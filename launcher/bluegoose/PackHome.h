// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QWidget>

class QScrollArea;
class PackHome final : public QWidget {
    Q_OBJECT
public:
    explicit PackHome(QWidget* parent = nullptr);
    void showLibrary();
signals:
    void classicRequested();
    void accountsRequested();
    void settingsRequested();
private:
    void render(bool detail);
    int m_index = 0;
    QScrollArea* m_scroll;
};
