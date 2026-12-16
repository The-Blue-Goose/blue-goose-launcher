// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QWidget>
#include "Collection.h"

class QScrollArea;
class PackHome final : public QWidget {
    Q_OBJECT
   public:
    explicit PackHome(QWidget* parent = nullptr);
    void showLibrary();
    static bool accepts(const QUrl& url);
    void importUrl(QUrl url);
   signals:
    void classicRequested();
    void accountsRequested();
    void settingsRequested();
    void archivesDropped(QList<QUrl> urls);

   protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

   private:
    void render(bool detail);
    void addLink();
    void review(const BlueGoose::Collection& collection);
    void exportSelection();
    void star(const BlueGoose::Pack& pack);
    void customize(const BlueGoose::Pack& pack, bool detail);
    void showMenu(BlueGoose::Pack pack, QPoint position, bool detail);
    BlueGoose::Collection m_library;
    QList<BlueGoose::Pack> m_packs;
    QString m_star, m_error;
    int m_index = 0;
    QScrollArea* m_scroll;
};
