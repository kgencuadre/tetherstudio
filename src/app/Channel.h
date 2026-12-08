#pragma once

// Canal con que se compiló la app. El de desarrollo (TETHERSTUDIO_DEV, lo pone
// comprobar.sh) guarda ajustes, registro y sesiones aparte para no tocar los reales.
namespace tetherstudio::channel {

inline constexpr bool kDev = TETHERSTUDIO_DEV != 0;

/// Nombre de la app y de su carpeta de sesiones por defecto.
inline constexpr const char* kAppName = kDev ? "TetherStudio Dev" : "TetherStudio";

}  // namespace tetherstudio::channel
