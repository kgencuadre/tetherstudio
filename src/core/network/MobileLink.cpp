#include "core/network/MobileLink.h"

#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

#include <optional>

#include <qrcodegen.hpp>

#include "core/network/StudioKey.h"
#include "core/network/TailnetPeers.h"

namespace tetherstudio {

namespace {

const QString kScheme = QStringLiteral("tetherseleccion");
const QString kAction = QStringLiteral("conectar");

/// Nombre de MagicDNS: letras, números y guiones (como una etiqueta DNS).
bool isHostName(const QString& host) {
    static const QRegularExpression label(QStringLiteral("^[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?$"));
    return label.match(host).hasMatch();
}

bool isUsableIp(const QHostAddress& ip) {
    return !ip.isNull() && TailnetPeers::isTailnetAddress(ip);
}

}  // namespace

QString MobileLink::toUrl() const {
    const QString normalized = StudioKey::normalize(key);
    const bool hasHost = isHostName(host);
    const bool hasIp = isUsableIp(ip);
    if (normalized.isEmpty() || (!hasHost && !hasIp)) return {};
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("v"), QString::number(kVersion));
    if (hasHost) query.addQueryItem(QStringLiteral("host"), host);
    if (hasIp) query.addQueryItem(QStringLiteral("ip"), ip.toString());
    query.addQueryItem(QStringLiteral("key"), normalized);
    return QStringLiteral("%1://%2?%3").arg(kScheme, kAction, query.toString(QUrl::FullyEncoded));
}

Result<MobileLink> MobileLink::parse(const QString& text) {
    const QUrl url(text.trimmed(), QUrl::StrictMode);
    if (!url.isValid() || url.scheme() != kScheme || url.host() != kAction)
        return fail(QStringLiteral("No es un enlace de Selección."));
    const QUrlQuery query(url);
    if (query.queryItemValue(QStringLiteral("v")) != QString::number(kVersion))
        return fail(QStringLiteral("Versión de enlace desconocida."));
    MobileLink link;
    link.key = StudioKey::normalize(query.queryItemValue(QStringLiteral("key")));
    if (link.key.isEmpty()) return fail(QStringLiteral("El enlace no trae una clave del estudio válida."));
    const QString host = query.queryItemValue(QStringLiteral("host"), QUrl::FullyDecoded);
    if (!host.isEmpty() && !isHostName(host)) return fail(QStringLiteral("Nombre de equipo no válido."));
    link.host = host;
    const QString ip = query.queryItemValue(QStringLiteral("ip"));
    if (!ip.isEmpty()) {
        link.ip = QHostAddress(ip);
        if (!isUsableIp(link.ip)) return fail(QStringLiteral("La dirección no es de Tailscale."));
    }
    if (link.host.isEmpty() && link.ip.isNull()) return fail(QStringLiteral("El enlace no dice a qué equipo conectar."));
    return link;
}

QImage MobileLink::qrImage(const QString& text, int scale) {
    if (text.isEmpty() || scale < 1) return {};
    const QByteArray utf8 = text.toUtf8();
    std::optional<qrcodegen::QrCode> encoded;
    try {
        encoded.emplace(qrcodegen::QrCode::encodeText(utf8.constData(), qrcodegen::QrCode::Ecc::MEDIUM));
    } catch (const qrcodegen::data_too_long&) {
        return {};  // no cabe en un QR: el texto se sigue mostrando para escribirlo
    }
    const qrcodegen::QrCode& qr = *encoded;
    const int modules = qr.getSize() + 2 * kQrBorder;
    QImage image(modules * scale, modules * scale, QImage::Format_RGB32);
    image.fill(Qt::white);
    for (int y = 0; y < qr.getSize(); ++y) {
        for (int x = 0; x < qr.getSize(); ++x) {
            if (!qr.getModule(x, y)) continue;
            for (int dy = 0; dy < scale; ++dy)
                for (int dx = 0; dx < scale; ++dx)
                    image.setPixel((x + kQrBorder) * scale + dx, (y + kQrBorder) * scale + dy, 0xFF000000);
        }
    }
    return image;
}

}  // namespace tetherstudio
