// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QJsonObject>
#include <QList>
#include <QUrl>

namespace BlueGoose {
struct Pack {
    // Only the portable fields are exported. Never use a publisher's ID as a file path.
    QString id, title, description;
    QUrl manifest, channel, background, logo;
    QString server, provider, project;
    QString instance, legacy;
    QString key() const;
    QString genre() const;
    QUrl updateLink() const;
    QJsonObject toJson() const;
    bool portable() const { return instance.isEmpty() && legacy.isEmpty(); }
};

struct Collection {
    QString id = "library", name = "My packs";
    QList<Pack> entries;
    QByteArray encode() const;
    QString readObject(const QJsonObject& root, bool local);
    QString parse(const QByteArray& bytes);
    void merge(const Pack& pack);
    QString load(const QString& filename);
    QString save(const QString& filename) const;
};
bool validId(const QString& id);
bool validUrl(const QUrl& url);
QString packKey(QString text);
QString fromLink(QUrl url, QString title, Pack& result);
QString parseChannel(const QByteArray& data, const Pack& pack, QUrl& manifest, QByteArray& digest, QString& revision);
}  // namespace BlueGoose
