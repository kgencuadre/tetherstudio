#pragma once

namespace tetherstudio {

/// Suelta la cámara que el sistema tomó por su cuenta al enchufarla por USB, para que
/// la app pueda abrirla sin pasos a mano. En macOS es `ptpcamerad`: se detiene y el
/// sistema lo vuelve a lanzar solo, ya sin la cámara. En el resto no hace nada.
/// Bloquea unos milisegundos: llamarla solo desde el hilo de cámara.
/// true si soltó algo y merece la pena reintentar en el acto.
bool releaseSystemCameraClaim();

}  // namespace tetherstudio
