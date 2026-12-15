// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2025 Trial97 <alexandru.tripon97@gmail.com>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "ui/themes/CatPainter.h"
#include <QPixmap>
#include "Application.h"
#include "settings/SettingsObject.h"

CatPainter::CatPainter(const QString& path, QObject* parent) : QObject(parent)
{
    // The bundled drawing is static. Keep high-DPI detail without covering the library.
    if (path == ":/backgrounds/goose") {
        m_image.load(path);
        m_image.setDevicePixelRatio(2.75);
        return;
    }

    // Attempt to load as a movie
    m_movie = new QMovie(path, QByteArray(), this);
    if (m_movie->isValid()) {
        // Start the animation if it's a valid movie file
        connect(m_movie, &QMovie::frameChanged, this, &CatPainter::updateFrame);
        m_movie->start();
    } else {
        // Otherwise, load it as a static image
        delete m_movie;
        m_movie = nullptr;

        m_image = QPixmap(path);
    }
}

void CatPainter::paint(QPainter* painter, const QRect& viewport)
{
    QPixmap frame = m_image;
    if (m_movie && m_movie->isValid()) {
        frame = m_movie->currentPixmap();
    }

    if (frame.isNull() || viewport.isEmpty())
        return;

    const auto fit = APPLICATION->settings()->get("CatFit").toString();
    QSize size = viewport.size();
    if (fit == "fill" || fit == "fit") {
        const QSize original = frame.deviceIndependentSize().toSize();
        if (fit == "fit")
            size = size.boundedTo(original);
        size = original.scaled(size, Qt::KeepAspectRatio);
    }

    QRect target(QPoint(), size);
    target.moveBottomRight(viewport.bottomRight());
    painter->save();
    painter->setOpacity(APPLICATION->settings()->get("CatOpacity").toFloat() / 100);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawPixmap(target, frame);
    painter->restore();
}
