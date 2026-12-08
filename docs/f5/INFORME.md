# Fase 5: Wi-Fi (investigación)

**Fecha:** 28-nov-2026 · **Estado:** ✅ la a7C funciona por Wi-Fi con libgphoto2, también en ráfaga (42 de 42).
Falta integrarlo en la app: la lista de cámaras en la red y la conexión con un toque.

## Lo que se probó

| Paso | Resultado |
|---|---|
| Descubrir la cámara en la red | **Sí.** Contesta a la búsqueda estándar SSDP (UPnP) con su nombre: «ILCE-7C · Sony Corporation» en `192.168.2.31` |
| mDNS (`_ptp._tcp`) | No se anuncia por mDNS. SSDP basta |
| Puerto PTP/IP (15740) | Abierto |
| Primera conexión | Pide **emparejar en la pantalla de la cámara**. Hasta aceptar, la conexión se queda esperando y caduca (-10, luego -7) |
| Conexión ya emparejada | **Sí**, en unos 1,5 s, con `ptpip:192.168.2.31` y el modelo genérico «PTP/IP Camera» |
| Configuración | La misma que por USB: modelo, batería, «PC Save Image Size = 2M», «Capture Target = card+sdram»… |
| Fotos | **2 de 2** (DSC09251–52, 380 y 277 KB). Descarga en 3 ms, porque llega con el aviso |

## Ráfaga de 20 por Wi-Fi (28-nov-2026): prueba inválida, hay que repetirla

La ráfaga se hizo **después** de que la escucha terminara: la instrucción se dio en
inglés y no se entendió. No sirve para concluir nada sobre ráfagas por Wi-Fi.

Lo único válido de esa prueba:
- Llegaron 2 fotos sueltas (DSC09253 y 09254).
- Sin disparos de por medio, hubo un «tiempo expirado de PTP» a los 29 s y la conexión
  se cortó a los 41 s. Hay que investigarlo.
- La red estaba lenta: ping de 137–305 ms, con picos de 1–2 s.

## Ráfaga por Wi-Fi, repetida bien (28-nov-2026)

Escucha de 3 minutos ya conectada; la ráfaga se hizo después de avisar.

| | |
|---|---|
| Fotos recibidas | **42 de 42** (DSC09327–09368): números seguidos, sin huecos ni repetidas |
| Tiempo de la primera a la última | **38 s**, algo más de 1 foto por segundo |
| Descarga de cada foto | 0–3 ms: la foto llega con el aviso, el tiempo se va en la red |
| Tamaño | Unos 300 KB por foto (copia 2M) |

**Conclusión:** por Wi-Fi no se pierde nada, tampoco en ráfaga. La cámara guarda las
fotos y las manda en orden a su ritmo. La única diferencia con USB es la velocidad:
una ráfaga larga tarda en aparecer completa. Para el trabajo normal de estudio (disparar,
mirar, disparar) la foto llega en menos de un segundo.

## Lo que hay que tener en cuenta

1. **Misma red.** Primero, el Mac (`192.168.1.x`) y la cámara (`192.168.2.x`) estaban en
   redes distintas del mismo router y no se veían. La búsqueda solo encuentra cámaras de
   la red del ordenador. La app tiene que decirlo cuando no encuentra ninguna.
2. **Emparejar la primera vez.** La cámara pregunta en su pantalla. La app debe avisar:
   «Acepta la conexión en la cámara».
3. **Errores de evento sueltos.** Hubo 14 respuestas -1 y un «tiempo expirado de PTP» a
   los 40 s, sin perder la conexión ni ninguna foto. Por Wi-Fi hay que tolerarlos más
   que por USB: no deben contar como desconexión.
4. **Velocidad.** Con la copia 2M, la foto llega a la vez que el aviso. Falta medirlo
   con ráfagas y con la foto «Original».

## En la app (28-nov-2026)

- **Inicio:** «Cámaras en la red» con búsqueda SSDP continua (`core/network/NetworkDiscovery`).
  Encontró la a7C en unos 10 s. Tocar «Usar» guarda el origen `wifi:<ip>` y el nombre
  de la cámara.
- **Prueba real:** sesión «lola» creada desde la app por Wi-Fi: **10 de 10** fotos
  (DSC09369–09378), guardadas y anotadas.
- **Ajustes:** cámara USB / Wi-Fi / Carpeta, y el **modo demostración** como
  interruptor aparte. Los ajustes viejos con «mock» como origen se convierten solos.
- **Fallos que salieron en la prueba y quedaron corregidos:**
  1. Las fotos de demostración sin sesión iban a «Sin sesión» en la carpeta real.
     Ahora van a una carpeta temporal y se borran.
  2. La importación de «Sin sesión» dejaba pasar copias idénticas con otro nombre.
     Ahora compara el contenido con toda la sesión.
- **Pruebas:** 22 de 22 (nuevas: buscador, interruptor, Wi-Fi, demostración sin
  sesión e importación sin copias).

## Plan de integración (hecho)

- `NetworkDiscovery` (núcleo): búsqueda SSDP periódica. Lista los dispositivos cuya
  descripción UPnP dice cámara (servicio «DigitalImaging» o `manufacturer`/`modelName`
  de cámara) con nombre e IP. Se prueba con respuestas grabadas.
- `GphotoBackend` con puerto fijo: `ptpip:<ip>` y el modelo «PTP/IP Camera». Por Wi-Fi,
  más tolerancia a errores sueltos y reconexión a la misma IP.
- Inicio: lista «Cámaras en la red» que se actualiza sola. Al tocar una, conecta y
  muestra «Acepta en la cámara» mientras espera el emparejamiento. Si no hay ninguna:
  «Comprueba que la cámara y el ordenador estén en la misma Wi-Fi».
- Ajustes: el origen «Cámara Wi-Fi», además de USB, Carpeta y Demostración.

## Fotos disparadas durante un corte (29-nov-2026)

Al reconectar, la app descartaba los avisos de arranque y, con ellos, las fotos que
esperaban en la cámara. Ahora, tras una conexión perdida, esas fotos se descargan y
entran en la sesión abierta. En una conexión nueva (abrir la app, soltar y volver a
usar la cámara) siguen sin importarse.

**Sin probar con la cámara:** no está medido cuántas fotos retiene la a7C mientras no
hay conexión, ni si las conserva por USB. Prueba pendiente: con la sesión abierta,
cortar la Wi-Fi del ordenador, disparar 3 veces, volver a conectarla y contar.


### Prueba con cámara (P031, 4-dic-2026)

Hecha con la **a7R IV** (la a7C no estaba a mano), por Wi-Fi a `ptpip:192.168.1.8`,
sesión «Prueba corte» abierta, app de desarrollo 0.2.0.

| Paso | Hora | Resultado |
|---|---|---|
| Antes del corte | 19:35:27 | DSC05931 y DSC05932 llegan |
| Wi-Fi de la Mac apagada, 3 disparos | 19:35:58–19:36:18 | La app solo ve tiempos de espera (-10) cada ~3 s; la conexión no se da por perdida |
| Wi-Fi de nuevo | 19:36:21–19:36:22 | Llegan los 3 avisos y se guardan DSC05933–35, **3 de 3**, por la misma conexión |
| ~10 s después | 19:36:33–19:36:36 | Errores -1 y -7 cada 0,3 s; «conexión perdida» |
| Reconexión | 19:36:38 | «reconexión: 0 fotos recuperadas al abrir» (no quedaba ninguna); conectada otra vez |

- Wi-Fi: no se perdió ninguna foto. En un corte corto (~20 s) la cámara retiene los
  avisos y los entrega al volver; no hizo falta reabrir para recuperarlos.
- La conexión se rompe igual unos segundos después y la app la rehace sola en ~2 s.
- **USB sin probar**: el dueño prefirió saltarlo. Queda pendiente sacar el cable,
  disparar 3 veces y contar.
