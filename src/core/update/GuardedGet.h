#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

namespace tetherstudio::update {

/// GET para la actualización: sin cookies, con un User-Agent que solo dice la app,
/// cada redirección pasa por `allowed` y se corta si llegan más de `maxBytes`.
QNetworkReply* guardedGet(QNetworkAccessManager& network, const QUrl& url,
                          const std::function<bool(const QUrl&)>& allowed, const QString& userAgent,
                          qint64 maxBytes, const QByteArray& accept = {});

/// Por qué falló una respuesta de guardedGet; vacío si salió bien.
QString guardedError(const QNetworkReply& reply);

}  // namespace tetherstudio::update
