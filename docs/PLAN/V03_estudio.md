# V1.0 · Captura lista para el estudio (P039–P059)

**Entrega:** paquetes completos para Mac, Windows y Linux, probados en los puestos reales.
**Lee antes:** `docs/f4/INFORME.md` y `docs/PLAN-WINDOWS-Y-ESTUDIO.md` (parte 1).

### P039 · Cobertura y calidad
▶ `./comprobar.sh cobertura`; subir `src/core` ≥ 80 % con pruebas en los archivos más bajos; ningún archivo de `src/app` > 400 líneas.
✔ Cifras anotadas.

### P040 · Formato del código
📁 `formatear.sh`
▶ `clang-format -i` sobre `src tools tests`; `--comprobar` falla si hay diferencias. Si el primer formateo cambia mucho, hacerlo en un commit aparte.
✔ `./formatear.sh --comprobar` sale 0 y las pruebas siguen verdes.

### P041 · 🙋 Texto LGPL-3.0
📁 `licenses/LGPL-3.0.txt`, `packaging/{macos/make-app.sh,windows/cross-zip.sh,linux/make-appimage.sh}`
▶ Copiarlo de una instalación local de Qt si está; si no, pedir permiso para descargarlo de gnu.org. Incluirlo en los tres paquetes y quitar la nota de «falta» en `THIRD_PARTY.md`.
✔ El DMG y el ZIP lo contienen.

### P042 · Aviso de componentes al día
📁 `THIRD_PARTY.md`
▶ Comparar con la lista real de bibliotecas de la `.app` y del ZIP.
✔ Cada biblioteca figura.

### P043 · Paquete de Mac sin dependencias externas
▶ Abrir la `.app` empaquetada y revisar con `lsof` que no carga nada de Homebrew; `--check-drivers` desde dentro.
✔ 0 externas y más de 0 modelos.

### P044 · 🙋 Zadig dentro del ZIP
📁 `empaquetar.sh`, `docs/ENTORNO.md`
▶ Si no hay `zadig.exe` autorizado, pedir permiso para descargarlo, comprobar firma o SHA-256 publicado y anotar la ruta; incluir GPL-3. Preguntar también si se puede instalar WinUSB en la cámara USB de cada puesto.
✔ El ZIP trae `zadig.exe`, licencia y guía, o decisión anotada.

### P045 · Detectar una Sony sin WinUSB
📁 `src/core/camera/UsbDriverCheck.{h,cpp}`, `tests/tst_usb_driver_check.cpp`, `src/core/CMakeLists.txt`
▶ W3: `bool needsWinUsb(const QVector<UsbDevice>&)` puro (VID `054C`, servicio ≠ `WinUSB`) y `listUsbDevices()` con SetupAPI solo en Windows (enlazar `setupapi`); vacío en otros sistemas.
✔ Pruebas con datos falsos; `cross-zip.sh` compila.

### P046 · Guía de USB en pantalla
📁 `src/app/qml/UsbGuide.qml`, `src/app/AppControllerCamera.cpp`, `src/app/qml/CameraPanel.qml`
▶ Propiedad `needsUsbDriver`; panel con pasos dibujados y «Abrir Zadig» (ruta absoluta junto al `.exe`, con confirmación). Variable de entorno de prueba para forzar el estado.
✔ Prueba del controlador y captura.

### P047 · Windows: icono y rutas largas
📁 `packaging/windows/{tetherstudio.rc,tetherstudio.manifest}`, `src/app/CMakeLists.txt`, `tools/tetherstudio-icon/main.cpp`
▶ Generar `.ico` en la herramienta de icono (se ejecuta en la Mac), recurso `.rc` y manifiesto `longPathAware`.
✔ `cross-zip.sh` produce un `.exe` con icono (`objdump` muestra recursos).

### P048 · Pruebas dentro de Windows
📁 `packaging/windows/zip-tests.sh`
▶ ZIP aparte con los ejecutables `tst_*`, sus DLL y datos, más `pruebas.cmd` que los corre y guarda `resultado.txt`.
✔ El ZIP se genera.

### P049 · 🙋 Pruebas en un PC Windows
▶ El usuario corre `pruebas.cmd`, abre la app y envía `resultado.txt` y el registro. Corregir cada fallo con su prueba.
✔ W1 y W2: pruebas verdes y la ventana abre.

### P050 · 🙋 Construir el AppImage
▶ Preguntar si hay máquina Linux o permiso para una máquina virtual; ejecutar `packaging/linux/make-appimage.sh`, `--check-drivers` y la regla udev. Si no, anotar bloqueo.
✔ AppImage probado o bloqueo anotado.

### P051 · Rendimiento
▶ `--bench 500` y `--bench 3000` en la Mac; pedir `--bench 500` en un puesto Windows.
✔ p95 ≤ 20 ms y < 600 MB con 500 (400 MB hasta el 5-dic); cifras anotadas.

### P052 · Versión 1.0.0
📁 `CMakeLists.txt`, `docs/NOTAS-1.0.md`
▶ Subir versión; notas en lenguaje de usuario. Avisar de hacer copia de sesiones y ajustes antes de instalar.
✔ Los dos paquetes dicen 1.0.0.

### P053 · 🙋 Prueba en estudio: USB
📁 `docs/pruebas/estudio.md`
▶ Sesión completa por USB: 200 fotos, desconexión, disco lleno, cierre en medio.
✔ Resultado por caso.

### P054 · 🙋 Prueba en estudio: varias cámaras
▶ M6: a7C por USB + 2 o 3 por Wi-Fi con RAW, IP fija en el router, prefijos distintos, pasar una cámara de puesto.
✔ Resultado y retardo anotados.

### P055 · 🙋 Prueba en puesto Windows
▶ W4: Wi-Fi y USB, sesión, selección, Taildrop, modo cliente y visor en la segunda pantalla táctil. Comparar con la versión con SDK abriendo la misma sesión.
✔ Resultado por caso.

### P056 · Corregir hallazgos
▶ Por cada fallo, un paso `P…a` con la prueba que lo reproduce.
✔ Lista vacía o aceptada por el usuario.

### P057 · Auditoría de requisitos de captura
📁 `docs/ESTADO-CAPTURA.md`
▶ Tabla CAP-01…CAP-92: hecho, decidido distinto o pendiente, con prueba o captura.
✔ Nada sin estado.

### P058 · Revisión de cierre V1.0
▶ `ecc:cpp-reviewer` y `ecc:security-reviewer` sobre los cambios desde V0.2.
✔ `./comprobar.sh`, `asan` y `./formatear.sh --comprobar` verdes.

### P059 · ⛔ Puerta V1.0
📁 `docs/informes/V10.md`
▶ `./empaquetar.sh`; entregar DMG y ZIP.
✔ El usuario aprueba usar la 1.0 en el estudio.
