# Plan: esta app en Windows y los puestos conectados por Tailscale

Fecha: 29-nov-2026. Estado: **en curso** (W1, W2 y la parte 4 escritas; W1 y W2 sin probar en Windows). Complementa a
[PLAN-MULTICAMARA.md](PLAN-MULTICAMARA.md).

## Lo que pide el dueño

- Los dos puestos del estudio son Windows. La Mac la usa solo el dueño.
- Quiere esta misma app en Windows, **igual a la de Mac**, para dejar de usar la
  versión con el SDK de Sony.
- Los equipos se conectan por **Tailscale**, y cada equipo con la app tiene que
  **identificarse**.
- Cada sesión guarda **con qué perfil se creó**. Por defecto se ven solo las sesiones
  del perfil activo, y en Ajustes se puede elegir verlas todas.
- El prefijo de los archivos se pone **en el menú de cada cámara** (camino A del plan
  de varias cámaras).

## Parte 1: la misma app en Windows

Es el mismo código, compilado para Windows. **No es una copia de la versión con SDK**:
la sala limpia sigue igual, y nada de esa versión se usa como referencia.

### Qué ya está a favor

- Qt 6 y libgphoto2 funcionan en Windows. libgphoto2 viene ya compilada en MSYS2
  (entorno UCRT64).
- El código de cámara, sesiones, red y archivos usa Qt, no llamadas del sistema. Solo
  `CrashLog.cpp` y `Bench.cpp` tienen partes de Unix, y ya están separadas con
  `#if`. Les falta su versión para Windows.
- La app ya sabe buscar los controladores de libgphoto2 junto al ejecutable
  (`useBundledDrivers`). Eso mismo sirve para el ZIP de Windows.

### Lo distinto en Windows

- **USB necesita cambiar el controlador.** Para que libgphoto2 vea una cámara por USB,
  Windows tiene que usar el controlador genérico **WinUSB** para esa cámara. Se
  instala una sola vez por cámara y por PC, con una herramienta como Zadig. Mientras
  tanto, esa cámara no funcionará por USB con los programas de Sony en ese PC.
  **Por Wi-Fi no hace falta nada de esto.** Como el plan es 3 cámaras por Wi-Fi y 1
  por USB, solo afecta a la cámara de USB de cada puesto.
- **Programa de C++:** se compila con MinGW de MSYS2, no con Visual Studio. Las
  bibliotecas viajan dentro del ZIP. Así no depende de lo que tenga instalado el PC,
  que fue lo que hizo fallar la versión anterior con `msvcp140`.
- **Yo no puedo abrir Windows desde esta Mac.** La compilación y las pruebas se harían
  en la CI de GitHub, que tiene máquinas Windows. La prueba con cámaras la tienes que
  hacer tú en un puesto.

### Compilar para Windows desde la Mac (29-nov-2026)

Sin Windows y sin la CI: `packaging/windows/cross-zip.sh` compila con MinGW-w64 de
Homebrew (GCC 16, UCRT) contra los paquetes de MSYS2 UCRT64 (Qt 6.12.1, libgphoto2
2.5.34) abiertos en `../work/msys2-ucrt64/sysroot`. Los paquetes se bajaron de
repo.msys2.org y se comprobaron con la huella SHA-256 de su índice. La firma GPG
del índice no se comprobó porque la Mac no tiene `gpg`. Las herramientas de Qt (moc,
rcc, qmltyperegistrar) son las de la Mac (Qt 6.12.0). En esta compilación el QML no
se precompila (`NO_CACHEGEN`): se compila al abrir la app, porque el código que genera
qmlcachegen 6.12.0 no encaja con Qt 6.12.1. Se comprobó que cada DLL que piden el
.exe y sus bibliotecas está en el ZIP o es de Windows. Falta abrirlo en un PC.

### Fases de Windows

| Fase | Qué | Cómo se da por hecha |
|---|---|---|
| W1 | La CI compila y pasa todas las pruebas en Windows. Se completan `CrashLog` y `Bench` para Windows. | La CI pasa en verde en macOS, Linux y Windows. |
| W2 | ZIP para Windows con Qt, libgphoto2 y sus controladores dentro. | La CI abre el ZIP en una máquina limpia, arranca la app y comprueba que libgphoto2 carga sus controladores (más de 0 modelos). |
| W3 | Guía en la app para USB: detecta una Sony sin WinUSB y explica el paso con dibujos. | Probado por el dueño en un puesto. |
| W4 | Prueba real en un puesto: a7C por Wi-Fi y por USB, sesión, selección, Taildrop y visor de cliente. | Lista de pruebas con lo que pasó en cada una. |

### Qué pasa con la versión de Windows actual (con SDK)

Las sesiones ya son compatibles (`session.json` v2 y `sync.json`). Por eso las dos
apps pueden convivir mientras se prueba la nueva: se abre la misma sesión con
cualquiera de las dos. Cuando la nueva esté probada, se deja la vieja.

## Parte 2: equipos que se reconocen

- Cada equipo ya tiene un **id interno** que usa `sync.json`. Se le suman un
  **nombre** («Puesto 1», «Puesto 2», «Mac de Kevin») y un **color**, que se eligen en
  Ajustes y se ven en la cabecera.
- Cada equipo se anuncia a los demás **solo dentro de la red Tailscale** (las IP
  100.x). No se abre nada a internet.
- En Ajustes aparece la lista «Equipos del estudio», con su estado (en línea o
  apagado) y, en la parte 3, qué cámaras tiene cada uno.

## Parte 3: compartir sesiones por Tailscale

Hay dos maneras de hacerlo. **El dueño eligió la opción 1** el 29-nov-2026.

### Opción 1 (recomendada): cada puesto guarda sus fotos y la app las copia al otro

- Las fotos se guardan **siempre primero en el disco del propio puesto**. Si la red
  se cae en medio de la sesión, no se pierde ninguna foto.
- Las apps se hablan entre ellas por Tailscale y copian al otro puesto las fotos que
  le falten, en segundo plano.
- Las elegidas y las estrellas se mezclan con `sync.json` (reloj HLC). Eso ya está
  hecho y probado con archivos reales de Windows.
- Si un puesto está apagado, el otro sigue trabajando con su copia. Al prenderse, se
  ponen al día.
- **Bonus:** cada foto queda guardada en dos discos.
- **Costo:** es la parte más grande de este plan.

### Opción 2: una carpeta compartida de Windows

- Un puesto comparte su carpeta de sesiones y el otro la abre por Tailscale.
- **Más rápida de hacer**, porque casi no lleva código.
- Si ese puesto está apagado, el otro no ve las sesiones. Si la red se corta mientras
  se dispara, las fotos del otro puesto quedan esperando en memoria. La app ya lo
  aguanta, pero es más frágil.

### Fases de la parte 3 (opción 1)

| Fase | Qué |
|---|---|
| T1 | Nombre y color del equipo; cada equipo se anuncia y encuentra a los demás en Tailscale. |
| T2 | Ver las sesiones del otro puesto y abrir una: se copian sus fotos y se sigue en este puesto. |
| T3 | Copia continua en segundo plano, con las dos sesiones abiertas a la vez, y mezcla de elegidas y estrellas. |
| T4 | Prueba real con los dos puestos y una cámara que pasa de uno a otro. |

## Parte 4: sesiones por perfil

**Estado (29-nov-2026): hecha en la rama `feat/windows`.** Se guardan `profileId` y
`createdOn` (`stationId`, `name`) en `session.json`. Inicio y el mosaico se filtran por
el perfil activo, y en Ajustes → Avanzado está «Mostrar sesiones de todos los
perfiles», que se guarda en el equipo. Al importar un `.tetherprofile` se conserva su
id, y si el perfil ya está en el equipo, se actualiza. Falta: asignar un perfil a las
sesiones antiguas.

- Al crear una sesión se guarda en `session.json` **el id del perfil** y **el equipo**
  donde se creó. Son claves nuevas que la versión vieja de Windows conserva sin
  tocarlas.
- En Inicio, por defecto, solo se ven las sesiones del perfil activo. En Ajustes →
  Sesiones hay un interruptor: **«Mostrar sesiones de todos los perfiles»**.
- Las sesiones antiguas, que no tienen perfil, solo se ven con «todos los perfiles».
  Desde ahí se les puede asignar uno.
- **Problema que hay que arreglar antes:** hoy, al importar un `.tetherprofile`, se
  crea siempre un perfil nuevo con un id nuevo. Así, el mismo perfil tiene un id
  distinto en cada puesto y el filtro no funcionaría entre puestos. La solución: el
  archivo lleva el id del perfil, y si el puesto ya tiene ese perfil, se **actualiza**
  en lugar de duplicarse. Con la opción 1 de la parte 3, los perfiles también podrían
  copiarse solos entre puestos.

## Orden propuesto

1. **W1 y W2:** la app compila y arranca en Windows. Sin esto, nada de lo demás llega
   a los puestos.
2. **Parte 4 (perfiles):** es corta y útil enseguida.
3. **M1 a M4 de [PLAN-MULTICAMARA.md](PLAN-MULTICAMARA.md):** varias cámaras.
4. **T1 a T3:** equipos y sesiones compartidas.
5. **W3, W4, M6 y T4:** pruebas reales en el estudio.

## Ideas para el ecosistema (para que el dueño elija)

1. **Mapa de cámaras del estudio:** en cualquier equipo se ve qué cámara está en qué
   puesto y si está conectada. Así no hay que preguntar «¿dónde está la cámara B?».
2. **«Pasar sesión al otro puesto»:** un botón suelta las cámaras y cierra la sesión
   en este puesto, y en el otro aparece «Sesión X lista: Abrir». Todo con un clic.
3. **Aviso de hora de la cámara:** si la hora de una cámara se aleja más de unos
   segundos de la del PC, la app avisa. Con varias cámaras, esto mantiene el orden de
   la galería.
4. **Filtrar la galería por cámara:** ver solo las fotos de la cámara A o de la B,
   usando el prefijo.
5. **Batería y tarjeta por cámara** en su pastilla, si la cámara da ese dato por
   PTP. Hay que probar qué da la Sony.
6. **Actualizaciones para los dos puestos:** el dueño publica una versión y los
   puestos la instalan con un clic, con la comprobación SHA-256 que ya pide la
   especificación (CAP-97).

## Preguntas abiertas para el dueño

1. ~~Compartir sesiones~~: resuelto, **opción 1** (cada puesto guarda sus fotos y la
   app las copia al otro).
2. **¿Qué ideas del ecosistema te gustan?**
3. **¿Se puede instalar WinUSB** en la cámara de USB de cada puesto? Recuerda que esa
   cámara dejaría de funcionar por USB con los programas de Sony en ese PC.
