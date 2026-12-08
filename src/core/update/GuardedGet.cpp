#include "core/update/GuardedGet.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <chrono>

namespace tetherstudio::update {

namespace {

constexpr std::chrono::seconds kTransferTimeout{30};
constexpr auto kRefusedHost = "tetherstudioRefusedHost";
constexpr auto kTooBig = "tetherstudioTooBig";

}  // namespace

QNetworkReply* guardedGet(QNetworkAccessManager& network, const QUrl& url,
                          const std::function<bool(const QUrl&)>& allowed, const QString& userAgent,
                          qint64 maxBytes, const QByteArray& accept) {
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::UserVerifiedRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(kTransferTimeout);
    if (!accept.isEmpty()) request.setRawHeader("Accept", accept);
    QNetworkReply* reply = network.get(request);
    QObject::connect(reply, &QNetworkReply::redirected, reply, [reply, allowed](const QUrl& target) {
        if (allowed(target)) {
            emit reply->redirectAllowed();
            return;
        }
        reply->setProperty(kRefusedHost, target.host());
        reply->abort();
    });
    QObject::connect(reply, &QNetworkReply::downloadProgress, reply,
                     [reply, maxBytes](qint64 received, qint64 total) {
                         if (received <= maxBytes && total <= maxBytes) return;
                         reply->setProperty(kTooBig, true);
                         reply->abort();
                     });
    return reply;
}

QString guardedError(const QNetworkReply& reply) {
    const QString refused = reply.property(kRefusedHost).toString();
    if (!refused.isEmpty())
        return QStringLiteral("Redirección a un servidor no permitido: %1").arg(refused);
    if (reply.property(kTooBig).toBool()) return QStringLiteral("La descarga es más grande de lo permitido");
    if (reply.error() != QNetworkReply::NoError)
        return QStringLiteral("Error de red: %1").arg(reply.errorString());
    return {};
}

}  // namespace tetherstudio::update
