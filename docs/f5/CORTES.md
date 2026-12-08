# Cortes por Wi-Fi (P032)

## Pregunta

¿Se cae la conexión porque libgphoto2 no contesta los paquetes de comprobación
(«probe») que la cámara manda por PTP/IP y que no son avisos de foto?

## Lo que dice el código (libgphoto2 2.5.34, `camlibs/ptp2/ptpip.c`)

- `ptp.h` define los tipos 13 (`PTPIP_PING`) y 14 (`PTPIP_PONG`): son los paquetes de
  comprobación de CIPA DC-005.
- `ptp_ptpip_event()` lee el canal de avisos y solo acepta el tipo 8 (`PTPIP_EVENT`).
  Cualquier otro se registra como «unknown/unhandled event type N» y **se descarta sin
  contestar**. Hay un `TODO: Handle cancel transaction and ping/pong`.
- Por tanto, si la cámara mandara un PING, nunca recibiría el PONG.

## Lo que pasó con la cámara (4-dic-2026, a7R IV por Wi-Fi)

`tetherstudio-probe --tether 180 --port ptpip:192.168.1.8 --model "PTP/IP Camera"
--debug`, enlazada con la compilación de libgphoto2 con registro
(`DYLD_LIBRARY_PATH`, `CAMLIBS` e `IOLIBS` hacia
`~/Developer/ThirdParty/libgphoto2-2.5.34-debug/install/lib`; con la de Homebrew el
registro sale vacío).

| Momento | Qué pasó |
|---|---|
| 0–22 s | Conectada en 0,45 s; sin errores. Foto DSC05940 llega |
| 25–46 s | Wi-Fi de la Mac apagada y 3 disparos: 8 tiempos agotados (-10), uno cada ~2,7 s |
| 47 s | Vuelve la Wi-Fi: llegan DSC05941–43, **3 de 3**, por la misma conexión |
| 90 s y 93 s | Dos tiempos agotados más **con la red bien** |
| 181 s | Fin: 4 fotos, 0 fallidas, 10 errores de aviso |

- En todo el registro (437 589 líneas) hay 51 paquetes de aviso de tipo 8 y **ningún
  tipo 13 ni «unhandled event type»**: la cámara no mandó comprobaciones.
- Cada tiempo agotado es `error 60` leyendo la respuesta de la orden Sony `0x9209`
  (`SDIO_GetAllExtDevicePropInfo`), que libgphoto2 manda en cada espera de avisos
  (`camera_wait_for_event` → `ptp_sony_getalldevicepropdesc`). Es el canal de órdenes,
  no el de avisos.

## Conclusión

- **Hipótesis descartada** para esta cámara y esta prueba: los cortes no vienen de
  comprobaciones sin contestar (la cámara no las mandó en 3 minutos).
- Hipótesis nueva para P033: por Wi-Fi, la respuesta grande de `0x9209` a veces tarda
  más de los 2,5 s que espera libgphoto2; si se encadenan, la app da la cámara por
  perdida. Medir con `ping` a la vez para ver si coincide con pérdida de paquetes.
- Sin cambios de código todavía.

## Medición de 10 minutos (P033, 4-dic-2026, 19:51–20:02)

a7R IV por Wi-Fi esperando en PC Remote, sin disparar; «Inicio ahorro energía»: 30 min.
`tetherstudio-probe --tether 600 --port ptpip:192.168.1.8 --model "PTP/IP Camera"`
sin la app, con `ping -i 1` a la cámara y al router (192.168.1.1) a la vez.

| Destino | Enviados | Perdidos | Mediana | p95 | Máximo | > 200 ms |
|---|---|---|---|---|---|---|
| Cámara 192.168.1.8 | 611 | 0 (0 %) | 19 ms | 98 ms | 199 ms | 0 |
| Router 192.168.1.1 | 611 | 0 (0 %) | 4 ms | 33 ms | 95 ms | 0 |

| Cortes de la sonda | Errores de aviso | Tiempos agotados (-10) |
|---|---|---|
| 0 | 0 | 0 |

- En 10 minutos quieta no hubo ningún corte ni pérdida de paquetes: con esta red y
  esta cámara la conexión aguanta en reposo.
- Los tiempos agotados de `0x9209` solo aparecieron en P032, alrededor de disparos y
  del corte provocado. No se repitió el corte espontáneo de la a7C del 29-nov; queda
  sin reproducir con la a7R IV.
- La cámara contesta al `ping` con picos de ~100–200 ms (la Wi-Fi de la cámara es más
  lenta que el router), lejos de los 2,5 s que espera libgphoto2.

## Decisión (P034, 4-dic-2026)

Anotar y esperar: **sin parche de libgphoto2 por ahora**. La red no perdió paquetes y
la a7R IV no tuvo cortes espontáneos; los dos puntos débiles de libgphoto2 (no
contestar PING y esperar solo 2,5 s la orden `0x9209`) no provocaron ningún corte
medible. Si el corte reaparece (p. ej. con la a7C), repetir P032–P033 con esa cámara
y volver a proponer el parche (fork LGPL público, pasos `P034a…`).

Recomendación de red para la guía (cuando exista):
- Cámara y ordenador en la misma Wi-Fi de 5 GHz si la cámara la admite, cerca del router.
- «Inicio ahorro energía» de la cámara en 30 min durante la sesión.
- Si las fotos tardan o la cámara se desconecta seguido, probar por USB.
