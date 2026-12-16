// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QUrl>
#include <functional>

namespace BlueGoose {
using Download = std::function<void(QByteArray, QString)>;
void fetch(const QUrl& url, QObject* owner, Download done, int limit = 1024 * 1024, bool providerRequest = false);
}  // namespace BlueGoose
