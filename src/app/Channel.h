#pragma once

// Canal con que se compiló la app. El de desarrollo (TETHERSTUDIO_DEV, lo pone
// comprobar.sh) guarda ajustes, registro y sesiones aparte para no tocar los reales.
namespace tetherstudio::channel {

inline constexpr bool kDev = TETHERSTUDIO_DEV != 0;

/// Nombre interno de la app: de él cuelgan los ajustes, el registro y el enlace con el
/// móvil, así que no cambia con el nombre que ve el usuario.
inline constexpr const char* kAppName = kDev ? "TetherStudio Dev" : "TetherStudio";

/// Carpeta de sesiones por defecto, dentro de Imágenes.
inline constexpr const char* kSessionsFolder = kDev ? "Reveluz Capture Dev" : "Reveluz Capture";

}  // namespace tetherstudio::channel
