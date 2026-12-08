#pragma once

#include <QString>
#include <compare>

#include "core/util/Result.h"

namespace tetherstudio::update {

/// Número de versión de un release: `v1.2.3`, `1.2` o `2` (lo que falta vale 0).
/// Se compara parte por parte como números, así que 1.10 > 1.9.
struct Version {
    int major = 0;
    int minor = 0;
    int patch = 0;

    /// Acepta una «v» delante y espacios alrededor; rechaza cualquier otra cosa
    /// (sufijos, partes vacías, más de tres partes, números enormes).
    static Result<Version> parse(const QString& text);

    /// «1.2.0», sin la «v».
    QString toString() const;

    auto operator<=>(const Version&) const = default;
};

}  // namespace tetherstudio::update
