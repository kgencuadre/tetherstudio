# V1.1 · Equipos del estudio conectados por Tailscale (P060–P087)

**Entrega:** los puestos se reconocen y comparten sesiones: cada uno guarda en su disco y
copia al otro; elegidas y estrellas se mezclan sin pérdidas.
**Lee antes:** `docs/PLAN-WINDOWS-Y-ESTUDIO.md` (partes 2 y 3).
**Protocolo de puesto:** puerto 8481, **solo** en la IP Tailscale (100.64.0.0/10),
cabecera `Authorization: Bearer <clave del estudio>`, JSON, nada abierto a internet.

### P060 · 🙋 Ideas del ecosistema
▶ Preguntar cuáles quiere: mapa de cámaras, «pasar sesión», aviso de hora, filtro por cámara, batería y tarjeta, actualizaciones. Las elegidas se añaden como pasos al final de esta versión.
✔ Anotado en `DECISIONES.md` y §J.

### P061 · Identidad del equipo
📁 `src/app/StationController.{h,cpp}`
▶ `sync/stationId`, `station/name`, `station/color`; propiedades QML; usar en `createdOn` y `legacy:`.
✔ Persistencia y valores por defecto (nombre del sistema).

### P062 · Identidad en pantalla
📁 `qml/settings/StationSettings.qml`, `HomePage.qml`
▶ Editar nombre y color; verlos en la cabecera.
✔ Captura.

### P063 · Fusión de registros
📁 `core/session/SyncSidecar.{h,cpp}`, `tests/tst_sync_sidecar.cpp`
▶ `Result<MergeReport> merge(const QJsonObject& remoteRegisters, const QHash<QString,QString>& photoIds)`: gana la marca HLC mayor por registro; observa relojes; idempotente y conmutativa; conserva claves desconocidas.
✔ Pruebas: A+B = B+A, aplicar dos veces no cambia, 1000 casos aleatorios con semilla fija.

### P064 · Proyectar fusión a la sesión
📁 `core/session/SessionStore.{h,cpp}`
▶ `Status applyMerged(OpenedSession&, const SyncSidecar&)`: escribe picked/rating en `Session` y guarda sin volver a sellar los cambios remotos.
✔ Guardar tras fusionar no cambia las marcas HLC remotas.

### P065 · Fotos con el mismo id
📁 `SyncSidecar.cpp`
▶ Al copiar una sesión, conservar `photoId`; dos fotos distintas con el mismo nombre en dos equipos reciben nombre `-2` y su propio id.
✔ Prueba de colisión.

### P066 · Clave del estudio
📁 `core/network/StudioKey.{h,cpp}`
▶ Generar 32 bytes aleatorios (base32 agrupada), validar, comparar en tiempo constante; guardar en ajustes.
✔ Pruebas.

### P067 · Dirección Tailscale propia y vecinos
📁 `core/network/TailnetPeers.{h,cpp}`
▶ Reutilizar `tailscale status --json`: IP propia (rango 100.64.0.0/10) y vecinos en línea con IP.
✔ Pruebas con JSON grabado y CLI falsa.

### P068 · 🙋 HttpServer en Windows
▶ `qt6-httpserver` **no está** en `../work/msys2-ucrt64/sysroot` (comprobado el 30-nov-2026). Pedir permiso para descargar ese paquete MSYS2 y sus dependencias, comprobar SHA-256, abrirlos en el sysroot, y añadirlos a `cross-zip.sh` y `THIRD_PARTY.md`.
✔ `find_package(Qt6 COMPONENTS HttpServer)` funciona en `build-wincross` y en la Mac.

### P069 · Servicio de puesto: arranque
📁 `core/network/PeerServer.{h,cpp}`, `tests/tst_peer_server.cpp`
▶ `QHttpServer` + `QTcpServer` ligado **solo** a la IP pasada; rechaza otras interfaces; sin clave → 401; límite de cuerpo 1 MB. Añadir `Qt6::HttpServer` a `src/core/CMakeLists.txt`.
✔ 401 sin clave; no escucha en 0.0.0.0 ni en la LAN.

### P070 · hello
📁 `PeerServer.cpp`
▶ `GET /peer/v1/hello` → `{stationId,name,color,version}`.
✔ Prueba en 127.0.0.1.

### P071 · Lista de sesiones remota
📁 `PeerServer.cpp`
▶ `GET /peer/v1/sessions` → `{id,name,createdAt,photoCount,profileId}` sin rutas.
✔ Prueba.

### P072 · Detalle de sesión
📁 `PeerServer.cpp`
▶ `GET /peer/v1/sessions/{id}` → `session`, `sync`, `files[{name,size,sha256}]`; id validado como UUID y buscado en el índice (nunca ruta).
✔ Prueba: id con `..` → 404.

### P073 · Descarga de foto
📁 `PeerServer.cpp`
▶ `GET /peer/v1/sessions/{id}/photos/{name}`: `isSafeFileName`, debe estar en el manifiesto, `Range` para reanudar.
✔ Pruebas de rango y de nombre hostil.

### P074 · Huellas en caché
📁 `core/media/HashCache.{h,cpp}`
▶ SHA-256 por (ruta, tamaño, fecha), calculado en hilo aparte.
✔ Prueba de invalidación.

### P075 · Cliente de puesto
📁 `core/network/PeerClient.{h,cpp}`
▶ Asíncrono: hello, sesiones, detalle; tiempos máximos; respuestas con tope y validadas.
✔ Contra `PeerServer` en pruebas; JSON hostil rechazado.

### P076 · Cliente: descargar fotos
📁 `PeerClient.cpp`
▶ Descargar a `.part`, reanudar, verificar SHA-256 y renombrar sin pisar.
✔ Pruebas de corte a mitad y huella falsa.

### P077 · Equipos del estudio
📁 `StationController.cpp`, `qml/settings/StationSettings.qml`
▶ Lista con estado (en línea/apagado) consultando `hello` cada 10 s en los vecinos; interruptor «Compartir con el estudio»; clave: ver, copiar, pegar.
✔ Dos instancias locales (puertos distintos, modo prueba) se ven.

### P078 · Abrir sesión de otro puesto
📁 `src/app/ShareController.{h,cpp}`
▶ T2: crear carpeta local con el mismo `id`, copiar manifiesto, sync.json y fotos con progreso; si ya existe, solo lo que falta; abrir y seguir.
✔ Prueba de extremo a extremo entre dos raíces.

### P079 · Interfaz de sesiones remotas
📁 `qml/RemoteSessions.qml`
▶ En Inicio, «Sesiones del estudio» agrupadas por equipo; progreso y cancelar.
✔ Captura.

### P080 · Copia continua
📁 `ShareController.cpp`
▶ T3: con la sesión abierta en ambos, cada 3 s pedir diferencias, traer fotos nuevas y añadirlas sin recargar la galería.
✔ Foto escrita en A aparece en B en < 5 s (prueba).

### P081 · Mezcla continua de marcas
📁 `PeerServer.cpp`, `ShareController.cpp`
▶ `POST /peer/v1/sessions/{id}/changes` y fusión en ambos sentidos; guardar con retardo.
✔ Elegir en A se ve en B; conflicto gana el último HLC.

### P082 · Sin red
📁 `ShareController.cpp`
▶ Cola persistente de pendientes; al volver el otro equipo se pone al día; indicador discreto.
✔ Prueba apagando y encendiendo el servidor B.

### P083 · Borrados
📁 `SyncSidecar.cpp`, `ShareController.cpp`
▶ Registro `deleted` por `photoId` con HLC: lo eliminado en un puesto va a la papelera en el otro (con aviso), nunca borrado definitivo.
✔ Prueba: no reaparece tras sincronizar.

### P084 · Perfiles entre equipos
📁 `PeerServer.cpp`, `ShareController.cpp`
▶ Ofrecer perfiles (formato `.tetherprofile`, sin PIN) e importarlos por UUID a pedido.
✔ Prueba.

### P084a · Pasar sesión al otro puesto
📁 `core/network/PeerServer.cpp`, `src/app/ShareController.cpp`, `HomePage.qml`
▶ Botón «Pasar sesión a <puesto>»: guarda, suelta las cámaras y cierra la sesión aquí; `POST /peer/v1/handoff {sessionId, from}` y en el otro puesto aparece «Sesión X lista: Abrir» (abre la copia ya traída por T3). Si el otro no responde, la sesión sigue abierta aquí y se avisa.
✔ Prueba con dos servidores en 127.0.0.1: la sesión queda cerrada en A y ofrecida en B; con B apagado no se cierra en A.

### P084b · Aviso de hora de la cámara
📁 `core/camera/CameraWorker.{h,cpp}`, `CameraStrip.qml`
▶ Al conectar (y cada hora) leer la hora de la cámara por PTP si la da; si se aleja más de 10 s de la del equipo, aviso en su pastilla «Hora de la cámara: +N s». Si no la da, nada.
✔ Prueba con cámara falsa adelantada 30 s y sin hora; captura del aviso.

### P084c · Filtrar la galería por cámara
📁 `src/app/PhotoModel.{h,cpp}`, `GalleryHeader.qml`
▶ Con fotos de más de una cámara, menú «Cámara: todas / A / B…» por el prefijo; se combina con los filtros que ya hay y se reinicia al cambiar de sesión.
✔ Prueba de `PhotoModel` con dos prefijos; captura.

### P084d · 🙋 Batería y tarjeta por cámara
📁 `core/camera/GphotoBackend.cpp`, `CameraStrip.qml`
▶ Con la cámara conectada, probar qué da la Sony por PTP (batería, espacio libre, fotos restantes), por USB y por Wi-Fi. Mostrar en la pastilla solo lo que dé, refrescado cada minuto; aviso con batería < 15 % o tarjeta casi llena.
✔ Valores leídos con la cámara real anotados en `docs/f5/BATERIA.md`; prueba con cámara falsa; captura.

### P084e · Aviso de versión entre puestos
📁 `src/app/ShareController.cpp`, `HomePage.qml`
▶ Con `hello` (P070) comparar versiones: si el otro puesto tiene una más nueva, aviso discreto «<puesto> tiene la versión X»; si son de versión de protocolo distinta, no se comparte y se dice por qué. Instalar sigue siendo cosa de V1.1b (P286a–d).
✔ Prueba con `hello` de versión mayor, igual y de protocolo distinto.

### P085 · Revisión de cierre V1.1
▶ `ecc:security-reviewer` (servicio de red, rutas, clave) y `ecc:cpp-reviewer`.
✔ `./comprobar.sh` y `asan` verdes.

### P086 · 🙋 Prueba entre los dos puestos
▶ T4: misma sesión en ambos, cámara que pasa de uno a otro, red cortada. Aceptar el aviso del cortafuegos de Windows solo para redes privadas.
✔ Ninguna foto ni marca perdida.

### P087 · ⛔ Puerta V1.1
📁 `docs/informes/V11.md`
▶ Versión 1.1.0, `./empaquetar.sh`, informe.
✔ El usuario aprueba seguir.
