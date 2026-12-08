#pragma once

#include <QString>
#include <QUrl>

#include "core/util/Result.h"

namespace tetherstudio::update::UrlPolicy {

/// Repositorio público, solo de binarios, de donde salen las actualizaciones (CAP-95).
inline constexpr auto kRepository = "kgencuadre/tethersession-releases";

/// `https://api.github.com/repos/<repositorio>/releases/latest`.
QUrl latestRelease();

/// Solo HTTPS, sin usuario ni puerto, hacia la API y la web de GitHub dentro del
/// repositorio de releases, o hacia sus servidores de descarga (CAP-97).
bool isAllowed(const QUrl& url);

/// La dirección a la que lleva una redirección desde `from` (también relativa),
/// si está permitida.
Result<QUrl> redirect(const QUrl& from, const QString& location);

}  // namespace tetherstudio::update::UrlPolicy
