// SPDX-License-Identifier: GPL-3.0-only

#include <QApplication>
#include <QOperatingSystemVersion>
#include <QStyleFactory>
#include <QStyledItemDelegate>
#include <QTest>
#include <QTreeWidget>

#include "ui/themes/HintOverrideProxyStyle.h"

class CheckboxItemDelegate : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::initStyleOption;
};

class MacItemViewCheckboxTest : public QObject {
    Q_OBJECT

   private slots:
    void laterRowsPaintAndToggle()
    {
        QTreeWidget tree;
        tree.setHeaderHidden(true);
        tree.setRootIsDecorated(false);
        tree.setSelectionMode(QAbstractItemView::NoSelection);
        tree.setFocusPolicy(Qt::NoFocus);
        for (int row = 0; row < 4; ++row) {
            auto* item = new QTreeWidgetItem(&tree, { QStringLiteral("Mod %1").arg(row + 1) });
            item->setCheckState(0, Qt::Unchecked);
        }
        tree.resize(260, 160);
        tree.show();
        QApplication::processEvents();

        CheckboxItemDelegate delegate;
        const auto unchecked = tree.viewport()->grab();
        const auto dpr = unchecked.devicePixelRatio();
        for (int row = 0; row < tree.topLevelItemCount(); ++row) {
            auto* item = tree.topLevelItem(row);
            QStyleOptionViewItem option;
            option.initFrom(&tree);
            option.rect = tree.visualItemRect(item);
            delegate.initStyleOption(&option, tree.model()->index(row, 0));
            const auto rect = tree.style()->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &option, &tree);
            QVERIFY(!rect.isEmpty());

            QTest::mouseClick(tree.viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
            QCOMPARE(item->checkState(0), Qt::Checked);
            const QRect pixels(rect.topLeft() * dpr, rect.size() * dpr);
            QTRY_VERIFY2(unchecked.copy(pixels).toImage() != tree.viewport()->grab().copy(pixels).toImage(),
                         qPrintable(QStringLiteral("The checkbox in row %1 did not repaint inside its hit area").arg(row + 1)));
        }
    }
};

int main(int argc, char** argv)
{
    // This regression requires the native Cocoa style on an affected macOS version.
    if (QOperatingSystemVersion::current().majorVersion() < 27)
        return 77;

    QApplication app(argc, argv);
    auto* style = QStyleFactory::create(QStringLiteral("macos"));
    if (!style)
        return 77;
    app.setStyle(new HintOverrideProxyStyle(style));

    MacItemViewCheckboxTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "MacItemViewCheckbox_test.moc"
