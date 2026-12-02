// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2024 TheKodeToad <TheKodeToad@proton.me>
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

#include "HintOverrideProxyStyle.h"

#ifdef Q_OS_MACOS
#include <QOperatingSystemVersion>
#include <QPainter>
#include <QStyleOption>
#endif

HintOverrideProxyStyle::HintOverrideProxyStyle(QStyle* style) : QProxyStyle(style)
{
    setObjectName(baseStyle()->objectName());

#ifdef Q_OS_MACOS
    m_drawItemChecksInLocalCoordinates = objectName() == QStringLiteral("macos") && QOperatingSystemVersion::current().majorVersion() >= 27;
#endif
}

#ifdef Q_OS_MACOS
void HintOverrideProxyStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const
{
    if (element == PE_IndicatorItemViewItemCheck && m_drawItemChecksInLocalCoordinates) {
        if (const auto* item = qstyleoption_cast<const QStyleOptionViewItem*>(option)) {
            // AppKit clips later rows when Qt passes their view-relative coordinates (PrismLauncher #5661).
            // Keep the native indicator and paint it at a local origin translated to the row.
            QStyleOptionViewItem checkbox(*item);
            painter->save();
            painter->translate(checkbox.rect.topLeft());
            checkbox.rect.moveTopLeft(QPoint());
            QProxyStyle::drawPrimitive(element, &checkbox, painter, widget);
            painter->restore();
            return;
        }
    }

    QProxyStyle::drawPrimitive(element, option, painter, widget);
}
#endif

int HintOverrideProxyStyle::styleHint(QStyle::StyleHint hint,
                                      const QStyleOption* option,
                                      const QWidget* widget,
                                      QStyleHintReturn* returnData) const
{
    // Prevent instances from being activated on single click
    if (hint == QStyle::SH_ItemView_ActivateItemOnSingleClick)
        return 0;

    // Make clicks on sliders directly set absolute position
    if (hint == QStyle::SH_Slider_AbsoluteSetButtons)
        return Qt::LeftButton | Qt::MiddleButton;
    if (hint == QStyle::SH_Slider_PageSetButtons)
        return Qt::RightButton;

    // Disable popups, they ignore QComboBox#maxVisibleItems
    if (hint == QStyle::SH_ComboBox_Popup)
        return 0;

    return QProxyStyle::styleHint(hint, option, widget, returnData);
}
