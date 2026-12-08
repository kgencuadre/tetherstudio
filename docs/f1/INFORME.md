# Fase 1: núcleo con pruebas primero

**Fecha:** 27-nov-2026 · **Puerta F1:** ✅ `ctest` en verde · cobertura ≥ 80 % ·
sesión completa sin interfaz.

## Qué hay

| Módulo | Archivos | Qué hace |
|---|---|---|
| Sesión | `session/Session.*` | Fotos en orden de llegada, selección, estrellas 0–5, filtros |
| Manifiesto | `session/SessionManifest.*` | `session.json` v1 con formato y versión; tolera entradas rotas y rechaza rutas peligrosas |
| Nombres | `session/SessionName.*` | Nombres de carpeta seguros en macOS, Linux y Windows |
| Almacén | `session/SessionStore.*` | `<raíz>/<fecha Nombre>/{session.json, photos/}`, lista, papelera |
| Escritura | `util/AtomicFile.*` | Guardado atómico, `.part` + rename, nunca pisa un archivo |
| Exportar | `export/SelectionExport.*` | Lista por líneas o con comas; JPG, ARW o ambos; sin repetidos |
| Errores | `camera/CameraError.*` | `GP_ERROR_*` → tipo, mensaje y consejo en español |
| Cámara USB | `camera/GphotoBackend.*` | libgphoto2: detectar, conectar, eventos, descarga, disparo y vaciado de avisos |
| Carpeta | `camera/FolderBackend.*` | Archivos nuevos con tamaño estable |
| Prueba | `camera/MockBackend.*` | JPEG generados y guion de pasos |
| Hilo | `camera/CameraWorker.*` | Hilo propio, sondeo, reconexión con espera creciente, guardado en la sesión |
| Miniaturas | `media/Thumbnailer.*` | Una decodificación reducida, tira derivada, caché asíncrona con invalidación |
| RAW | `media/RawPreview.*` | JPEG incrustado de ARW/DNG con lector TIFF propio y acotado |
| EXIF | `media/ExifReader.*` | Exposición, diafragma, ISO, focal, lente, fecha y orientación |

## Verificación

| Prueba | Resultado |
|---|---|
| `ctest` | **14 de 14** suites |
| Cobertura de líneas de `src/core` (llvm-cov) | **86,3 %** (1.115 líneas, 153 sin cubrir) |
| Cobertura sin `GphotoBackend` (sin hardware) | 92,1 % |
| AddressSanitizer + UBSan | 14 de 14, sin informes |
| `tetherstudio-demo --source mock` | 7 fotos, selección, exportación, `session.json` releído |
| `tetherstudio-demo --source usb` con la a7C | **3 de 3** disparos guardados, nombres `DSC09117.JPG`… sin `capt_`, exportación ARW coherente |

`GphotoBackend.cpp` queda en 51 %: lo que falta sin probar en ctest es el camino
con cámara real (eventos y descarga). Ese camino se validó a mano con la a7C.

## Errores encontrados durante la fase

1. **UB en las pruebas:** `QVERIFY2(r.has_value(), qPrintable(r.error()))` evalúa
   `error()` aunque el resultado sea correcto. Provocó un SIGSEGV. Se corrigió en
   todas las pruebas.
2. **AUTOMOC** no regeneraba al añadir un header nuevo con `Q_OBJECT`. Solución:
   borrar `build/src/core/tetherstudio_core_autogen` (anotado en CLAUDE.md).

## Decisiones

- C++23 por `std::expected`. Los errores esperados son valores, sin excepciones.
- Las pruebas no mandan carpetas a la papelera del usuario (`setUseTrash(false)`).
- El nombre de la foto en disco es el de la tarjeta, sin el `capt_` de libgphoto2,
  para que la exportación case con los ARW en Lightroom.

## Revisión de cierre (agentes ECC)

Tres revisiones en paralelo: `cpp-reviewer`, `silent-failure-hunter` y
`security-reviewer`. Cada hallazgo se comprobó contra el código antes de tocarlo.

**Corregido:**

| Hallazgo | Corrección |
|---|---|
| Si fallaba una descarga en una ráfaga, se perdían también las fotos ya bajadas en ese sondeo | Cola de descargas pendientes. Se entrega lo descargado, cada archivo se reintenta hasta 3 veces y al final se informa por su nombre |
| Un error de espera con fotos ya descargadas se perdía | Se guarda y se entrega en el siguiente sondeo |
| Una foto hecha con el botón de la cámara en los 300 ms de vaciado tras un disparo se perdía | El vaciado pasa a la cola los archivos nuevos que no son el recién disparado |
| Si la descarga fallaba después del disparo, la foto quedaba solo en la tarjeta | Pasa a la cola y se reintenta |
| `open()` no comprobaba ocho llamadas de libgphoto2: un fallo al cargar camlibs/iolibs aparecía como «modelo no encontrado» | Se comprueba cada llamada y el error dice la causa real |
| Una descarga vacía se guardaba como foto de 0 bytes | Ahora es un error y se reintenta |
| `writeNew` no comprobaba el vaciado del búfer: con el disco lleno podía renombrar un `.part` truncado | `flush()` y `error()` se comprueban antes de renombrar |
| `writeNew` seguía un enlace simbólico `.part` plantado | Se borra el `.part` viejo y se abre con `NewOnly` (O_EXCL) |
| Un nombre de archivo de cámara muy largo, con `:` o con un punto final rompía el guardado | `isSafeFileName` limita a 200 bytes y rechaza `:`, caracteres de control y punto o espacio final; esos nombres usan `foto-NNNN.JPG` |
| `mkpath` del destino no se comprobaba | Error propio: «no se pudo crear la carpeta» |
| Si la papelera fallaba, `remove()` borraba la sesión para siempre | Devuelve error y no borra |
| `remove()` aceptaba `photos/`, carpetas que no son sesiones y enlaces simbólicos | Solo acepta hijos directos de la raíz que tengan `session.json` y no sean enlaces |
| Una sesión con `session.json` dañado desaparecía de la lista | Aparece con su campo `error` relleno |
| Lecturas sin tope: un `session.json` enorme o una FIFO agotaban la memoria | `session.json` hasta 16 MB; RAW y EXIF hasta 256 MB, siempre con `read()` acotado y `isFile()` |
| `startsWith("MM\0*")` comprobaba solo «MM» | `QByteArrayView` con longitud explícita |
| `qRound` desbordaba `int` con valores EXIF absurdos | `qRound64`; LONG > INT_MAX se descarta; orientación limitada a 1–8 |
| Una lectura corta o fallida en `FolderBackend` se reintentaba para siempre sin aviso | Tope de 5 intentos, error con el nombre y el resto de fotos se entrega |
| La demo perdía los `photoSaved` en cola al parar, repetía los disparos en cada reconexión y salía con 0 aunque `session.json` fallara | `processEvents()` tras `stop()`, disparo solo en la primera conexión y código de salida 4 |

**Pruebas nuevas:** nombres (`:`, caracteres de control, punto final, 200 bytes,
UTF-8), enlace `.part` plantado, `.part` viejo, `remove()` sobre `photos/`, sobre
una carpeta suelta y sobre un enlace, sesión dañada visible en la lista,
manifiesto gigante, «MM» falso, carpeta como EXIF, desbordamiento EXIF y archivo
ilegible en `FolderBackend`. **14 de 14** con y sin ASan/UBSan. Demo con la a7C
después de los cambios: **3 de 3** (DSC09120–22).

**Queda para la F3 (robustez):**
- Reintento en memoria cuando falla el guardado en disco (hoy se avisa y la foto
  queda en la tarjeta).
- `CameraController::stop()` bloquea la interfaz mientras dura una transferencia
  USB (máximo unos 3 s). Habrá que hacerlo asíncrono antes de la F2.
- `fromJson` descarta en silencio las entradas inválidas y el siguiente `save()`
  las borra. Falta un aviso o una copia `.bak`.
- La rutina de `rename` de Qt no pisa archivos, pero esa garantía depende de la
  plataforma: verificarla en Linux con `renameat2(RENAME_NOREPLACE)`.
