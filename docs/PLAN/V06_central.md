# V1.3 · Central: el servidor del estudio (P110–P148)

**Entrega:** `tetherstudio-central` en el iMac, privado por Tailscale: usuarios, equipos,
sesiones, subida de JPG, vistas previas y cambios en vivo.
**Lee antes:** `./paso.sh seccion I`; `docs/ESPECIFICACION-FUNCIONAL.md` §C1–C3.
**Código:** `src/central/` (biblioteca `tetherstudio_central`, sin `tetherstudio_camera`); pruebas
`tests/central/` con el servidor en el mismo proceso.

### P110 · 🙋 Lenguaje del servidor (Q10)
▶ Prueba corta: `QHttpServer` respondiendo `/health` y generando una vista previa con `Thumbnailer`. Recomendar C++/Qt (reutiliza sesión, HLC y medios) y preguntar.
✔ Decisión anotada. (El resto asume C++/Qt ≥ 6.8; si cambia, reescribir V1.3–V1.8 antes.)

### P111 · Separar la biblioteca de cámara
📁 `src/core/CMakeLists.txt`, `src/app/CMakeLists.txt`, `tests/CMakeLists.txt`, `tools/*/CMakeLists.txt`
▶ Partir `tetherstudio_core`: `src/core/camera` pasa a `tetherstudio_camera` (enlaza gphoto2 y a `tetherstudio_core`); el resto queda sin gphoto2. Si algo fuera de `camera` incluye un header de cámara con código (p. ej. `KnownCameras`), moverlo o enlazarlo bien.
✔ `./comprobar.sh` verde; `otool -L` de una prueba sin cámara no muestra libgphoto2; `./empaquetar.sh` funciona.

### P112 · Objetivo del servidor
📁 `src/central/{CMakeLists.txt,main.cpp}`
▶ `tetherstudio_central` (`tetherstudio_core`, `Qt6::HttpServer`, `Qt6::Sql`, `Qt6::WebSockets`); ejecutable con `--data <dir>`, `--port` (8480), `--version`; opción CMake `TETHERSTUDIO_CENTRAL` (OFF al cruzar a Windows).
✔ Arranca y se detiene con Ctrl+C limpiamente.

### P113 · Configuración
📁 `central/Config.{h,cpp}`
▶ `config.json` en `--data` (nombre de nodo, puerto, límites, cuotas); crear por defecto; validar.
✔ Pruebas de valores inválidos.

### P114 · Respuestas y errores
📁 `central/Reply.{h,cpp}`
▶ Sobre de `01 §I`; códigos de error estables; nunca filtrar rutas ni SQL.
✔ Pruebas del formato.

### P115 · Registro sin datos personales
📁 `central/AccessLog.{h,cpp}`
▶ Método, ruta con ids recortados, estado, duración; **nunca** nombres, códigos, tokens ni cuerpos (RED-53).
✔ Prueba que busca un nombre y un código en el log.

### P116 · Servidor HTTP y health
📁 `central/Server.{h,cpp}`, `tests/central/tst_health.cpp`
▶ Escuchar solo `127.0.0.1`; `GET /api/v1/health`; cabeceras de seguridad (CSP, nosniff, no-store en API); límite de cuerpo.
✔ Prueba de cabeceras y 404 en sobre.

### P117 · Base de datos
📁 `central/db/Database.{h,cpp}`
▶ SQLite por hilo, `journal_mode=WAL`, `foreign_keys=ON`, `busy_timeout`; transacción RAII.
✔ Pruebas.

### P118 · Migraciones
📁 `central/db/{Migrations.{h,cpp},sql/*.sql}`
▶ Tabla `schema_version`; archivos numerados en recursos; aplicar en transacción; rechazar base más nueva.
✔ Migrar dos veces es inocuo.

### P119 · Esquema: personas y accesos
📁 `sql/001_auth.sql`
▶ `users(id,name,role,pass_hash,salt,iterations,disabled)`, `devices(id,name,kind,token_hash,revoked)`, `web_sessions`, `pair_codes`, `audit(ts,actor,action,target)`.
✔ Migración aplica.

### P120 · Esquema: sesiones y fotos
📁 `sql/002_sessions.sql`
▶ `sessions(id,station_id,name,created_at,state,profile_json,retention_days)`, `photos(id,session_id,name,size,sha256,uploaded_at,deleted)`, único `(session_id,id)`.
✔ Migración aplica.

### P121 · Esquema: cambios y subidas
📁 `sql/003_sync.sql`
▶ `registers(photo_id,register,value,hlc,author)` clave `(photo_id,register)`; `changes(seq autoincrement,session_id,photo_id,register,value,hlc,author,node)`; `uploads(id,session_id,photo_id,size,sha256,offset)`.
✔ Migración aplica.

### P122 · Contraseñas
📁 `central/auth/Password.{h,cpp}`
▶ PBKDF2-SHA-256 (`QPasswordDigestor`) 600000 iteraciones, sal 16 B, comparación constante, mínimo 10 caracteres.
✔ Pruebas.

### P123 · Tokens
📁 `central/auth/Token.{h,cpp}`
▶ 32 bytes aleatorios base64url; guardar solo SHA-256.
✔ Pruebas.

### P124 · Repositorio de usuarios
📁 `central/repo/Users.{h,cpp}`
▶ Crear, buscar, desactivar, listar; consultas preparadas.
✔ Pruebas.

### P125 · Primer administrador
📁 `central/main.cpp`
▶ `--create-admin <nombre>`: leer contraseña de la terminal sin eco (nunca por argumento). Solo si no hay admin (RED-40).
✔ Prueba con entrada estándar.

### P126 · Límite de intentos
📁 `central/auth/RateLimit.{h,cpp}`
▶ Por clave (IP+usuario, o código): 5 en 5 min → bloqueo 15 min.
✔ Pruebas con reloj inyectado.

### P127 · Inicio y cierre de sesión web
📁 `central/routes/Auth.{h,cpp}`
▶ Rutas de `01 §I`; cookie `HttpOnly; Secure; SameSite=Strict`; expira 12 h; token CSRF en `/auth/me`.
✔ Pruebas de login, expiración y bloqueo.

### P128 · Protección de peticiones
📁 `central/auth/Guard.{h,cpp}`
▶ Resolver identidad (cookie o `Bearer`), exigir `X-CSRF` en escrituras con cookie, comprobar `Origin`, rechazar tipos de contenido inesperados.
✔ Pruebas de cada rechazo.

### P129 · Roles
📁 `central/auth/Policy.{h,cpp}`
▶ Funciones puras: admin, photographer, station, sala; quién ve y escribe cada sesión.
✔ Tabla de pruebas completa.

### P130 · Emparejar equipos
📁 `central/routes/Devices.{h,cpp}`, `repo/Devices.{h,cpp}`
▶ Código de 8 caracteres (10 min, un uso) → token; revocar; auditar.
✔ Pruebas: reutilizar y caducar fallan.

### P131 · Alta y actualización de sesión
📁 `central/routes/Sessions.cpp`, `repo/Sessions.cpp`
▶ `PUT /sessions/{sid}`: solo la estación dueña (RED-05); ids UUID; topes de tamaño.
✔ Otra estación → 403.

### P132 · Listar y ver sesiones
📁 `routes/Sessions.cpp`
▶ Filtros estación, fecha y texto, paginado; detalle con fotos y registros.
✔ Pruebas de permisos y paginado.

### P133 · Almacén de archivos
📁 `central/blobs/BlobStore.{h,cpp}`
▶ `blobs/ab/<sha256>.jpg`, escritura atómica, deduplicado, comprobación de ruta.
✔ Pruebas.

### P134 · Iniciar subida
📁 `central/routes/Uploads.{h,cpp}`
▶ `POST /uploads`: validar estación dueña, tamaño ≤ 60 MB, cuota; si la huella existe → `done`; si hay subida a medias → su `offset`.
✔ Pruebas.

### P135 · Trozos
📁 `routes/Uploads.cpp`
▶ `PATCH` con `Upload-Offset` exacto (si no, 409 con el correcto), trozo ≤ 1 MiB, a `uploads/<id>.part`.
✔ Corte y reanudación.

### P136 · Cerrar subida
📁 `routes/Uploads.cpp`, `central/blobs/JpegCheck.{h,cpp}`
▶ Verificar tamaño, SHA-256 y que el **contenido** sea JPEG decodificable (RED-02); registrar foto; limpiar.
✔ Un ARW renombrado a .JPG se rechaza; subir dos veces no duplica.

### P137 · Vistas previas
📁 `central/blobs/Previews.{h,cpp}`
▶ 1024 y 2048 con `Thumbnailer`, sin metadatos EXIF, en hilo aparte, caché en disco; `QT_QPA_PLATFORM=offscreen`.
✔ Tamaños y sin EXIF.

### P138 · Servir vistas previas
📁 `routes/Photos.{h,cpp}`
▶ `GET /photos/{pid}/preview?size=`: autorizado; **nunca el original** a sala (RED-34); `Cache-Control: no-store` para sala.
✔ Pruebas.

### P139 · Registros: fusionar
📁 `central/sync/Merge.{h,cpp}`
▶ Reutilizar `Hlc`: gana mayor; guardar en `registers` y en `changes` solo si cambió (RED-07).
✔ Orden aleatorio converge; repetir no añade filas.

### P140 · Capas y autores
📁 `central/sync/Merge.cpp`, `auth/Policy.cpp`
▶ RED-08: `picked` (cliente), `photographerPicked` y `rating` (fotógrafo/estación; sala solo `picked` y `rating` si el perfil lo permite); autor fijado por el servidor.
✔ Tabla de permisos.

### P141 · Rutas de cambios
📁 `routes/Changes.{h,cpp}`
▶ POST por lotes (≤ 500) y GET `since`; respuesta con el último `seq`.
✔ Pruebas.

### P142 · Ciclo de la sesión
📁 `central/sync/Lifecycle.{h,cpp}`, `routes/Sessions.cpp`
▶ RED-10: capturando → subida → en selección → enviada (bloqueada) → entregada → archivada → purgada; transiciones válidas; con «enviada», cambios de `picked` → 409; `reopen` solo fotógrafo.
✔ Pruebas de todas las transiciones.

### P143 · En vivo
📁 `central/live/LiveHub.{h,cpp}`
▶ WebSocket `/live?session=`: autorizar en la actualización, emitir `change`, `photo`, `state`; latido 20 s; límite de conexiones.
✔ Dos clientes reciben un cambio en < 2 s (RED-09).

### P144 · Cerrar bien
📁 `central/Server.cpp`
▶ SIGTERM: dejar de aceptar, terminar escrituras, cerrar base.
✔ Prueba de proceso.

### P145 · Servicio en macOS
📁 `packaging/central/{cl.kgencuadre.central.plist,instalar-mac.sh}`
▶ Paquete del servidor autónomo (macdeployqt), `launchd` del usuario, carpeta de datos; desinstalador.
✔ `plutil -lint` y prueba local del guion con `--dry-run`.

### P146 · 🙋 HTTPS por Tailscale
▶ En el iMac: instalar el servicio y `tailscale serve --bg https / http://127.0.0.1:8480` (lo confirma el usuario). Verificar `*.ts.net` sin avisos y sin puertos abiertos (RED-01).
✔ `health` por HTTPS desde otro equipo del estudio.

### P147 · Revisión de cierre V1.3
▶ `ecc:security-reviewer` y `ecc:cpp-reviewer` sobre `src/central`.
✔ `./comprobar.sh` y `asan` verdes.

### P148 · ⛔ Puerta V1.3
📁 `docs/informes/V13.md`
▶ `./empaquetar.sh` + paquete de Central; informe.
✔ El usuario aprueba seguir.
