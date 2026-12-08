#pragma once

#include <QHostAddress>
#include <QImage>
#include <QString>

#include "core/util/Result.h"

namespace tetherstudio {

/// Enlace que lee Selección (Android) para conectarse a este puesto:
/// tetherseleccion://conectar?v=1&host=<MagicDNS>&ip=<100.x>&key=<clave>.
/// Va en el QR de «Conectar un móvil» y también se puede escribir a mano.
struct MobileLink {
    static constexpr int kVersion = 1;
    static constexpr int kQrBorder = 4;  ///< margen blanco, en módulos (lo pide la norma)

    QString host;      ///< nombre corto de MagicDNS; puede faltar si hay IP
    QHostAddress ip;   ///< dirección en 100.64.0.0/10; puede faltar si hay nombre
    QString key;       ///< clave del estudio

    /// Vacío si falta la clave o no hay ni nombre ni IP válidos.
    QString toUrl() const;
    static Result<MobileLink> parse(const QString& url);

    /// QR en blanco y negro, `scale` píxeles por módulo; nula si el texto está vacío.
    static QImage qrImage(const QString& text, int scale);
};

}  // namespace tetherstudio
