#pragma once

#include <QString>
#include <expected>

namespace tetherstudio {

/// Resultado de una operación que puede fallar de forma esperada (disco, JSON,
/// cámara). El error es un texto listo para mostrar o registrar.
template <typename T>
using Result = std::expected<T, QString>;

using Status = std::expected<void, QString>;

inline std::unexpected<QString> fail(QString message) {
    return std::unexpected<QString>(std::move(message));
}

}  // namespace tetherstudio
