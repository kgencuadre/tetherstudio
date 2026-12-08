#pragma once

#include <QString>

#include "core/session/Session.h"

namespace tetherstudio::SelectionExport {

enum class Extension {
    Original,   ///< el nombre tal como llegó (DSC0001.JPG)
    None,       ///< solo la raíz (DSC0001), útil para buscar en Lightroom
    Jpg,        ///< DSC0001.JPG
    Arw,        ///< DSC0001.ARW: el original que quedó en la tarjeta
    JpgAndArw,  ///< las dos líneas
};

enum class Format {
    Lines,  ///< un nombre por línea
    Comma,  ///< «DSC0001, DSC0002» para pegar en un filtro de texto
};

struct Options {
    PhotoFilter filter = PhotoFilter::All;
    Extension extension = Extension::Original;
    Format format = Format::Lines;
    int minRating = 0;  ///< solo cuenta con filtros que incluyen valoración
};

/// Lista de nombres de la selección en orden de llegada, sin repetidos.
QString build(const Session& session, const Options& options);

}  // namespace tetherstudio::SelectionExport
