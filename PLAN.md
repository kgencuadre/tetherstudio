# TetherStudio: plan de ingeniería

> **Estado:** F0–F3 terminadas el 27-nov-2026 y F4 en macOS el 28-nov-2026 ([F0](docs/f0/INFORME.md) · [F1](docs/f1/INFORME.md) · [F2](docs/f2/INFORME.md) · [F3](docs/f3/INFORME.md) · [F4](docs/f4/INFORME.md)). Falta construir el AppImage de Linux (CI) y después la F5 (Wi-Fi).
> **Fecha:** 26-nov-2026 · **Nombre:** TetherStudio (nombre de trabajo).

## 1. Qué se construye

Una app de escritorio para estudios de fotografía:

1. La cámara Sony Alpha (a7C y a7R IV) está conectada por **USB** en modo
   «PC Remote».
2. Cada disparo llega a la app en segundos y se guarda en la carpeta de la sesión.
3. El cliente ve una **galería editorial**: hoja de contactos, visor a pantalla
   completa, zoom.
4. El cliente marca fotos y las califica con estrellas de 1 a 5. Se filtra por esas
   marcas y se exporta la lista de nombres para Lightroom.
5. Cada sesión es una carpeta con sus fotos y un `session.json` propio.

Decisiones tomadas:

| Tema | Decisión |
|---|---|
| Plataformas v1 | **macOS (arm64) + Linux (x86_64)**. Windows queda para la fase 6. |
| Stack | **Qt 6.12 + C++20**. Interfaz en **Qt Quick (QML)**, lógica en C++. |
| Cámara | **libgphoto2 2.5.x** con enlace dinámico (LGPL-2.1+). Sin SDK de Sony. |
| Conexión | **USB primero.** Wi-Fi (PTP/IP) es una investigación aparte, la fase 5, que no bloquea la v1. |
| Legal | Sala limpia: [docs/CLEAN-ROOM.md](docs/CLEAN-ROOM.md). |
| Código previo | No se reutiliza nada de «la versión antigua con SDK de Sony» (carpetas `../TetherStudio` y `../TetherSession-linux`, repos `tetherstudio-qt` y `tetherstudio-sdk`). |

Fuera de la v1: live view, cambiar ajustes de la cámara desde la app, segundo
monitor, revelado RAW y Windows.

## 2. Arquitectura

```text
TetherStudio/
├── CMakeLists.txt
├── src/
│   ├── core/                    sin Qt GUI: se prueba con ctest
│   │   ├── camera/
│   │   │   ├── CameraBackend.h        interfaz: detect, connect, eventos, descarga
│   │   │   ├── GphotoBackend.*        libgphoto2 (único archivo que la incluye)
│   │   │   ├── MockBackend.*          fotos generadas, para demo y pruebas
│   │   │   ├── FolderBackend.*        vigila una carpeta (respaldo sin cámara)
│   │   │   ├── CameraWorker.*         QThread propio, bucle wait_for_event
│   │   │   └── CameraError.h          GP_ERROR_* → errores propios con texto
│   │   ├── session/
│   │   │   ├── Session.*              modelo: fotos, selección, estrellas
│   │   │   ├── SessionStore.*         carpetas y session.json (escritura atómica)
│   │   │   └── SessionIndex.*         sesiones anteriores, fijadas
│   │   ├── media/
│   │   │   ├── Thumbnailer.*          decodifica una vez y deriva los tamaños
│   │   │   ├── RawPreview.*           JPEG incrustado de ARW (lector TIFF propio)
│   │   │   └── ExifReader.*           exposición, ISO, lente (libexif)
│   │   └── export/
│   │       └── SelectionExport.*      lista de nombres, JPG/ARW, portapapeles
│   ├── app/                     puente C++ ↔ QML (QAbstractListModel, propiedades)
│   └── qml/                     Inicio, Galería, Visor, Ajustes, tema
├── tools/
│   └── tetherstudio-probe/        CLI de diagnóstico de cámara (fase 0)
├── tests/                       Qt Test, un archivo por módulo de core
├── packaging/                   macOS .app, Linux AppImage, avisos de licencia
├── licenses/
└── docs/                        CLEAN-ROOM, FUENTES, ADR, informes de fase
```

Cómo viaja una foto:

```text
cámara ──USB──▶ libgphoto2 ──▶ CameraWorker (hilo propio)
                                 │  gp_camera_wait_for_event → GP_EVENT_FILE_ADDED
                                 │  gp_camera_file_get → carpeta de la sesión (.part → rename)
                                 ▼
                         señal photoArrived(path) ──▶ Session ──▶ SessionStore (session.json)
                                                        │
                                                        ▼
                                  Thumbnailer (pool) ──▶ GalleryModel ──▶ QML
```

Principios:

- La interfaz nunca espera a la cámara. Todo pasa por señales con cola.
- Un archivo que no se puede leer se conserva y se marca, no desaparece.
- `session.json` se escribe a un archivo temporal y luego se renombra, para no
  corromperlo nunca.
- La cámara manda: se muestra «conectada» solo después de un `gp_camera_init` real.

## 3. Fases

Cada fase termina en una **puerta**: una condición medible. No se pasa a la
siguiente sin cumplirla.

### Fase 0: preparación y prueba de cámara (1 día)
1. Instalar dependencias con Homebrew: `libgphoto2`, `ninja` y `clang-format`.
   *Necesita tu permiso, porque descarga software.*
2. Esqueleto CMake mínimo y `tetherstudio-probe` con estos comandos:
   - `--list`: cámaras detectadas, modelo y puerto.
   - `--summary`: resumen y configuración disponible. Ahí se busca si expone tamaño
     de imagen, destino de guardado, etc.
   - `--capture`: dispara y descarga.
   - `--tether N`: espera disparos hechos en la cámara durante N segundos, descarga
     cada uno y mide la latencia.
3. Probar con la **a7C por USB** en este Mac. En macOS, `ptpcamerad` toma la cámara
   antes que nadie; se documenta cómo liberarla.
4. Informe `docs/f0/INFORME.md` con los tiempos medidos y lo que funciona y lo que no.

**Puerta F0:** se dispara en la cámara, la foto llega a una carpeta y `--tether`
no pierde ninguna en 20 disparos seguidos.
Si la a7C no funciona con libgphoto2 por USB, **se detiene el proyecto** y se
replantea antes de escribir la app.

### Fase 1: núcleo con pruebas primero (2–3 días)
- `CameraBackend`, `GphotoBackend`, `MockBackend`, `FolderBackend` y `CameraWorker`.
- `Session`, `SessionStore`, `SessionIndex` y el esquema `session.json` v1, con
  versión y migración.
- `Thumbnailer`, `RawPreview`, `ExifReader` y `SelectionExport`.
- Las pruebas se escriben antes del código.

**Puerta F1:** `ctest` en verde, cobertura de `src/core` ≥ 80 % y una sesión de
demo completa con `MockBackend`, sin interfaz.

### Fase 2: interfaz (3–4 días)
- Identidad visual propia: tokens de color, tipografía libre (OFL) y movimiento.
  Se define antes de maquetar.
- Pantallas:
  - **Inicio**: estudio, cámara, nueva sesión y sesiones anteriores.
  - **Galería**: hoja de contactos, estado en vivo, selección, estrellas, filtro y
    contador.
  - **Visor**: pantalla completa, flechas, zoom y tira de miniaturas.
  - **Exportar** y **Ajustes**.
- Atajos de teclado y accesibilidad: foco visible, contraste y «reducir movimiento».

**Puerta F2:** sesión real con la a7C de principio a fin. Fluidez a 60 fps con 500
fotos y memoria por debajo de 400 MB.

### Fase 3: robustez (1–2 días)
- Desconexión y reconexión del cable sin perder la sesión.
- Disco lleno, nombres repetidos, cámara apagada, ráfaga de 10 fotos.
- Registro de diagnóstico que se puede exportar.

**Puerta F3:** ninguna foto perdida ni duplicada en la batería de casos.

### Fase 4: paquetes (1–2 días)
- **macOS**: `.app` con `macdeployqt` y los `camlibs`/`iolibs` de libgphoto2
  reubicados dentro del bundle. Universal opcional. Firma y notarización cuando
  tengas Developer ID.
- **Linux**: AppImage, y regla `udev` para usar la cámara sin ser root.
- Avisos LGPL y OFL dentro del paquete. CI en GitHub Actions para macOS y Linux.

**Puerta F4:** el paquete se instala en una máquina limpia y conecta con la cámara.

### Fase 5: investigación Wi-Fi (abierta, sin compromiso)
- Probar `ptpip:IP` de libgphoto2 con la a7C en «PC Remote (Wi-Fi)».
- Si funciona, sumarlo como un `GphotoBackend` más. Si no, documentar exactamente
  dónde falla y valorar una contribución a libgphoto2, siempre en sala limpia.

### Fase 6: Windows (después de la v1)
- libgphoto2 con MSYS2, driver WinUSB y un instalador que lo guíe.

## 4. Cómo se usa ECC en cada fase

| Momento | Herramienta ECC |
|---|---|
| Este plan | `/plan` |
| Antes de cada módulo | skill `tdd-workflow` + `cpp-testing` (pruebas primero) |
| Estilo C++ | skill `cpp-coding-standards` |
| Errores de compilación | `/cpp-build`, agente `cpp-build-resolver` |
| Al cerrar cada fase | agente `cpp-reviewer` (`/cpp-review`) + `silent-failure-hunter` |
| Archivos y rutas del usuario | `security-review` (nombres de sesión, rutas, JSON) |
| Identidad visual | skills `design-system` y `frontend-design-direction` |
| Puertas de fase | `verification-loop` + `/checkpoint` |
| Entre sesiones de trabajo | `/save-session` y `/resume-session` |
| Commits | agente `commit-reviewer` |

Los agentes revisores corren en paralelo al cerrar cada fase. La escritura de
código la hace una sola sesión, para que no se pisen archivos.

## 5. Riesgos

| Riesgo | Prob. | Impacto | Mitigación |
|---|---|---|---|
| La a7C o la a7R IV no hacen tethering por USB con libgphoto2 | Media | Alto | Lo decide la puerta F0 antes de escribir la app. |
| `ptpcamerad` de macOS toma la cámara | Alta | Medio | Detectarlo y explicarlo en la app; documentar la solución. |
| No hay forma de forzar la copia reducida (2M) desde libgphoto2 | Media | Medio | Ajustar en la cámara el tamaño o formato a JPEG; la app muestra lo que llega. |
| Llegan ARW pesados por USB | Media | Medio | Vista previa del JPEG incrustado; descarga en el hilo de cámara. |
| Empaquetar libgphoto2 en `.app` (rutas de camlibs) | Alta | Medio | Variables `CAMLIBS`/`IOLIBS` relativas al bundle; se prueba en F4. |
| Wi-Fi no viable con libgphoto2 | Alta | Medio | Es la fase 5, fuera de la v1. USB es el camino garantizado. |
| Contaminación de sala limpia | Baja | Alto | CLEAN-ROOM.md, FUENTES.md y reglas en CLAUDE.md. |

## 6. Complejidad estimada

**Alta**, en unos 10–14 días de trabajo efectivo. El mayor riesgo está concentrado
en la F0, que dura un día.

## 7. Qué necesito de ti para empezar

1. **Permiso para instalar** con Homebrew `libgphoto2`, `ninja` y `clang-format`.
2. La **a7C conectada por USB** a este Mac, en modo «PC Remote», para la F0.
3. Decidir si el repo va a GitHub (privado) ahora o más adelante.
