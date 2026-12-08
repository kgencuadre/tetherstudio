#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

#include "core/update/Version.h"
#include "core/util/Result.h"

namespace tetherstudio::update {

/// Lo que importa del último release de GitHub (`releases/latest`) para la
/// actualización de Windows (CAP-95, MIG-01).
struct ReleaseInfo {
    Version version;
    QString notes;
    QUrl pageUrl;
    /// El asset `*-win64.zip`, con un nombre sin rutas.
    QString zipName;
    QUrl zipUrl;
    qint64 zipSize = 0;
    /// Huella SHA-256 en hexadecimal (minúsculas) del campo `digest` del asset,
    /// o vacía si no la trae.
    QString sha256;
    /// Si no hay `digest`: el asset `<zip>.sha256` que la contiene.
    QUrl sha256Url;

    /// Sin huella no se instala nada (CAP-97).
    bool installable() const { return !sha256.isEmpty() || !sha256Url.isEmpty(); }

    /// Rechaza borradores, prereleases, JSON roto y releases sin un ZIP de Windows.
    static Result<ReleaseInfo> parse(const QByteArray& json);
};

}  // namespace tetherstudio::update
