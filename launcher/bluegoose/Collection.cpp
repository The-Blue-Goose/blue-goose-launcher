// SPDX-License-Identifier: GPL-3.0-only
#include "Collection.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <algorithm>

namespace BlueGoose {
namespace {
constexpr int maxEntries = 256;
constexpr qint64 maxBytes = 1024 * 1024;

bool plain(const QString& value, int limit)
{
    return !value.trimmed().isEmpty() && value.size() <= limit &&
           std::all_of(value.begin(), value.end(), [](QChar ch) { return ch.isPrint() || ch.isSurrogate(); });
}

bool fields(const QJsonObject& object, const QStringList& allowed)
{
    for (const auto& key : object.keys())
        if (!allowed.contains(key))
            return false;
    return true;
}

bool address(const QString& text)
{
    static const QRegularExpression pattern(R"(^[a-zA-Z0-9-]+(?:\.[a-zA-Z0-9-]+)*(?::[0-9]{1,5})?\z)");
    if (text.size() > 259 || !pattern.match(text).hasMatch())
        return false;
    auto port = text.section(':', 1).toUInt();
    return !text.contains(':') || (port > 0 && port <= 65535);
}

QString readPack(const QJsonObject& obj, Pack& p)
{
    if (!fields(obj, { "id", "name", "description", "source", "background", "logo", "server", "provider", "project" }))
        return QObject::tr("Unknown pack field.");
    p.id = obj["id"].toString();
    p.title = obj["name"].toString().trimmed();
    if (!validId(p.id) || !plain(p.title, 120))
        return QObject::tr("Use a lowercase pack ID and a name of up to 120 characters.");
    p.description = obj["description"].toString();
    if (obj.contains("description") && !plain(p.description, 600))
        return QObject::tr("Invalid description.");
    const auto source = obj["source"];
    if (!source.isNull()) {
        const auto spec = source.toObject();
        if (spec.size() != 1 || !fields(spec, { "manifest", "channel" }))
            return QObject::tr("Use one manifest or channel in source.");
        const bool direct = spec.contains("manifest");
        QUrl url(spec.begin().value().toString(), QUrl::StrictMode);
        if (url.hasFragment() && url.fragment() != "pack=" + p.id)
            return QObject::tr("Pack ID does not match the update link.");
        url.setFragment({});
        if (!validUrl(url) || url.fileName() != (direct ? "pack.toml" : "live.json"))
            return QObject::tr("Use a direct HTTPS pack.toml or channel URL.");
        (direct ? p.manifest : p.channel) = url;
    }
    for (const auto& field : { QString("background"), QString("logo") }) {
        if (!obj.contains(field))
            continue;
        auto& image = field == "background" ? p.background : p.logo;
        image = QUrl(obj[field].toString(), QUrl::StrictMode);
        if (!validUrl(image))
            return QObject::tr("Artwork needs a direct HTTPS link.");
    }
    p.server = obj["server"].toString();
    if (obj.contains("server") && !address(p.server))
        return QObject::tr("Expected a server hostname and optional port.");
    p.provider = obj["provider"].toString();
    p.project = obj["project"].toString();
    if (obj.contains("provider") || obj.contains("project")) {
        static const QRegularExpression modrinth(R"(^[a-zA-Z0-9_-]{1,128}\z)"), numeric(R"(^[1-9][0-9]{0,14}\z)");
        if (!(p.provider == "modrinth" && modrinth.match(p.project).hasMatch()) &&
            !((p.provider == "curseforge" || p.provider == "ftb") && numeric.match(p.project).hasMatch()))
            return QObject::tr("Supply a Modrinth project ID or a numeric CurseForge or FTB project ID.");
    }
    return {};
}
}  // namespace

bool validId(const QString& id)
{
    static const QRegularExpression re(R"(^[a-z0-9][a-z0-9-]{0,63}\z)");
    return re.match(id).hasMatch();
}

bool validUrl(const QUrl& url)
{
    const QString host = url.host();
    QHostAddress ip(host);
    return url.isValid() && url.scheme() == "https" && host.contains('.') && !host.endsWith('.') && !host.endsWith(".localhost") &&
           !host.endsWith(".local") && ip.isNull() && !url.authority().contains('@') && !url.hasQuery() && !url.hasFragment() &&
           url.toEncoded().size() <= 2048 && !url.fileName().isEmpty();
}

QString packKey(QString value)
{
    return QString::fromLatin1(QCryptographicHash::hash(value.toUtf8(), QCryptographicHash::Sha256).toHex());
}

QString Pack::key() const
{
    if (!legacy.isEmpty())
        return legacy;
    if (!instance.isEmpty())
        return packKey("instance:" + instance);
    return packKey(id + "|" + manifest.toString(QUrl::FullyEncoded) + "|" + channel.toString(QUrl::FullyEncoded));
}

QUrl Pack::updateLink() const
{
    QUrl url = channel.isEmpty() ? manifest : channel;
    if (!url.isEmpty())
        url.setFragment("pack=" + id);
    return url;
}

QString Pack::genre() const
{
    if (!legacy.isEmpty())
        return QObject::tr("Legacy instance");
    if (!instance.isEmpty() && provider == "ftb")
        return QStringLiteral("FTB");
    if (!instance.isEmpty())
        return provider.isEmpty() ? QObject::tr("Prism instance")
                                  : (provider == "modrinth" ? QStringLiteral("Modrinth") : QStringLiteral("CurseForge"));
    if (updateLink().isEmpty())
        return QObject::tr("Preview only");
    return (channel.isEmpty() ? QStringLiteral("packwiz") : QObject::tr("Release channel")) + "  /  " + updateLink().host();
}

QJsonObject Pack::toJson() const
{
    QJsonObject result{ { "id", id }, { "name", title }, { "source", QJsonValue::Null } };
    if (!updateLink().isEmpty())
        result["source"] = QJsonObject{ { channel.isEmpty() ? "manifest" : "channel", updateLink().toString(QUrl::FullyEncoded) } };
    if (!description.isEmpty())
        result["description"] = description;
    if (!server.isEmpty())
        result["server"] = server;
    if (!background.isEmpty())
        result["background"] = background.toString(QUrl::FullyEncoded);
    if (!logo.isEmpty())
        result["logo"] = logo.toString(QUrl::FullyEncoded);
    if (!provider.isEmpty()) {
        result["provider"] = provider;
        result["project"] = project;
    }
    return result;
}

QString fromLink(QUrl url, QString title, Pack& result)
{
    QString id;
    if (url.hasFragment()) {
        if (!url.fragment().startsWith("pack="))
            return QObject::tr("Expected #pack= followed by the full pack ID.");
        id = url.fragment().mid(5);
        url.setFragment({});
    } else {
        id = url.path().section('/', -2, -2).toLower();
        if (!validId(id))
            id = "pack-" + packKey(url.toString()).left(12);
    }
    if (title.isEmpty())
        title = id;
    if (url.fileName() != "pack.toml" && url.fileName() != "live.json")
        return QObject::tr("Expected pack.toml or live.json.");
    const QString type = url.fileName() == "pack.toml" ? "manifest" : "channel";
    Pack next;
    const auto error =
        readPack({ { "id", id }, { "name", title }, { "source", QJsonObject{ { type, url.toString(QUrl::FullyEncoded) } } } }, next);
    if (error.isEmpty())
        result = next;
    return error;
}

QByteArray Collection::encode() const
{
    QJsonArray packs;
    for (const auto& entry : entries)
        if (entry.portable())
            packs.append(entry.toJson());
    return QJsonDocument(QJsonObject{ { "schema", 1 }, { "id", id }, { "name", name }, { "packs", packs } }).toJson();
}

QString Collection::parse(const QByteArray& bytes)
{
    if (bytes.size() > maxBytes)
        return QObject::tr("Collection exceeds 1 MiB.");
    return readObject(QJsonDocument::fromJson(bytes).object(), false);
}

QString Collection::readObject(const QJsonObject& root, bool local)
{
    if (!fields(root, { "schema", "id", "name", "packs" }) || root["schema"].toInt() != 1 || !validId(root["id"].toString()) ||
        !plain(root["name"].toString(), 120))
        return QObject::tr("Expected a Blue Goose schema 1 collection with an ID and name.");
    const auto array = root["packs"].toArray();
    if (!root["packs"].isArray() || (local && array.size() > 1024))
        return QObject::tr("Expected a pack list with up to 1,024 saved entries.");
    if (!local && (array.isEmpty() || array.size() > maxEntries))
        return QObject::tr("A collection must contain 1–256 packs.");
    Collection next{ root["id"].toString(), root["name"].toString(), {} };
    QSet<QString> seen;
    for (const auto& item : array) {
        Pack pack;
        const auto error = readPack(item.toObject(), pack);
        if (!error.isEmpty())
            return QObject::tr("Pack %1 — %2").arg(next.entries.size() + 1).arg(error);
        if (seen.contains(pack.key()))
            return QObject::tr("Duplicate pack and source.");
        seen.insert(pack.key());
        next.entries.append(pack);
    }
    *this = next;
    return {};
}

void Collection::merge(const Pack& pack)
{
    for (auto& entry : entries)
        if (entry.key() == pack.key()) {
            entry = pack;
            return;
        }
    entries.append(pack);
}

QString Collection::load(const QString& filename)
{
    QFile file(filename);
    if (!QFileInfo(filename).isFile())
        return QObject::tr("Select a regular collection file.");
    if (!file.open(QIODevice::ReadOnly))
        return file.errorString();
    return parse(file.read(maxBytes + 1));
}

QString Collection::save(const QString& filename) const
{
    const QByteArray data = encode();
    Collection check;
    auto error = check.parse(data);
    if (!error.isEmpty())
        return error;
    QSaveFile file(filename);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        return file.errorString();
    return {};
}

QString parseChannel(const QByteArray& data, const Pack& pack, QUrl& manifest, QByteArray& digest, QString& revision)
{
    const auto obj = QJsonDocument::fromJson(data).object();
    manifest = QUrl(obj["manifest"].toString(), QUrl::StrictMode);
    revision = obj["revision"].toString();
    static const QRegularExpression hash(R"(^[0-9a-f]{64}\z)");
    if (!validUrl(manifest) || !manifest.path().endsWith("/pack.toml") || manifest.authority() != pack.channel.authority() ||
        !plain(revision, 80) || !hash.match(obj["sha256"].toString()).hasMatch() || (obj.contains("id") && obj["id"].toString() != pack.id))
        return QObject::tr("Invalid channel, pack ID, manifest host or SHA-256.");
    digest = QByteArray::fromHex(obj["sha256"].toString().toLatin1());
    return {};
}
}  // namespace BlueGoose
