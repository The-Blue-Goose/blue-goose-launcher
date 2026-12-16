// SPDX-License-Identifier: GPL-3.0-only
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>
#include "bluegoose/Artwork.h"
#include "bluegoose/Library.h"
#include "bluegoose/OfficialPack.h"

class BlueGooseReleaseTest : public QObject {
    Q_OBJECT
   private slots:
    void previewOnly()
    {
        BlueGoose::Collection sample;
        QVERIFY(sample.load(QFINDTESTDATA("../docs/examples/preview.json")).isEmpty());
        QCOMPARE(sample.entries.size(), 2);
        for (const auto& pack : std::as_const(sample.entries)) {
            QVERIFY(pack.updateLink().isEmpty());
            QVERIFY(pack.toJson().value("source").isNull());
        }
        auto previous = sample.encode();
        sample.entries.append(sample.entries.front());
        BlueGoose::Collection check;
        QVERIFY(!check.parse(sample.encode()).isEmpty());
        QVERIFY(check.parse(previous).isEmpty());
    }
    void portableCollections()
    {
        using namespace BlueGoose;
        Collection sample;
        auto error = sample.load(QFINDTESTDATA("../docs/examples/collection.json"));
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(sample.entries.size(), 2);
        const auto channel = sample.entries.last();
        QCOMPARE(channel.updateLink().fragment(), "pack=railway-survival");
        Pack imported;
        QVERIFY(fromLink(channel.updateLink(), "Other name", imported).isEmpty());
        QCOMPARE(imported.key(), channel.key());
        sample.merge(channel);
        QCOMPARE(sample.entries.size(), 2);
        auto local = channel;
        local.instance = "local-instance";
        sample.entries.append(local);
        QVERIFY(!sample.encode().contains("local-instance"));
        Collection copy;
        QVERIFY(copy.parse(sample.encode()).isEmpty());
        QCOMPARE(copy.entries.size(), 2);
        QCOMPARE(copy.entries.last().logo, channel.logo);
        QCOMPARE(copy.entries.last().background, channel.background);
        QCOMPARE(copy.entries.last().server, channel.server);
        QCOMPARE(copy.entries.last().key(), channel.key());
        QVERIFY(!copy.entries.last().channel.hasFragment());
        auto another = channel;
        another.channel.setHost("another.example.org");
        copy.merge(another);
        QCOMPARE(copy.entries.size(), 3);
        QTemporaryDir dir;
        auto path = dir.filePath("list.json");
        QVERIFY(copy.save(path).isEmpty());
        QVERIFY(sample.load(path).isEmpty());
        QCOMPARE(sample.entries.size(), 3);
    }

    void invalidCollectionsLeaveLibraryIntact()
    {
        using namespace BlueGoose;
        Collection collection;
        QByteArray good =
            "{\"schema\":1,\"name\":\"Group\",\"id\":\"group\",\"packs\":[{\"id\":\"one\",\"name\":\"One\",\"source\":{\"manifest\":"
            "\"https://packs.example.org/one/pack.toml#pack=one\"}}]}";
        QVERIFY(collection.parse(good).isEmpty());
        const auto before = collection.encode();
        for (const auto& invalid : QList<QByteArray>{
                 "http://packs.example.org/pack.toml", "file:///pack.toml", "https://127.0.0.1/pack.toml", "https://a.local/pack.toml",
                 "https://user:secret@packs.example.org/pack.toml", "https://packs.example.org/pack.toml?token=x",
                 "https://packs.example.org/pack.toml#pack=other", "https://packs.example.org/page.html" }) {
            auto data = good;
            data.replace("https://packs.example.org/one/pack.toml#pack=one", invalid);
            QVERIFY2(!collection.parse(data).isEmpty(), invalid.constData());
            QCOMPARE(collection.encode(), before);
        }
        QVERIFY(!collection.parse(QByteArray(good).replace("\"schema\":1", "\"schema\":2")).isEmpty());
        QVERIFY(!collection.parse(QByteArray(good).replace("\"source\":", "\"command\":\"x\",\"source\":")).isEmpty());
        QVERIFY(
            !collection.parse(QByteArray(good).replace("\"manifest\":", "\"channel\":\"https://example.org/x\",\"manifest\":")).isEmpty());
        QVERIFY(!collection.parse(QByteArray(1024 * 1024 + 1, ' ')).isEmpty());
        QCOMPARE(collection.encode(), before);
    }

    void repoAddresses()
    {
        using namespace BlueGoose;
        const QUrl project("https://github.com/Example-Team/Club_packs/");
        const QUrl raw("https://raw.githubusercontent.com/Example-Team/Club_packs/HEAD/bluegoose.json");
        QCOMPARE(repositoryIndex(project), raw);
        QVERIFY(isRepoUrl(raw));
        QVERIFY(isRepoUrl(repositoryIndex(QUrl("https://packs.example.org/repo.bluegoose"))));
        for (const QString text : { "https://github.com/example/pack?key=a", "http://github.com/example/pack",
                                    "https://git@github.com/example/pack", "https://github.com/example/pack/blob/main/list.json",
                                    "https://github.com/example/pack#readme", "https://github.com/example/.." }) {
            const QUrl rejected(text);
            QCOMPARE(repositoryIndex(rejected), rejected);
            QVERIFY(!isRepoUrl(rejected));
        }
    }

    void repoLifecycle()
    {
        using namespace BlueGoose;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("profile.json");
        Collection snapshot;
        QVERIFY(snapshot.load(QFINDTESTDATA("../docs/examples/collection.json")).isEmpty());
        QVERIFY(snapshot.save(path).isEmpty());
        Library library;
        QVERIFY(library.loadProfile(path).isEmpty());
        auto url = QUrl("https://packs.example.org/repo.json");
        RepoChanges delta;
        const auto first = snapshot.entries.at(0);
        const auto other = snapshot.entries.at(1);
        library.hidden.insert(first.key());
        QVERIFY(library.apply(url, snapshot, delta).isEmpty());
        QVERIFY(delta.changed);
        QCOMPARE(delta.added, 0);
        QVERIFY(library.saveProfile(path).isEmpty());
        Library restored;
        QVERIFY(restored.loadProfile(path).isEmpty());
        QVERIFY(restored.hidden.contains(first.key()));
        QCOMPARE(restored.repos.size(), 1);
        QCOMPARE(restored.owner(first.key()), snapshot.name);
        QVERIFY(restored.apply(url, snapshot, delta).isEmpty());
        QVERIFY(!delta.changed);
        snapshot.entries[0].title = "New name";
        snapshot.entries[0].server = "play.example.org";
        snapshot.entries.removeLast();
        auto newEntry = first;
        newEntry.id = "new-pack";
        newEntry.title = "New pack";
        newEntry.manifest = QUrl("https://packs.example.org/new/pack.toml");
        snapshot.entries.append(newEntry);
        QVERIFY(restored.apply(url, snapshot, delta).isEmpty());
        QCOMPARE(delta.added, 1);
        QCOMPARE(delta.updated, 1);
        QCOMPARE(delta.retained, 1);
        QCOMPARE(restored.entries.size(), 3);
        QVERIFY(restored.hidden.contains(first.key()));
        QCOMPARE(restored.entries.first().title, "New name");
        QVERIFY(restored.owner(other.key()).isEmpty());
        QCOMPARE(restored.entries.at(1).channel, other.channel);
        QVERIFY(restored.saveProfile(path).isEmpty());
        QVERIFY(library.loadProfile(path).isEmpty());
        QCOMPARE(library.entries.size(), 3);
        QCOMPARE(library.repos.first().keys.size(), 2);
        Collection exported;
        QVERIFY(exported.parse(library.encode()).isEmpty());
        QVERIFY(!library.encode().contains("repo.json"));
        QVERIFY(!library.encode().contains("hidden"));
        QVERIFY(!exported.load(path).isEmpty());  // Local subscriptions cannot be imported as portable data.
        library.repos.clear();
        QVERIFY(library.saveProfile(path).isEmpty());
        QVERIFY(restored.loadProfile(path).isEmpty());
        QVERIFY(restored.repos.isEmpty());
        QCOMPARE(restored.entries.size(), 3);
        QVERIFY(restored.hidden.contains(first.key()));
    }

    void repoIdentityAndOverlap()
    {
        using namespace BlueGoose;
        Collection source;
        QVERIFY(source.load(QFINDTESTDATA("../docs/examples/collection.json")).isEmpty());
        Library library;
        RepoChanges delta;
        const QUrl a("https://example.org/a.json"), b("https://example.org/b.bluegoose");
        QVERIFY(library.apply(a, source, delta).isEmpty());
        QCOMPARE(delta.added, 2);
        const auto original = source.entries.first();
        auto mirror = source;
        mirror.entries[0].title = "Other name";
        QVERIFY(library.apply(b, mirror, delta).isEmpty());
        QCOMPARE(library.entries.size(), 2);
        QCOMPARE(library.entries.first().title, original.title);
        const auto before = library.encode();
        mirror.id = "replacement";
        QVERIFY(!library.apply(b, mirror, delta).isEmpty());
        mirror.id = source.id;
        mirror.entries[1].id = original.id;
        QVERIFY(!library.apply(a, mirror, delta).isEmpty());
        QCOMPARE(library.encode(), before);
        QCOMPARE(library.repos.size(), 2);
        source.entries[0].manifest.setHost("other.example.org");
        QVERIFY(library.apply(a, source, delta).isEmpty());
        QCOMPARE(delta.added, 1);
        QCOMPARE(library.entries.size(), 3);
        QCOMPARE(library.entries.first().manifest, original.manifest);
        QCOMPARE(library.entries.last().manifest.host(), "other.example.org");
        QVERIFY(library.apply(b, source, delta).isEmpty());
        QCOMPARE(library.entries.size(), 3);
        QVERIFY(library.owner(original.key()).isEmpty());
        for (const QString bad :
             { "http://example.org/test.json", "https://example.org/live.json", "https://example.org/mod/pack.toml",
               "https://example.org/repo.json#pack=x", "https://example.org/repo.json?token=private", "file:///tmp/repo.json" })
            QVERIFY(!isRepoUrl(QUrl(bad)));
    }

    void damagedRepoState()
    {
        using namespace BlueGoose;
        QTemporaryDir dir;
        const auto path = dir.filePath("test.json");
        Library library;
        library.hidden.insert(packKey("local Prism UUID"));
        QVERIFY(library.saveProfile(path).isEmpty());
        Library check;
        QVERIFY(check.loadProfile(path).isEmpty());
        QCOMPARE(check.hidden, library.hidden);
        Collection source;
        QVERIFY(source.load(QFINDTESTDATA("../docs/examples/preview.json")).isEmpty());
        RepoChanges delta;
        QVERIFY(library.apply(QUrl("https://packs.example.org/list.json"), source, delta).isEmpty());
        QVERIFY(library.saveProfile(path).isEmpty());
        library.repos[0].keys.append("not-known");
        QVERIFY(!library.saveProfile(path).isEmpty());
        QVERIFY(check.loadProfile(path).isEmpty());
        QCOMPARE(check.repos.first().keys.size(), 2);
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("{");
        f.close();
        QVERIFY(!check.loadProfile(path).isEmpty());
        QCOMPARE(check.entries.size(), 2);
    }

    void pinnedChannel()
    {
        using namespace BlueGoose;
        Pack pack;
        QVERIFY(fromLink(QUrl("https://packs.example.org/other/live.json#pack=full-project-id"), "Demo", pack).isEmpty());
        QCOMPARE(pack.id, "full-project-id");
        QUrl manifest;
        QByteArray digest;
        QString revision;
        auto obj = QJsonObject{ { "id", pack.id },
                                { "manifest", "https://packs.example.org/r17/pack.toml" },
                                { "revision", "r17" },
                                { "sha256", QString(64, 'a') } };
        auto parse = [&] { return parseChannel(QJsonDocument(obj).toJson(), pack, manifest, digest, revision); };
        QVERIFY(parse().isEmpty());
        QCOMPARE(revision, "r17");
        QCOMPARE(digest.size(), 32);
        obj["manifest"] = "https://other.example.org/r17/pack.toml";
        QVERIFY(!parse().isEmpty());
        obj["manifest"] = "https://packs.example.org/r17/pack.toml";
        obj["sha256"] = "bad";
        QVERIFY(!parse().isEmpty());
        obj["sha256"] = QString(64, 'a');
        obj["id"] = "other";
        QVERIFY(!parse().isEmpty());
    }

    void providerGalleries()
    {
        using namespace BlueGoose;
        auto cf = galleryImages("curseforge",
                                "{\"data\":{\"screenshots\":[{\"url\":\"https://example.org/first.png\",\"thumbnailUrl\":\"https://"
                                "example.org/thumb.png\"},{\"url\":\"file:///bad.png\"},{\"url\":\"https://example.org/next.jpg\"}]}}");
        QCOMPARE(cf.size(), 2);
        QCOMPARE(cf.first().url.fileName(), "first.png");
        QCOMPARE(cf.first().thumbnail.fileName(), "thumb.png");
        auto mr = galleryImages(
            "modrinth", "{\"icon_url\":\"https://example.org/icon.png\",\"gallery\":[{\"url\":\"https://example.org/sunset.png\"}]}");
        QCOMPARE(mr.size(), 1);
        QCOMPARE(mr.first().thumbnail.fileName(), "sunset.png");
        QVERIFY(galleryImages("modrinth", "{}").isEmpty());
    }

    void ftbArtwork()
    {
        using namespace BlueGoose;
        const QByteArray meta =
            "{\"art\":[{\"type\":\"square\",\"url\":\"https://example.org/icon.png\"},{\"type\":\"splash\",\"url\":\"https://example.org/"
            "cover.png\"},{\"type\":\"banner\",\"url\":\"https://example.org/cover.png\"},{\"type\":\"screenshot\",\"url\":\"file:///"
            "local.png\"},{\"type\":\"screenshot\",\"url\":\"https://example.org/second.png\"}]}";
        const auto images = galleryImages("ftb", meta);
        QCOMPARE(images.size(), 2);
        QCOMPARE(images.front().url.fileName(), "cover.png");
        QCOMPARE(images.last().url.fileName(), "second.png");
        QVERIFY(galleryImages("unknown", meta).isEmpty());

        const QByteArray collection =
            "{\"schema\":1,\"name\":\"Group\",\"id\":\"group\",\"packs\":[{\"id\":\"one\",\"name\":\"One\",\"source\":null,\"provider\":"
            "\"ftb\",\"project\":\"126\"}]}";
        Collection source, copy;
        QVERIFY(source.parse(collection).isEmpty());
        QVERIFY(copy.parse(source.encode()).isEmpty());
        QCOMPARE(copy.entries.front().project, "126");
        QCOMPARE(copy.entries.front().provider, "ftb");
        QVERIFY(!copy.parse(QByteArray(collection).replace("126", "../other")).isEmpty());
    }

    void instanceScreenshots()
    {
        using namespace BlueGoose;
        QTemporaryDir root;
        QVERIFY(root.isValid());
        QVERIFY(screenshotFiles(root.path()).isEmpty());
        QVERIFY(QDir(root.path()).mkpath("screenshots"));
        QVERIFY(QDir(root.path()).mkpath("screenshots/other"));
        for (const auto& file : { "outside.png", "screenshots/older.png", "screenshots/newer.JPG", "screenshots/other/nested.png",
                                  "screenshots/readme.txt" }) {
            QFile shot(root.filePath(file));
            QVERIFY(shot.open(QIODevice::WriteOnly));
            if (shot.fileName().endsWith("older.png"))
                QVERIFY(shot.setFileTime(QDateTime::currentDateTimeUtc().addDays(-1), QFileDevice::FileModificationTime));
        }
#ifndef Q_OS_WIN
        QVERIFY(QFile::link(root.filePath("outside.png"), root.filePath("screenshots/link.png")));
#endif
        const auto images = screenshotFiles(root.path());
        QCOMPARE(images.size(), 2);
        QCOMPARE(images.first().fileName(), "newer.JPG");
        QCOMPARE(images.last().fileName(), "older.png");
        QVERIFY(screenshotFiles(QString()).isEmpty());
    }

    void validVersions_data()
    {
        QTest::addColumn<QByteArray>("loader");
        QTest::addColumn<QString>("uid");
        QTest::newRow("Vanilla") << QByteArray() << QString();
        QTest::newRow("Forge") << QByteArray("forge") << QString("net.minecraftforge");
        QTest::newRow("NeoForge") << QByteArray("neoforge") << QString("net.neoforged");
        QTest::newRow("Fabric") << QByteArray("fabric") << QString("net.fabricmc.fabric-loader");
        QTest::newRow("Quilt") << QByteArray("quilt") << QString("org.quiltmc.quilt-loader");
    }

    void validVersions()
    {
        QFETCH(QByteArray, loader);
        QFETCH(QString, uid);
        QByteArray manifest = "version='Winter'\n[versions]\nminecraft='1.21.1'\n";
        if (!loader.isEmpty())
            manifest += loader + "='1.2.3'\n";
        BlueGoose::Release release;
        QVERIFY(release.readManifest(manifest).isEmpty());
        QCOMPARE(release.version, "Winter");
        auto components = release.components["components"].toArray();
        QCOMPARE(components.size(), uid.isEmpty() ? 1 : 2);
        QCOMPARE(components[0].toObject()["uid"].toString(), "net.minecraft");
        QCOMPARE(components[0].toObject()["version"].toString(), "1.21.1");
        if (!uid.isEmpty())
            QCOMPARE(components[1].toObject()["uid"].toString(), uid);
    }

    void preservesCustomComponents()
    {
        BlueGoose::Release release;
        QVERIFY(release.readManifest("[versions]\nminecraft='1.21.1'\nfabric='0.16.0'").isEmpty());
        QJsonObject current{ { "formatVersion", 1 },
                             { "components", QJsonArray{ QJsonObject{ { "uid", "net.minecraft" }, { "version", "1.20.1" } },
                                                         QJsonObject{ { "uid", "net.minecraftforge" }, { "version", "old" } },
                                                         QJsonObject{ { "uid", "net.fabricmc.intermediary" }, { "version", "1.20.1" } },
                                                         QJsonObject{ { "uid", "example.custom" }, { "version", "2" } } } } };
        const auto entries = release.mergeComponents(current)["components"].toArray();
        QCOMPARE(entries.size(), 3);
        QCOMPARE(entries[0].toObject()["version"].toString(), "1.21.1");
        QCOMPARE(entries[1].toObject()["uid"].toString(), "net.fabricmc.fabric-loader");
        QCOMPARE(entries[2].toObject()["uid"].toString(), "example.custom");
    }

    void syncComponents()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile file(dir.filePath("mmc-pack.json"));
        BlueGoose::Release release;
        QVERIFY(release.readManifest("[versions]\nminecraft='1.21.1'\nfabric='0.16.0'").isEmpty());
        const QByteArray initial = R"({"formatVersion":1,"components":[
            {"uid":"net.minecraft","version":"1.21.1","cachedName":"Minecraft"},
            {"uid":"net.fabricmc.fabric-loader","version":"0.16.0"},
            {"uid":"custom","version":"1"}]})";
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(initial), initial.size());
        file.close();
        QVERIFY(release.syncComponents(file.fileName()).isEmpty());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), initial);  // No reserialization or dropped cache when current.
        file.close();

        auto modified = initial;
        modified.replace("\"0.16.0\"", "\"0.16.0\",\"disabled\":true");
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(modified), modified.size());
        file.close();
        QVERIFY(release.syncComponents(file.fileName()).isEmpty());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto fixed = QJsonDocument::fromJson(file.readAll()).object()["components"].toArray();
        QCOMPARE(fixed.size(), 3);
        QVERIFY(!fixed[1].toObject()["disabled"].toBool());
        QCOMPARE(fixed[1].toObject()["uid"].toString(), "net.fabricmc.fabric-loader");
        QCOMPARE(fixed[2].toObject()["uid"].toString(), "custom");
        file.close();

        QVERIFY(release.readManifest("[versions]\nminecraft='1.20.1'").isEmpty());
        QVERIFY(release.syncComponents(file.fileName()).isEmpty());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto vanilla = QJsonDocument::fromJson(file.readAll()).object()["components"].toArray();
        QCOMPARE(vanilla.size(), 2);
        QCOMPARE(vanilla[0].toObject()["version"].toString(), "1.20.1");
        QCOMPARE(vanilla[1].toObject()["uid"].toString(), "custom");
    }

    void damagedProfileIsUntouched_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::newRow("broken JSON") << QByteArray("{");
        QTest::newRow("future format") << QByteArray("{\"formatVersion\":2,\"components\":[]}");
        QTest::newRow("invalid entry") << QByteArray("{\"formatVersion\":1,\"components\":[{}]}");
        QTest::newRow("missing array") << QByteArray("{\"formatVersion\":1}");
    }

    void damagedProfileIsUntouched()
    {
        QFETCH(QByteArray, data);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile file(dir.filePath("mmc-pack.json"));
        BlueGoose::Release release;
        QVERIFY(release.readManifest("[versions]\nminecraft='1.21.1'").isEmpty());
        QVERIFY(!release.syncComponents(file.fileName()).isEmpty());
        QVERIFY(!file.exists());
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(data), data.size());
        file.close();
        QVERIFY(!release.syncComponents(file.fileName()).isEmpty());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), data);
    }

    void invalidManifest_data()
    {
        QTest::addColumn<QByteArray>("manifest");
        QTest::newRow("truncated TOML") << QByteArray("[versions");
        QTest::newRow("missing game") << QByteArray("[versions]\nfabric='1'");
        QTest::newRow("empty game") << QByteArray("[versions]\nminecraft=''");
        QTest::newRow("blank game") << QByteArray("[versions]\nminecraft='  '");
        QTest::newRow("path instead of version") << QByteArray("[versions]\nminecraft='../1.21.1'");
        QTest::newRow("invalid loader version") << QByteArray("[versions]\nminecraft='1'\nforge='a\\b'");
        QTest::newRow("unknown loader") << QByteArray("[versions]\nminecraft='1'\nunsupported='2'");
        QTest::newRow("conflicting loaders") << QByteArray("[versions]\nminecraft='1'\nfabric='2'\nquilt='3'");
    }

    void invalidManifest()
    {
        QFETCH(QByteArray, manifest);
        BlueGoose::Release release;
        QVERIFY(release.readManifest("version='Last good'\n[versions]\nminecraft='1'").isEmpty());
        QVERIFY(!release.readManifest(manifest).isEmpty());
        QVERIFY(release.components.isEmpty());
        QVERIFY(release.version.isEmpty());
    }
};
QTEST_GUILESS_MAIN(BlueGooseReleaseTest)
#include "BlueGooseRelease_test.moc"
