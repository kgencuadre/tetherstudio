#include "core/media/PreviewStore.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include "core/media/Thumbnailer.h"
#include "core/util/AtomicFile.h"

namespace tetherstudio::PreviewStore {

namespace {

constexpr int kSmallEdge = 1024;
constexpr int kLargeEdge = 2048;
constexpr qsizetype kMaxIdLength = 64;

/// La caché vale si se escribió después del último cambio de la foto.
std::optional<QByteArray> readFresh(const QString& cachePath, const QFileInfo& photo) {
    const QFileInfo cached(cachePath);
    if (!cached.exists() || cached.lastModified() < photo.lastModified())
        return std::nullopt;
    QFile file(cachePath);
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    QByteArray bytes = file.readAll();
    if (bytes.isEmpty())
        return std::nullopt;
    return bytes;
}

Result<QByteArray> encode(const QImage& image) {
    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "JPG", kQuality))
        return fail(QStringLiteral("No se pudo codificar la vista previa"));
    return jpeg;
}

}  // namespace

bool isAllowedSize(int size) {
    return size == kSmallEdge || size == kLargeEdge;
}

bool isSafePhotoId(const QString& photoId) {
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9-]+$"));
    return !photoId.isEmpty() && photoId.size() <= kMaxIdLength && pattern.match(photoId).hasMatch();
}

QString pathFor(const QString& sessionFolder, const QString& photoId, int size) {
    return sessionFolder + QStringLiteral("/.tetherstudio/previews/%1-%2.jpg").arg(photoId).arg(size);
}

Result<Preview> get(const QString& sessionFolder, const QString& photoPath,
                    const QString& photoId, int size) {
    if (!isAllowedSize(size))
        return fail(QStringLiteral("Tamaño de vista previa no admitido: %1").arg(size));
    if (!isSafePhotoId(photoId))
        return fail(QStringLiteral("Id de foto no válido"));
    const QFileInfo photo(photoPath);
    if (!photo.isFile())
        return fail(QStringLiteral("No existe %1").arg(photo.fileName()));

    const QString cachePath = pathFor(sessionFolder, photoId, size);
    if (auto cached = readFresh(cachePath, photo))
        return Preview{std::move(*cached), true};

    auto decoded = Thumbnailer::decode(photoPath, size);
    if (!decoded) return fail(decoded.error());
    auto jpeg = encode(decoded->image);
    if (!jpeg) return fail(jpeg.error());
    // Si no se puede guardar, la vista previa se sirve igual; se rehará la próxima vez.
    if (QDir().mkpath(QFileInfo(cachePath).path()))
        (void)AtomicFile::write(cachePath, *jpeg);
    return Preview{std::move(*jpeg), false};
}

}  // namespace tetherstudio::PreviewStore
