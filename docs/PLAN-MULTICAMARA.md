# Plan: varias cámaras por puesto

Fecha: 29-nov-2026. Estado: **en curso**. M1, M2 y M3 están hechas en `main`.

## Lo que pide el dueño

- Un puesto puede tener conectadas a la vez **hasta 3 cámaras por Wi-Fi y 1 por USB**.
- Todas las fotos van a **la sesión abierta en ese puesto**, a ningún otro sitio.
- **Una sola cámara se conecta sola** al abrir la app: la que el puesto marque como
  automática. Las demás se conectan **a mano**, y así vienen por defecto.
- El estudio tiene 2 puestos y 4 cámaras. Cada puesto tiene una cámara fija, pero a
  veces una cámara pasa al otro puesto.
- En el puesto 2 se tiene que poder abrir la misma sesión y seguirla sin perder fotos.
  Basta con conectar la cámara a mano.

## Cómo está hoy

- `AppController` maneja **un solo** `CameraController` (`camera_`). Al elegir otra
  cámara, suelta la anterior.
- Cada `CameraController` ya tiene su propio hilo y su propia conexión a libgphoto2.
  Por eso varias cámaras pueden funcionar a la vez sin estorbarse.
- `GphotoBackend::detect()` ya encuentra todas las cámaras USB, y la búsqueda de red
  (SSDP) ya encuentra todas las de Wi-Fi.
- El ajuste «conectar automáticamente» está en el **perfil**, no en el puesto, y se
  aplica a la única cámara que hay.
- Las fotos con el mismo nombre no se pisan (`AtomicFile::writeNew` agrega `-2`), y
  una foto repetida no se guarda dos veces (`findIdentical`).
- La sesión no se entera de las fotos que otro puesto agregue mientras está abierta.

## Diseño

### 1. Central de cámaras (`CameraHub`, en `src/app/`)

Una clase nueva que saca de `AppController` todo lo de la cámara.
`AppController.cpp` ya tiene 1.166 líneas, así que conviene sacarlo.

- Mantiene una lista de cámaras conectadas, cada una con su `CameraController`.
- Pone los límites: **1 USB y 3 Wi-Fi**. Si se intenta pasar el límite, explica por
  qué no se puede.
- Les da a todas la misma carpeta de destino, la de la sesión abierta. Al cambiar de
  sesión, cambia el destino de todas a la vez.
- Envía cada foto guardada a la sesión junto con el **id de la cámara** que la sacó.
- Al terminar la sesión o cerrar la app, suelta todas las cámaras sin perder las fotos
  que estén en camino. Para eso se reutiliza la lógica que ya existe en `stopping_`.

### 2. «Mis cámaras»: la lista de cámaras conocidas

Cada cámara que el puesto ya usó queda guardada con estos datos:

| Dato | Para qué |
|---|---|
| id estable | El número de serie, si la cámara lo da. Si no, la IP. Así se reconoce una cámara aunque cambie de IP. |
| nombre | Por ejemplo «Cámara A». Es lo que se ve en pantalla. |
| tipo | USB o Wi-Fi, con su IP. |
| **automática** | Sí o no. **Solo una por puesto.** |

- La marca de «automática» se guarda **en el puesto**, en sus ajustes, no en el
  perfil. Así cada puesto tiene su propia cámara fija aunque usen el mismo perfil.
- Por defecto, una cámara nueva es **manual**.
- Al actualizar la app, la cámara que hoy esté elegida pasa a ser la automática, si
  el perfil tenía «conectar automáticamente» encendido. Así nadie nota el cambio.

### 3. Conectar, soltar y reintentar

- **Automática:** se conecta al abrir la app. Si se cae, reintenta sola, como hoy.
- **Manual:** se conecta con su botón. Si se cae, también reintenta sola, pero **solo
  hasta que alguien la suelte**.
- **«Soltar»:** desconecta la cámara y deja de reintentar. Es lo que se hace antes de
  llevar una cámara al otro puesto. Si se suelta la automática, no vuelve a conectarse
  sola hasta el próximo arranque o hasta que se conecte a mano.
- **Cámara ocupada:** una Sony por Wi-Fi solo acepta un equipo a la vez. Si el puesto
  2 no logra conectarse, debe decir «La cámara no responde: puede estar apagada o
  conectada en otro puesto. Suéltala allí y vuelve a intentar».

> Sin «Soltar», el puesto 1 seguiría intentando conectarse a la cámara que se llevaron
> al puesto 2. En cuanto el puesto 2 la soltara, el puesto 1 la tomaría solo. «Soltar»
> evita ese tironeo.

### 4. Nombres de archivo

Dos cámaras pueden sacar dos fotos con el mismo nombre (`DSC01234.JPG`). Hay dos
caminos, y **el dueño debe elegir uno** (ver «Preguntas abiertas»):

- **A. Prefijo en la cámara (recomendado).** En el menú de cada Sony se cambian las 3
  primeras letras del nombre de archivo, por ejemplo `AAA`, `BBB`, `CCC` y `DDD`. El
  prefijo viaja con la cámara de un puesto a otro, no hay que configurar nada en la
  app y la selección de Lightroom sigue funcionando.
- **B. Prefijo puesto por la app.** La app agrega el nombre corto de la cámara, por
  ejemplo `A_DSC01234.JPG`. El problema es que hay que poner el mismo prefijo en los
  dos puestos, y los nombres ya no coinciden con los de la tarjeta.

Con cualquiera de los dos caminos, la app guarda en `photoInfo` qué cámara sacó cada
foto y lo muestra en el panel de información. Si aun así llegan dos fotos distintas
con el mismo nombre, se guarda la segunda con `-2` (como hoy) y **avisa una vez**.

### 5. Seguir la sesión en el otro puesto

- El puesto 2 abre la sesión y ve todas las fotos que ya están en su carpeta. Las
  fotos nuevas de las cámaras conectadas en el puesto 2 se suman a esa misma sesión.
- `session.json` v2 y `sync.json` con reloj HLC ya están hechos para que dos equipos
  escriban sin pisarse las elegidas ni las estrellas.
- **Nuevo:** si los dos puestos tienen la misma sesión abierta a la vez, cada uno debe
  ver las fotos que agrega el otro. Para eso la app vigila la carpeta de fotos
  (`QFileSystemWatcher`, más una revisión cada pocos segundos, porque en carpetas de
  red los avisos fallan) y suma lo nuevo sin recargar todo.

### 6. Interfaz

- En la cabecera, una **pastilla por cámara** con su nombre y estado (conectada,
  conectando, sin respuesta), además de un botón «+ Cámara».
- Al tocar una pastilla: **Conectar / Soltar**, «Usar para disparar» y «Conectar sola
  en este puesto».
- **Disparar desde el ordenador** usa la cámara elegida para disparar. Si hay solo
  una, usa esa.
- En Ajustes, la sección «Cámaras» muestra «Mis cámaras»: renombrar, olvidar, elegir
  la automática y ver la IP o el puerto.

## Fases

| Fase | Qué | Cómo se da por hecha |
|---|---|---|
| M1 ✅ | `CameraHub` con varias cámaras y sus límites; `AppController` lo usa. Por ahora sigue habiendo una sola cámara en pantalla. | Pruebas con 3 `MockBackend` a la vez: todas las fotos llegan a la sesión, ninguna se pierde al cambiar de sesión o al cerrar, y se rechaza una segunda USB o una cuarta Wi-Fi. Las pruebas de hoy siguen pasando. |
| M2 ✅ | «Mis cámaras», la cámara automática del puesto, «Soltar» y el paso de los ajustes viejos. | Pruebas: solo la automática arranca sola, una cámara soltada no reintenta, y los ajustes actuales pasan a ser la cámara automática. |
| M3 ✅ | Pastillas en la cabecera, cámara para disparar y sección «Cámaras» en Ajustes. | Funciona con la app en modo demostración con 2 o 3 cámaras simuladas. |
| M4 ✅ | Nombres de archivo (camino A o B), cámara de origen en `photoInfo` y aviso de nombre repetido. | Prueba: dos cámaras simuladas con el mismo nombre de archivo no se pisan, y cada foto muestra su cámara. Hecho en P020–P023 (4-dic-2026): la cámara se anota al llegar, sale en el panel de información, y se avisa una vez por sesión si dos cámaras usan el mismo nombre. |
| M5 | Vigilar la carpeta para ver las fotos del otro puesto. | Prueba: una foto escrita en la carpeta desde fuera aparece en la galería en pocos segundos. |
| M6 | Prueba real en el estudio: a7C por USB, 2 o 3 cámaras por Wi-Fi, y una cámara que pasa del puesto 1 al puesto 2. | Lista de pruebas escrita en `docs/f6/`, con lo que pasó en cada una. |

Cada fase se hace con las pruebas primero, pasa la CI de macOS y Linux, y se revisa
antes de subirla.

## Riesgos

- **USB en Mac:** el sistema (`ptpcamerad`) a veces toma la cámara antes que la app.
  Ya pasa hoy con una cámara, y no empeora con varias.
- **Wi-Fi:** con 3 cámaras mandando RAW a la vez, la red del estudio puede quedarse
  corta. Hay que medirlo en la fase M6. Conviene darle a cada cámara una IP fija en el
  router.
- **Número de serie:** no todas las cámaras lo dan por Wi-Fi. Si no lo da, se usa la
  IP, que tiene que ser fija.
- **Horas de las cámaras:** para que la galería ordene bien, todas las cámaras tienen
  que tener la misma hora.

## Decisiones del dueño (29-nov-2026)

1. **Nombres de archivo:** camino A. El prefijo se pone en el menú de cada cámara, y
   la app no agrega ninguno.
2. **Los dos puestos son Windows.** Esta app se lleva a Windows y las sesiones se
   comparten por Tailscale. El plan está en
   [PLAN-WINDOWS-Y-ESTUDIO.md](PLAN-WINDOWS-Y-ESTUDIO.md), que reemplaza al punto 5
   en lo que toca a compartir la sesión entre puestos.

## Cómo quedó M2 y M3 (29-nov-2026)

- `KnownCameras` (núcleo) guarda «Mis cámaras» en los ajustes del equipo
  (`station/cameras`, `station/autoCamera`). Por ahora el id es el origen (`usb` o
  `wifi:<ip>`), no el número de serie: la cámara Wi-Fi necesita IP fija en el router.
- `CameraDeck` (app) da a la pantalla las pastillas, «+ Cámara», «Soltar», «Usar para
  disparar» y «Conectar sola en este puesto». La principal sigue siendo la de
  `AppController`; las demás se conectan a mano.
- Pastillas en la cabecera de la galería y en Inicio; sección «Mis cámaras» en
  Ajustes › Cámara y conexión.
- Una cámara soltada no vuelve sola al abrir otra sesión; vuelve al conectarla a mano
  o en el próximo arranque si es la automática.
