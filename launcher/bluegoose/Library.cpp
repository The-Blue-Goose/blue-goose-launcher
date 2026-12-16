// SPDX-License-Identifier: GPL-3.0-only
#include "Library.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>

namespace BlueGoose {
namespace {
constexpr int maxRepos = 16;
constexpr int maxProfileBytes = 12 * 1024 * 1024;

QString invalidProfile()
{
    return QObject::tr("The saved library has invalid repository or visibility data.");
}

QStringList sortedKeys(const QSet<QString>& keys)
{
    QStringList list = keys.values();
    list.sort();
    return list;
}
}  // namespace

QUrl repositoryIndex(const QUrl& url)
{
    // Show the resolved file address in review and persist that same address.
    // Never forward a query, embedded credentials or a nonstandard port.
    if (url.scheme() != "https" || url.authority() != "github.com" || url.hasQuery() || url.hasFragment())
        return url;
    static const QRegularExpression root(R"(^/([A-Za-z0-9][A-Za-z0-9-]{0,38}/[A-Za-z0-9_.-]{1,100})/?$)");
    const auto match = root.match(url.path(QUrl::FullyEncoded));
    if (!match.hasMatch())
        return url;
    const auto name = match.captured(1);
    if (name.endsWith("/.") || name.endsWith("/.."))
        return url;
    return QUrl("https://raw.githubusercontent.com/" + name + "/HEAD/bluegoose.json");
}

bool isRepoUrl(const QUrl& url)
{
    return validUrl(url) && url.host() != "github.com" && url.fileName() != "live.json" &&
           (url.path().endsWith(".json", Qt::CaseInsensitive) || url.path().endsWith(".bluegoose", Qt::CaseInsensitive));
}

int Library::indexOf(const QUrl& url) const
{
    for (int i = 0; i < repos.size(); ++i)
        if (repos[i].url == url)
            return i;
    return -1;
}

QString Library::owner(const QString& key) const
{
    for (const auto& repo : repos)
        if (repo.keys.contains(key))
            return repo.name;
    return {};
}

QString Library::apply(const QUrl& url, const Collection& incoming, RepoChanges& changes)
{
    changes = {};
    if (!isRepoUrl(url))
        return QObject::tr("Use a direct HTTPS collection link without a pack fragment.");
    int position = indexOf(url);
    if (position < 0 && repos.size() >= maxRepos)
        return QObject::tr("You can follow up to 16 repositories.");
    if (position >= 0 && repos.at(position).id != incoming.id)
        return QObject::tr("The collection ID changed. Check the publisher before following this address again.");
    if (incoming.entries.isEmpty())
        return QObject::tr("The repository has no entries.");

    Repository repo{ url, incoming.id, incoming.name, {} };
    QSet<QString> ids;
    for (const auto& pack : incoming.entries) {
        if (ids.contains(pack.id))
            return QObject::tr("Each pack in a repository needs a different ID.");
        ids.insert(pack.id);
        repo.keys.append(pack.key());
    }

    // Match by ID and full update source. Never change the backend of an
    // existing instance. Removing a listing simply detaches the saved entry.
    QHash<QString, int> rows;
    for (int i = 0; i < entries.size(); ++i)
        rows.insert(entries.at(i).key(), i);
    if (position < 0)
        position = repos.size();
    QSet<QString> earlier;
    for (int i = 0; i < position; ++i)
        for (const auto& key : repos.at(i).keys)
            earlier.insert(key);
    for (int i = 0; i < repo.keys.size(); ++i) {
        const auto& pack = incoming.entries.at(i);
        const auto& key = repo.keys.at(i);
        const int row = rows.value(key, -1);
        if (row < 0) {
            entries.append(pack);
            ++changes.added;
        } else if (!earlier.contains(key) && entries.at(row).toJson() != pack.toJson()) {
            entries[row] = pack;
            ++changes.updated;
        }
    }
    if (position == repos.size()) {
        repos.append(repo);
        changes.changed = true;
    } else {
        const auto& previous = repos.at(position);
        for (const auto& key : previous.keys)
            if (!repo.keys.contains(key))
                ++changes.retained;
        changes.changed = changes.added || changes.updated || previous.name != repo.name || previous.keys != repo.keys;
        if (changes.changed)
            repos[position] = repo;
    }
    return {};
}

QString Library::decode(const QByteArray& bytes)
{
    if (bytes.size() > maxProfileBytes)
        return QObject::tr("The local library exceeds 12 MiB.");
    auto root = QJsonDocument::fromJson(bytes).object();
    if (!root.contains("libraryVersion"))
        return parse(bytes);  // original schema 1 snapshot
    if (root.take("libraryVersion").toInt() != 1)
        return invalidProfile();
    const auto sources = root.take("repositories");
    const auto hiddenKeys = root.take("hidden");
    if (!sources.isArray() || sources.toArray().size() > maxRepos || !hiddenKeys.isArray())
        return invalidProfile();
    const auto error = readObject(root, true);
    if (!error.isEmpty())
        return error;
    QHash<QString, QString> known;
    for (const auto& entry : std::as_const(entries))
        known.insert(entry.key(), entry.id);
    for (const auto& item : sources.toArray()) {
        const auto object = item.toObject();
        Repository repo{ QUrl(object["url"].toString(), QUrl::StrictMode), object["id"].toString(), object["name"].toString(), {} };
        const auto keys = object["keys"].toArray();
        if (object.size() != 4 || !isRepoUrl(repo.url) || indexOf(repo.url) >= 0 || !validId(repo.id) || repo.name.trimmed().isEmpty() ||
            repo.name.size() > 120 || keys.isEmpty() || keys.size() > 256)
            return invalidProfile();
        QSet<QString> ids;
        for (const auto& ref : keys) {
            const auto key = ref.toString();
            if (!known.contains(key) || ids.contains(known.value(key)))
                return invalidProfile();
            ids.insert(known.value(key));
            repo.keys.append(key);
        }
        repos.append(repo);
    }
    for (const auto& ref : hiddenKeys.toArray()) {
        const auto key = ref.toString();
        if (!validId(key))
            return invalidProfile();
        hidden.insert(key);
    }
    return {};
}

QString Library::loadProfile(const QString& path)
{
    QFile file(path);
    if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly))
        return QObject::tr("Cannot read the saved library.");
    Library next;
    const auto error = next.decode(file.read(maxProfileBytes + 1));
    if (error.isEmpty())
        *this = std::move(next);
    return error;
}

QString Library::saveProfile(const QString& path) const
{
    auto bytes = encode();
    if (!repos.isEmpty() || !hidden.isEmpty() || entries.isEmpty() || entries.size() > 256 || bytes.size() > 1024 * 1024) {
        auto root = QJsonDocument::fromJson(bytes).object();
        QJsonArray sources;
        for (const auto& repo : repos)
            sources.append(QJsonObject{ { "url", repo.url.toString(QUrl::FullyEncoded) },
                                        { "id", repo.id },
                                        { "name", repo.name },
                                        { "keys", QJsonArray::fromStringList(repo.keys) } });
        root["libraryVersion"] = 1;
        root["repositories"] = sources;
        root["hidden"] = QJsonArray::fromStringList(sortedKeys(hidden));
        bytes = QJsonDocument(root).toJson(QJsonDocument::Compact);
    }
    Library check;
    const auto error = check.decode(bytes);
    if (!error.isEmpty())
        return error;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return file.errorString();
    return {};
}
}  // namespace BlueGoose
