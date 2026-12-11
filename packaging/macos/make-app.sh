#!/usr/bin/env bash
# Construye dist/Reveluz Capture.app y dist/ReveluzCapture-<versión>-macos-<arq>.dmg.
#
# Todo lo que la app necesita va dentro del paquete: Qt, libgphoto2 con sus
# controladores (ptp2 para la cámara, usb1 y ptpip para el puerto), libexif,
# libusb y las licencias. libgphoto2 sigue enlazada de forma dinámica (LGPL):
# se puede sustituir cambiando el .dylib dentro de Contents/Frameworks.
#
# Funciona desde macOS 14.4 (el mínimo del Qt oficial): usa el Qt oficial de
# ~/Qt y las bibliotecas de packaging/macos/build-deps.sh, no las de Homebrew,
# que piden el macOS de la Mac que compila.
#
# Uso: packaging/macos/make-app.sh
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="$ROOT/build-release"
DIST="$ROOT/dist"
QT="${TETHERSTUDIO_QT_MACOS:-$HOME/Qt/6.12.1/macos}"
PREFIX="${TETHERSTUDIO_DEPS:-$HOME/Developer/deps-macos14}/prefix"
MIN_MACOS="14.4"
HOMEBREW="${HOMEBREW_PREFIX:-/opt/homebrew}"
# Nada del paquete puede apuntar a estas carpetas.
FUERA="$PREFIX|$QT|$HOMEBREW|/usr/local/"
[ -x "$QT/bin/macdeployqt" ] || { echo "Falta el Qt oficial en $QT" >&2; exit 2; }
[ -f "$PREFIX/lib/pkgconfig/libgphoto2.pc" ] ||
    { echo "Faltan las bibliotecas: ejecuta packaging/macos/build-deps.sh" >&2; exit 2; }
export PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"
export PKG_CONFIG_PATH=""

echo "== Compilación Release con paquete"
rm -f "$BUILD/CMakeCache.txt"   # que no quede el Qt de Homebrew de antes
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH="$QT;$PREFIX" -DCMAKE_OSX_DEPLOYMENT_TARGET="$MIN_MACOS" \
      -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" -DTETHERSTUDIO_BUNDLE=ON \
      -DTETHERSTUDIO_DEV=OFF >/dev/null
cmake --build "$BUILD" --target tetherstudio

VERSION="$(/usr/libexec/PlistBuddy -c 'Print CFBundleShortVersionString' "$BUILD/Info.plist")"
ARCH="$(uname -m)"
APP="$DIST/Reveluz Capture.app"
rm -rf "$DIST"
mkdir -p "$DIST"
cp -R "$BUILD/bin/ReveluzCapture.app" "$APP"

echo "== Controladores de libgphoto2"
CAMLIBS="$(pkg-config --variable=driverdir libgphoto2)"
IOLIBS="$(pkg-config --variable=driverdir libgphoto2_port)"
DRIVERS="$APP/Contents/PlugIns/libgphoto2"
mkdir -p "$DRIVERS/camlibs" "$DRIVERS/iolibs"
# Solo lo que usa Reveluz Capture: PTP (Sony y demás) por USB y, para la F5, por red.
cp "$CAMLIBS/ptp2.so" "$DRIVERS/camlibs/"
cp "$IOLIBS/usb1.so" "$IOLIBS/ptpip.so" "$DRIVERS/iolibs/"
chmod u+w "$DRIVERS"/*/*.so

echo "== Qt y bibliotecas (macdeployqt)"
EXTRA=()
for so in "$DRIVERS"/*/*.so; do EXTRA+=("-executable=$so"); done
"$QT/bin/macdeployqt" "$APP" -libpath="$PREFIX/lib" -qmldir="$ROOT/src/app/qml" -always-overwrite "${EXTRA[@]}"

echo "== Fuera estilos de Qt que no se usan (la app usa Basic con su propio diseño)"
QML="$APP/Contents/Resources/qml/QtQuick/Controls"
for style in FluentWinUI3 Fusion Imagine Material Universal iOS macOS designer; do
    rm -rf "${QML:?}/$style"
done
for fw in FluentWinUI3 FluentWinUI3StyleImpl Fusion FusionStyleImpl IOS IOSStyleImpl Imagine \
          ImagineStyleImpl MacOSStyleImpl Material MaterialStyleImpl Universal \
          UniversalStyleImpl; do
    rm -rf "$APP/Contents/Frameworks/QtQuickControls2$fw.framework"
done

# Estilo nativo de Qt: todas las pantallas importan QtQuick.Controls.Basic y el
# del Qt oficial arrastra los estilos macOS y Fusion, que ya no van.
for fw in QtQuickControls2Native QtQuickNativeStyle QtQuickControls2Macos; do
    rm -rf "$APP/Contents/Frameworks/$fw.framework"
done
rm -rf "$APP/Contents/Resources/qml/QtQuick/NativeStyle"
rm -f "$APP"/Contents/PlugIns/quick/libqtquickcontrols2nativestyleplugin.dylib \
      "$APP"/Contents/PlugIns/quick/libqtquicknativestyleplugin.dylib
# Bases de datos: solo SQLite; las demás piden bibliotecas que no van en el paquete.
find "$APP/Contents/PlugIns/sqldrivers" -name '*.dylib' ! -name 'libqsqlite.dylib' -delete

echo "== Fuera complementos sin sus bibliotecas y rutas hacia fuera"
# macdeployqt copia complementos de módulos que la app no usa (PDF, teclado
# virtual, 3D…) sin sus frameworks. Con la ruta a Homebrew en el ejecutable, en
# una Mac con Qt instalado los completaban desde fuera y cargaban un segundo Qt.
missing_dep() {
    local dep
    for dep in $(otool -L "$1" | tail -n +2 | awk '{print $1}' | grep '^@rpath/' || true); do
        [ -e "$APP/Contents/Frameworks/${dep#@rpath/}" ] || return 0
    done
    return 1
}
while IFS= read -r -d '' plugin; do
    [ -e "$plugin" ] || continue  # enlace a uno ya borrado
    if missing_dep "$plugin"; then rm -f "$plugin"; fi
done < <(find "$APP/Contents/PlugIns" "$APP/Contents/Resources/qml" -name '*.dylib' -print0)
# Enlaces que apuntaban a lo borrado.
find "$APP/Contents" -type l ! -exec test -e {} \; -delete
EXE="$APP/Contents/MacOS/ReveluzCapture"
for rpath in $(otool -l "$EXE" | awk '/LC_RPATH/{r=1} r && $1=="path"{print $2; r=0}' | grep -E "^($FUERA)" || true); do
    install_name_tool -delete_rpath "$rpath" "$EXE"
done

echo "== Licencias"
LIC="$APP/Contents/Resources/licenses"
mkdir -p "$LIC"
cp "$ROOT/THIRD_PARTY.md" "$LIC/"
cp "$ROOT"/assets/fonts/OFL-*.txt "$LIC/"
# Qt: la LGPL-3.0 se apoya en la GPL-3.0 y pide entregar las dos.
cp "$ROOT"/licenses/LGPL-3.0.txt "$ROOT"/licenses/GPL-3.0.txt "$LIC/"
WORK="$PREFIX/../work"   # fuentes que dejó build-deps.sh
cp "$WORK"/libgphoto2-*/COPYING "$LIC/LGPL-2.1-libgphoto2.txt"
cp "$WORK"/libexif-*/COPYING "$LIC/LGPL-2.1-libexif.txt"
cp "$WORK"/libusb-*/COPYING "$LIC/LGPL-2.1-libusb.txt"
cp "$WORK"/libtool-*/libltdl/COPYING.LIB "$LIC/LGPL-2.1-libltdl.txt"
cp "$WORK"/gettext-*/gettext-runtime/intl/COPYING.LIB "$LIC/LGPL-2.1-libintl.txt"
cp "$ROOT/licenses/libjpeg-turbo-LICENSE.md" "$LIC/"

echo "== Traducciones de libgphoto2"
"$ROOT/packaging/copy-gphoto2-locale.sh" "$PREFIX/share/locale" "$APP/Contents/Resources/locale"

echo "== Firma ad hoc (necesaria en Apple Silicon tras cambiar las bibliotecas)"
codesign --force --deep --sign - "$APP"

echo "== Comprobación: nada debe apuntar fuera del paquete"
BAD=0
# Solo binarios: ejecutables, .dylib, .so y el binario de cada framework.
while IFS= read -r -d '' f; do
    if [[ "$f" == *.dylib || "$f" == *.so || -x "$f" ]] && file -b "$f" | grep -q '^Mach-O'; then
        # La primera línea tras el nombre es el id propio de una biblioteca: no cuenta.
        ID="$(otool -D "$f" | tail -n +2)"
        DEPS="$(otool -L "$f" | tail -n +2 | awk '{print $1}' | grep -vxF "${ID:-none}" || true)"
        if echo "$DEPS" | grep -E "^($FUERA)" >/dev/null; then
            echo "  depende de fuera: $f"
            echo "$DEPS" | grep -E "^($FUERA)"
            BAD=1
        fi
        if missing_dep "$f"; then
            echo "  le falta una biblioteca: $f"
            BAD=1
        fi
        if otool -l "$f" | grep -A2 LC_RPATH | grep -E "path ($FUERA)" >/dev/null &&
           [ "$f" = "$EXE" ]; then
            echo "  busca bibliotecas fuera del paquete: $f"
            BAD=1
        fi
        # Ninguna pieza puede pedir un macOS más nuevo que el mínimo.
        for minos in $(vtool -show-build "$f" 2>/dev/null | awk '/minos/{print $2}'); do
            if [ "$(printf '%s\n%s\n' "$minos" "$MIN_MACOS" | sort -V | tail -1)" != "$MIN_MACOS" ]; then
                echo "  pide macOS $minos: $f"
                BAD=1
            fi
        done
        # Lo compilado por nosotros no puede usar funciones del sistema más nuevas que el
        # mínimo (quedan «weak» y saltan a la dirección 0). Qt las protege por su cuenta.
        propio=1
        [[ "$f" == *.framework/* ]] && propio=0
        [[ "$f" == */PlugIns/* && "$f" != */PlugIns/libgphoto2/* ]] && propio=0
        if [ "$propio" = 1 ] && nm -m "$f" 2>/dev/null | grep 'undefined.*weak external' | grep -v 'libc++' >/dev/null; then
            echo "  usa funciones que no hay en macOS $MIN_MACOS: $f"
            nm -m "$f" | grep 'undefined.*weak external' | grep -v 'libc++'
            BAD=1
        fi
    fi
done < <(find "$APP" -type f ! -name "*.qml" ! -name "*.qmltypes" ! -name "qmldir" ! -name "*.png" ! -name "*.plist" -print0)
[ "$BAD" = 0 ] || { echo "ERROR: el paquete depende de algo de fuera o pide un macOS más nuevo"; exit 3; }
codesign --verify --deep --strict "$APP"
echo "  correcto"

echo "== Imagen de disco"
DMG="$DIST/ReveluzCapture-$VERSION-macos-$ARCH.dmg"
STAGE="$DIST/dmg"
mkdir -p "$STAGE"
cp -R "$APP" "$STAGE/"
ln -s /Applications "$STAGE/Aplicaciones"
hdiutil create -quiet -volname "Reveluz Capture $VERSION" -srcfolder "$STAGE" -ov -format UDZO "$DMG" >/dev/null
rm -rf "$STAGE"
du -sh "$APP" "$DMG"
echo "Listo: $DMG"
