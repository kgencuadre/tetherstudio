#include "core/media/ExifReader.h"

#include <libexif/exif-data.h>
#include <libexif/exif-utils.h>

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <cmath>
#include <limits>
#include <memory>

namespace tetherstudio {

namespace {

// Un ARW sin comprimir de 61 MP ronda 125 MB; 256 MB deja margen sin agotar memoria.
constexpr qint64 kMaxFileSize = 256LL * 1024 * 1024;
constexpr auto kTagLensModel = static_cast<ExifTag>(0xA434);

struct ExifDataDeleter {
    void operator()(ExifData* d) const { exif_data_unref(d); }
};
using ExifDataPtr = std::unique_ptr<ExifData, ExifDataDeleter>;

ExifEntry* find(ExifData* data, ExifTag tag) {
    for (int i = 0; i < EXIF_IFD_COUNT; ++i)
        if (ExifEntry* e = exif_content_get_entry(data->ifd[i], tag)) return e;
    return nullptr;
}

QString text(ExifData* data, ExifTag tag) {
    ExifEntry* e = find(data, tag);
    if (!e || e->format != EXIF_FORMAT_ASCII || !e->data) return {};
    return QString::fromUtf8(
               reinterpret_cast<const char*>(e->data),
               static_cast<qsizetype>(qstrnlen(reinterpret_cast<const char*>(e->data), e->size)))
        .trimmed();
}

double rational(ExifData* data, ExifTag tag) {
    ExifEntry* e = find(data, tag);
    if (!e || !e->data || e->size < 8) return 0;
    const ExifByteOrder order = exif_data_get_byte_order(data);
    if (e->format == EXIF_FORMAT_RATIONAL) {
        const ExifRational r = exif_get_rational(e->data, order);
        return r.denominator ? double(r.numerator) / r.denominator : 0;
    }
    if (e->format == EXIF_FORMAT_SRATIONAL) {
        const ExifSRational r = exif_get_srational(e->data, order);
        return r.denominator ? double(r.numerator) / r.denominator : 0;
    }
    return 0;
}

int integer(ExifData* data, ExifTag tag, int fallback) {
    ExifEntry* e = find(data, tag);
    if (!e || !e->data) return fallback;
    const ExifByteOrder order = exif_data_get_byte_order(data);
    if (e->format == EXIF_FORMAT_SHORT && e->size >= 2) return exif_get_short(e->data, order);
    if (e->format == EXIF_FORMAT_LONG && e->size >= 4) {
        const ExifLong v = exif_get_long(e->data, order);
        return v > ExifLong(std::numeric_limits<int>::max()) ? fallback : int(v);
    }
    return fallback;
}

QString trimmedNumber(double v) {
    return QString::number(v, 'f', 1).remove(QRegularExpression(QStringLiteral("\\.0$")));
}

}  // namespace

QString ExifInfo::exposureText() const {
    if (exposureSeconds <= 0) return {};
    if (exposureSeconds >= 1) return trimmedNumber(exposureSeconds) + QStringLiteral(" s");
    // qRound64: un racional absurdo (1/4294967295) no desborda un int.
    return QStringLiteral("1/%1 s").arg(qRound64(1.0 / exposureSeconds));
}

QString ExifInfo::apertureText() const {
    return fNumber > 0 ? QStringLiteral("f/") + trimmedNumber(fNumber) : QString();
}

QString ExifInfo::isoText() const {
    return iso > 0 ? QStringLiteral("ISO %1").arg(iso) : QString();
}

QString ExifInfo::focalText() const {
    return focalLength > 0 ? QStringLiteral("%1 mm").arg(qRound64(focalLength)) : QString();
}

namespace ExifReader {

Result<ExifInfo> read(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("No se pudo abrir %1: %2").arg(path, file.errorString()));
    // Lectura acotada: size() vale 0 en una FIFO, así que no basta con comprobarlo.
    if (!QFileInfo(path).isFile()) return fail(QStringLiteral("%1 no es un archivo").arg(path));
    QByteArray bytes = file.read(kMaxFileSize + 1);
    if (bytes.size() > kMaxFileSize)
        return fail(QStringLiteral("%1 es demasiado grande").arg(path));

    const bool isJpeg = bytes.startsWith("\xFF\xD8");
    // Con longitud explícita: un literal con \0 se cortaría en «MM».
    const bool isTiff = bytes.startsWith(QByteArrayView("II*\0", 4)) ||
                        bytes.startsWith(QByteArrayView("MM\0*", 4));
    if (!isJpeg && !isTiff) return fail(QStringLiteral("%1 no tiene EXIF legible").arg(path));
    // Un RAW basado en TIFF es un bloque EXIF sin su cabecera «Exif\0\0».
    if (isTiff) bytes.prepend(QByteArray("Exif\0\0", 6));

    ExifDataPtr data(exif_data_new());
    if (!data) return fail(QStringLiteral("Sin memoria para leer EXIF"));
    exif_data_unset_option(data.get(), EXIF_DATA_OPTION_FOLLOW_SPECIFICATION);
    exif_data_load_data(data.get(), reinterpret_cast<const unsigned char*>(bytes.constData()),
                        static_cast<unsigned int>(bytes.size()));

    ExifInfo info;
    info.model = text(data.get(), EXIF_TAG_MODEL);
    info.lens = text(data.get(), kTagLensModel);
    info.exposureSeconds = rational(data.get(), EXIF_TAG_EXPOSURE_TIME);
    info.fNumber = rational(data.get(), EXIF_TAG_FNUMBER);
    info.iso = integer(data.get(), EXIF_TAG_ISO_SPEED_RATINGS, 0);
    info.focalLength = rational(data.get(), EXIF_TAG_FOCAL_LENGTH);
    info.orientation = integer(data.get(), EXIF_TAG_ORIENTATION, 1);
    if (info.orientation < 1 || info.orientation > 8) info.orientation = 1;  // EXIF: 1–8
    info.takenAt = QDateTime::fromString(text(data.get(), EXIF_TAG_DATE_TIME_ORIGINAL),
                                         QStringLiteral("yyyy:MM:dd HH:mm:ss"));

    if (info.model.isEmpty() && info.exposureSeconds == 0 && info.iso == 0 &&
        !info.takenAt.isValid())
        return fail(QStringLiteral("%1 no tiene datos EXIF").arg(QFileInfo(path).fileName()));
    return info;
}

}  // namespace ExifReader

}  // namespace tetherstudio
