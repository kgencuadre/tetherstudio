#pragma once

#include <QByteArray>
#include <QString>

#include "core/util/Result.h"

namespace tetherstudio::RawPreview {

/// Extrae el JPEG de vista previa más grande de un RAW basado en TIFF (ARW, DNG…).
/// Recorre IFD0, la cadena de IFD siguientes y los SubIFD (etiqueta 0x014A)
/// buscando JPEGInterchangeFormat (0x0201) y su longitud (0x0202).
/// Implementado a partir de la especificación pública TIFF 6.0. Todo offset se
/// valida contra el tamaño del archivo: un RAW roto devuelve error, nunca lee fuera.
Result<QByteArray> extractJpeg(const QByteArray& tiff);

Result<QByteArray> extractFromFile(const QString& path);

bool isRawFile(const QString& name);

}  // namespace tetherstudio::RawPreview
