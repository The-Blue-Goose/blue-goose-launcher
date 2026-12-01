// SPDX-License-Identifier: GPL-3.0-only
#include "OfficialPack.h"

#include "Application.h"
#include "InstanceList.h"
#include "launch/LaunchTask.h"
#include "launch/steps/LaunchCommand.h"
#include "minecraft/PackProfile.h"

#include <algorithm>
#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>
#include <toml++/toml.h>

namespace BlueGoose {
const std::vector<Pack>& packs()
{
    static const std::vector<Pack> result{
        { "keep-creating", "Create: Keep creating", "Engineering", "Build a workshop by the water. Turn a single spinning shaft into a factory of your own design." },
        { "cobblemon-refined", "Cobblemon Refined", "Exploration", "Set out from camp, discover wild companions and build a team for the road ahead." },
        { "create-cobblemon", "Create: Cobblemon", "Machines & companions", "Lay track between habitats and take your team aboard. Mechanical invention meets creature collecting." },
        { "vanilla-with-sprinkles", "Vanilla with Sprinkles", "Survival", "Plant a garden, follow a river and make a home. Familiar survival with a few extra touches." },
    };
    return result;
}

namespace {
const QString repo = "https://raw.githubusercontent.com/The-Blue-Goose/blue-goose-packs/";
const QMap<QString, QString> loaders{
    { "fabric", "net.fabricmc.fabric-loader" }, { "quilt", "org.quiltmc.quilt-loader" },
    { "forge", "net.minecraftforge" }, { "neoforge", "net.neoforged" }
};

void fetch(QUrl url, QObject* context, std::function<void(QByteArray, QString)> done, bool channel)
{
    // A live pointer changes when the server deploys. Immutable manifests and files can use the CDN cache.
    if (channel) url.setQuery("check=" + QString::number(QDateTime::currentMSecsSinceEpoch()));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, APPLICATION->getUserAgent().toUtf8());
    if (channel) request.setRawHeader("Cache-Control", "no-cache");
    request.setTransferTimeout(20000);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    auto* reply = APPLICATION->network()->get(request);
    QObject::connect(context, &QObject::destroyed, reply, &QNetworkReply::abort);
    QObject::connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    QObject::connect(reply, &QNetworkReply::finished, context, [reply, done, channel] {
        if (reply->error() != QNetworkReply::NoError) {
            const bool missing = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 404;
            done({}, channel && missing ? QObject::tr("Awaiting the first server release.") : reply->errorString());
            return;
        }
        done(reply->readAll(), {});
    });
}

} // namespace

QString Release::readManifest(const QByteArray& bytes)
{
    toml::table pack;
#if TOML_EXCEPTIONS
    try {
        pack = toml::parse(bytes.toStdString());
    } catch (const std::exception& e) {
        return QString::fromUtf8(e.what());
    }
#else
    auto parsed = toml::parse(bytes.toStdString());
    if (!parsed)
        return QObject::tr("Invalid pack.toml.");
    pack = std::move(parsed).table();
#endif
    auto versions = pack["versions"].as_table();
    if (!versions || !pack["versions"]["minecraft"].is_string())
        return QObject::tr("The pack must specify a Minecraft version.");
    QJsonArray entries;
    for (const auto& [key, value] : *versions) {
        const QString name = QString::fromStdString(std::string(key.str()));
        const auto componentVersion = value.value<std::string>();
        if (!componentVersion || componentVersion->empty() || (name != "minecraft" && !loaders.contains(name)))
            return QObject::tr("Unsupported pack version field: %1").arg(name);
        QJsonObject component{ { "uid", name == "minecraft" ? "net.minecraft" : loaders.value(name) },
                               { "version", QString::fromStdString(*componentVersion) } };
        if (name == "minecraft") {
            component.insert("important", true);
            entries.prepend(component);
        } else {
            entries.append(component);
        }
    }
    if (entries.size() > 2)
        return QObject::tr("A pack can use one mod loader.");
    components = { { "formatVersion", 1 }, { "components", entries } };
    version = QString::fromStdString(pack["version"].value_or(std::string("")));
    return {};
}

QJsonObject Release::mergeComponents(const QJsonObject& current) const
{
    auto result = current;
    auto entries = components["components"].toArray();
    for (const auto& entry : current["components"].toArray()) {
        const auto uid = entry.toObject()["uid"].toString();
        if (uid != "net.minecraft" && uid != "net.fabricmc.intermediary" && !loaders.values().contains(uid))
            entries.append(entry);
    }
    result.insert("formatVersion", 1);
    result.insert("components", entries);
    return result;
}

namespace {
bool writeFile(const QString& path, const QByteArray& data)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

class CheckRelease final : public LaunchStep {
public:
    CheckRelease(LaunchTask* task, std::shared_ptr<Release> release) : LaunchStep(task), m_release(std::move(release)) {}
    void executeTask() override
    {
        auto* inst = m_parent->instance();
        emit logLine(tr("Checking the official server release…"), MessageLevel::Launcher);
        fetchRelease(inst->getManagedPackID(), this, [this, inst](Release release, QString error) {
            if (!isRunning()) return;
            if (!error.isEmpty()) { emitFailed(error); return; }
            auto* profile = inst->getPackProfile();
            if (profile->getCurrentTask()) {
                emitFailed(tr("Instance components are being updated. Try again when the update finishes."));
                return;
            }
            profile->saveNow();
            // Preserve Prism's dependency cache when the required components already match.
            QMap<QString, QString> wanted;
            for (const auto entry : release.components["components"].toArray()) {
                auto c = entry.toObject();
                wanted.insert(c["uid"].toString(), c["version"].toString());
            }
            QStringList managed = loaders.values();
            managed.append("net.minecraft");
            for (const auto& uid : managed) {
                if (profile->getComponentVersion(uid) != wanted.value(uid)) {
                    const auto path = QDir(inst->instanceRoot()).filePath("mmc-pack.json");
                    QFile currentFile(path);
                    if (!currentFile.open(QIODevice::ReadOnly)) {
                        emitFailed(tr("Could not read the instance components."));
                        return;
                    }
                    QJsonParseError parseError;
                    const auto current = QJsonDocument::fromJson(currentFile.readAll(), &parseError);
                    if (parseError.error != QJsonParseError::NoError || !current.isObject() ||
                        !current.object().value("components").isArray()) {
                        emitFailed(tr("The instance component file is invalid."));
                        return;
                    }
                    currentFile.close();
                    if (!writeFile(path, QJsonDocument(release.mergeComponents(current.object())).toJson())) {
                        emitFailed(tr("Could not save the official Minecraft and loader versions."));
                        return;
                    }
                    break;
                }
            }
            *m_release = std::move(release);
            emitSucceeded();
        });
    }
private:
    std::shared_ptr<Release> m_release;
};
}

void fetchRelease(const QString& id, QObject* context, ReleaseCallback done)
{
    if (std::none_of(packs().begin(), packs().end(), [&id](const Pack& pack) { return pack.id == id; })) {
        done({}, QObject::tr("Unknown official pack."));
        return;
    }
    fetch(QUrl(repo + "live/" + id + ".txt"), context, [id, context, done](QByteArray data, QString error) {
        if (!error.isEmpty()) { done({}, error); return; }
        const auto commit = QString::fromLatin1(data.trimmed());
        static const QRegularExpression validCommit("^[0-9a-f]{40}$");
        if (!validCommit.match(commit).hasMatch()) { done({}, QObject::tr("Invalid server release commit.")); return; }
        const QUrl manifest(repo + commit + "/" + id + "/pack.toml");
        fetch(manifest, context, [manifest, done](QByteArray bytes, QString failure) {
            Release release;
            release.manifest = manifest;
            if (failure.isEmpty()) failure = release.readManifest(bytes);
            done(release, failure);
        }, false);
    }, true);
}

MinecraftInstance* installed(const Pack& pack)
{
    auto list = APPLICATION->instances();
    for (int i = 0; i < list->count(); ++i) {
        auto* inst = list->at(i);
        if (inst->getManagedPackType() == "bluegoose" && inst->getManagedPackID() == pack.id)
            return inst;
    }
    return nullptr;
}

MinecraftInstance* ensureInstance(const Pack& pack, const Release& release, QString& error)
{
    if (auto* existing = installed(pack)) return existing;
    auto list = APPLICATION->instances();
    QDir root(list->primaryDir());
    const QString id = "tbg-" + pack.id;
    const QString staging = root.filePath(".tbg-staging");
    if (!QDir().mkpath(staging)) { error = QObject::tr("Could not create the instance staging folder."); return nullptr; }
    QTemporaryDir dir(staging + "/install-XXXXXX");
    const QByteArray config = ("[General]\nInstanceType=OneSix\nManagedPack=true\nManagedPackType=bluegoose\nManagedPackID=" +
                               pack.id + "\nname=" + pack.title + "\n").toUtf8();
    if (!dir.isValid() || list->getInstanceById(id) || !writeFile(dir.filePath("instance.cfg"), config) ||
        !writeFile(dir.filePath("mmc-pack.json"), QJsonDocument(release.components).toJson()) ||
        !root.rename(dir.path(), root.filePath(id))) {
        error = QObject::tr("Could not create %1. Check folder permissions and whether that instance ID is already in use.").arg(id);
        return nullptr;
    }
    dir.setAutoRemove(false);
    list->loadList();
    if (auto* inst = installed(pack)) {
        list->setInstanceGroup(inst->id(), "TBG Packs");
        return inst;
    }
    error = QObject::tr("Prism could not load the new instance.");
    return nullptr;
}

void appendReleaseCheck(LaunchTask* task, std::shared_ptr<Release> release)
{
    task->appendStep(makeShared<CheckRelease>(task, std::move(release)));
}

void appendPackSync(LaunchTask* task, std::shared_ptr<Release> release)
{
    auto args = [task, release] {
        const QString jar = APPLICATION->getJarPath("packwiz-installer.jar");
        if (jar.isEmpty() || release->manifest.isEmpty()) return QStringList{};
        return QStringList{ task->instance()->settings()->get("JavaPath").toString(), "-cp", jar,
                            "link.infra.packwiz.installer.Main", "-g", "-s", "client", release->manifest.toString() };
    };
    auto sync = makeShared<LaunchCommand>(task, args, QObject::tr("Official pack update"));
    sync->setWorkingDirectory(task->instance()->gameRoot());
    task->appendStep(sync);
}
}
