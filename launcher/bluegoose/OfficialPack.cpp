// SPDX-License-Identifier: GPL-3.0-only
#include "OfficialPack.h"

#include "Application.h"
#include "InstanceList.h"
#include "launch/LaunchTask.h"
#include "launch/steps/LaunchCommand.h"
#include "minecraft/PackProfile.h"

#include <toml++/toml.h>
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTemporaryDir>
#include <algorithm>
#include "Fetch.h"
#include "Library.h"

namespace BlueGoose {
QString libraryPath()
{
    return QDir(APPLICATION->dataRoot()).filePath("bluegoose-library.json");
}

Pack forInstance(MinecraftInstance* inst)
{
    Pack p;
    p.title = inst->name();
    p.instance = inst->uuid();
    if (p.instance.isEmpty())
        p.instance = inst->id();
    auto type = inst->getManagedPackType();
    if (type == "modrinth" || type == "flame" || type == "ftb") {
        p.provider = type == "flame" ? "curseforge" : type;
        p.project = inst->getManagedPackID();
    }
    if (type == "bluegoose" && validId(inst->getManagedPackID()) && inst->getManagedPackID().size() < 64)
        p.legacy = inst->getManagedPackID();
    return p;
}

QList<Pack> homePacks(const Collection& collection)
{
    auto result = collection.entries;
    QSet<QString> known;
    for (const auto& p : collection.entries)
        known.insert(p.key());
    auto instances = APPLICATION->instances();
    for (int i = 0; i < instances->count(); ++i) {
        auto* inst = instances->at(i);
        if (inst->getManagedPackType() == "bluegoose" && known.contains(inst->getManagedPackID()))
            continue;
        result.append(forInstance(inst));
    }
    return result;
}

namespace {
const QString repo = "https://raw.githubusercontent.com/The-Blue-Goose/blue-goose-packs/";
const QMap<QString, QString> loaders{ { "fabric", "net.fabricmc.fabric-loader" },
                                      { "quilt", "org.quiltmc.quilt-loader" },
                                      { "forge", "net.minecraftforge" },
                                      { "neoforge", "net.neoforged" } };
const auto loaderIds = loaders.values();

}  // namespace

QString Release::readManifest(const QByteArray& bytes)
{
    version.clear();
    components = {};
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
        const auto text = QString::fromStdString(*componentVersion);
        // Component versions become local metadata filenames. Allow legacy names with spaces.
        if (text.size() > 128 || text != text.trimmed() || text == "." || text == ".." || text.contains('/') || text.contains('\\') ||
            text.contains(':') || std::any_of(text.cbegin(), text.cend(), [](QChar c) { return !c.isPrint(); }))
            return QObject::tr("Invalid version for %1.").arg(name);
        QJsonObject component{ { "uid", name == "minecraft" ? "net.minecraft" : loaders.value(name) }, { "version", text } };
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
        if (uid != "net.minecraft" && uid != "net.fabricmc.intermediary" && !loaderIds.contains(uid))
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

}  // namespace

QString Release::syncComponents(const QString& path) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QObject::tr("Could not read the instance components.");
    const auto current = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    if (current.value("formatVersion").toInt() != 1 || !current.value("components").isArray())
        return QObject::tr("Invalid or unsupported instance component file.");

    // Check the file Prism is about to reload, including disabled or duplicate loaders.
    // A failed or interrupted launch can leave the in-memory profile one revision behind.
    QMap<QString, QString> required;
    for (const auto entry : components["components"].toArray()) {
        const auto c = entry.toObject();
        required.insert(c["uid"].toString(), c["version"].toString());
    }
    if (!required.contains("net.minecraft"))
        return QObject::tr("The pack must specify a Minecraft version.");

    bool changed = false;
    for (const auto entry : current["components"].toArray()) {
        const auto c = entry.toObject();
        const auto uid = c["uid"].toString();
        if (uid.isEmpty())
            return QObject::tr("Invalid instance component.");
        if (uid != "net.minecraft" && !loaderIds.contains(uid))
            continue;
        const auto expected = required.take(uid);
        if (expected.isEmpty() || c["version"].toString() != expected || c["disabled"].toBool())
            changed = true;
    }
    if (!changed && required.isEmpty())
        return {};  // Keep the existing dependency cache and avoid a write on normal launches.
    if (!writeFile(path, QJsonDocument(mergeComponents(current)).toJson()))
        return QObject::tr("Could not save the required Minecraft and loader versions.");
    return {};
}

namespace {
class CheckRelease final : public LaunchStep {
   public:
    CheckRelease(LaunchTask* task, std::shared_ptr<Release> release) : LaunchStep(task), m_release(std::move(release))
    {
        setAbortable(true);
    }
    void executeTask() override
    {
        auto* inst = m_parent->instance();
        emit logLine(tr("Checking the pack release…"), MessageLevel::Launcher);
        fetchRelease(inst->getManagedPackID(), this, [this, inst](Release release, QString error) {
            if (!isRunning())
                return;
            if (!error.isEmpty()) {
                emitFailed(error);
                return;
            }
            auto* profile = inst->getPackProfile();
            if (profile->getCurrentTask()) {
                emitFailed(tr("Instance components are being updated. Try again when the update finishes."));
                return;
            }
            if (!profile->saveNow()) {
                emitFailed(tr("Could not save pending changes to the instance components."));
                return;
            }
            const auto failure = release.syncComponents(QDir(inst->instanceRoot()).filePath("mmc-pack.json"));
            if (!failure.isEmpty()) {
                emitFailed(failure);
                return;
            }
            *m_release = std::move(release);
            emitSucceeded();
        });
    }

   private:
    std::shared_ptr<Release> m_release;
};
}  // namespace

void fetchRelease(const QString& id, QObject* context, ReleaseCallback done)
{
    auto getManifest = [context, done](QUrl url, QString revision = {}, QByteArray digest = {}) {
        fetch(url, context, [=](QByteArray data, QString error) {
            Release release;
            release.manifest = url;
            release.revision = revision;
            release.digest = QCryptographicHash::hash(data, QCryptographicHash::Sha256);
            if (error.isEmpty() && !digest.isEmpty() && release.digest != digest)
                error = QObject::tr("The pack.toml checksum differs from the published release.");
            if (error.isEmpty())
                error = release.readManifest(data);
            done(release, error);
        });
    };
    // Short managed IDs belong to existing pre-0.2 instances. No legacy catalog is shipped.
    if (validId(id) && id.size() < 64) {
        fetch(
            QUrl(repo + "live/" + id + ".txt"), context,
            [=](QByteArray data, QString error) {
                const auto commit = QString::fromLatin1(data.trimmed());
                static const QRegularExpression sha("^[0-9a-f]{40}$");
                if (!error.isEmpty())
                    return done({}, error);
                if (!sha.match(commit).hasMatch())
                    return done({}, QObject::tr("Invalid release commit."));
                getManifest(QUrl(repo + commit + "/" + id + "/pack.toml"), commit);
            },
            128);
        return;
    }
    Library library;
    auto failure = library.loadProfile(libraryPath());
    if (!failure.isEmpty())
        return done({}, failure);
    for (const auto& pack : library.entries) {
        if (pack.key() != id)
            continue;
        if (!pack.manifest.isEmpty())
            return getManifest(pack.manifest);
        if (pack.channel.isEmpty())
            break;
        fetch(
            pack.channel, context,
            [=](QByteArray data, QString error) {
                QUrl manifest;
                QString revision;
                QByteArray digest;
                if (error.isEmpty())
                    error = parseChannel(data, pack, manifest, digest, revision);
                if (!error.isEmpty())
                    return done({}, error);
                getManifest(manifest, revision, digest);
            },
            65536);
        return;
    }
    done({}, QObject::tr("No active update source for this pack."));
}

MinecraftInstance* installed(const Pack& pack)
{
    auto list = APPLICATION->instances();
    if (!pack.instance.isEmpty())
        return list->getInstanceById(pack.instance);
    for (int i = 0; i < list->count(); ++i) {
        auto* inst = list->at(i);
        if (inst->getManagedPackType() == "bluegoose" && inst->getManagedPackID() == pack.key())
            return inst;
    }
    return nullptr;
}

MinecraftInstance* ensureInstance(const Pack& pack, const Release& release, QString& error)
{
    if (auto* existing = installed(pack))
        return existing;
    if (!pack.portable() || pack.updateLink().isEmpty() || release.components.isEmpty()) {
        error = QObject::tr("This pack has no verified release.");
        return nullptr;
    }
    auto list = APPLICATION->instances();
    QDir root(list->primaryDir());
    const QString id = "bg-" + pack.key().left(20);
    const QString staging = root.filePath(".tbg-staging");
    if (!QDir().mkpath(staging)) {
        error = QObject::tr("Could not create the instance staging folder.");
        return nullptr;
    }
    QTemporaryDir dir(staging + "/install-XXXXXX");
    const QByteArray config =
        ("[General]\nInstanceType=OneSix\nManagedPack=true\nManagedPackType=bluegoose\nManagedPackID=" + pack.key() + "\nname=" + id + "\n")
            .toUtf8();
    if (!dir.isValid() || list->getInstanceById(id) || !writeFile(dir.filePath("instance.cfg"), config) ||
        !writeFile(dir.filePath("mmc-pack.json"), QJsonDocument(release.components).toJson()) ||
        !root.rename(dir.path(), root.filePath(id))) {
        error = QObject::tr("Could not create %1. Check folder permissions and whether that instance ID is already in use.").arg(id);
        return nullptr;
    }
    dir.setAutoRemove(false);
    list->loadList();
    if (auto* inst = installed(pack)) {
        inst->setName(pack.title);
        list->setInstanceGroup(inst->id(), "Blue Goose");
        return inst;
    }
    error = QObject::tr("Prism could not load the new instance.");
    return nullptr;
}

void appendReleaseCheck(LaunchTask* task, std::shared_ptr<Release> release)
{
    task->appendStep(makeShared<CheckRelease>(task, std::move(release)));
}

// The installer reads the manifest again. Stop before starting Minecraft if the
// publisher moved the channel or the manifest changed while the installer ran.
class VerifyRelease final : public LaunchStep {
   public:
    VerifyRelease(LaunchTask* task, std::shared_ptr<Release> release) : LaunchStep(task), m_release(std::move(release)) {}
    void executeTask() override
    {
        fetchRelease(m_parent->instance()->getManagedPackID(), this, [this](Release current, QString error) {
            if (!isRunning())
                return;
            if (!error.isEmpty())
                return emitFailed(error);
            if (current.digest != m_release->digest || current.manifest != m_release->manifest || current.revision != m_release->revision)
                return emitFailed(tr("The pack changed during installation. Retry to use the latest release."));
            emitSucceeded();
        });
    }

   private:
    std::shared_ptr<Release> m_release;
};

void appendPackSync(LaunchTask* task, std::shared_ptr<Release> release)
{
    auto args = [task, release] {
        const QString jar = APPLICATION->getJarPath("packwiz-installer.jar");
        if (jar.isEmpty() || release->manifest.isEmpty())
            return QStringList{};
        return QStringList{ task->instance()->settings()->get("JavaPath").toString(),
                            "-cp",
                            jar,
                            "link.infra.packwiz.installer.Main",
                            "-g",
                            "-s",
                            "client",
                            release->manifest.toString() };
    };
    auto sync = makeShared<LaunchCommand>(task, args, QObject::tr("Packwiz update"));
    sync->setWorkingDirectory(task->instance()->gameRoot());
    task->appendStep(sync);
    task->appendStep(makeShared<VerifyRelease>(task, release));
}
}  // namespace BlueGoose
