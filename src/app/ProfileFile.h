#pragma once

#include <QByteArray>
#include <QString>

#include "app/StudioProfiles.h"
#include "core/util/Result.h"

namespace tetherstudio::ProfileFile {

/// Archivo `.tetherprofile` (JSON): `format: "tetherstudio-profile"`,
/// `version: 1`, el perfil completo (colores, presentación, mosaico, paquetes,
/// tramos, anticipos, maquillaje, tipos) y la imagen de marca en base64. Nunca
/// incluye el PIN ni rutas del equipo.
inline constexpr auto kFormat = "tetherstudio-profile";
inline constexpr int kVersion = 1;
inline constexpr qint64 kMaxBytes = 25 * 1024 * 1024;  ///< 25 MB
inline constexpr int kMaxImageSide = 8000;

QByteArray write(const StudioProfile& profile);

/// Con el id de un perfil que ya está en este equipo, lo actualiza (conserva el
/// PIN y el modo cliente de aquí). Si no, crea un perfil con ese id, o con uno
/// nuevo si el archivo no trae un UUID válido (nombre repetido → «(2)»), lo activa
/// y deja el modo cliente apagado. La imagen de marca, si es
/// PNG, JPG o WebP válida y de 8000 × 8000 como mucho, se guarda en `brandDir`.
/// Devuelve el id del perfil nuevo.
Result<QString> import(const QByteArray& file, StudioProfiles* profiles, const QString& brandDir);

}  // namespace tetherstudio::ProfileFile
