// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QJsonObject>
#include <QUrl>
#include <functional>
#include <memory>
#include "Collection.h"

class QObject;
class LaunchTask;
class MinecraftInstance;

namespace BlueGoose {
QString libraryPath();
Pack forInstance(MinecraftInstance* instance);
QList<Pack> homePacks(const Collection& collection);

struct Release {
    QUrl manifest;
    QString version, revision;
    QByteArray digest;
    QJsonObject components;
    QString readManifest(const QByteArray& bytes);
    QString syncComponents(const QString& path) const;
    QJsonObject mergeComponents(const QJsonObject& current) const;
};

using ReleaseCallback = std::function<void(Release, QString)>;
void fetchRelease(const QString& id, QObject* context, ReleaseCallback done);
MinecraftInstance* installed(const Pack& pack);
MinecraftInstance* ensureInstance(const Pack& pack, const Release& release, QString& error);
void appendReleaseCheck(LaunchTask* task, std::shared_ptr<Release> release);
void appendPackSync(LaunchTask* task, std::shared_ptr<Release> release);
}  // namespace BlueGoose
