// SPDX-License-Identifier: GPL-3.0-only
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>
#include "bluegoose/OfficialPack.h"

class BlueGooseReleaseTest : public QObject {
    Q_OBJECT
private slots:
    void validVersions_data() {
        QTest::addColumn<QByteArray>("loader");
        QTest::addColumn<QString>("uid");
        QTest::newRow("Vanilla") << QByteArray() << QString();
        QTest::newRow("Forge") << QByteArray("forge") << QString("net.minecraftforge");
        QTest::newRow("NeoForge") << QByteArray("neoforge") << QString("net.neoforged");
        QTest::newRow("Fabric") << QByteArray("fabric") << QString("net.fabricmc.fabric-loader");
        QTest::newRow("Quilt") << QByteArray("quilt") << QString("org.quiltmc.quilt-loader");
    }

    void validVersions() {
        QFETCH(QByteArray, loader);
        QFETCH(QString, uid);
        QByteArray manifest = "version='Winter'\n[versions]\nminecraft='1.21.1'\n";
        if (!loader.isEmpty()) manifest += loader + "='1.2.3'\n";
        BlueGoose::Release release;
        QVERIFY(release.readManifest(manifest).isEmpty());
        QCOMPARE(release.version, "Winter");
        auto components = release.components["components"].toArray();
        QCOMPARE(components.size(), uid.isEmpty() ? 1 : 2);
        QCOMPARE(components[0].toObject()["uid"].toString(), "net.minecraft");
        QCOMPARE(components[0].toObject()["version"].toString(), "1.21.1");
        if (!uid.isEmpty()) QCOMPARE(components[1].toObject()["uid"].toString(), uid);
    }

    void preservesCustomComponents() {
        BlueGoose::Release release;
        QVERIFY(release.readManifest("[versions]\nminecraft='1.21.1'\nfabric='0.16.0'").isEmpty());
        QJsonObject current{
            { "formatVersion", 1 },
            { "components", QJsonArray{
                QJsonObject{ { "uid", "net.minecraft" }, { "version", "1.20.1" } },
                QJsonObject{ { "uid", "net.minecraftforge" }, { "version", "old" } },
                QJsonObject{ { "uid", "net.fabricmc.intermediary" }, { "version", "1.20.1" } },
                QJsonObject{ { "uid", "example.custom" }, { "version", "2" } }
            } }
        };
        const auto entries = release.mergeComponents(current)["components"].toArray();
        QCOMPARE(entries.size(), 3);
        QCOMPARE(entries[0].toObject()["version"].toString(), "1.21.1");
        QCOMPARE(entries[1].toObject()["uid"].toString(), "net.fabricmc.fabric-loader");
        QCOMPARE(entries[2].toObject()["uid"].toString(), "example.custom");
    }

    void syncComponents() {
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
        QCOMPARE(file.readAll(), initial); // No reserialization or dropped cache when current.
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

    void damagedProfileIsUntouched_data() {
        QTest::addColumn<QByteArray>("data");
        QTest::newRow("broken JSON") << QByteArray("{");
        QTest::newRow("future format") << QByteArray(R"({"formatVersion":2,"components":[]})");
        QTest::newRow("invalid entry") << QByteArray(R"({"formatVersion":1,"components":[{}]})");
        QTest::newRow("missing array") << QByteArray(R"({"formatVersion":1})");
    }

    void damagedProfileIsUntouched() {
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

    void invalidManifest_data() {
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

    void invalidManifest() {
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
