// SPDX-License-Identifier: GPL-3.0-only
#include "Fetch.h"
#include "Application.h"
#include "Collection.h"
#include "net/ApiHeaderProxy.h"

#include <QHostInfo>
#include <QNetworkReply>
#include <QTimer>

namespace BlueGoose {
void fetch(const QUrl& url, QObject* owner, Download done, int limit, bool providerRequest)
{
    if (!validUrl(url)) {
        done({}, QObject::tr("Expected a direct HTTPS file on a public host."));
        return;
    }
    QHostInfo::lookupHost(url.host(), owner, [=](const QHostInfo& info) {
        if (info.addresses().isEmpty()) {
            done({}, info.errorString());
            return;
        }
        for (const auto& ip : info.addresses()) {
            if (!ip.isGlobal() || ip.isPrivateUse() || ip.isInSubnet(QHostAddress("100.64.0.0"), 10)) {
                done({}, QObject::tr("Pack sources must use a public host."));
                return;
            }
        }
        QNetworkRequest request(url);
        request.setHeader(QNetworkRequest::UserAgentHeader, APPLICATION->getUserAgent().toUtf8());
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
        request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
        request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
        request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
        request.setTransferTimeout(20000);
        if (providerRequest) {
            for (const auto& pair : Net::ApiHeaderProxy().headers(request))
                request.setRawHeader(pair.headerName, pair.headerValue);
        }
        auto* reply = APPLICATION->network()->get(request);
        reply->setReadBufferSize(limit + 1);
        QObject::connect(reply, &QNetworkReply::readyRead, reply, [reply, limit] {
            if (reply->bytesAvailable() > limit)
                reply->abort();
        });
        QTimer::singleShot(30000, reply, &QNetworkReply::abort);
        QObject::connect(owner, &QObject::destroyed, reply, [reply, owner] {
            QObject::disconnect(reply, nullptr, owner, nullptr);
            if (reply->isRunning())
                reply->abort();
        });
        QObject::connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
        QObject::connect(reply, &QNetworkReply::finished, owner, [=] {
            if (reply->bytesAvailable() > limit)
                return done({}, QObject::tr("File exceeds the size limit."));
            if (reply->error() != QNetworkReply::NoError)
                return done({}, reply->errorString());
            if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200)
                return done({}, QObject::tr("Expected a direct file. Check for redirects or sign-in pages."));
            done(reply->readAll(), {});
        });
    });
}
}  // namespace BlueGoose
