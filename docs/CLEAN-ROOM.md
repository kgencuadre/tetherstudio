# Política de sala limpia (clean-room)

TetherStudio es una implementación **independiente**. Esta política existe para que
el proyecto se pueda distribuir, y vender, sin depender de licencias de Sony.

> No es asesoría legal. Antes de vender la app, conviene que la revise un abogado
> de propiedad intelectual del país donde se publica.

## Fuentes permitidas

| Fuente | Uso |
|---|---|
| libgphoto2 / gphoto2 (LGPL-2.1+, GPL para el CLI) | Se enlaza como biblioteca dinámica. Se puede leer su código y su documentación. |
| ISO 15740 (PTP), CIPA DC-005 (PTP/IP), USB Still Image Class | Estándares públicos. |
| Manuales públicos de la cámara | Ajustes y modos («PC Remote», etc.). |
| Observación de la cámara propia del usuario | Solo con libgphoto2 o con código de este repo, nunca con software de Sony. |
| Documentación de Qt, libexif, etc. | Uso normal. |

## Fuentes prohibidas

1. **Sony Camera Remote SDK**: sus binarios, sus headers (`CrDeviceProperty.h`,
   `CrDefines.h`…), su documentación y sus ejemplos. No se copian constantes,
   nombres ni estructuras.
2. **Imaging Edge Remote / Desktop** y cualquier otra app de Sony: nada de
   decompilar, desensamblar ni capturar su tráfico con la cámara.
3. **La versión antigua con SDK de Sony**: carpetas `../TetherStudio` y `../TetherSession-linux`, repos `tetherstudio-qt` y `tetherstudio-sdk`. Esta app se llama igual desde el 28-nov-2026, pero no comparte nada con ella. Esas carpetas y repos dependen del
   SDK y se escribieron con él a la vista. No se copia código de ahí.
4. **Herramientas de ingeniería inversa** (REA, Ghidra, Frida…) apuntadas a
   cualquier binario de Sony.

## Marca

- No se usa «Sony», «Alpha» ni logos en el nombre, el icono ni la marca.
- Sí se puede escribir de forma descriptiva: «compatible con cámaras Sony Alpha
  por USB».

## LGPL de libgphoto2: cómo se cumple

- Se enlaza **dinámicamente** (`libgphoto2.dylib` / `.so`). Nunca de forma estática.
- La app incluye `licenses/LGPL-2.1.txt` y un aviso con la versión de libgphoto2 y
  el enlace a su código fuente.
- Cualquier cambio a libgphoto2 vive en un fork público con la misma licencia.
- El usuario puede reemplazar la biblioteca: no se firma ni se verifica de una
  forma que lo impida.

## Registro

Cada vez que se use una fuente externa para resolver algo del protocolo, se
anota en `docs/FUENTES.md`: qué se buscó, dónde y el enlace.
