// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Collection.h"

#include <QSet>
#include <QStringList>

namespace BlueGoose {
struct Repository {
    QUrl url;
    QString id, name;
    QStringList keys;
};

struct RepoChanges {
    int added = 0, updated = 0, retained = 0;
    bool changed = false;
};

// A private profile contains subscriptions and visibility as well as the
// portable entries. Only Collection is accepted from a publisher or exported.
struct Library : Collection {
    QList<Repository> repos;
    QSet<QString> hidden;

    int indexOf(const QUrl& url) const;
    QString owner(const QString& key) const;
    QString apply(const QUrl& url, const Collection& incoming, RepoChanges& changes);
    QString loadProfile(const QString& path);
    QString saveProfile(const QString& path) const;

   private:
    QString decode(const QByteArray& bytes);
};

QUrl repositoryIndex(const QUrl& url);
bool isRepoUrl(const QUrl& url);
}  // namespace BlueGoose
