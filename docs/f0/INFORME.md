# Fase 0: tethering USB con libgphoto2

**Fecha:** 27-nov-2026 · **Cámara:** Sony ILCE-7C (a7C), firmware 2.00, en
«PC Remote» por USB · **Mac:** Apple Silicon, macOS 27.2
**Biblioteca:** libgphoto2 2.5.34 de Homebrew. Para diagnosticar se usó una
compilación propia con registro, en `~/Developer/ThirdParty/libgphoto2-2.5.34-debug`.

## Resultado

**La puerta F0 pasa.** Se puede seguir con la fase 1.

| Prueba | Resultado |
|---|---|
| Detección (`--list`) | `Sony ILCE-7C (Control)` en ~70 ms |
| Conexión (`gp_camera_init`) | 60–85 ms |
| Configuración (`--summary`) | 152 ajustes; expone `pcsaveimgsize` (Original / **2M**), `capturetarget`, `imagequality` y `pcsaveimgformat` |
| **Disparos hechos en la cámara (`--tether 120`)** | **29 de 29** recibidas, 0 fallos, 0 errores de evento, numeración sin huecos |
| Latencia disparo → foto en disco | mín 0,85 s · **media 1,47 s** · máx 3,45 s (24 pares medidos) |
| Disparos desde el Mac (`--capture 20`) | **20 de 20**, unos 3,1 s de media por ciclo completo |
| Tamaño recibido | JPEG de **1616 × 1080**, unos 155 KB; descarga de 0–3 ms |

## Hallazgos

1. **La copia 2M existe sin el SDK.** Con `pcsaveimgsize = 2M`, la cámara entrega un
   JPEG reducido aunque la tarjeta guarde RAW. Es exactamente lo que pide la galería.
2. **Sin autoenfoque disponible, el disparo desde el Mac falla.** Con AF y sin
   enfoque, `gp_camera_capture` devolvió `-7` (E/S) y la sesión USB quedó bloqueada
   hasta reiniciar la cámara. Con MF funciona. La app tiene que avisar del problema
   y recuperarse sin pedir que se reinicie la cámara (fase 3).
3. **Aviso tardío de la a7C.** Después de cada descarga, la cámara envía
   `0xC201` (objeto añadido) y `0xC202` (objeto quitado) para la foto ya
   transferida. Si no se consumen, el siguiente `gp_camera_capture` pide ese
   objeto y falla con `0x2009`: fallaba un disparo de cada dos. La solución es
   vaciar los avisos hasta 300 ms sin novedades antes de volver a disparar. En
   modo espera (`--tether`) el bucle de eventos ya los consume y no hace falta.
4. **El libgphoto2 de Homebrew viene sin registro de depuración**: sus funciones
   `gp_log_*` están vacías. Para diagnosticar hay que usar la compilación propia.
5. **Las rutas con espacios** («Apps con REA») rompen la compilación con autotools
   de libgphoto2. Eso afecta al empaquetado de la fase 4.
6. El primer intento de espera falló a los 4 s con `-7` y no se repitió después de
   reiniciar la cámara. Queda como caso de robustez para la fase 3.

## Ajustes recomendados en la cámara

- Remote Shoot › PC Remote: **activado**, conexión USB.
- Tamaño de imagen para guardar en el PC: **2M**.
- Destino de guardado: tarjeta + PC (`card+sdram`). El original se queda en la tarjeta.

## Pendiente fuera de la F0

- La a7R IV no se probó: no había cámara.
- No se probó la pérdida de conexión al desconectar el cable (fase 3).
