# Fase 2: interfaz

**Fecha:** 27-nov-2026 · **Puerta F2:** ✅ sesión real con la a7C de principio a fin ·
60 fps con 500 fotos · memoria por debajo de 400 MB.

## Qué hay

| Pieza | Archivos | Qué hace |
|---|---|---|
| Controlador | `app/AppController.*` | Puente QML ↔ núcleo: cámara, sesión, ajustes, exportar, EXIF en segundo plano |
| Fotos | `app/PhotoModel.*` | Modelo filtrado de la sesión. Selección y estrellas guardadas con retardo de 300 ms; una foto nueva se guarda al momento |
| Sesiones | `app/SessionListModel.*` | Sesiones anteriores, fijadas primero; las dañadas aparecen marcadas |
| Imágenes | `app/PhotoImageProvider.*` | `image://photo/<ruta base64>`. Decodifica ya reducida en 4 hilos y cancela lo que sale de la pantalla |
| Medición | `app/Bench.*` | `tetherstudio --bench N`: puerta de rendimiento |
| Tema | `qml/Theme.qml` | Tokens: negro cálido `#0B0B0C`, oro `#C9A24B`, crema `#F5F1E8`, verde `#4CD680`; tipos, espacios y duraciones |
| Inicio | `qml/HomePage.qml`, `Mosaic.qml` | Marca del estudio, pasos 01/02/03, nueva sesión, mosaico 2×3 en vivo y sesiones anteriores con estrella |
| Galería | `qml/GalleryPage.qml`, `PhotoCell.qml`, `InfoPanel.qml` | Hoja de contactos de 4 columnas 3:2, «N.º 42 · 17:20», marca de elegida, estrellas, filtro con «N de M», estado en vivo, panel EXIF |
| Visor | `qml/ViewerPage.qml` | Pantalla completa, flechas, zoom con rueda o pellizco hasta 12×, arrastre, doble clic y tira de miniaturas |
| Exportar | `qml/ExportSheet.qml` | Elegidas, valoradas o ambas · JPG, ARW o los dos · por líneas o con comas · copiar o enviar por correo |
| Ajustes | `qml/SettingsSheet.qml` | Nombre del estudio, carpeta de sesiones, origen (USB, carpeta o demostración), reducir movimiento |

Cambio en el núcleo: `CameraController::requestStop()` para sin bloquear y emite
`stopped()`. Cambiar de origen ya no congela la interfaz (era el aviso de la F1).
También hay un filtro nuevo, `PhotoFilter::PickedOrRated`, para exportar «ambas».

## Atajos

| Tecla | Galería | Visor |
|---|---|---|
| Flechas | moverse | foto anterior o siguiente |
| Inicio / Fin | primera / última | primera / última |
| Espacio | elegir o quitar | elegir o quitar |
| 1–5 / 0 | estrellas / quitar | estrellas / quitar |
| Intro | abrir el visor | — |
| I | panel de información | — |
| Ctrl+E | exportar | exportar |
| Ctrl+, | ajustes | — |
| Ctrl+↓ | ir a la última y seguir las nuevas | ir a la última |
| + / − / Z / Ctrl+0 | — | zoom |
| Esc | cerrar el panel | cerrar el visor |

Accesibilidad: anillo de foco oro, nombres `Accessible` en botones, estrellas,
marcas y celdas. «Reducir movimiento» pone a 0 todas las duraciones y detiene el
zoom del mosaico. El mosaico se detiene con la ventana inactiva y suelta sus fotos
cuando la galería lo tapa.

## Verificación

| Prueba | Resultado |
|---|---|
| `ctest` (18 suites: 14 del núcleo y 4 de la interfaz; 3 casos nuevos tras la revisión) | **18 de 18** |
| AddressSanitizer + UBSan | **18 de 18** |
| `tst_qml_smoke`: las 5 pantallas cargadas sin pantalla | sin un solo aviso de QML |
| `--bench 500`, 3 pasadas tras la revisión | p95 **17,0–17,2 ms**, p99 ≤ 18,1 ms, como mucho 2 fotogramas por encima de 25 ms · pico **348–366 MB** |
| Sesión real con la a7C (`--source usb --capture 3`) | 3 de 3 en la galería en vivo, `session.json` al día, estado «Sony ILCE-7C (Control)» |

Las fotos de la prueba con la a7C salieron negras porque la cámara estaba a
oscuras. Los archivos están bien (150 KB, 1616×1080).

### Cómo se mide la puerta

`tetherstudio --bench 500`:
1. Genera 500 JPEG de 1616×1080 (el tamaño de la copia «2M» de la a7C).
2. Abre la galería y la desplaza sin parar de arriba abajo durante 12 s.
3. Mide el tiempo entre fotogramas (`frameSwapped`) y la memoria residente y
   pico.

**Criterio:** el 95 % de los fotogramas en ≤ 20 ms, menos del 1 % por encima de
25 ms y un pico por debajo de 400 MB. Los fps medios se informan, pero no deciden:
macOS deja de pedir fotogramas si la ventana queda tapada, y eso no es un tirón.

### Lo que hizo falta para pasar

| Primera medida | Causa | Arreglo |
|---|---|---|
| Pico de 406 MB | Al desplazar rápido se decodificaban fotos que ya habían salido de la pantalla | Cancelación en `PhotoImageProvider` y una sola fila de reserva |
| Picos de 410–430 MB al arrancar | Con `--open`, el inicio se creaba debajo de la galería, con mosaico y portadas | El inicio se crea solo al volver a él (carga diferida de StackView); como mucho 4 hilos de decodificación |

## Tipografía

Cormorant Garamond (normal y cursiva, variables) e Inter (variable), descargadas
del repositorio oficial google/fonts el 27-nov-2026. Están en `assets/fonts/` con
sus licencias SIL OFL 1.1 y van incluidas en el ejecutable. Si faltaran, la app usa
Georgia y la fuente del sistema. Lista de componentes y licencias en
[THIRD_PARTY.md](../../THIRD_PARTY.md).

## Para probar a mano

```bash
./build/bin/tetherstudio                       # con la a7C en «PC Remote» por USB
./build/bin/tetherstudio --source mock         # demostración sin cámara
./build/bin/tetherstudio --bench 500           # puerta de rendimiento
```

## Revisión de cierre (agentes ECC)

Dos revisiones en paralelo: `cpp-reviewer` sobre la capa C++ y `code-reviewer`
sobre el QML (UX y accesibilidad). Cada hallazgo se comprobó en el código antes de
tocarlo.

**Corregido en C++:**

| Hallazgo | Corrección |
|---|---|
| Al salir, las fotos en cola en el controlador de cámara no llegaban a session.json | `sendPostedEvents(nullptr, …)` después de parar también las cámaras que ya estaban parando |
| Una foto llegada sin sesión abierta se perdía | Se guarda en `Sin sesión/` dentro de la carpeta de sesiones y se avisa |
| Si fallaba el guardado al cerrar o abrir una sesión, se perdían las estrellas | `flush()` devuelve si guardó y lleva un indicador de cambios pendientes; se reintenta cada 2 s y la sesión no se cierra con cambios sin guardar |
| Reabrir la sesión ya abierta la recargaba del disco y perdía las ediciones pendientes | Si ya está abierta no se recarga; con otra, primero se guarda |
| Cambiar de origen A→B→C rápido dejaba la cámara en B | Lista de cámaras que están parando; al final arranca con la fuente guardada en ese momento |
| Avisos tardíos de la cámara vieja tocaban el estado de la nueva | Solo siguen conectados `photoSaved` y `stopped` de la vieja |
| Las fotos con `sourceSize` de una sola dimensión se decodificaban a 2048 px | Se usa la dimensión pedida que no sea 0 |
| `lastFile` no avisaba al cambiar de sesión | Señal propia `lastFileChanged` |
| Las rutas se comparaban sin resolver enlaces (/var frente a /private/var) | Comparación por ruta canónica |
| `Bench` no compilaba fuera de macOS y Linux, y la página medía 4096 fijos en Linux | Guardas `Q_OS_UNIX` / `Q_OS_LINUX` y `sysconf(_SC_PAGESIZE)` |
| Un cierre por señal del sistema no guardaba | `aboutToQuit` llama a `flush()` |
| `stop()` volvía sin esperar si antes se había llamado a `requestStop()` | Ahora espera siempre |

**Corregido en QML:**

| Hallazgo | Corrección |
|---|---|
| Un clic en un botón o en un filtro apagaba todos los atajos, y Espacio volvía a pulsar ese botón (por ejemplo «Disparar») | Los botones solo toman el foco con Tab; los atajos dependen de que la galería esté delante, no del foco; flechas por `Shortcut` |
| Al llegar una foto, la selección saltaba a ella y la estrella siguiente caía en esa foto | Moverse a una anterior deja de seguir las nuevas |
| Elegir, valorar o la llegada de una foto reiniciaban el zoom del visor | El visor sigue a su foto por nombre y solo cambia si la foto sale de la lista |
| El panel de información se abría vacío | Pide los datos al abrirse y lee la ruta del delegado actual |
| `Segmented` rompía el enlace de quien lo usaba: al cancelar «Carpeta» seguía marcada | El componente ya no se asigna a sí mismo |
| El mosaico cambiaba de golpe en el primer ciclo | La fuente ya no va enlazada; el fundido es igual en cada ciclo |
| Esc, Ctrl+E y Ctrl+↓ de la galería se disparaban desde el visor o desde una hoja | Desactivados mientras hay visor u hoja delante; Ctrl+↓ propio en el visor |
| El visor mostraba la posición filtrada como «N.º» | Muestra el número de llegada, como la galería |
| Redimensionar la ventana redecodificaba cada miniatura en cada píxel | `sourceSize` en pasos de 160 px |
| El texto gris tenía un contraste de unos 4,3:1 | Alfa 0,56, unos 5,5:1 (AA) |
| El visor dejaba pasar el tabulador a la galería de detrás y no avisaba de una foto ilegible | La galería se desactiva con el visor abierto; aviso «No se puede mostrar esta foto» |
| Sin acceso a los ajustes desde la galería, «Copiado ✓» quedaba viejo e Intro con el nombre vacío daba error | Botón «Ajustes» y Ctrl+,; «Copiado» se borra al cambiar la lista; Intro respeta `enabled` |
| Las tarjetas de sesión solo funcionaban con el ratón | Foco con Tab, Intro o Espacio, nombre `Accessible` y anillo de foco |

**Queda para la F3:**
- `refreshSessions()` y el mosaico leen todos los `session.json` en el hilo de la interfaz. Hay que pasarlos a segundo plano.
- Estrellas y marca de elegida accesibles con teclado dentro de la celda. Hoy se usan los atajos 1–5 y Espacio.
- Opción de mantener el zoom al pasar de foto, para comparar nitidez.
- Deshacer (Ctrl+Z) una selección quitada sin querer con un filtro activo.
- Importar a una sesión lo que cayó en «Sin sesión».

**No verificado a mano todavía:** el uso real con teclado y ratón. Las pruebas cargan
las pantallas, pero no pulsan teclas.
