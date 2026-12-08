# V0.2 · Preparar y ordenar el código (P001–P019)

**Entrega:** la misma app, sin cambios para quien la usa, con comprobación y empaquetado
de un comando, un canal de desarrollo que no toca los datos reales y archivos pequeños
para que cada chat lea poco.
**Lee antes:** `./paso.sh seccion B` y `seccion F`.
**Regla de esta versión:** mover código sin cambiar su comportamiento. Si una prueba
cambia de resultado, es un error del paso.

### P001 · Guardar el plan y punto de partida
📁 `docs/PLAN/`, `paso.sh`, `CLAUDE.md`
▶ Revisar `git status`; si solo hay archivos del plan, commit. Confirmar `cmake --build build` y `ctest --test-dir build`.
✔ 35 de 35 (o más) y árbol limpio. Si algo falla, anotarlo en `docs/BLOQUEOS.md`.

### P002 · Guion comprobar.sh
📁 `comprobar.sh`
▶ `set -euo pipefail`. Sin argumentos: configura `build` (`-DCMAKE_PREFIX_PATH=/opt/homebrew -DTETHERSTUDIO_WERROR=ON`), compila y `ctest --output-on-failure`. `tst_x`: compila ese objetivo y `ctest -R ^tst_x$`. `asan [tst_x]` en `build-asan` con `TETHERSTUDIO_SANITIZE=ON`. `cobertura` en `build-cov` + `xcrun llvm-profdata merge` + `llvm-cov report` de `src/core`. Ocultar la salida de compilación; si falla, últimas 40 líneas.
✔ `./comprobar.sh tst_session` imprime < 15 líneas; con un error de sintaxis temporal sale ≠ 0 y lo muestra.

### P003 · Guion empaquetar.sh
📁 `empaquetar.sh`
▶ Ejecutar `packaging/macos/make-app.sh` y `packaging/windows/cross-zip.sh` (respetando `TETHERSTUDIO_ZADIG` y `TETHERSTUDIO_GPL3` si están definidas); salida resumida y, al final, ruta, tamaño y SHA-256 del DMG y del ZIP. Falla si cualquiera falla.
✔ `./empaquetar.sh` deja los dos paquetes nuevos.

### P004 · Documentos de control
📁 `docs/DECISIONES.md`, `docs/BLOQUEOS.md`
▶ Tablas fecha · paso · decisión · motivo, y paso · qué falla · probado · opciones.
✔ Existen.

### P005 · Canal de desarrollo
📁 `CMakeLists.txt`, `src/app/CMakeLists.txt`, `src/app/main.cpp`, `src/app/AppController.cpp`, `comprobar.sh`
▶ Opción `TETHERSTUDIO_DEV` (OFF por defecto, ON solo en `comprobar.sh`). Con ON: `applicationName` «TetherStudio Dev» (ajustes y registro aparte), carpeta de sesiones por defecto `<Imágenes>/TetherStudio Dev` y **sin** `Migration::fromTetherOpen`. Los guiones de empaquetado pasan `-DTETHERSTUDIO_DEV=OFF` de forma explícita.
✔ Prueba nueva en `tst_app_controller`: carpeta por defecto según la opción; `./build/bin/tetherstudio --version` dice «TetherStudio Dev».

### P006 · Claves de ajustes compartidas
📁 `src/app/AppControllerKeys.h`, `src/app/AppController.cpp`
▶ Mover las constantes `kKey…` y las de tiempo (`kSaveDelayMs`, `kSaveRetryMs`, mosaico, demo) a un header interno `namespace tetherstudio::appkeys` o equivalente.
✔ `./comprobar.sh` verde.

### P007 · Separar cámara
📁 `src/app/AppControllerCamera.cpp`, `src/app/CMakeLists.txt`
▶ Mover desde `AppController.cpp`: `statusSource`, `cameraState`, `cameraModel`, `cameraSource`, `setCameraSource`, `startCamera`, `demoMode`, `setDemoMode`, `effectiveSource`, `wifiCameraName`, `networkCameras`, `rescanNetwork`, `connectIp`, `autoStart`, `attachCamera`, `releasePrimary`, `wireHub`, `clearCameraNotice`, `capture`, `createDeck`, `connectPrimary`, `messageAboutLink`, `homeMessageVisible`.
✔ `./comprobar.sh` verde.

### P008 · Separar sesiones
📁 `src/app/AppControllerSession.cpp`, `src/app/CMakeLists.txt`
▶ Mover: `inboxDir`, `updateDestination`, `samePhotosDir`, `onPhotoSaved`, `scheduleSave`, `flush`, `setLastFile`, `openOpened`, `endSession`, `trashSession`, `deletePhoto`, `deletePhotos`, `setUseTrash`, `newSession`, `openSession`, `closeSession`, `readSessions`, `refreshSessions`, `togglePinned`, `countInbox`, `findInSession`, `importInbox`.
✔ `./comprobar.sh` verde.

### P009 · Separar ajustes y perfiles
📁 `src/app/AppControllerPrefs.cpp`, `src/app/CMakeLists.txt`
▶ Mover: `cornerRadius`, `autoConnect` y sus setters, todo el bloque «Perfiles de estudio» hasta `applyAppIcon`, `configureStore`, `showAllProfiles`, `followLatest`, `studioTitle`, `sessionsRoot`, `checkSessionsRoot`, `reduceMotion` y sus setters.
✔ `./comprobar.sh` verde.

### P010 · Separar exportación y diagnóstico
📁 `src/app/{AppControllerExport.cpp,AppControllerDiagnostics.cpp}`, `src/app/CMakeLists.txt`
▶ Export: `exportText`, `localPath`, `exportFolder`, `saveText`, `exportPhoto`, `revealPhoto`, `copyText`, `emailText`, `revealSession`, `revealFile`, `requestExif` (con `humanSize`). Diagnóstico: `exportDiagnostics`.
✔ `./comprobar.sh` verde y todos los `AppController*.cpp` ≤ 400 líneas.

### P011 · Galería: atajos aparte
📁 `src/app/qml/{GalleryShortcuts.qml,GalleryPage.qml}`, `src/app/CMakeLists.txt`
▶ Mover todos los `Shortcut` a `GalleryShortcuts { page: …; photos: …; grid: … }`. Mismas teclas y mismas condiciones `enabled`.
✔ `tst_qml_smoke` y `tst_app_controller` verdes; probar en la demo flechas, 1–5, M y Esc.

### P012 · Galería: cabecera y avisos
📁 `src/app/qml/{GalleryHeader,GalleryNotices}.qml`
▶ Extraer los bloques «Cabecera (CAP-11)» y «Avisos: fotos esperando y bandeja». Conservar los `objectName` (`galleryLock`, `galleryCameras`, `galleryModules`, `sessionLast`, `galleryFilters`, `dealPill`, `sessionInfo`, `sessionTrash`, `sessionEnd`).
✔ `tst_qml_smoke` verde; capturas antes y después iguales en ambos módulos.

### P013 · Galería: barra inferior
📁 `src/app/qml/{GalleryBottomBar,GalleryBulkBar}.qml`
▶ Extraer «Barra inferior (CAP-18)» y «Barra de acciones en grupo» (`gallerySelectMany`, `galleryDelete`, `galleryExport`).
✔ `tst_qml_smoke` verde; captura con y sin selección.

### P014 · Galería: hoja de contactos
📁 `src/app/qml/ContactSheet.qml`
▶ Extraer el `GridView` (`galleryGrid`) con su cálculo de columnas, Ctrl+rueda y clics; `GalleryPage.qml` queda como composición.
✔ `GalleryPage.qml` ≤ 400 líneas; `tst_qml_smoke` verde.

### P015 · Visor: escenario
📁 `src/app/qml/ViewerStage.qml`
▶ Extraer el `Item` `viewerStage` con zoom, arrastre, pellizco, rueda, toques y precarga (`resetZoom`, `clampPan`, `zoomAt`).
✔ `tst_qml_smoke` verde; en la demo: zoom al punto, arrastre y doble clic.

### P016 · Visor: barra, acciones y tira
📁 `src/app/qml/{ViewerTopBar,ViewerActions,ViewerStrip}.qml`
▶ Extraer velo y barra superior (`viewerTitle`, `viewerClose`), fila de acciones y flechas, y `ListView` `viewerStrip` (conservar la sincronización manual de la fila actual).
✔ `ViewerPage.qml` ≤ 400 líneas; `tst_qml_smoke` verde y capturas iguales.

### P017 · Repartir la prueba del controlador
📁 `tests/{tst_app_session,tst_app_camera,tst_app_prefs}.cpp`, `tests/AppFixture.h`, `tests/CMakeLists.txt`
▶ Repartir los casos de `tst_app_controller.cpp` por área con el montaje común en `AppFixture.h`; borrar el archivo viejo solo cuando el número de casos coincida.
✔ Mismo número de casos antes y después; todo verde.

### P018 · Revisión de cierre V0.2
▶ Comprobar con `git diff -M --stat` que fue un traslado. Agente `ecc:code-reviewer` solo sobre lo movido. `./comprobar.sh` y `./comprobar.sh asan`.
✔ Verdes.

### P019 · ⛔ Puerta V0.2
📁 `docs/informes/V02.md`
▶ Versión 0.2.0 en `CMakeLists.txt`, `./empaquetar.sh`, informe corto. El usuario abre la app y comprueba que todo sigue igual.
✔ El usuario aprueba seguir.
