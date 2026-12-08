# Pruebas en estudio

## P053 · USB (5-dic, Mac)

Sony a7C (ILCE-7C) en «PC Remote» por USB, MacBook Air, macOS 27.2. JPEG «2M»
(~108 KB), destino tarjeta + PC. App compilada desde `main` con el arreglo
`4deab5b` (ptpcamerad), sesiones en una carpeta de prueba.

### Antes de empezar: macOS tenía la cámara

Al enchufarla, `ptpcamerad` la tomaba y la app fallaba con -53 («otra app tiene la
cámara»). Cerrarlo a mano no servía: macOS lo relanza en ~2 s. **Arreglado** en
`4deab5b`: la app lo detiene y reintenta en el acto. Desde entonces conectó sola en
cada arranque, en 1–3 s.

### Resultado por caso

| Caso | Resultado | Detalle |
|---|---|---|
| 1 · 200 fotos | ✅ Pasa | 202 recibidas, DSC09666–DSC09867 sin huecos, ninguna vacía ni repetida, 202 en `session.json`, sin errores. |
| 2 · Desconexión | ⚠️ Pasa a medias | La app detecta el corte y pasa a «reconectando». Al volver a enchufar, la cámara no contesta (-10 y -105) hasta desconectarla y conectarla otra vez. Las disparadas durante el corte (DSC09872–DSC09884) quedan en la tarjeta: por USB la cámara las guarda allí en el acto y en «PC Remote» la tarjeta no se ve (P035a). Tras reconectar, 5 de 5 llegan bien. |
| 3 · Disco lleno | ⚠️ Pasa a medias | Disco de 200 MB casi lleno: 5 guardadas, la 6.ª falla por espacio, la app no se cierra ni pierde nada y, al liberar espacio, guarda sola las que esperaban (7 de 7). **Pero la pantalla no avisa** de que el disco está lleno. |
| 4 · Cierre en medio | ⚠️ Pasa a medias | Cierre forzado (`kill -9`) en plena ráfaga, con 3 fotos avisadas y aún sin guardar: la sesión queda bien (sin archivos `.part` ni rotos) y lo ya guardado está entero. Las avisadas y no guardadas (desde DSC09953) no pasan a la Mac al reabrir: quedan en la tarjeta. Tras el cierre, la cámara no reconecta sola: hubo que desconectar el cable y pulsar «Conectar por USB». |

En ráfaga, la cámara avisa de cada foto pero las entrega todas al terminar la ráfaga
(26 guardadas en el mismo segundo).

### Para corregir

1. Tras un corte o un cierre forzado, reconectar sin desconectar el cable ni pulsar
   nada (la cámara se queda en -10/-105). **Arreglado (5-dic), falta probarlo con la
   cámara:** si al abrir la cámara no contesta (-10, -7, -1), la app reinicia el puerto
   USB (`gp_port_reset`), igual que desenchufar el cable, y vuelve a intentarlo.
   Probado con la cámara simulada.
2. Aviso en pantalla cuando el disco se llena, y otro cuando vuelve a haber espacio.
   **Arreglado (5-dic):** había aviso, pero era una franja fina en la galería y un texto
   abajo que se oculta si la ventana es estrecha. Ahora sale un aviso grande en
   cualquier pantalla («Disco lleno: … no se pudo guardar», en ámbar) y, al guardarse,
   «Hay espacio otra vez» en verde durante 6 s. Visto en capturas con un disco lleno
   de verdad y con una carpeta sin permiso de escritura.
3. Las fotos que quedan en la tarjeta tras un corte: decidir cómo avisar al fotógrafo
   (no se pueden traer en «PC Remote»). **Arreglado (5-dic, P056), falta probarlo con
   la cámara:** al llegar una foto, la app mira el salto en la numeración desde la
   anterior de esa cámara y muestra un aviso grande hasta «Entendido»: «Faltan 13 fotos
   de … (DSC09872–DSC09884): quedaron en la tarjeta de la cámara». Queda anotado en la
   sesión (`missingOnCard` en `session.json`) y en el registro. Probado con la cámara
   simulada y visto en captura.

## P086 · T4: dos puestos con la misma sesión (guion)

Mac (macbook-air) y un PC con Windows, los dos en Tailscale, con los paquetes del 5-dic
(DMG `cdad57bb…`, ZIP `44f40cc5…`). Una cámara por Wi-Fi que pasa de un puesto al otro.
Al final, en los dos puestos, «Selección» debe dar los mismos números: Todas, Elegidas y
cada estrella.

| Caso | Qué se hace | Qué debe pasar | Resultado |
|---|---|---|---|
| 0 · Preparar | Abrir la app en Windows; al aviso del cortafuegos, marcar **solo redes privadas**. En los dos, Ajustes → Puestos: la misma clave del estudio. | Cada puesto ve al otro «en línea». | |
| 1 · Misma sesión | En la Mac: sesión nueva «Prueba T4», cámara conectada, 10 fotos. En Windows: Inicio → sesiones de otros puestos → «Abrir aquí». | Windows tiene las 10. Cada foto nueva en la Mac llega a Windows en menos de 5 s. | |
| 2 · Marcas cruzadas | Estrellas en Windows, elegidas en la Mac; en una misma foto, 2★ en un puesto y luego 4★ en el otro. | En los dos, las mismas marcas; en la foto disputada, 4★ (la última). | ✅ 5-dic, sesión «Nikol Riaño 15» (178 fotos, copiada de Windows a la Mac completa con sus 25 elegidas 5★). DSC02096: 2★ en la Mac (13:45) y luego 4★ en Windows (13:51) → 4★ en los dos. DSC02086: 4★ de Windows llegó a la Mac. |
| 3 · La cámara pasa | Mac: «Pasar sesión» → el PC. Conectar la cámara en Windows y disparar 10. | Las 10 llegan a la Mac con sus marcas. | ✅ 5-dic, sesión «2026-12-05 prueba»: «Pasar sesión» abrió el aviso en Windows y «Abrir» abrió la sesión. Fotos hechas desde Windows: la Mac pasó de 16 a 28, con sus marcas (DSC09989 4★, DSC09991 3★, DSC09992 elegida). |
| 4 · Red cortada | Desconectar Tailscale en Windows. Disparar 5 y poner marcas en los dos puestos. Volver a conectar. | Mientras tanto, «N cambios sin mandar». Al volver la red, en menos de 10 s todo igual en los dos. | ✅ 5-dic, confirmado por el usuario en los dos puestos. Hallazgo: «Última» no seguía las fotos que llegaban de otro puesto; arreglado (fb74964). |
| 5 · Recuento | Comparar los números de la barra de filtros en los dos puestos. | Ninguna foto ni marca perdida. | ✅ 5-dic, sesión «2026-12-05 yeray» (de Windows): en los dos, Todas 205, Elegidas 10, 3★ 18, 4★ 4, 5★ 10. |
