#include <QTest>

#include <QDate>
#include <QFileInfo>
#include <QList>
#include <QTemporaryFile>
#include "FileSystem.h"
#include "ui/themes/CatPack.h"
#include "ui/themes/BlueGooseTheme.h"
#include <QImage>

class CatPackTest : public QObject {
    Q_OBJECT
   private slots:
    void builtInBackgrounds()
    {
        Q_INIT_RESOURCE(backgrounds);
        const BasicCatPack goose("goose");
        QCOMPARE(goose.path(), QStringLiteral(":/backgrounds/goose"));
        const QImage image(goose.path());
        QVERIFY(!image.isNull());
        QVERIFY(image.hasAlphaChannel());
        QVERIFY(!QImage(BasicCatPack("kitteh").path()).isNull());
        QVERIFY(!QFile::exists(":/backgrounds/rory"));
        QVERIFY(!QFile::exists(":/backgrounds/teawie"));
    }

    void blueGooseModes()
    {
        BlueGooseTheme automatic;
        BlueGooseTheme light(Qt::ColorScheme::Light);
        BlueGooseTheme dark(Qt::ColorScheme::Dark);
        QCOMPARE(automatic.id(), QStringLiteral("blue-goose"));
        QCOMPARE(light.id(), QStringLiteral("blue-goose-day"));
        QCOMPARE(dark.id(), QStringLiteral("blue-goose-night"));
        for (auto* theme : { &light, &dark }) {
            const auto p = theme->colorScheme();
            QVERIFY(qAbs(p.window().color().lightness() - p.windowText().color().lightness()) > 150);
            QVERIFY(qAbs(p.button().color().lightness() - p.buttonText().color().lightness()) > 140);
            QVERIFY(qAbs(p.highlight().color().lightness() - p.highlightedText().color().lightness()) > 120);
            QCOMPARE(p.base().color().lightness() > 128, theme == &light);
        }
    }

    void test_catPack()
    {
        auto dataDir = QDir(QFINDTESTDATA("testdata/CatPacks")).absolutePath();
        auto fileName = FS::PathCombine(dataDir, "index.json");
        auto fileinfo = QFileInfo(fileName);
        auto cat = JsonCatPack::create(fileinfo);
        if (!cat) {
            QFAIL(cat.error().toLatin1());
        }
        QCOMPARE((*cat)->path(QDate(2023, 4, 12)), FS::PathCombine(fileinfo.path(), "oneDay.png"));
        QCOMPARE((*cat)->path(QDate(2023, 4, 11)), FS::PathCombine(fileinfo.path(), "maxwell.png"));
        QCOMPARE((*cat)->path(QDate(2023, 4, 13)), FS::PathCombine(fileinfo.path(), "maxwell.png"));
        QCOMPARE((*cat)->path(QDate(2023, 12, 21)), FS::PathCombine(fileinfo.path(), "christmas.png"));
        QCOMPARE((*cat)->path(QDate(2023, 12, 28)), FS::PathCombine(fileinfo.path(), "christmas.png"));
        QCOMPARE((*cat)->path(QDate(2023, 12, 29)), FS::PathCombine(fileinfo.path(), "newyear.png"));
        QCOMPARE((*cat)->path(QDate(2023, 12, 30)), FS::PathCombine(fileinfo.path(), "newyear2.png"));
        QCOMPARE((*cat)->path(QDate(2023, 12, 31)), FS::PathCombine(fileinfo.path(), "newyear2.png"));
        QCOMPARE((*cat)->path(QDate(2024, 1, 1)), FS::PathCombine(fileinfo.path(), "newyear2.png"));
        QCOMPARE((*cat)->path(QDate(2024, 1, 2)), FS::PathCombine(fileinfo.path(), "newyear.png"));
        QCOMPARE((*cat)->path(QDate(2024, 1, 3)), FS::PathCombine(fileinfo.path(), "newyear.png"));
        QCOMPARE((*cat)->path(QDate(2024, 1, 4)), FS::PathCombine(fileinfo.path(), "maxwell.png"));
    }
};

QTEST_GUILESS_MAIN(CatPackTest)

#include "CatPack_test.moc"
