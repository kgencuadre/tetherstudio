# V0.3 · Pendientes de captura (P020–P038)

**Entrega:** cada foto sabe qué cámara la sacó, las sesiones antiguas se pueden asignar a
un perfil y los cortes por Wi-Fi quedan medidos y explicados.
**Lee antes:** `./paso.sh seccion F`.

### P020 · M4: cámara en la sesión
📁 `src/core/session/{Session.h,Session.cpp,SessionManifest.cpp}`, `tests/tst_session_manifest.cpp`
📄 `src/core/session/Session.h`
▶ Añadir `QString camera` a `Photo` y `bool setCamera(const QString& file, const QString& name)` (limpiar control, máx. 80). En el manifiesto: `photoInfo.<nombre>.camera` solo si no está vacío; leerlo en `readSharedPhotos`.
✔ Prueba nueva `cameraSurvivesRoundTrip`; `readsASessionWrittenByWindows` y `writesTheWindowsShape` siguen verdes.

### P021 · M4: anotar la cámara al llegar
📁 `src/app/{AppController.h,AppControllerCamera.cpp,AppControllerSession.cpp}`
▶ `onPhotoSaved` recibe además el `source` (la señal `CameraHub::photoSaved` ya lo trae). Nombre = `deck_->displayName(source)`. Anotarlo en la sesión abierta y en la rama «llegó a una sesión ya cerrada».
✔ Prueba nueva: dos cámaras simuladas; cada foto guarda la suya, también tras cambiar de sesión.

### P022 · M4: cámara en el panel de información
📁 `src/app/AppControllerExport.cpp`, `src/app/qml/InfoPanel.qml`
▶ En `requestExif`, tomar antes del hilo la cámara de la foto si pertenece a la sesión abierta y devolverla como `camera`. En `InfoPanel.qml` añadir la fila «Cámara» (si falta, «—»).
✔ Prueba nueva del mapa de `exifReady` y captura del panel.

### P023 · M4: aviso de nombre repetido
📁 `src/app/AppControllerSession.cpp`, `src/app/AppController.h`
▶ Si llega `nombre-N.ext` y en la sesión está `nombre.ext` de **otra** cámara, avisar una sola vez por sesión: «Dos cámaras usan el mismo nombre de archivo» · «Cambia el prefijo en el menú de una de ellas». Reiniciar la marca en `openOpened`. Nada se pisa (ya lo hace `writeNew`).
✔ Prueba nueva: avisa una vez, no avisa con la misma cámara.

### P024 · Perfil de una sesión antigua: núcleo
📁 `src/core/session/SessionStore.{h,cpp}`, `tests/tst_session_store.cpp`
📄 `src/core/session/SessionStore.h`
▶ `Status assignProfile(const QString& folder, const QString& profileId) const`: solo carpetas de sesión; si ya tiene perfil, error; conserva claves desconocidas.
✔ Prueba nueva: asigna, rechaza la segunda vez y una carpeta ajena.

### P025 · Perfil de una sesión antigua: controlador
📁 `src/app/{AppController.h,AppControllerSession.cpp,SessionListModel.h,SessionListModel.cpp}`
▶ `Q_INVOKABLE bool assignProfile(folder, profileId)`: nada con el candado del modo cliente; perfil existente; refrescar. Rol nuevo `ProfileRole` («profileId») en el modelo.
✔ Prueba nueva: la sesión asignada aparece al filtrar por ese perfil.

### P026 · Perfil de una sesión antigua: interfaz
📁 `src/app/qml/HomePage.qml` (componente `SessionCard`, pasarlo a `SessionCard.qml` si el archivo pasa de 400)
▶ Con «Mostrar sesiones de todos los perfiles» y sin perfil, menú `HouseMenu` «Asignar al perfil…» con la lista de perfiles (botón ≥ 44 px).
✔ `tst_qml_smoke` verde y captura.

### P027 · CAP-56: aviso de guardado bloqueado
📁 `src/app/AppControllerSession.cpp` (`flush`)
▶ Seguir reintentando cada 2 s. Primer fallo: sin aviso. Desde el segundo: avisar **una vez por sesión** con la ruta de `session.json` y qué revisar (permisos, antivirus, sincronización). Al cambiar de sesión, último intento (ya existe).
✔ Prueba nueva con carpeta de solo lectura: un único aviso.

### P028 · 🙋 CAP-06: sesión sin cámara
▶ Preguntar: ¿se puede iniciar sin cámara conectada? (recomendado: sí, como hoy). Si dice no: botón «Iniciar» desactivado sin cámara ni demostración, con motivo visible.
✔ Anotado en `DECISIONES.md` y probado.

### P029 · 🙋 Tipo y maquillaje como en Windows
📁 `src/core/business/Pricing.cpp`, `tests/data/`
▶ Pedir un `session.json` de Windows con tipo de sesión y maquillaje (sin datos de clientes). Escribir esos nombres leyendo también los actuales. Si no hay muestra, anotar y seguir.
✔ Prueba con la muestra, o decisión anotada.

### P030 · 🙋 Perfiles entre versiones
📁 `src/app/ProfileFile.cpp`, `tests/data/`
▶ Pedir un `.tetherprofile` de Windows; admitir sus nombres de campo. Si no hay muestra, anotar y seguir.
✔ Prueba con la muestra, o decisión anotada.

### P031 · 🙋 Recuperación tras un corte
▶ Con sesión abierta y la a7C por Wi-Fi: cortar la Wi-Fi del equipo, disparar 3 veces, reconectar y contar. Repetir por USB sacando el cable. Buscar en el registro «reconexión: N fotos recuperadas». Regla E8.
✔ Resultado en `docs/f5/INFORME.md`; si faltan fotos, bloqueo con registro.

### P032 · Cortes: revisar PTP/IP en libgphoto2
📁 `docs/f5/CORTES.md`, `docs/FUENTES.md`
▶ Leer `camlibs/ptp2/ptpip.c` en `~/Developer/ThirdParty/libgphoto2-2.5.34-debug` (fuente permitida) y comparar con CIPA DC-005: ¿contesta los paquetes de comprobación (probe) que no son eventos? Registrar con depuración durante un corte. No cambiar código todavía.
✔ Informe con la evidencia: hipótesis confirmada o descartada.

### P033 · 🙋 Cortes: medir con la cámara
▶ `tetherstudio-probe --tether --port ptpip:<ip> --model "PTP/IP Camera" --debug-log <ruta>` junto a `ping` a la cámara y al router, 10 minutos sin la app, con ahorro de energía de la cámara anotado.
✔ Tabla de cortes frente a pérdida de paquetes en `CORTES.md`.

### P034 · Cortes: actuar según la evidencia
▶ Si es el enlace: recomendación de red en la guía. Si es la biblioteca: proponer al usuario un parche para libgphoto2 (fork público LGPL) y añadirlo como pasos `P…a` solo con su visto bueno.
✔ Decisión anotada.

### P035 · 🙋 Recuperar desde la tarjeta (opcional)
▶ Preguntar si quiere importar desde la tarjeta las fotos que no llegaron. Si sí, diseñarlo como pasos `P…a` antes de seguir.
✔ Decisión anotada.

### P035a · 🙋 Tarjeta: ¿se ve por PC Remote?
📁 `tools/tetherstudio-probe/main.cpp`, `docs/f5/TARJETA.md`
▶ Opción `--files` en la sonda: lista carpetas y archivos de la cámara (`gp_camera_folder_list_*`, `gp_camera_file_list`) con nombre, tamaño y fecha. Con la a7R IV en «PC+cámara»: probar por Wi-Fi y por USB en PC Remote; si no se ve la tarjeta, probar USB en modo MTP/almacenamiento. No tocar la app.
✔ `TARJETA.md` dice en qué modo se ve la tarjeta y cómo se llaman sus archivos. Si no se ve en ninguno: anotar la decisión y saltar a P036.

### P035b · Tarjeta: qué falta en la sesión (núcleo)
📁 `src/core/session/CardDiff.{h,cpp}`, `tests/tst_card_diff.cpp`
▶ Función pura: archivos de la tarjeta + fotos de la sesión + ventana de tiempo (inicio de la sesión → ahora) → los que faltan. Se comparan por nombre sin extensión (`DSC05933.ARW` cuenta como llegada si está `DSC05933.JPG`) y por los renombrados `-N`. Por defecto solo JPEG si la sesión recibe JPEG.
✔ Prueba nueva: RAW+JPEG, renombradas, fuera de la ventana y tarjeta vacía.

### P035c · Tarjeta: leer e importar (cámara y controlador)
📁 `src/core/camera/{CameraBackend.h,GphotoBackend.cpp,MockBackend.cpp,CameraWorker.cpp}`, `src/app/AppControllerSession.cpp`
▶ En el hilo de cámara: `listCard()` y `downloadFromCard(paths)`. `Q_INVOKABLE` `checkCard()` (cuenta lo que falta, sin descargar) e `importFromCard()`: guarda con `writeNew`, no duplica (`findIdentical`), anota la cámara. Nada con el candado del modo cliente.
✔ Prueba nueva con la cámara simulada: 3 en la tarjeta, 1 ya en la sesión → importa 2 y una segunda vez 0.

### P035d · Tarjeta: interfaz
📁 `src/app/qml/` (menú de la sesión)
▶ «Buscar fotos en la tarjeta»: dice cuántas faltan y ofrece «Importar N»; también se ofrece tras «conexión perdida» y al reconectar. Botones ≥ 44 px.
✔ `tst_qml_smoke` verde y captura.

### P035e · 🙋 Tarjeta: probar con la cámara
▶ Sesión abierta, cortar la Wi-Fi el tiempo suficiente para que se pierdan fotos (o soltar la cámara y disparar), reconectar y usar «Buscar fotos en la tarjeta».
✔ Resultado en `docs/f5/TARJETA.md`: todas las que faltaban, sin duplicados.

### P036 · 🙋 Visor del cliente y táctil
▶ El usuario prueba el visor en dos pantallas y el uso con el dedo (pendiente en `PARIDAD-WINDOWS.md`). Corregir lo que falle con prueba.
✔ Resultado anotado.

### P037 · Revisión de cierre V0.3
▶ `ecc:cpp-reviewer` sobre lo cambiado. `./comprobar.sh` y `asan`.
✔ Verdes; `docs/ESTADO-PARTE-A.md` y `PLAN-MULTICAMARA.md` (M4) actualizados.

### P038 · ⛔ Puerta V0.3
📁 `docs/informes/V03.md`
▶ Versión 0.3.0, `./empaquetar.sh`, informe.
✔ El usuario aprueba seguir.
