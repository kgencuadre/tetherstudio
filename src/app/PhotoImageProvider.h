#pragma once

#include <QQuickAsyncImageProvider>
#include <QThreadPool>

namespace tetherstudio {

/// «image://photo/<ruta en base64url>»: decodifica en un hilo aparte, ya
/// reducida al tamaño que pide QML (sourceSize). Sirve a la cuadrícula, la tira
/// y el visor. La caché la lleva el propio motor de QML.
class PhotoImageProvider : public QQuickAsyncImageProvider {
public:
    PhotoImageProvider();
    QQuickImageResponse* requestImageResponse(const QString& id,
                                              const QSize& requestedSize) override;

    /// Lado largo máximo cuando QML no pide tamaño.
    static constexpr int kDefaultEdge = 2048;
    static constexpr int kMaxDecodeThreads = 4;
    static QString pathFromId(const QString& id);
    /// Radio de esquinas pedido con «?r=N» (píxeles de la imagen), o 0.
    static int radiusFromId(const QString& id);
    /// «?cover»: el tamaño pedido es una caja que la foto debe cubrir en los dos
    /// lados (teselas que recortan), no un tope del lado largo.
    static bool coversFromId(const QString& id);
    /// Esquinas redondeadas con transparencia, hechas al decodificar (CAP-81):
    /// así 500 miniaturas no necesitan máscaras en la interfaz.
    static QImage rounded(const QImage& image, int radius);

private:
    QThreadPool pool_;
};

}  // namespace tetherstudio
