# Batería y tarjeta por cámara (P084d)

Lectura real con `tetherstudio-probe --summary` el 5-dic-2026: Sony a7C (ILCE-7C) **por Wi-Fi**
(PTP/IP en 192.168.1.29). El USB no se pudo probar: la cámara no apareció por cable.

| Dato | Ajuste de libgphoto2 | Valor leído | ¿Lo usa la app? |
|---|---|---|---|
| Batería | `batterylevel` (texto) | «83%» | Sí |
| Batería (número Sony) | `d218` | 83 | No: repite el anterior |
| Indicador de batería | `d20e` | 7 | No |
| Estado de la tarjeta 1 | `d248` | 1 | No |
| Disparos restantes, tarjeta 1 | `d249` (rango 0…4 294 967 295) | 2733 | Sí |
| Tiempo de vídeo restante, tarjeta 1 | `d24a` | 0 | No |
| Fecha y hora de la cámara | `d223` «Configurar Fecha/Hora» | vacío | No (sin `datetime`, el aviso de hora de P084b no sale por Wi-Fi) |
| Espacio libre en bytes | — (`get_summary` da «Error general de PTP») | — | No hay |

## Qué hace la app

- Al conectar y luego cada minuto, el hilo de cámara lee `batterylevel` y `d249`
  (`GphotoBackend::power()`); solo avisa a la interfaz si cambió.
- La pastilla muestra «Batería 83 %» y «2733 fotos» solo si la cámara los da.
- Aviso (color de alerta) con batería < 15 % o menos de 100 disparos restantes: «tarjeta casi
  llena» se juzga por disparos, porque no hay bytes libres.

## Sin probar

- Por USB (la misma cámara u otras Sony): es posible que den `datetime` y bytes libres.
- Cámaras con dos ranuras: solo se lee la ranura 1 (`d249`).
