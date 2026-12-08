#include "core/media/Thumbnailer.h"

#include <QBuffer>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QImageReader>
#include <QTimer>
#include <QtConcurrent>
#include <cmath>

#include "core/media/RawPreview.h"

namespace tetherstudio {

namespace Thumbnailer {

namespace {

// Abre la foto (o el JPEG incrustado del RAW) y llama a `scaleFor` con el tamaño
// guardado y si va girada; devuelve el tamaño de decodificación (vacío = entera).
// El búfer vive en todo el ámbito y recibe los datos antes de abrirse.
template <typename ScaleFor>
Result<Decoded> decodeWith(const QString& path, ScaleFor scaleFor, bool sizeOnly = false) {
    QBuffer buffer;
    QImageReader reader;
    if (RawPreview::isRawFile(path)) {
        auto jpeg = RawPreview::extractFromFile(path);
        if (!jpeg) return fail(jpeg.error());
        buffer.setData(*jpeg);
        if (!buffer.open(QIODevice::ReadOnly))
            return fail(QStringLiteral("No se pudo preparar la vista previa de %1")
                            .arg(QFileInfo(path).fileName()));
        reader.setDevice(&buffer);
    } else {
        reader.setFileName(path);
    }
    reader.setAutoTransform(true);

    const QSize original = reader.size();
    if (!original.isValid())
        return fail(QStringLiteral("No se puede leer %1: %2")
                        .arg(QFileInfo(path).fileName(), reader.errorString()));

    const bool turned = reader.transformation().testFlag(QImageIOHandler::TransformationRotate90);
    if (const QSize scaled = scaleFor(original, turned); scaled.isValid() && scaled != original)
        reader.setScaledSize(scaled);
    if (sizeOnly) return Decoded{QImage(), original};

    Decoded out{reader.read(), original};
    if (out.image.isNull())
        return fail(QStringLiteral("No se pudo decodificar %1: %2")
                        .arg(QFileInfo(path).fileName(), reader.errorString()));
    return out;
}

}  // namespace

Result<Decoded> decode(const QString& path, int maxEdge) {
    return decodeWith(path, [maxEdge](QSize original, bool) {
        if (maxEdge <= 0 || std::max(original.width(), original.height()) <= maxEdge)
            return QSize();
        return original.scaled(maxEdge, maxEdge, Qt::KeepAspectRatio);
    });
}

Result<Decoded> decodeCovering(const QString& path, QSize box) {
    return decodeWith(path, [box](QSize stored, bool turned) {
        if (box.isEmpty()) return QSize();
        // La caja se compara con la foto tal como se ve: girada, se cruza.
        const QSize target = turned ? box.transposed() : box;
        const double scale = std::max(double(target.width()) / stored.width(),
                                      double(target.height()) / stored.height());
        if (scale >= 1.0) return QSize();  // nunca se amplía
        return QSize(std::max(1, int(std::ceil(stored.width() * scale))),
                     std::max(1, int(std::ceil(stored.height() * scale))));
    });
}

Result<QSize> displaySize(const QString& path) {
    QSize shown;
    // Solo la cabecera: con sizeOnly no se decodifica la imagen.
    auto decoded = decodeWith(path, [&shown](QSize stored, bool turned) {
        shown = turned ? stored.transposed() : stored;
        return QSize();
    }, /*sizeOnly=*/true);
    if (!decoded) return fail(decoded.error());
    return shown;
}

Result<Thumbnails> render(const QString& path, int gridEdge, int stripEdge) {
    auto decoded = decode(path, gridEdge);
    if (!decoded) return fail(decoded.error());
    Thumbnails out;
    out.original = decoded->original;
    out.grid = std::move(decoded->image);
    out.strip =
        out.grid.scaled(stripEdge, stripEdge, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return out;
}

}  // namespace Thumbnailer

ThumbnailCache::ThumbnailCache(int gridEdge, int stripEdge, QObject* parent)
    : QObject(parent), gridEdge_(gridEdge), stripEdge_(stripEdge) {
    setMaxMegabytes(300);
}

void ThumbnailCache::setMaxMegabytes(int megabytes) {
    cache_.setMaxCost(qsizetype(megabytes) * 1024);  // coste en KB
}

std::optional<Thumbnails> ThumbnailCache::cached(const QString& path) const {
    const Entry* e = cache_.object(path);
    if (!e || QFileInfo(path).lastModified() != e->modified) return std::nullopt;
    return e->thumbs;
}

void ThumbnailCache::request(const QString& path) {
    if (cached(path)) {
        QTimer::singleShot(0, this, [this, path] { emit ready(path); });
        return;
    }
    if (inFlight_.contains(path)) return;
    inFlight_.insert(path);

    const QDateTime modified = QFileInfo(path).lastModified();
    const int grid = gridEdge_;
    const int strip = stripEdge_;
    auto* watcher = new QFutureWatcher<Result<Thumbnails>>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, path, modified] {
        inFlight_.remove(path);
        const Result<Thumbnails> result = watcher->result();
        watcher->deleteLater();
        if (!result) {
            emit failed(path, result.error());
            return;
        }
        const auto cost = (result->grid.sizeInBytes() + result->strip.sizeInBytes()) / 1024 + 1;
        cache_.insert(path, new Entry{modified, *result}, cost);
        emit ready(path);
    });
    watcher->setFuture(
        QtConcurrent::run([path, grid, strip] { return Thumbnailer::render(path, grid, strip); }));
}

}  // namespace tetherstudio
