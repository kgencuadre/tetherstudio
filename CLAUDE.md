# Reveluz Capture — reglas para agentes

**Nombre**: la app se llama **Reveluz Capture** (antes TetherStudio), de la familia Reveluz
(Reveluz Raw, Reveluz Portrait). Los identificadores internos siguen siendo `tetherstudio` a
propósito (ajustes, carpeta de sesiones, perfiles, formatos, id del paquete, enlace con el
móvil): cambiarlos haría perder datos. Los textos nuevos que vea el usuario usan el nombre nuevo.
En Windows el ejecutable sigue siendo `TetherStudio.exe` y el ZIP termina en `-win64.zip`
(MIG-01): la 0.6.x solo actualiza con ese nombre. Lo vigila `tst_update`.

App de tethering para estudios con cámaras Sony Alpha, construida sobre
**libgphoto2** y **Qt 6 / C++23**. El plan vigente está en
[docs/PLAN](docs/PLAN/00_LEEME_PRIMERO.md); [PLAN.md](PLAN.md) es el plan inicial (histórico).

## Plan por pasos

Cuando el usuario escriba «paso», «siguiente paso», «paso 5», «continúa» o similar, usar
la skill **`tether`** (`/tether`): ahí está el protocolo completo. No usar la skill
`siguiente-paso`, que es de otro proyecto (Motor2D). **No leer el plan entero.**

Si la skill no está disponible: `./paso.sh` muestra el paso; prueba primero, comprobar ✔,
`./paso.sh hecho P012`, commit local `P012: mensaje`, empaquetar Mac y Windows si cambió
código, y parar en los pasos 🙋 y en las puertas.

## Reglas duras

- Hablar siempre en **español** (también preguntas, botones y listas de tareas).
- Nada se sube ni se publica sin orden expresa: sin CI de GitHub, releases ni etiquetas.
  Pedir permiso antes de instalar o descargar algo.
- **Sala limpia**: lee [docs/CLEAN-ROOM.md](docs/CLEAN-ROOM.md) antes de tocar
  código de cámara. Prohibido usar el Sony Camera Remote SDK, apps de Sony o los
  la versión antigua con SDK de Sony (carpetas `../TetherStudio` y
  `../TetherSession-linux`, repos `tetherstudio-qt` y `tetherstudio-sdk`) como referencia de
  código. Esta app se llama igual, TetherStudio, pero es otra: escrita desde cero sobre libgphoto2.
- Toda fuente de protocolo nueva se anota en `docs/FUENTES.md`.
- libgphoto2 solo con enlace dinámico.
- Las llamadas a libgphoto2 son bloqueantes: viven siempre en el hilo de cámara
  (`CameraWorker`), nunca en el hilo de la interfaz.

## Convenciones

- Código y comentarios en español; identificadores en inglés.
- C++23 (`std::expected` para errores esperados), `-Wall -Wextra -Werror` en CI. Sin excepciones a través de la frontera C
  de libgphoto2: cada código `GP_ERROR_*` se convierte en un `CameraError`.
- Pruebas con Qt Test vía `ctest`. Cada módulo de `src/core` tiene prueba.
- Interfaz en Qt Quick (QML); la lógica vive en C++, no en QML.

## Comandos

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/opt/homebrew
cmake --build build
ctest --test-dir build --output-on-failure
./build/bin/tetherstudio-probe --help
```

## Trucos

- Al añadir un header nuevo con `Q_OBJECT`, si el enlazador no encuentra
  `staticMetaObject`, borra `build/src/core/tetherstudio_core_autogen` y recompila.
- `QVERIFY2(r, qPrintable(r ? QString() : r.error()))`: nunca leas `error()` de un
  `std::expected` correcto.
- Cobertura: `-DTETHERSTUDIO_COVERAGE=ON` en `build-cov/`, luego
  `xcrun llvm-profdata` + `xcrun llvm-cov report`.
