// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <functional>
#include "Collection.h"
class QWidget;
namespace BlueGoose {
struct GalleryImage {
    QUrl url, thumbnail;
};
QList<GalleryImage> galleryImages(const QString& provider, const QByteArray& bytes);
QString artPath(const Pack& pack, bool logo = false);
void loadDefaults(const QList<Pack>& packs, QObject* owner, std::function<void(int)> refresh);
bool editArtwork(const Pack& pack, QWidget* parent);
}  // namespace BlueGoose
