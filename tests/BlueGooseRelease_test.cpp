// SPDX-License-Identifier: GPL-3.0-only
#include <QJsonArray>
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

    void invalidManifest_data() {
        QTest::addColumn<QByteArray>("manifest");
        QTest::newRow("truncated TOML") << QByteArray("[versions");
        QTest::newRow("missing game") << QByteArray("[versions]\nfabric='1'");
        QTest::newRow("empty game") << QByteArray("[versions]\nminecraft=''");
        QTest::newRow("unknown loader") << QByteArray("[versions]\nminecraft='1'\nunsupported='2'");
        QTest::newRow("conflicting loaders") << QByteArray("[versions]\nminecraft='1'\nfabric='2'\nquilt='3'");
    }

    void invalidManifest() {
        QFETCH(QByteArray, manifest);
        BlueGoose::Release release;
        QVERIFY(!release.readManifest(manifest).isEmpty());
    }
};
QTEST_GUILESS_MAIN(BlueGooseReleaseTest)
#include "BlueGooseRelease_test.moc"
