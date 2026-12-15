// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "DarkTheme.h"
#include <QGuiApplication>
#include <QStyleHints>

class BlueGooseTheme final : public DarkTheme {
   public:
    explicit BlueGooseTheme(Qt::ColorScheme mode = Qt::ColorScheme::Unknown) : m_mode(mode) {}

    QString id() override
    {
        if (m_mode == Qt::ColorScheme::Unknown)
            return "blue-goose";
        // Keep the saved IDs for existing profiles.
        return m_mode == Qt::ColorScheme::Light ? "blue-goose-day" : "blue-goose-night";
    }

    QString name() override
    {
        if (m_mode == Qt::ColorScheme::Unknown)
            return QObject::tr("Blue Goose (System)");
        return m_mode == Qt::ColorScheme::Light ? QObject::tr("Blue Goose Light") : QObject::tr("Blue Goose Dark");
    }

    QColor fadeColor() override { return QColor(isLight() ? "#d9eaf4" : "#132d42"); }

    QPalette colorScheme() override
    {
        const bool light = isLight();
        QPalette p;
        const QColor ink(light ? "#102f44" : "#ecf6ff");
        p.setColor(QPalette::Window, fadeColor());
        p.setColor(QPalette::Base, QColor(light ? "#f3faff" : "#0d2233"));
        p.setColor(QPalette::AlternateBase, QColor(light ? "#e4f1fa" : "#19384c"));
        p.setColor(QPalette::Button, QColor(light ? "#cae2f1" : "#24465d"));
        for (auto role : { QPalette::WindowText, QPalette::ButtonText, QPalette::Text, QPalette::ToolTipText })
            p.setColor(role, ink);
        p.setColor(QPalette::ToolTipBase, p.color(QPalette::Base));
        p.setColor(QPalette::Highlight, QColor(light ? "#226181" : "#9edbe9"));
        p.setColor(QPalette::HighlightedText, QColor(light ? "#ffffff" : "#102c3c"));
        p.setColor(QPalette::Link, QColor(light ? "#0b5c80" : "#a0ddff"));
        p.setColor(QPalette::PlaceholderText, QColor(light ? "#546b7a" : "#abc0ce"));
        p.setColor(QPalette::LinkVisited, QColor(light ? "#644488" : "#d2baff"));
        p.setColor(QPalette::Accent, p.color(QPalette::Highlight));
        p.setColor(QPalette::Light, QColor(light ? "#ffffff" : "#4a7089"));
        p.setColor(QPalette::Midlight, QColor(light ? "#e6f3fc" : "#385870"));
        p.setColor(QPalette::Mid, QColor(light ? "#94b3c6" : "#365268"));
        p.setColor(QPalette::Dark, QColor(light ? "#65889d" : "#0b1d2b"));
        p.setColor(QPalette::Shadow, QColor(light ? "#3a596c" : "#081521"));
        return fadeInactive(p, .4, fadeColor());
    }

    LogColors logColorScheme() override
    {
        LogColors colors;
        const bool light = isLight();
        colors.foreground[MessageLevel::Launcher] = QColor(light ? "#6a3285" : "#e8a5ff");
        colors.foreground[MessageLevel::Debug] = QColor(light ? "#176338" : "#89dfae");
        colors.foreground[MessageLevel::Warning] = QColor(light ? "#854600" : "#ffcd80");
        colors.foreground[MessageLevel::Error] = QColor(light ? "#a8202f" : "#ff989e");
        colors.background[MessageLevel::Fatal] = QColor("#821b2a");
        colors.foreground[MessageLevel::Fatal] = Qt::white;
        return colors;
    }

    QString appStyleSheet() override { return {}; }
    bool hasStyleSheet() override { return false; }

   private:
    bool isLight() const
    {
        if (m_mode != Qt::ColorScheme::Unknown)
            return m_mode == Qt::ColorScheme::Light;
        const auto scheme = QGuiApplication::styleHints()->colorScheme();
        if (scheme == Qt::ColorScheme::Unknown)
            return QGuiApplication::palette().window().color().lightness() >= 128;
        return scheme == Qt::ColorScheme::Light;
    }

    Qt::ColorScheme m_mode;
};
