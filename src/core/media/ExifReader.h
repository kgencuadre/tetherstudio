#pragma once

#include <QDateTime>
#include <QString>

#include "core/util/Result.h"

namespace tetherstudio {

/// Datos de toma para el panel de información.
struct ExifInfo {
    QString model;
    QString lens;
    double exposureSeconds = 0;
    double fNumber = 0;
    int iso = 0;
    double focalLength = 0;
    int orientation = 1;
    QDateTime takenAt;

    QString exposureText() const;  ///< «1/250 s»
    QString apertureText() const;  ///< «f/2.8»
    QString isoText() const;       ///< «ISO 400»
    QString focalText() const;     ///< «85 mm»
};

namespace ExifReader {

/// Lee EXIF de un JPEG (segmento APP1) o de un RAW basado en TIFF, con libexif.
Result<ExifInfo> read(const QString& path);

}  // namespace ExifReader

}  // namespace tetherstudio
