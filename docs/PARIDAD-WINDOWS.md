# Paridad con la versión de Windows

Comparación con el informe de cambios de la versión de Windows del 28 y 29 de
noviembre de 2026 (`INFORME-CAMBIOS-LOCAL.md`). Ese informe describe comportamiento
y formatos, sin código. Todo lo de esta app se escribió desde cero a partir de él,
como pide la sala limpia ([CLEAN-ROOM.md](CLEAN-ROOM.md)). Última actualización:
29-nov-2026.

## Decisiones del dueño (29-nov-2026)

- Filtros como en Windows: Todas · Elegidas · ★1…★5. Se quitan «Valoradas» y «Ambas»,
  que pedía la especificación funcional (CAP-19).
- Sesiones compatibles entre Mac y Windows.
- Ajustes a pantalla completa, con menú lateral y buscador.
- La Mac sigue subiéndose al repositorio privado. La regla «nada a GitHub» es solo de
  Windows.

## Hecho

| Sección | Qué |
|---|---|
| A | Galería en dos módulos, «Sesión» y «Selección» (tecla M); se recuerda el último. |
| B | Filtros por estrellas exactas con su número; recuentos en el visor; aviso de 1 s; al salir del filtro queda la foto vecina. |
| C | Selección múltiple (ya existía), comparar 2–4, Ctrl+Z (50 pasos), atajos 0/E/Ctrl+1…5, miniaturas de 3 a 6 columnas, precarga en el visor. |
| D | Visor del cliente en otra pantalla, con avisos en las dos. |
| E | Moneda (CLP por defecto), paquetes con tramos, anticipos, maquillaje, tipos, «Mostrar precios al cliente»; copia del paquete en la sesión; contador y cuenta en la galería; avisos con paquete. |
| F | Modo cliente con PIN (sal + PBKDF2-SHA-256), candado L que sobrevive a un reinicio, teclado numérico, 3 fallos → 30 s, no se cierra la app. |
| G | Exportar por categorías con encabezado y cuenta; preferencias por perfil; Taildrop (ya existía). |
| H | Inicio sin 01/02/03, formulario con tipo, paquete, anticipo y maquillaje; tarjetas que cambian de foto cada 3 s; 6 visibles y «Ver todas»; mosaico automático, a la izquierda o arriba, del 30 al 50 %; responsiva. |
| I | Ajustes a pantalla completa: menú por categorías, perfil activo, buscador y tarjetas; lista desplegable bajo 900 px. |
| J | Cambio rápido de perfil (⇅); `.tetherprofile` con la imagen en base64, sin el PIN ni rutas; importar crea siempre uno nuevo. |
| K | Teclado en lo nuevo (Tab, Intro, flechas en comparar y en el teclado del PIN). |
| session.json v2 | Se lee y se escribe el esquema de Windows (`photos` como nombres, `selected`, `ratings`, `schemaVersion`, `id`, fecha sin milisegundos) y el paquete con sus nombres (`extraBase`, tramos `from/percent/value`, `paid`, `currency`, `id`). Lo propio de la Mac va en `photoInfo`. Se conservan las claves desconocidas. Probado con un `session.json` real de Windows. |
| sync.json | Ids por foto, registros «elegida» y «estrellas» con reloj HLC, huella del último session.json escrito, cambios de otra app como `legacy:<equipo>`, id de equipo guardado en los ajustes. Probado con un `sync.json` real de Windows. |
| Id de la sesión | Si session.json no lo trae, se usa el `sessionId` de sync.json (lo calculó Windows); si no hay, uno nuevo que la otra versión conserva. |

## Pendiente

- **Tipo de sesión y maquillaje en el `deal`.** La muestra de Windows no los trae, así que
  no se sabe con qué nombres los guarda. La Mac usa `sessionType`, `makeup` y
  `makeupPrice`. Hace falta una sesión de Windows con tipo y maquillaje.
- **Espacio de nombres del UUID v5.** Ya no hace falta para abrir sesiones (se usa el
  `sessionId` de sync.json), pero sí para calcular el mismo id en una sesión de
  Windows que todavía no tenga sync.json.
- **`.tetherprofile` entre las dos versiones.** Aquí se usan los nombres de campo del
  Anexo 2 de la especificación. Para leer un perfil de Windows hace falta un archivo
  de muestra.
- **L, actualizaciones desde una carpeta del estudio.** En Windows usa un ZIP; la Mac
  no tiene actualizador. Queda para cuando se decida cómo distribuir la versión de Mac.
- **M, herramientas.** Los scripts de PowerShell son de Windows. Aquí ya hay CTest y CI.
- **Sin probar a mano:** el visor en dos monitores y el uso táctil real. (P036, 4-dic-2026: sigue sin probar; el dueño no tiene segunda pantalla ni pantalla táctil a mano. Se retoma cuando las haya.)
