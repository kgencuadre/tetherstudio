# Componentes de terceros

Reveluz Capture usa estos componentes sin modificarlos. Las bibliotecas LGPL se
enlazan de forma dinámica y van como archivos separados dentro del paquete:
- macOS: `Reveluz Capture.app/Contents/Frameworks` y `Contents/PlugIns/libgphoto2`.
- Linux: `usr/lib` dentro del AppImage.
- Windows: la carpeta de `TetherStudio.exe` y `libgphoto2\camlibs` / `libgphoto2\iolibs`.

Se pueden sustituir por otra versión compatible reemplazando el archivo.

## Bibliotecas

| Componente | Uso | Licencia | Código fuente |
|---|---|---|---|
| libgphoto2 2.5.x y libgphoto2_port (controladores ptp2, usb1, ptpip) | Control de la cámara (PTP) | LGPL-2.1 o posterior | https://github.com/gphoto/libgphoto2 |
| libexif | Lectura de EXIF | LGPL-2.1 o posterior | https://github.com/libexif/libexif |
| libusb 1.0 | Acceso USB | LGPL-2.1 o posterior | https://github.com/libusb/libusb |
| libltdl (GNU libtool) | Carga de los controladores de libgphoto2 | LGPL-2.1 o posterior | https://www.gnu.org/software/libtool/ |
| libintl (GNU gettext) | Mensajes de libgphoto2 | LGPL-2.1 o posterior | https://www.gnu.org/software/gettext/ |
| libjpeg-turbo | JPEG en Qt; en Windows también en libgphoto2 | IJG / BSD-3-Clause / Zlib | https://libjpeg-turbo.org |
| qrcodegen 1.8.0 (Nayuki), copiada en `third_party/qrcodegen` | QR «Conectar un móvil» | MIT | https://github.com/nayuki/QR-Code-generator |
| Qt 6 (Core, Gui, Concurrent, Qml, Quick, Quick Controls 2, Dialogs, Svg y los módulos que estos usan: Network, WebSockets, OpenGL, Sql, Widgets, DBus, Multimedia, Labs; y sus complementos de plataforma, iconos e imágenes) | Interfaz | LGPL-3.0 | https://download.qt.io/official_releases/qt/ |
| Qt HttpServer | Servicio entre puestos y conexión del móvil | GPL-3.0 (compatible con la licencia de Reveluz Capture) | https://download.qt.io/official_releases/qt/ |

Qt lleva además sus propios componentes de terceros; la lista completa está en
https://doc.qt.io/qt-6/licenses-used-in-qt.html.

## Dependencias de Qt y de libgphoto2

Bibliotecas que viajan en el paquete de Windows (carpeta de `TetherStudio.exe`) porque
las necesitan Qt o libgphoto2. El paquete de Mac usa el Qt oficial, que lleva dentro lo
que necesita (ver el enlace de Qt de arriba), y libgphoto2, libexif, libusb, libltdl y
libintl compiladas desde el código fuente con `packaging/macos/build-deps.sh`, para que
funcione desde macOS 14.4.

| Componente | Paquete | Licencia | Código fuente |
|---|---|---|---|
| GLib (libglib) | Windows | LGPL-2.1 o posterior | https://gitlab.gnome.org/GNOME/glib |
| libiconv | Windows | LGPL-2.1 o posterior | https://www.gnu.org/software/libiconv/ |
| graphite2 | Windows | MIT, MPL-2.0, LGPL-2.1+ o GPL-2.0+, a elegir | https://github.com/silnrsi/graphite |
| ICU | Windows | Unicode-3.0 | https://github.com/unicode-org/icu |
| HarfBuzz | Windows | MIT | https://github.com/harfbuzz/harfbuzz |
| FreeType | Windows | FreeType License (FTL) | https://freetype.org |
| PCRE2 (8 y 16 bits) | Windows | BSD-3-Clause | https://github.com/PCRE2Project/pcre2 |
| libpng | Windows | libpng-2.0 | http://www.libpng.org |
| Brotli | Windows | MIT | https://github.com/google/brotli |
| WebP (libwebp, libwebpdemux, libwebpmux, libsharpyuv) | Windows | BSD-3-Clause | https://chromium.googlesource.com/webm/libwebp |
| zstd | Windows | BSD-3-Clause (o GPL-2.0) | https://github.com/facebook/zstd |
| libb2 (BLAKE2) | Windows | CC0-1.0 | https://github.com/BLAKE2/libb2 |
| double-conversion | Windows | BSD-3-Clause | https://github.com/google/double-conversion |
| md4c | Windows | MIT | https://github.com/mity/md4c |
| zlib | Windows | Zlib | https://zlib.net |
| bzip2 | Windows | Licencia de bzip2 (tipo BSD) | https://sourceware.org/bzip2/ |
| libxml2 | Windows | MIT | https://gitlab.gnome.org/GNOME/libxml2 |
| TRE y libsystre | Windows | BSD-2-Clause | https://github.com/laurikari/tre |

## Herramientas incluidas (solo Windows)

| Componente | Uso | Licencia | Código fuente |
|---|---|---|---|
| Zadig 2.9 (`zadig.exe`) | Instalar el controlador WinUSB para usar una cámara por USB. Es un programa aparte: Reveluz Capture no lo enlaza ni lo modifica. | GPL-3.0 (`licencias\Zadig-GPL-3.0.txt`) | https://github.com/pbatard/libwdi |
| Bibliotecas de MinGW-w64 de MSYS2 (libstdc++, libgcc, winpthreads) | Ejecución del programa | GPL-3.0 con la excepción de biblioteca de GCC / MIT y BSD | https://www.msys2.org |

En Windows, cada biblioteca de MSYS2 lleva su licencia en `licencias\`.

## Tipografías

| Componente | Uso | Licencia | Origen |
|---|---|---|---|
| Cormorant Garamond | Títulos | SIL OFL 1.1 (`OFL-CormorantGaramond.txt`) | github.com/google/fonts, `ofl/cormorantgaramond` |
| Inter | Interfaz | SIL OFL 1.1 (`OFL-Inter.txt`) | github.com/google/fonts, `ofl/inter` |

Las fuentes van dentro del ejecutable como recurso, sin cambios y con sus nombres
originales. La OFL permite incluirlas si viajan con su licencia y no se venden por
separado.

## Textos de licencia en el paquete

- macOS: `Reveluz Capture.app/Contents/Resources/licenses/`. Incluye LGPL-2.1, que
  vale para libgphoto2, libexif y libusb; las OFL y la licencia de libjpeg-turbo.
- Linux: `usr/share/doc/tetherstudio/` dentro del AppImage, con los archivos
  `copyright` de Debian de cada biblioteca.
- Windows: carpeta `licencias/` junto a `TetherStudio.exe`, con las licencias de
  cada paquete de MSYS2.
- Los tres paquetes llevan `LGPL-3.0.txt`, la licencia de Qt, y `GPL-3.0.txt`, en la
  que se apoya (copias de `licenses/` en este repositorio).
