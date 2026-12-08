# Fase 4: paquetes

**Fecha:** 28-nov-2026 · **Puerta F4:**
- macOS: ✅ el paquete funciona solo y conecta con la a7C.
- Linux: ⏳ preparado, pero sin construir: hace falta CI o una máquina Linux.

## macOS

```bash
packaging/macos/make-app.sh      # → dist/TetherStudio.app y dist/TetherStudio-0.1.0-macos-arm64.dmg
```

| Paso | Qué hace |
|---|---|
| Compilación | Release con `-DTETHERSTUDIO_BUNDLE=ON`: `.app` con `Info.plist`, icono y versión |
| Controladores | Copia `ptp2.so` (cámara), `usb1.so` y `ptpip.so` (puertos) en `Contents/PlugIns/libgphoto2/{camlibs,iolibs}` |
| Dependencias | `macdeployqt` con `-qmldir` y `-executable` para cada controlador: Qt, libgphoto2, libexif, libusb, libltdl y libintl van a `Contents/Frameworks` con rutas `@loader_path` |
| Recorte | Quita 8 estilos de Qt que no se usan: −25 MB |
| Licencias | `Contents/Resources/licenses`: THIRD_PARTY.md, LGPL-2.1, las OFL y libjpeg-turbo |
| Firma | Ad hoc (`codesign -s -`), que Apple Silicon exige tras tocar las bibliotecas |
| Comprobación | El script falla si algún binario apunta a Homebrew o a `/usr/local` |
| DMG | Con un acceso a Aplicaciones |

En el arranque, `GphotoBackend::useBundledDrivers()` fija `CAMLIBS` e `IOLIBS` a la
carpeta del paquete antes de la primera llamada a libgphoto2. El registro dice cuántos
modelos reconoce: si dijera «0 modelos», el paquete estaría roto.

### Verificación

| Prueba | Resultado |
|---|---|
| Dependencias de todos los binarios | Ninguna fuera del paquete (comprobación del script) |
| Bibliotecas cargadas por la app en marcha (`lsof`) | 51 del paquete, 0 de Homebrew; el resto, del sistema |
| Controladores | «2.467 modelos · 5 puertos», leídos del paquete |
| a7C con la app empaquetada | Conectada; `ptp2.so` y `usb1.so` cargados desde el `.app`; 3 de 3 fotos (DSC09247–49), sesión correcta |
| Tamaño | `.app` 113 MB · DMG 51 MB |
| `ctest` | 21 de 21 |

**Limitación de la prueba:** se hizo en este Mac, que tiene Homebrew. El paquete no lo
usa (comprobado con `lsof`), pero falta probarlo en un Mac sin Homebrew.

Libgphoto2 de Homebrew busca sus traducciones (`.mo`) en la ruta de Homebrew. En otro
Mac no las encuentra y sus mensajes internos salen en inglés. No afecta: la app
traduce los códigos de error por su cuenta.

### Sin hacer en macOS
- **Firma con Developer ID y notarización.** Sin ellas, en otro Mac la primera vez hay
  que abrirla con clic derecho → Abrir. Hace falta una cuenta de Apple Developer.
- **Binario universal (Intel + Apple Silicon).** Homebrew solo trae arm64. Haría falta
  compilar Qt y libgphoto2 para las dos arquitecturas, o un segundo paquete hecho en un
  Mac Intel.

## Linux

```bash
packaging/linux/make-appimage.sh   # → dist/TetherStudio-0.1.0-x86_64.AppImage + 60-tetherstudio.rules
```

- **AppImage.** Se construye con linuxdeploy y su plugin de Qt. Los controladores van en
  `usr/lib/libgphoto2-drivers`, y la app los encuentra con la misma función que en macOS.
- **Regla udev** (`packaging/linux/60-tetherstudio.rules`). Da acceso sin root a cámaras
  PTP (clase 06/01/01) y a los tres modelos Sony probados (`uaccess`). Un AppImage no
  puede instalarla solo: va al lado, con las instrucciones en el propio archivo.
- **Aviso en la app.** En Linux, el mensaje de «cámara ocupada» menciona la regla.
- **Escritorio.** `tetherstudio.desktop` y un icono de 512 px.

**Sin construir ni probar.** En este Mac no hay Docker. Se construirá en CI.

## CI

`.github/workflows/ci.yml`: compila, prueba y empaqueta en `macos-14` y `ubuntu-24.04`
con Qt 6.8. Los paquetes quedan como artefactos. Empezará a funcionar cuando el
proyecto esté en GitHub. Esa decisión es tuya: aún no se ha subido nada.

## Icono

`tools/tetherstudio-icon` dibuja un iris dorado sobre negro cálido con QPainter, sin
imágenes de fuera ni marcas de terceros. Genera el `.iconset`/`.icns` de macOS y el PNG
de Linux.

## Licencias

[THIRD_PARTY.md](../../THIRD_PARTY.md) recoge todo lo que va dentro del paquete:
libgphoto2, libexif, libusb, libltdl, libintl, libjpeg-turbo, Qt y sus dependencias, y
las tipografías.

**Falta el texto de LGPL-3.0 (Qt).** No está en este Mac y descargarlo de gnu.org
necesita tu permiso.
