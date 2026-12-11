# Reveluz Capture

**Tethering para estudios fotográficos.** Las fotos pasan de la cámara a la pantalla
mientras disparas, por USB o por Wi-Fi, y la clienta puede elegir las suyas en el momento.

Aplicación de escritorio para **macOS, Windows y Linux**, escrita en C++23 y Qt 6 sobre
[libgphoto2](https://github.com/gphoto/libgphoto2). Software libre bajo **GPL-3.0**.

**[⬇ Descargar la última versión](https://github.com/kgencuadre/tetherstudio/releases/latest)**

![Pantalla de inicio](docs/capturas/inicio.png)

## Contenido

- [Qué hace](#qué-hace)
- [Cámaras compatibles](#cámaras-compatibles)
- [Instalación](#instalación)
- [Primeros pasos](#primeros-pasos)
- [Atajos de teclado](#atajos-de-teclado)
- [Dónde se guardan las fotos](#dónde-se-guardan-las-fotos)
- [Estado y limitaciones](#estado-y-limitaciones)
- [Compilar desde el código](#compilar-desde-el-código)
- [Licencia](#licencia)

## Qué hace

### Captura desde la cámara

- Conexión por **USB** o **Wi-Fi** (PTP/IP).
- Búsqueda de cámaras en la red, conexión por dirección IP y cámaras recordadas.
- Varias cámaras a la vez, con filtro por cámara en la galería.
- Si se corta la conexión, al volver recupera las fotos que faltan.
- Avisos de saltos en la numeración, batería y tarjeta.
- Se puede abrir una sesión sin cámara, y hay un modo **Prueba** con fotos de ejemplo.

### Inicio y sesiones

- Mosaico animado con fotos de sesiones anteriores (movimiento y separación configurables).
- Sesión nueva con nombre de la clienta, tipo de sesión, paquete, abono y maquillaje.
- Sesiones anteriores, con las importantes fijadas con una estrella.

### Galería

![Galería en modo Selección](docs/capturas/seleccion.png)

- Dos módulos: **Sesión** (disparar) y **Selección** (elegir).
- Hoja de contactos con tamaño de miniatura ajustable.
- Modo **Última**: sigue siempre la foto recién llegada.
- Marcar como elegida y puntuar de 1 a 5 estrellas, también en varias fotos a la vez.
- Filtros por elegidas y por número exacto de estrellas, con su contador.
- Comparar de 2 a 4 fotos lado a lado.
- Panel con los datos EXIF.
- Deshacer (hasta 50 pasos). Lo borrado va a la papelera del sistema.

### Visor

![Visor de fotos](docs/capturas/visor.png)

- En ventana o a pantalla completa, con zoom hasta 12×.
- Tira de miniaturas; se puede elegir, puntuar y borrar sin salir.
- **Visor para la clienta** en una segunda pantalla.

### Trabajo con la clienta

- **Modo cliente con PIN**: bloquea la app para que la clienta solo vea y elija.
  El bloqueo se mantiene aunque se reinicie la app.
- **Paquetes y precios**: tramos por cantidad de fotos, abonos, maquillaje y tipos de
  sesión. La galería cuenta las fotos elegidas, y puedes decidir si la clienta ve los precios.

### Entrega y exportación

- Lista de nombres de las fotos elegidas para **Lightroom** o **Capture One** (RAW o JPG,
  separados por comas o por línea): copiar, guardar en `.txt`, enviar por correo o por Taildrop.
- Exportar la foto actual.

### Personalización

- Perfiles de estudio con color, tipografías, imagen de marca e icono.
- Cambio rápido de perfil, e importación y exportación (`.tetherprofile`).

### Estudio con varios puestos

Varios ordenadores del estudio conectados por [Tailscale](https://tailscale.com):

- Nombre y color para cada puesto, protegidos con una clave de estudio.
- Abrir sesiones de otro puesto y mantener una copia al día.
- Juntar las elegidas y las estrellas marcadas en puestos distintos.
- Pasar una sesión a otro puesto y avisos de hora de cámara o de versión nueva.

El servicio escucha solo en la dirección de Tailscale (puerto 8481) y exige la clave.

La app también muestra un código QR para conectar un móvil con **Selección**, la
aplicación Android del proyecto (no está incluida en este repositorio).

## Cámaras compatibles

Pensada para cámaras **Sony Alpha**. Probada con:

| Cámara | USB | Wi-Fi |
|---|---|---|
| a7C (ILCE-7C) | ✔ | ✔ |
| a7R IV (ILCE-7RM4 / 7RM4A) | ✔ | |

Otros modelos que libgphoto2 maneje en modo «PC Remote» pueden funcionar, pero no se
han probado. Si pruebas uno, [cuéntalo en una incidencia](https://github.com/kgencuadre/tetherstudio/issues).

## Instalación

Los paquetes están en [Releases](https://github.com/kgencuadre/tetherstudio/releases).

### macOS (Apple Silicon, macOS 14.4 o posterior)

1. Abre el `.dmg` y arrastra **Reveluz Capture** a Aplicaciones.
2. La app no está notarizada por Apple, así que la primera vez macOS la bloquea. Ve a
   **Ajustes del Sistema → Privacidad y seguridad** y pulsa **Abrir igualmente**.

### Windows (64 bits)

1. Descomprime el ZIP y abre `TetherStudio.exe`.
2. La app no está firmada: si aparece SmartScreen, pulsa **Más información → Ejecutar de todas formas**.
3. **Solo para USB:** cada cámara necesita una vez el controlador WinUSB, que se instala con
   el `zadig.exe` incluido. Sigue [estas instrucciones](packaging/windows/COMO-INSTALAR-USB.txt).
   Mientras use WinUSB, los programas de Sony no verán esa cámara por USB en ese PC.
   Por Wi-Fi no hace falta nada.

### Linux (x86_64)

**AppImage** (si la versión lo incluye):

```bash
chmod +x ReveluzCapture-*-x86_64.AppImage
```

```bash
./ReveluzCapture-*-x86_64.AppImage
```

Para usar la cámara por USB sin ser administrador, instala la regla
`60-tetherstudio.rules` que acompaña al AppImage:

```bash
sudo cp 60-tetherstudio.rules /etc/udev/rules.d/
```

```bash
sudo udevadm control --reload && sudo udevadm trigger
```

**Desde el código**, con un script que instala las dependencias, compila e instala
(Ubuntu/Debian, Fedora o Arch):

```bash
git clone https://github.com/kgencuadre/tetherstudio.git
```

```bash
bash tetherstudio/packaging/linux/instalar-linux.sh
```

## Primeros pasos

1. En la cámara, activa el modo **«PC Remote»** (por USB o por Wi-Fi).
2. Configura el tamaño de guardado en el PC en **2M** y el destino en **PC+tarjeta**:
   las fotos llegan rápido y el RAW queda en la tarjeta.
3. Abre Reveluz Capture y comprueba que la cámara aparece como conectada.
4. Escribe el nombre de la clienta, pulsa **Iniciar** y dispara.

## Atajos de teclado

En macOS, `Ctrl` es `Cmd`.

| Tecla | Acción |
|---|---|
| Flechas, `Inicio`, `Fin` | Moverse entre fotos |
| `Espacio` | Abrir el visor |
| `Intro` | Marcar como elegida |
| `1` – `5` | Estrellas |
| `Supr` / `Retroceso` | Borrar (va a la papelera) |
| `M` | Cambiar entre Sesión y Selección |
| `U` | Seguir la última foto |
| `I` | Información EXIF |
| `L` | Bloquear (modo cliente) |
| `E` | Ver solo las elegidas |
| `0` | Ver todas |
| `Ctrl` + `1` – `5` | Filtrar por estrellas |
| `Ctrl` + `A` | Seleccionar todo |
| `Ctrl` + `+` / `-` | Tamaño de las miniaturas |
| `Ctrl` + `Z` | Deshacer |
| `Ctrl` + `E` | Exportar la foto actual |

## Dónde se guardan las fotos

En la carpeta **Imágenes/TetherStudio**, una carpeta por sesión. Las elecciones, las
estrellas y los datos de la sesión van en `session.json`, junto a las fotos. No hay base
de datos ni nube.

## Estado y limitaciones

Versión **1.1.1**. El proyecto está en desarrollo activo.

- La actualización automática no está terminada: las versiones nuevas se descargan a mano.
- En el visor, deslizar con el dedo todavía no cambia de foto.
- Varias cámaras reales a la vez: implementado, falta probarlo en el estudio.
- Windows: probado en uso básico; el rendimiento no está medido.
- Linux: es la plataforma menos probada.
- La interfaz está solo en español.

## Compilar desde el código

Necesitas CMake 3.25+, un compilador con C++23 (GCC 13+, Clang o MinGW), Qt 6.12+
(incluidos Qt HttpServer y Qt WebSockets), libgphoto2 2.5.27+ y libexif.

```bash
cmake -S . -B build
```

```bash
cmake --build build
```

```bash
ctest --test-dir build --output-on-failure
```

En macOS con Homebrew añade `-DCMAKE_PREFIX_PATH=/opt/homebrew` al primer comando.

Para probar sin cámara:

```bash
./build/bin/tetherstudio --source mock
```

### Estructura

| Carpeta | Contenido |
|---|---|
| `src/core` | Cámara, sesiones, red y lógica, sin interfaz |
| `src/app` | Aplicación y pantallas en Qt Quick |
| `tools` | Utilidades de diagnóstico (`probe`, `discover`, `demo`, `icon`) |
| `tests` | Pruebas con Qt Test |
| `packaging` | Paquetes de macOS, Windows y Linux |
| `docs` | Especificación, decisiones y [plan de trabajo](docs/PLAN/00_LEEME_PRIMERO.md) |

### Contribuir

Las incidencias y los cambios son bienvenidos. Antes de tocar el código de cámara lee la
[política de sala limpia](docs/CLEAN-ROOM.md): Reveluz Capture es una implementación
independiente y no se aceptan aportes basados en el SDK ni en las apps de Sony.

## Licencia

Reveluz Capture se distribuye bajo la [GNU GPL versión 3](LICENSE). Las bibliotecas y
tipografías de terceros mantienen sus licencias: ver [THIRD_PARTY.md](THIRD_PARTY.md).

Reveluz Capture no está afiliado a Sony ni respaldado por Sony. «Sony» y «Alpha» son marcas
de sus propietarios y se mencionan solo para describir la compatibilidad.
