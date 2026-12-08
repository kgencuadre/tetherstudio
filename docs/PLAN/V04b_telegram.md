# V1.1b · Sincronización por Telegram (P274–P289)

**Entrega:** con la misma cuenta de Telegram en cada equipo, un canal privado sirve para
sincronizar por internet: «Sincronizar selección» publica el `.txt` de «Exportar
selección», «Subir sesión» publica la sesión **solo con JPEG y cifrada**, y cada equipo ve
qué sesiones hay en el canal para descargarlas o sincronizarlas. Si el dueño sube una versión
nueva de la app al mismo canal, cada equipo la detecta, pregunta si quiere actualizar y solo
se actualiza si dice que sí.
**Lee antes:** `docs/DECISIONES.md` (fila del 2026-12-04 sobre Telegram) y la cabecera de
`V04_equipos_tailscale.md` (identidad del equipo, clave del estudio y fusión de marcas).
**Reglas de esta versión:** el RAW **nunca** sube (una prueba lo garantiza); todo lo que
sale a Telegram va cifrado con AES-256-GCM, con una clave derivada de la clave del estudio
(P066); TDLib con enlace dinámico; las llamadas a TDLib viven en su propio hilo, nunca en
el de la interfaz; la cuenta la inicia el usuario en la app (teléfono, código y contraseña
los escribe él, no el agente).

### P274 · 🙋 Cuenta, claves y biblioteca de Telegram
📁 `docs/DECISIONES.md`, `docs/ENTORNO.md`
▶ Pedir permiso para descargar TDLib (Mac: Homebrew; Windows: paquete de MSYS2 o compilarla) y que el usuario cree `api_id` y `api_hash` en my.telegram.org y el canal privado. Preguntar si el `.txt` de la selección va cifrado como todo lo demás (recomendado) o legible desde el móvil.
✔ Decisiones anotadas; rutas y versiones en `ENTORNO.md`, sin claves en el repositorio.

### P275 · TDLib en la compilación
📁 `CMakeLists.txt`, `src/core/CMakeLists.txt`, `packaging/macos/make-app.sh`, `packaging/windows/cross-zip.sh`, `THIRD_PARTY.md`
▶ Opción `TETHERSTUDIO_TELEGRAM` (activa por defecto si se encuentra `tdjson`); enlace dinámico; la biblioteca y su licencia (Boost) dentro de la `.app` y del ZIP.
✔ Compila en Mac y en la cruzada de Windows; `otool -L` / `objdump` muestran `tdjson` del paquete.

### P276 · Cifrado de paquetes
📁 `src/core/sync/PackageCipher.{h,cpp}`, `tests/tst_package_cipher.cpp`
▶ AES-256-GCM por bloques (OpenSSL, que ya trae TDLib) con nonce por bloque y cabecera con versión; clave con HKDF desde la clave del estudio y un propósito («telegram»).
✔ Pruebas: ida y vuelta, un byte cambiado o un bloque reordenado se detecta, clave equivocada falla sin datos a medias.

### P277 · Paquete de sesión solo JPEG
📁 `src/core/sync/SessionPackage.{h,cpp}`, `tests/tst_session_package.cpp`
▶ Escribe las JPEG de la sesión, `session.json` y `sync.json` en partes cifradas de 1,9 GB como máximo, con manifiesto (SHA-256 por archivo); lee y verifica.
✔ Pruebas: un `.ARW` (o cualquier RAW) nunca entra; varias partes; parte que falta o alterada se detecta.

### P278 · Índice del canal
📁 `src/core/sync/TelegramIndex.{h,cpp}`, `tests/tst_telegram_index.cpp`
▶ JSON cifrado: por sesión id, nombre, equipo, fecha, fotos, tamaño, mensajes de cada parte y última selección; fusión de los índices de dos equipos (gana lo más nuevo por sesión, sin perder sesiones).
✔ Pruebas: fusión conmutativa e idempotente; versión desconocida se rechaza con mensaje claro.

### P279 · Cliente de Telegram
📁 `src/core/network/TelegramClient.h`, `src/core/network/TdlibClient.{h,cpp}`, `tests/FakeTelegramClient.h`, `tests/tst_telegram_client.cpp`
▶ Interfaz: estados de inicio de sesión, enviar documento con avance, descargar, leer y cambiar el mensaje fijado del canal. `TdlibClient` usa `td_json` en su hilo; datos de TDLib en la carpeta de la app.
✔ Pruebas con el cliente falso; `TdlibClient` compila en las dos plataformas.

### P280 · Inicio de sesión y canal en Ajustes
📁 `src/app/TelegramController.{h,cpp}`, `src/app/qml/settings/TelegramSettings.qml`, `tests/tst_telegram_controller.cpp`
▶ Teléfono, código, contraseña de dos pasos y «Cerrar sesión»; elegir el canal privado entre los de la cuenta; estado visible.
✔ Prueba del controlador con el cliente falso y captura.

### P281 · Sincronizar selección
📁 `src/app/TelegramController.cpp`, `src/app/qml/ExportSheet.qml`
▶ Botón «Sincronizar selección» junto a «Enviar por Taildrop»: sube el `.txt` de «Exportar selección» al canal y lo anota en el índice.
✔ Prueba con el cliente falso: el `.txt` subido es el mismo que exporta la app.

### P282 · Aplicar una selección recibida
📁 `src/app/TelegramController.cpp`, `src/app/qml/GalleryNotices.qml`, `tests/tst_telegram_controller.cpp`
▶ En los otros equipos: aviso «Selección nueva de <equipo>» en esa sesión; «Aplicar» marca las elegidas por nombre de archivo y mezcla con la fusión de marcas (P063), sin quitar las locales.
✔ Pruebas: aplicar dos veces no cambia nada; nombres que no existen se cuentan y se avisan.

### P283 · Subir sesión
📁 `src/app/TelegramController.cpp`, menú de sesión en QML
▶ «Subir a Telegram (JPEG cifrados)»: empaqueta, cifra y sube por partes con avance; si se corta, sigue desde la última parte subida; actualiza el índice al terminar.
✔ Prueba con el cliente falso: corte a mitad y reanudación sin repetir partes.

### P284 · Sesiones en Telegram
📁 `src/app/TelegramSessionsModel.{h,cpp}`, `src/app/qml/HomePage.qml`, `tests/tst_telegram_sessions_model.cpp`
▶ Lista de las sesiones del canal: equipo, fecha, fotos, tamaño y estado (no la tengo · la tengo · hay una más nueva).
✔ Prueba del modelo y captura.

### P285 · Descargar o sincronizar una sesión
📁 `src/app/TelegramController.cpp`, `src/core/sync/SessionPackage.cpp`
▶ «Descargar»: sesión nueva como copia de otro equipo (solo JPEG, marcada «de <equipo>»). «Sincronizar»: en una que ya existe añade las fotos que faltan y mezcla marcas; nunca borra nada local.
✔ Pruebas: descarga completa verificada; sincronizar dos veces no duplica fotos.

### P286 · Avisos y límites
📁 `src/app/TelegramController.cpp`, `tests/tst_telegram_controller.cpp`
▶ Sin internet, sesión de Telegram cerrada, canal sin permiso, disco lleno y espera pedida por Telegram (FLOOD_WAIT): mensaje claro y reintento, sin colgar la interfaz.
✔ Pruebas con el cliente falso, una por caso.

### P286a · Paquete de actualización firmado
📁 `src/core/update/UpdatePackage.{h,cpp}`, `tests/tst_update_package.cpp`, `empaquetar.sh`
▶ `./empaquetar.sh` produce además, para Mac y para Windows, un archivo de actualización con versión, plataforma, SHA-256 y **firma Ed25519**. La clave privada vive solo en la Mac del dueño (fuera del repositorio); la pública va dentro de la app. Estar en el canal no basta: sin firma válida no se instala.
✔ Pruebas: firma correcta se acepta; un byte cambiado, otra clave, otra plataforma o una versión igual o más vieja se rechazan.

### P286b · Detectar una versión nueva en el canal
📁 `src/app/TelegramController.cpp`, `tests/tst_telegram_controller.cpp`
▶ Cuando el dueño sube un archivo de actualización al mismo canal, la app lo ve (al abrir y al llegar mensajes nuevos), comprueba versión y plataforma sin descargarlo entero y lo anuncia. Una versión que el usuario rechazó no se vuelve a preguntar hasta que haya otra más nueva.
✔ Pruebas con el cliente falso: versión nueva se anuncia; igual, vieja, de otra plataforma o rechazada no.

### P286c · Preguntar y actualizar solo si dice que sí
📁 `src/app/UpdateController.{h,cpp}`, `src/app/qml/UpdateDialog.qml`, `tests/tst_update_controller.cpp`
▶ Aviso «Hay una versión nueva (X). ¿Actualizar ahora?» con «Actualizar» y «Ahora no». **Nunca durante una sesión abierta**: espera a que se cierre. Solo con «Actualizar»: descarga (límite de tamaño, `*.part`), verifica firma y SHA-256, guarda copia de la versión actual, instala y reinicia. Con «Ahora no» no descarga nada. Si algo falla, sigue la versión actual y lo dice.
✔ Pruebas: con «Ahora no» no hay descarga; con sesión abierta no se pregunta; descarga cortada o firma mala no tocan la app instalada.

### P286d · Instalar en Mac y en Windows
📁 `src/app/UpdateInstaller_mac.cpp`, `src/app/UpdateInstaller_win.cpp`, `tests/tst_update_installer.cpp`
▶ Mac: reemplazar la `.app` y abrirla de nuevo. Windows: un ayudante espera a que la app se cierre, reemplaza la carpeta y la abre. En ambos, si la versión nueva no arranca, vuelve a la anterior. V1.2 (actualización de Windows) reutiliza esta instalación.
✔ Prueba con una carpeta de prueba en cada sistema; probado a mano subiendo una versión al canal en P288.

### P287 · Revisión de cierre V1.1b
▶ Revisores (seguridad incluida): ningún dato sale sin cifrar, ningún RAW sube, ninguna actualización se instala sin firma válida ni sin el «sí» del usuario, claves fuera del repositorio y del registro, TDLib fuera del hilo de la interfaz. Corregir CRÍTICO y ALTO.
✔ Informe en `docs/informes/` y pruebas en verde.

### P288 · 🙋 Prueba entre dos equipos con la cuenta real
▶ Mac y PC Windows con la misma cuenta y el mismo canal: sincronizar selección, subir una sesión, verla y descargarla en el otro, sincronizar tras añadir fotos; subir una versión nueva al canal y comprobar que cada equipo pregunta y solo se actualiza al decir que sí.
✔ Lista de pruebas con lo que pasó en cada una.

### P289 · ⛔ Puerta V1.1b
▶ Enseñar el resultado y esperar el visto bueno.
✔ Visto bueno del dueño.
