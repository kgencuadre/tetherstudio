# Fase 3: robustez

**Fecha:** 27-nov-2026 · **Puerta F3:** ✅ ninguna foto perdida ni duplicada en la
batería de casos, tanto en la automática como en la hecha con la a7C.

## Qué hay

| Pieza | Archivos | Qué hace |
|---|---|---|
| Cola de guardado | `camera/CameraWorker.*` | Si el disco no acepta una foto, espera en memoria y se guarda sola, en orden, cuando puede. Cada destino se reintenta por separado. Si la sesión de destino ya no existe, va a la actual. Avisa una vez, no en cada reintento |
| Contrapresión | `camera/CameraWorker.*` | Con más de la mitad del tope ocupado (256 MB), no se piden más fotos ni se dispara: esperan en la cámara |
| Duplicados | `util/AtomicFile::findIdentical` | La misma foto entregada dos veces se reconoce por su contenido y no se vuelve a guardar. Si se repite un nombre con otra foto, se guarda como `-2` |
| Descarga inmediata | `camera/GphotoBackend.*` | Cada foto se descarga en cuanto la cámara la anuncia. Si falla, se reintenta 5 veces en unos 15 s |
| Revisión de sesión | `session/SessionCheck.*` | Detecta fotos anotadas sin archivo, archivos sin anotar, restos `.part` y repetidas (tamaño, luego primeros 64 KB, luego contenido entero). Al abrir una sesión recupera las fotos sin anotar |
| Manifiesto dañado | `session/SessionStore.*` | Si `session.json` tiene entradas ilegibles, hace una copia `.bak`, una sola por contenido |
| «Sin sesión» | `app/AppController` | Las fotos que llegan sin sesión abierta se guardan ahí y se importan con un botón. Del original solo se borra cuando la sesión está guardada |
| Diagnóstico | `util/Log.*` | Registro rotativo (1 MB × 3) seguro entre hilos. «Exportar diagnóstico» escribe en el Escritorio versiones, estado y registro |
| Salir | `qml/Main.qml` | Si hay fotos sin guardar, pide confirmación |
| Interfaz | `AppController` | El listado de sesiones y el mosaico se leen en segundo plano |

## Batería automática (`tst_robustness`, de punta a punta)

Cámara simulada → hilo de cámara → disco → `session.json`. Cada caso termina
comprobando que no falta ni sobra nada.

| Caso | Resultado |
|---|---|
| Ráfaga de 10 en un sondeo | 10 de 10 |
| Cable fuera a mitad de ráfaga (4 + 5) | 9 de 9, reconectada |
| Cámara apagada al empezar (3 intentos fallidos) | 2 de 2 |
| Disco sin escritura y luego liberado | 3 de 3, en orden, aviso quitado |
| Aviso repetido dos veces y nombre reutilizado | 2 de 2, sin duplicados |
| Fotos antes de abrir sesión e importadas después | 2 de 2 |
| Cambio de sesión con fotos llegando | 2 + 2, cada una en su sesión |
| Salir con una valoración pendiente | 5 de 5, valoración guardada |

Comprobación de la propia batería: desactivé a propósito la detección de duplicados
y la prueba falló como debía (4 en vez de 2).

Pruebas unitarias nuevas para el registro, la revisión de sesión, la cola, la
contrapresión, el reenvío a la sesión actual, la copia `.bak` y la importación.
**21 de 21** suites, con y sin ASan/UBSan.

## Pruebas con la a7C

| Prueba | Tarjeta | Resultado |
|---|---|---|
| 1. Ráfaga, cable fuera y apagado | DSC09189–09198 | 9 de 10. Cable y apagado sin pérdidas; **falló la primera de la ráfaga** |
| 2. Ráfaga de 20 | DSC09199–09218 | **3 de 20**. Así se encontró la causa |
| 3. Ráfaga tras el arreglo | DSC09219–09244 | **26 de 26**, sin huecos ni repetidas |

### El fallo de las ráfagas

- **Síntoma:** las primeras fotos de cada ráfaga daban «Error no especificado (-1)» al descargarse, en todos los reintentos.
- **Causa:** el sondeo leía todos los avisos de la ráfaga y descargaba al final. libgphoto2 solo conserva en memoria las últimas capturas `capt_*.JPG` de la a7C, así que cuando se iba a buscar las primeras ya no estaban. Este orden lo introduje en la F1 al corregir otro fallo; la sonda de la F0 descargaba en el acto, y por eso entonces funcionó.
- **Arreglo:** cada foto se descarga en cuanto la cámara la anuncia, antes de leer el siguiente aviso. También durante el vaciado que sigue a un disparo.
- **Lección:** el orden «aviso → descarga» es parte del protocolo. Está anotado en `docs/FUENTES.md` y en un comentario de `GphotoBackend::takeNow`.

### Reconexión

- La espera entre intentos tiene ahora un tope de 3 s (antes 8 s). Tras enchufar el cable tardaba hasta 24 s en volver.
- Con el cable fuera o la cámara apagada, libgphoto2 da primero -7 y después -52, y al reintentar da -105 hasta que la cámara vuelve. Todo eso se trata como desconexión.

### Lo que no se volvió a probar con la cámara

Cable y apagado se probaron con la versión anterior al arreglo de la descarga. El
arreglo no toca esa parte, y la batería automática la cubre. Repetirlo con la
cámara es una buena prueba para la F4, con la app empaquetada.

Las fotos perdidas en las pruebas 1 y 2 (DSC09189 y DSC09199–09215) siguen en la
tarjeta.

## Queda abierto

- Recuperar fotos que solo estén en la tarjeta (listar la tarjeta e importar). Hoy se avisa de que siguen allí.
- Mantener el zoom al pasar de foto en el visor, deshacer (Ctrl+Z), y estrellas y elegida accesibles con teclado dentro de la celda.
- Comprobar en Linux que `QFile::rename` no sobrescribe archivos (F4, con CI).
