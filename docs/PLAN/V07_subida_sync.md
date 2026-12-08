# V1.4 · Subida desde Captura y sincronización (P149–P171)

**Entrega:** cada JPG sube solo, sin frenar el disparo, y las elecciones viajan en ambos
sentidos.
**Lee antes:** `./paso.sh seccion I`; `docs/ESPECIFICACION-FUNCIONAL.md` §C2.

### P149 · Ajustes de Central
📁 `src/app/CentralSettings.{h,cpp}`, `qml/settings/CentralSettings.qml`
▶ Direcciones (principal y respaldo), solo `https://*.ts.net` (http solo 127.0.0.1 en pruebas); token en el llavero del sistema (macOS Keychain, Windows Credential Manager; Linux archivo 0600).
✔ Validación y guardado del secreto (prueba con almacén falso).

### P150 · Almacén de secretos
📁 `core/security/SecretStore.{h,cpp}` y variantes por sistema
▶ Interfaz `get/set/remove`; implementaciones nativas.
✔ Prueba en Mac; compila en Windows.

### P151 · Cliente de Central
📁 `core/network/CentralClient.{h,cpp}`, `tests/tst_central_client.cpp`
▶ Asíncrono, sobre de respuesta, tiempos máximos, sin seguir redirecciones, verificación TLS siempre.
✔ Contra `tetherstudio_central` en proceso.

### P152 · Emparejar el puesto
📁 `CentralSettings.cpp`
▶ Introducir código de la Consola → token; estados claros.
✔ Prueba de extremo a extremo.

### P153 · Qué subir
📁 `core/network/UploadSelection.{h,cpp}`
▶ RED-02: solo JPG; sesión solo RAW → vista previa incrustada (`RawPreview`); nunca un ARW.
✔ Pruebas con carpeta mixta.

### P154 · Cola persistente
📁 `core/network/UploadQueue.{h,cpp}`
▶ Archivo en datos de la app (atómico): sesión, foto, huella, estado, intentos, próximo intento; sobrevive a cierres.
✔ Reabrir conserva la cola.

### P155 · Subir con reanudación
📁 `core/network/Uploader.{h,cpp}`
▶ RED-04: hilo aparte, 1 MiB, pregunta `offset`, `finish`; borra de la cola al confirmar.
✔ Corte a mitad y reanudar.

### P156 · Reintentos
📁 `Uploader.cpp`
▶ Esperas 2, 5, 15, 60, 300 s; errores permanentes (4xx) se marcan y avisan una vez.
✔ Pruebas con reloj inyectado.

### P157 · Registrar sesiones
📁 `core/network/SessionPublisher.{h,cpp}`
▶ `PUT /sessions/{sid}` al crear y cambiar; interruptor por sesión «Publicar en el estudio».
✔ Prueba.

### P158 · No frenar el disparo
▶ RED-03: medir llegada de 100 fotos con la red caída y con red lenta simulada.
✔ Sin diferencia > 5 % respecto a sin Central.

### P159 · Indicador de sincronía
📁 `GalleryHeader.qml`, `CentralController.{h,cpp}`
▶ Junto a «EN VIVO»: «Sincronizado» · «Subiendo 12» · «Sin conexión · 37 pendientes».
✔ Capturas de los tres.

### P160 · Capa del fotógrafo en la sesión
📁 `core/session/{Session,SessionManifest,SyncSidecar}.*`
▶ `Photo::photographerPicked`; registro nuevo en sync.json; `selected` sigue siendo la capa del cliente.
✔ Compatibilidad con muestras de Windows.

### P161 · Marca del fotógrafo en la interfaz
📁 `PhotoModel.cpp`, `PhotoCell.qml`, `ViewerActions.qml`
▶ Marca distinta (tecla P), oculta en modo cliente.
✔ Prueba QML.

### P162 · Enviar cambios
📁 `core/network/ChangeSync.{h,cpp}`
▶ Cola de registros con HLC; lotes; idempotente.
✔ Cambios sin red llegan al volver.

### P163 · Recibir cambios
📁 `ChangeSync.cpp`
▶ `since` guardado en sync.json (`serverSeq`) + WebSocket; fusionar y proyectar sin rebotar.
✔ Cambio en Central visible en Captura en < 2 s.

### P164 · Reconexión en vivo
📁 `ChangeSync.cpp`
▶ Reconectar con espera creciente y pedir lo perdido por `since`.
✔ Prueba reiniciando el servidor.

### P165 · Selección cerrada
📁 `CentralController.cpp`, `GalleryPage.qml`
▶ RED-10: «Selección cerrada por el cliente», elegidas bloqueadas hasta «Reabrir».
✔ Prueba.

### P166 · Datos del perfil para Sala
📁 `SessionPublisher.cpp`
▶ Enviar nombre del estudio, acento, tipografías, logo y paquete (precios solo si el perfil los muestra).
✔ Sin PIN ni rutas.

### P167 · Enviar a Sala
📁 `qml/SendToRoom.qml`, `central/routes/Access.{h,cpp}`
▶ RED-31: elegir un puesto de sala emparejado; la Sala recibe la sesión sin teclear.
✔ Prueba contra un puesto simulado.

### P168 · Código para el cliente
📁 `qml/ShareAccess.qml`
▶ Pedir y mostrar código de 6 dígitos con caducidad; revocar.
✔ Captura.

### P169 · Prueba larga
▶ 1000 fotos, cortes aleatorios y reinicios de Central y Captura.
✔ Todo en Central una vez, huellas iguales.

### P170 · Revisión de cierre V1.4
▶ `ecc:security-reviewer` (secretos, TLS) y `ecc:cpp-reviewer`.
✔ `./comprobar.sh` y `asan` verdes.

### P171 · ⛔ Puerta V1.4
📁 `docs/informes/V14.md`
▶ `./empaquetar.sh`; 🙋 sesión real subiendo al iMac.
✔ El usuario aprueba seguir.
