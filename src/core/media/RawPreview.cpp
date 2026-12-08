#include "core/media/RawPreview.h"

#include <QFile>
#include <QFileInfo>
#include <QQueue>
#include <QSet>
#include <QStringList>
#include <QtEndian>

namespace tetherstudio::RawPreview {

namespace {

constexpr quint16 kTagJpegOffset = 0x0201;
constexpr quint16 kTagJpegLength = 0x0202;
constexpr quint16 kTagSubIfds = 0x014A;
constexpr quint16 kTypeShort = 3;
constexpr quint16 kTypeLong = 4;
constexpr quint16 kTypeIfd = 13;
constexpr int kMaxIfds = 64;
constexpr int kMaxEntries = 1024;
// Un ARW sin comprimir de 61 MP ronda 125 MB; 256 MB deja margen sin agotar memoria.
constexpr qint64 kMaxFileSize = 256LL * 1024 * 1024;
constexpr qint64 kMinTiffSize = 8;

class Reader {
public:
    Reader(const QByteArray& data, bool big) : data_(data), big_(big) {}

    bool has(quint64 offset, quint64 length) const {
        return offset <= quint64(data_.size()) && length <= quint64(data_.size()) - offset;
    }
    quint16 u16(quint64 at) const {
        const auto* p = reinterpret_cast<const uchar*>(data_.constData() + at);
        return big_ ? qFromBigEndian<quint16>(p) : qFromLittleEndian<quint16>(p);
    }
    quint32 u32(quint64 at) const {
        const auto* p = reinterpret_cast<const uchar*>(data_.constData() + at);
        return big_ ? qFromBigEndian<quint32>(p) : qFromLittleEndian<quint32>(p);
    }

private:
    const QByteArray& data_;
    bool big_;
};

struct Span {
    quint32 offset = 0;
    quint32 length = 0;
};

}  // namespace

// Dónde está la vista previa más grande, sin copiarla.
Result<Span> locateJpeg(const QByteArray& tiff) {
    if (tiff.size() < 8) return fail(QStringLiteral("Archivo demasiado corto para ser TIFF"));
    const bool big = tiff.startsWith("MM");
    if (!big && !tiff.startsWith("II")) return fail(QStringLiteral("No es un RAW basado en TIFF"));
    const Reader r(tiff, big);
    if (r.u16(2) != 42) return fail(QStringLiteral("Cabecera TIFF inválida"));

    QQueue<quint32> pending;
    QSet<quint32> visited;
    pending.enqueue(r.u32(4));

    quint32 bestOffset = 0;
    quint32 bestLength = 0;

    while (!pending.isEmpty() && visited.size() < kMaxIfds) {
        const quint32 ifd = pending.dequeue();
        if (ifd == 0 || visited.contains(ifd) || !r.has(ifd, 2)) continue;
        visited.insert(ifd);

        const quint16 count = r.u16(ifd);
        if (count > kMaxEntries || !r.has(quint64(ifd) + 2, quint64(count) * 12 + 4)) continue;

        quint32 jpegOffset = 0;
        quint32 jpegLength = 0;
        for (quint16 i = 0; i < count; ++i) {
            const quint64 e = quint64(ifd) + 2 + quint64(i) * 12;
            const quint16 tag = r.u16(e);
            const quint16 type = r.u16(e + 2);
            const quint32 n = r.u32(e + 4);
            const quint32 value = (type == kTypeShort && n == 1) ? r.u16(e + 8) : r.u32(e + 8);

            if (tag == kTagJpegOffset)
                jpegOffset = value;
            else if (tag == kTagJpegLength)
                jpegLength = value;
            else if (tag == kTagSubIfds && (type == kTypeLong || type == kTypeIfd)) {
                if (n == 1) {
                    pending.enqueue(value);
                } else if (n <= kMaxIfds && r.has(value, quint64(n) * 4)) {
                    for (quint32 k = 0; k < n; ++k) pending.enqueue(r.u32(quint64(value) + k * 4));
                }
            }
        }

        const bool valid = jpegLength >= 4 && r.has(jpegOffset, jpegLength) &&
                           uchar(tiff.at(jpegOffset)) == 0xFF &&
                           uchar(tiff.at(qsizetype(jpegOffset) + 1)) == 0xD8;
        if (valid && jpegLength > bestLength) {
            bestOffset = jpegOffset;
            bestLength = jpegLength;
        }
        pending.enqueue(r.u32(quint64(ifd) + 2 + quint64(count) * 12));  // siguiente IFD
    }

    if (bestLength == 0) return fail(QStringLiteral("El RAW no tiene vista previa JPEG"));
    return Span{bestOffset, bestLength};
}

Result<QByteArray> extractJpeg(const QByteArray& tiff) {
    const auto span = locateJpeg(tiff);
    if (!span) return fail(span.error());
    return tiff.mid(span->offset, span->length);
}

Result<QByteArray> extractFromFile(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("No se pudo abrir %1: %2").arg(path, file.errorString()));
    // Lectura acotada: size() vale 0 en una FIFO, así que no basta con comprobarlo.
    if (!QFileInfo(path).isFile()) return fail(QStringLiteral("%1 no es un archivo").arg(path));
    const qint64 size = file.size();
    if (size > kMaxFileSize) return fail(QStringLiteral("%1 es demasiado grande").arg(path));
    if (size < kMinTiffSize) return fail(QStringLiteral("Archivo demasiado corto para ser TIFF"));
    // Proyectado en memoria: solo se leen del disco los IFD y la vista previa, no los
    // datos del sensor. Leerlo entero costaba decenas de MB por RAW en cada lista.
    uchar* mapped = file.map(0, size);
    if (!mapped) return fail(QStringLiteral("No se pudo leer %1: %2").arg(path, file.errorString()));
    const QByteArray view = QByteArray::fromRawData(reinterpret_cast<const char*>(mapped), size);
    const auto span = locateJpeg(view);
    // Copia propia antes de soltar la proyección: lo devuelto no depende del archivo.
    QByteArray jpeg = span ? QByteArray(view.constData() + span->offset, span->length) : QByteArray();
    file.unmap(mapped);
    if (!span) return fail(span.error());
    return jpeg;
}

bool isRawFile(const QString& name) {
    static const QStringList raw = {"arw", "srf", "sr2", "dng"};
    return raw.contains(QFileInfo(name).suffix().toLower());
}

}  // namespace tetherstudio::RawPreview
