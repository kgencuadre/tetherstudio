# V2.1 · Mosaico que respeta el rostro (P290–P294)

**Entrega:** el mosaico (Inicio y pared a pantalla completa) recorta y mueve cada foto
hacia su rostro, de modo que el rostro nunca queda cortado ni fuera del encuadre.
**Cuándo:** después de la versión 2.0; no bloquea nada de antes (pedido el 2026-12-06).
**Reglas de esta versión:** la detección es siempre local (nada sale del equipo); se hace una
sola vez por foto y el resultado se guarda; sin rostro o sin detector, el mosaico se ve como
hoy. Antes de empezar, leer cómo recorta y mueve hoy `MosaicTile.qml` y `MosaicPlan`.

### P290 · Punto de interés de cada foto
📁 `src/core/session/FocusPoint.{h,cpp}`, `tests/tst_focus_point.cpp`
▶ Cada foto puede guardar un punto de interés (centro del rostro y su tamaño, en fracciones de 0 a 1) junto a sus demás metadatos de sesión. Sin dato, se usa «un poco por encima del centro». Un archivo viejo sin el campo se lee sin error.
✔ Pruebas: guardar y leer; valores fuera de 0–1 se rechazan; sesión vieja sin campo carga con el valor por defecto.

### P291 · El mosaico recorta y mueve hacia el punto
📁 `src/app/qml/MosaicTile.qml`, `MosaicWall.qml`, `src/app/MosaicPlan.{h,cpp}`
▶ El recorte de cada baldosa se centra en el punto de interés y el zoom o desplazamiento lento se dirige hacia él, sin sacarlo nunca del encuadre.
✔ Prueba: con un punto en una esquina, el rostro queda dentro de la baldosa en todos los cuadros del movimiento. Mirar la captura.

### P292 · Detector de rostros en la Mac
📁 `src/core/vision/FaceFinder.h`, `src/core/vision/FaceFinderMac.mm`, `tests/tst_face_finder.cpp`
▶ Interfaz `FaceFinder` y su versión para macOS con el framework Vision (ya incluido en el sistema; no se instala nada). Se ejecuta en segundo plano al importar la foto y guarda el resultado con P290. Si hay varios rostros, se toma el mayor.
✔ Prueba con una foto de muestra con rostro (generada o libre de derechos) y otra sin él.

### P293 · 🙋 Windows: detector o recorte por defecto
📁 `src/core/vision/FaceFinderDefault.cpp`, `docs/DECISIONES.md`
▶ En Windows empieza con el recorte «un poco por encima del centro». Preguntar al usuario si quiere además añadir OpenCV u otro modelo pequeño (dependencia nueva, hay que empaquetarla y compilarla en cruzado) y anotar la decisión.
✔ Decisión anotada; Windows compila y el mosaico se ve bien sin detector.

### P294 · Forma de la baldosa según el rostro
📁 `src/app/MosaicPlan.{h,cpp}`, `tests/tst_mosaic.cpp`
▶ Si el rostro quedaría cortado en una baldosa, el plan puede elegir una baldosa más alta o más ancha para esa foto, sin dejar huecos en la pared.
✔ Pruebas: sin huecos ni solapes; las fotos con rostro alargado reciben una forma que lo contiene.
