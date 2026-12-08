#pragma once

#include <QString>

#include "core/util/Result.h"

class QSettings;

namespace tetherstudio {

/// Clave del estudio: 32 bytes aleatorios en base32 (RFC 4648), en grupos de 4
/// letras con guiones para dictarla o copiarla a mano. Todos los puestos del
/// estudio tienen la misma y la mandan en cada petición entre ellos.
namespace StudioKey {

inline constexpr int kBytes = 32;
inline constexpr int kChars = 52;  ///< ceil(32 × 8 / 5)
inline constexpr int kGroup = 4;
inline const QString kSettingsKey = QStringLiteral("studio/key");

/// Clave nueva, con el generador aleatorio del sistema.
QString generate();
/// Sin espacios ni guiones y en mayúsculas; vacía si no es una clave válida.
QString normalize(const QString& text);
bool isValid(const QString& text);
/// ¿Son la misma clave? Tiempo constante; una clave vacía o rota nunca coincide.
bool matches(const QString& a, const QString& b);

/// La clave guardada en los ajustes, agrupada; vacía si no hay o está dañada.
QString load(const QSettings& settings);
/// Guarda la clave agrupada. Una clave inválida no se guarda.
Status save(QSettings& settings, const QString& key);

}  // namespace StudioKey
}  // namespace tetherstudio
