// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QHash>
#include <QTimer>
#include <QWidget>
#include "Library.h"

class QScrollArea;
class QPushButton;
class PackHome final : public QWidget {
    Q_OBJECT
   public:
    explicit PackHome(QWidget* parent = nullptr);
    void showLibrary();
    static bool accepts(const QUrl& url);
    void importUrl(QUrl url, bool follow = false);
    void refreshRepos();
   signals:
    void classicRequested();
    void browseRequested(QString page);
    void repoStatusChanged();
    void packTrashed();
    void accountsRequested();
    void settingsRequested();
    void archivesDropped(QList<QUrl> urls);

   protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

   private:
    void render(bool detail);
    QString sourceLabel(const BlueGoose::Pack& pack) const;
    void addLink();
    void review(const BlueGoose::Collection& collection, QUrl url = {}, bool follow = false);
    void manageRepos();
    void fetchNextRepo();
    void reloadView(bool keepSelection = false);
    void hiddenPacks();
    void hidePack(const BlueGoose::Pack& pack);
    void uninstall(BlueGoose::Pack pack);
    bool commitLibrary(const BlueGoose::Library& next);

    void exportSelection();
    void star(const BlueGoose::Pack& pack);
    void customize(const BlueGoose::Pack& pack, bool detail);
    void showMenu(BlueGoose::Pack pack, QPoint position, bool detail);
    BlueGoose::Library m_library;
    QTimer m_poll, m_redraw;
    QList<QUrl> m_pending;
    QHash<QUrl, QString> m_status;
    QSet<QUrl> m_failures;
    QHash<QUrl, quint64> m_generation;
    int m_inFlight = 0;
    bool m_started = false, m_detail = false;
    QList<BlueGoose::Pack> m_hidden;
    QSet<QString> m_installed;
    QHash<QString, QString> m_labels;
    QPushButton* m_repos;
    QList<BlueGoose::Pack> m_packs;
    QString m_star, m_error;
    int m_index = 0;
    QScrollArea* m_scroll;
};
