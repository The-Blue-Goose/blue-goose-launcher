// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "DarkTheme.h"
#include <QObject>

class BlueGooseTheme final : public DarkTheme {
public:
    explicit BlueGooseTheme(bool light) : m_light(light) {}
    QString id() override { return m_light ? "blue-goose-day" : "blue-goose-night"; }
    QString name() override { return m_light ? QObject::tr("Blue Goose · Day") : QObject::tr("Blue Goose · Night"); }
    QColor fadeColor() override { return QColor(m_light ? "#d9eaf4" : "#132d42"); }
    QPalette colorScheme() override {
        QPalette p;
        const QColor ink(m_light ? "#102f44" : "#ecf6ff");
        p.setColor(QPalette::Window, fadeColor());
        p.setColor(QPalette::Base, QColor(m_light ? "#f3faff" : "#0d2233"));
        p.setColor(QPalette::AlternateBase, QColor(m_light ? "#e4f1fa" : "#19384c"));
        p.setColor(QPalette::Button, QColor(m_light ? "#cae2f1" : "#24465d"));
        for (auto role : { QPalette::WindowText, QPalette::ButtonText, QPalette::Text, QPalette::ToolTipText })
            p.setColor(role, ink);
        p.setColor(QPalette::ToolTipBase, p.color(QPalette::Base));
        p.setColor(QPalette::Highlight, QColor(m_light ? "#226181" : "#9edbe9"));
        p.setColor(QPalette::HighlightedText, QColor(m_light ? "#ffffff" : "#102c3c"));
        p.setColor(QPalette::Link, QColor(m_light ? "#0b5c80" : "#a0ddff"));
        p.setColor(QPalette::PlaceholderText, QColor(m_light ? "#546b7a" : "#abc0ce"));
        return fadeInactive(p, .4, fadeColor());
    }
    QString appStyleSheet() override { return {}; }
    bool hasStyleSheet() override { return false; }
private:
    bool m_light;
};
