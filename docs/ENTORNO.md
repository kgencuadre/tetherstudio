# Entorno de la Mac de compilación

Programas de terceros que se usan al empaquetar y no están en el repositorio.

## Zadig (ZIP de Windows)

Autorizado por el usuario el 4-dic-2026 (P044), junto con instalar WinUSB en la cámara
USB de cada puesto.

| | |
|---|---|
| Ruta | `~/Developer/ThirdParty/zadig/zadig-2.9.exe` |
| Origen | https://github.com/pbatard/libwdi/releases/download/v1.5.1/zadig-2.9.exe (release oficial v1.5.1) |
| Tamaño | 5 334 088 bytes (igual al publicado en la release) |
| SHA-256 | `4ecaa95df3da3621486a043aef8b3050b8bafe7c901402871e816229ef82039b` |
| Firma | Authenticode de «Akeo Consulting» (EV, Sectigo Public Code Signing CA EV R36). El hash Authenticode del archivo coincide con el firmado. La validez criptográfica de la firma se comprueba en Windows (Propiedades > Firmas digitales). |
| Licencia | GPL-3.0: se incluye `licenses/GPL-3.0.txt` como `licencias/Zadig-GPL-3.0.txt` |

`packaging/windows/cross-zip.sh` (y por tanto `empaquetar.sh`) lo usa si está en esa ruta; con `TETHERSTUDIO_ZADIG` se puede
indicar otro. La guía para el usuario es `packaging/windows/COMO-INSTALAR-USB.txt`.

## Paquete de Mac (desde macOS 14.4)

Añadido el 5-dic-2026, con permiso del usuario para descargar las fuentes.

| | |
|---|---|
| Qt | Qt oficial 6.12.1 en `~/Qt/6.12.1/macos` (pide macOS 14.4); `TETHERSTUDIO_QT_MACOS` para otro |
| Bibliotecas | `~/Developer/deps-macos14` (`TETHERSTUDIO_DEPS` para otra): fuentes en `src/` con su SHA-256 en `src/sums.txt` (gettext 1.0, libtool 2.6.2, libusb 1.0.30, libexif 0.6.26, libgphoto2 2.5.34) |
| Compilar | `packaging/macos/build-deps.sh` una vez; luego `packaging/macos/make-app.sh` |

`make-app.sh` falla si algún archivo del paquete apunta fuera de él o pide un macOS más
nuevo que 14.4. Las bibliotecas de Homebrew no sirven: piden el macOS de la Mac que compila.
