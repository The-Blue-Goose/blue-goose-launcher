// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QFileInfo>
#include <functional>
#include "Collection.h"
class QWidget;
namespace BlueGoose {
struct GalleryImage {
    QUrl url, thumbnail;
};
QList<GalleryImage> galleryImages(const QString& provider, const QByteArray& bytes);
QFileInfoList screenshotFiles(const QString& gameRoot);
void rememberTechnicImages(const Pack& pack, const QList<QUrl>& images);
QString artPath(const Pack& pack, bool logo = false);
// Only request a row once it is visible. A featured row also needs its logo.
using RequestArt = std::function<void(int row, bool featured)>;
RequestArt artworkLoader(const QList<Pack>& packs, QObject* owner, std::function<void(int)> refresh);
bool editArtwork(const Pack& pack, QWidget* parent);
}  // namespace BlueGoose
