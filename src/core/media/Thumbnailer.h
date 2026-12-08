#pragma once

#include <QCache>
#include <QDateTime>
#include <QImage>
#include <QObject>
#include <QSet>
#include <optional>

#include "core/util/Result.h"

namespace tetherstudio {

struct Thumbnails {
    QImage grid;     ///< miniatura de la cuadrícula (lado largo ≤ gridEdge)
    QImage strip;    ///< derivada de `grid` para la tira del visor
    QSize original;  ///< tamaño del original (o de la vista previa del RAW)
};

namespace Thumbnailer {

/// Imagen decodificada ya reducida y el tamaño del original.
struct Decoded {
    QImage image;
    QSize original;
};

/// Decodifica una vez con el lado largo ≤ `maxEdge` (sin ampliar), con la
/// orientación EXIF aplicada. Para RAW usa el JPEG incrustado. Es seguro
/// llamarla desde cualquier hilo.
Result<Decoded> decode(const QString& path, int maxEdge);

/// Decodifica lo justo para **cubrir** `box` (recorte tipo PreserveAspectCrop):
/// los dos lados quedan ≥ los de `box`, con la orientación EXIF ya aplicada. Nunca
/// amplía: si la original es menor, sale entera. `box` vacío = original.
Result<Decoded> decodeCovering(const QString& path, QSize box);

/// Tamaño de la foto tal como se ve (con la orientación EXIF), leyendo solo la
/// cabecera. Para RAW, el de su JPEG incrustado (eso sí lee el archivo).
Result<QSize> displaySize(const QString& path);

/// Decodifica **una sola vez**, ya reducida, y deriva la tira de esa imagen.
/// Respeta la orientación EXIF. Para RAW usa el JPEG incrustado.
Result<Thumbnails> render(const QString& path, int gridEdge, int stripEdge);

}  // namespace Thumbnailer

/// Caché en memoria con cálculo en segundo plano (pool de hilos). Se usa desde
/// el hilo de la interfaz.
class ThumbnailCache : public QObject {
    Q_OBJECT

public:
    ThumbnailCache(int gridEdge, int stripEdge, QObject* parent = nullptr);

    /// Pide las miniaturas; responde con `ready` o `failed` (siempre asíncrono).
    void request(const QString& path);
    /// Miniaturas en memoria y vigentes (el archivo no cambió desde entonces).
    std::optional<Thumbnails> cached(const QString& path) const;
    void setMaxMegabytes(int megabytes);

signals:
    void ready(const QString& path);
    void failed(const QString& path, const QString& error);

private:
    struct Entry {
        QDateTime modified;
        Thumbnails thumbs;
    };

    int gridEdge_;
    int stripEdge_;
    QCache<QString, Entry> cache_;
    QSet<QString> inFlight_;
};

}  // namespace tetherstudio
