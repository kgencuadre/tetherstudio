# 01 · Tipos y convenciones

Leer solo la sección que pida el paso: `./paso.sh seccion X`.

## §A Decisiones cerradas (mandan sobre la especificación)

| Tema | Decisión |
|---|---|
| Producto | TetherStudio (Captura · Sala · Central · Consola). Una sola versión para todo |
| Stack | C++23, Qt 6, QML estilo `Basic`, libgphoto2 **dinámica**, libexif |
| Plataformas | macOS arm64, Windows x64 (compilación cruzada desde la Mac), Linux AppImage |
| Compilar | Solo en la Mac. Sin CI de GitHub. Sin push, releases ni etiquetas salvo que lo pida |
| Entrega | Todo cambio se compila **y se empaqueta** para Mac y Windows; el trabajo va a `main` |
| Filtros | Todas · Elegidas · ★1…★5 (número exacto) |
| Galería | Módulos «Sesión» y «Selección» |
| Inicio | Sin pasos numerados; una sola lista de cámaras; «Prueba» está en Ajustes |
| Ajustes | Pantalla completa, menú lateral y buscador |
| Táctil | Botones en cápsula de 44 px o más |
| Del recorrido de Windows 0.6.6 | Solo lo ya aplicado; no proponer el resto |
| Cámaras | 1 USB + 3 Wi-Fi por puesto; una automática por equipo; «Soltar»; el prefijo de archivo se pone en la cámara |
| Compartir entre puestos | Cada puesto guarda en su disco y la app copia al otro por Tailscale |
| Estudio en red | Privado por Tailscale. RAW nunca sube. Dos capas de elegidas. Una estación por sesión. Central en iMac M1 + AWS `sa-east-1` |
| Telegram (V1.1b) | Opción de sincronizar por internet con la cuenta del usuario y un canal privado: selección, índice y sesión **solo JPEG**, todo cifrado (AES-256-GCM). El RAW sigue solo por Tailscale |

## §B Estructura

```
src/core/{business,camera,export,media,network,session,util}  → tetherstudio_core
src/app/*.cpp → tetherstudio_ui      src/app/qml → tetherstudio_qml
src/app/main.cpp → tetherstudio      tools/  tests/  packaging/  assets/
src/central → tetherstudio_central (desde V1.3)      web/ (desde V1.5)
```

En los pasos desde V1.1 las rutas se abrevian: `core/…` = `src/core/…`,
`central/…` y `routes/…` = dentro de `src/central/`, `qml/…` = `src/app/qml/…`.

Opciones CMake: `TETHERSTUDIO_WERROR`, `TETHERSTUDIO_COVERAGE`, `TETHERSTUDIO_SANITIZE`,
`TETHERSTUDIO_BUNDLE`, `TETHERSTUDIO_DEV` (desde V0.2).

## §C Convenciones

- Comentarios y textos en español; identificadores en inglés.
- Errores esperados: `std::expected`. Ninguna excepción cruza la frontera de libgphoto2.
- Funciones < 50 líneas; archivos nuevos ≤ 400 líneas.
- Prueba primero. Cada módulo de `src/core` tiene prueba; cobertura ≥ 80 %.
- Nunca leer `error()` de un `std::expected` correcto.
- Al añadir un header con `Q_OBJECT`, si falta `staticMetaObject`, borrar
  `build/**/<lib>_autogen`.
- Toda entrada externa (JSON, red, nombres) se valida y tiene tope de tamaño.
- Todo `.qml` y `.cpp` nuevo se añade a su `CMakeLists.txt` (el núcleo usa `GLOB`).

## §D Formatos

- Sesión: `<raíz>/<yyyy-MM-dd Nombre>/{session.json, photos/, .tetherstudio/sync.json}`.
- `session.json` v2 (compatible con Windows): `src/core/session/SessionManifest.h`. Lo
  propio de esta app va en `photoInfo`; las claves desconocidas se conservan.
- `sync.json` con reloj HLC `ms:contador:actor`: `src/core/session/SyncSidecar.h`.
- `.tetherprofile`: `src/app/ProfileFile.h`.

## §E Reglas de cámara aprendidas con la a7C (no se negocian)

1. libgphoto2 solo desde el hilo de cámara.
2. Descargar cada foto en cuanto se anuncia, antes del siguiente aviso.
3. Tras disparar, vaciar avisos (300 ms, máx. 3 s) sin tirar fotos nuevas.
4. «Conectada» solo tras un `gp_camera_init` real.
5. Por Wi-Fi los errores sueltos son normales; 10 seguidos = desconexión.
6. Tras un corte no se descartan los avisos de arranque; en una conexión nueva, sí.
7. Probar los cortes primero con la sonda y `ping` antes de culpar a la app.
8. Antes de pedir que dispare, confirmar que la escucha está **activa** y decirlo en
   español.

## §F Controlador de la app (tras V0.2)

Una sola clase `AppController` (`src/app/AppController.h`), repartida en:

| Archivo | Contiene |
|---|---|
| `AppController.cpp` | constructor, fábrica de cámaras, preferencias genéricas, avisos |
| `AppControllerCamera.cpp` | cámara principal, central, Wi-Fi, deck, avisos de conexión |
| `AppControllerSession.cpp` | sesiones, fotos que llegan, guardado, borrado, «Sin sesión» |
| `AppControllerPrefs.cpp` | ajustes y perfiles |
| `AppControllerExport.cpp` | exportar, mostrar archivos, portapapeles, EXIF |
| `AppControllerDiagnostics.cpp` | informe de diagnóstico |

Controladores aparte ya existentes: `CameraDeck`, `DealController`, `ClientModeController`,
`TaildropController`, `StudioProfiles`.

## §G Interfaz

- Color, tamaño y duración salen de `src/app/qml/Theme.qml`.
- La lógica vive en C++; QML solo presenta. Controles probados con `objectName`.
- Tras un cambio visual: `./build/bin/tetherstudio --root <tmp> --source mock --shot x.png --page <p>`
  y **mirar** la captura.

## §H Atajos

Están en `src/app/qml/GalleryShortcuts.qml` (tras V0.2) y `ViewerPage.qml`; la tabla de
referencia es el anexo 3 de la especificación, con M (módulo), L (candado), C (comparar),
0/E/Ctrl+1…5 (filtros).

## §I API de Central (desde V1.3)

Base `/api/v1`, JSON con sobre `{"ok":bool,"data":…,"error":{"code","message"}|null}`.
Central escucha solo en `127.0.0.1:8480`; HTTPS lo pone `tailscale serve`.

| Método y ruta | Quién | Qué |
|---|---|---|
| GET `/health` | todos | `{node, version, time}` |
| POST `/auth/login` · `/auth/logout` · GET `/auth/me` | usuario | cookie `ts_session` HttpOnly+Secure+SameSite=Strict; `X-CSRF` en escrituras |
| POST `/devices/pair-codes` · POST `/devices/pair` | admin · estación/sala | código de 8 caracteres, 10 min → token `Bearer` |
| PUT `/sessions/{sid}` · GET `/sessions` · GET `/sessions/{sid}` | estación · consola | metadatos y fotos |
| POST `/uploads` `{sessionId,photoId,name,size,sha256}` | estación | `{uploadId,offset}` o `{done:true}` |
| PATCH `/uploads/{uid}` (`Upload-Offset`) · POST `/uploads/{uid}/finish` | estación | trozos de 1 MiB; finish verifica SHA-256 y JPEG |
| GET `/photos/{pid}/preview?size=1024\|2048` | autorizado | JPEG derivado |
| POST `/sessions/{sid}/changes` · GET `…/changes?since=n` | estación, sala, consola | registros HLC |
| WS `/live?session={sid}` | autorizado | eventos `change`, `photo`, `state` |
| POST `/sessions/{sid}/access` · DELETE `…/access` | fotógrafo | código de 6 dígitos / token de puesto |
| POST `/sala/enter` · `/sala/leave` · `/sessions/{sid}/submit` · `/reopen` | sala · fotógrafo | acceso del cliente y ciclo |

Registro de cambio: `{photoId, register:"picked"|"photographerPicked"|"rating", value, hlc, author}`.

## §J Cambios aprobados

- 2026-12-04 · Sincronización por Telegram (V1.1b, P274–P289): solo JPEG cifrados; el RAW no sube.
- 2026-12-05 · Ideas del ecosistema en V1.1 (P084a–P084e): pasar sesión, aviso de hora, filtro por cámara, batería y tarjeta, aviso de versión entre puestos. Sin mapa de cámaras.
- 2026-12-06 · Mosaico que respeta el rostro (V2.1, P290–P294), para después de la 2.0: detección local, una vez por foto; Vision en Mac y recorte por defecto en Windows (OpenCV se decide en P293).
