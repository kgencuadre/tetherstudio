#pragma once

#include <QSet>
#include <QString>

#include "core/session/Session.h"

namespace tetherstudio::CategoryExport {

/// Cómo se escribe cada foto.
enum class Naming {
    Bare,        ///< sin extensión: DSC00042
    Arw,         ///< DSC00042.ARW (el original en la tarjeta)
    Jpg,         ///< DSC00042.JPG
    Both,        ///< las dos, una tras otra
    NumberOnly,  ///< 42
};
enum class Grouping {
    ByCategory,  ///< un bloque por categoría con su título («Elegidas (12)», «★5 (3)»)
    SingleList,  ///< todas juntas, en orden de llegada y sin repetidas
};
enum class Separator { Lines, Comma };

struct Options {
    bool picked = true;  ///< categoría «Elegidas»
    QSet<int> stars;     ///< ★1…★5, cada una con su número exacto
    Grouping grouping = Grouping::ByCategory;
    Separator separator = Separator::Lines;
    Naming naming = Naming::Arw;
    QString header;  ///< «Cliente · Tipo · fecha»; vacío = sin encabezado
    QString footer;  ///< la cuenta del paquete; vacío = sin pie
};

/// Lista para pegar en Lightroom o Capture One, o para mandar al iMac.
/// Las categorías vacías no aparecen; el orden es Elegidas, ★5 … ★1.
QString build(const Session& session, const Options& options);

}  // namespace tetherstudio::CategoryExport
