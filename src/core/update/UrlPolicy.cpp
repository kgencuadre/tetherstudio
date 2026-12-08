#include "core/update/UrlPolicy.h"

#include <QStringList>

namespace tetherstudio::update::UrlPolicy {

namespace {

const QString kApiHost = QStringLiteral("api.github.com");
const QString kWebHost = QStringLiteral("github.com");
/// Servidores de descarga de GitHub: sus direcciones son firmadas y no llevan el
/// repositorio, así que basta con el host.
const QStringList kDownloadHosts = {QStringLiteral("objects.githubusercontent.com"),
                                    QStringLiteral("release-assets.githubusercontent.com")};

QString repository() { return QString::fromLatin1(kRepository); }

/// La ruta ya decodificada y sin `.`/`..`, que no puede salir del prefijo.
bool pathUnder(const QUrl& url, const QString& prefix) {
    const QString raw = url.path(QUrl::FullyDecoded);
    if (raw.contains(QStringLiteral("/../")) || raw.endsWith(QStringLiteral("/..")) ||
        raw.contains(QStringLiteral("/./")))
        return false;
    return raw.startsWith(prefix);
}

}  // namespace

QUrl latestRelease() {
    return QUrl(QStringLiteral("https://%1/repos/%2/releases/latest").arg(kApiHost, repository()));
}

bool isAllowed(const QUrl& url) {
    if (!url.isValid() || url.scheme() != QStringLiteral("https")) return false;
    if (!url.userInfo().isEmpty() || url.port() != -1) return false;
    const QString host = url.host().toLower();
    if (host == kApiHost) return pathUnder(url, QStringLiteral("/repos/%1/").arg(repository()));
    if (host == kWebHost) return pathUnder(url, QStringLiteral("/%1/").arg(repository()));
    return kDownloadHosts.contains(host);
}

Result<QUrl> redirect(const QUrl& from, const QString& location) {
    const QUrl target = from.resolved(QUrl(location));
    if (!isAllowed(target))
        return fail(QStringLiteral("Redirección a una dirección no permitida: %1")
                        .arg(target.toDisplayString(QUrl::RemoveQuery | QUrl::RemoveUserInfo)));
    return target;
}

}  // namespace tetherstudio::update::UrlPolicy
