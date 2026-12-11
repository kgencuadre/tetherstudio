#!/usr/bin/env bash
# Construye dist/ReveluzCapture-<versión>-win64.zip. Se ejecuta en MSYS2 (UCRT64)
# con Qt 6, libgphoto2, libexif, cmake, ninja y pkgconf de MSYS2 (ver la CI).
#
# Todo va en una carpeta junto a TetherStudio.exe: Qt, libgphoto2 con sus
# controladores en libgphoto2/camlibs y libgphoto2/iolibs (la app los encuentra
# sola, GphotoBackend::useBundledDrivers), las bibliotecas de MinGW y las licencias.
# libgphoto2 sigue siendo un .dll aparte (LGPL): se puede sustituir.
#
# Con TETHERSTUDIO_ZADIG=<ruta de zadig.exe> y TETHERSTUDIO_GPL3=<texto de la GPL-3>
# se incluye Zadig para instalar WinUSB (la CI lo descarga y comprueba su firma).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="$ROOT/build-windows"
DIST="$ROOT/dist"
APP="$DIST/ReveluzCapture"
PREFIX="${MINGW_PREFIX:-/ucrt64}"

echo "== Compilación Release"
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DTETHERSTUDIO_DEV=OFF
cmake --build "$BUILD" --target tetherstudio tetherstudio-probe
VERSION="$(sed -n 's/^project(TetherStudio VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"

rm -rf "$APP"
mkdir -p "$APP"
cp "$BUILD/bin/TetherStudio.exe" "$BUILD/bin/tetherstudio-probe.exe" "$APP/"
cp "$ROOT/packaging/windows/qt.conf" "$APP/"

echo "== Controladores de libgphoto2"
# Solo lo que usa Reveluz Capture: PTP (Sony y demás) por USB y por red.
pick() {  # pick <carpeta> <nombre>: el módulo, sea .dll o .so
    for ext in dll so; do
        if [ -f "$1/$2.$ext" ]; then echo "$1/$2.$ext"; return; fi
    done
    echo "No está el controlador $2 en $1. Hay:" >&2
    ls "$1" >&2
    exit 1
}
CAMLIBS="$(cygpath -u "$(pkg-config --variable=driverdir libgphoto2)")"
IOLIBS="$(cygpath -u "$(pkg-config --variable=driverdir libgphoto2_port)")"
mkdir -p "$APP/libgphoto2/camlibs" "$APP/libgphoto2/iolibs"
cp "$(pick "$CAMLIBS" ptp2)" "$APP/libgphoto2/camlibs/"
cp "$(pick "$IOLIBS" usb1)" "$(pick "$IOLIBS" ptpip)" "$APP/libgphoto2/iolibs/"

echo "== Qt (windeployqt)"
WINDEPLOYQT="$(command -v windeployqt6 || command -v windeployqt || echo "$PREFIX/share/qt6/bin/windeployqt.exe")"
"$WINDEPLOYQT" --release --qmldir "$ROOT/src/app/qml" --no-translations --no-system-d3d-compiler \
    --no-opengl-sw "$APP/TetherStudio.exe"

echo "== Fuera estilos de Qt que no se usan (la app usa Basic con su propio diseño)"
for style in FluentWinUI3 Fusion Imagine Material Universal Windows; do
    rm -rf "$APP/qml/QtQuick/Controls/${style:?}"
done

echo "== Bibliotecas de MSYS2 que faltan (las de Qt, libgphoto2 y sus controladores)"
# Se repite hasta que no aparezca ninguna nueva: cada .dll copiado trae las suyas.
while :; do
    added=0
    while IFS= read -r dll; do
        name="$(basename "$dll")"
        [ -f "$APP/$name" ] && continue
        cp "$dll" "$APP/"
        echo "   $name"
        added=1
    done < <(find "$APP" -iname '*.dll' -o -iname '*.exe' | while IFS= read -r f; do
                 ldd "$f" 2>/dev/null | awk '{print $3}' | grep -i "^$PREFIX/" || true
             done | sort -u)
    [ "$added" = 0 ] && break
done

echo "== Licencias y ayuda de USB"
LIC="$APP/licencias"
mkdir -p "$LIC"
cp "$ROOT/THIRD_PARTY.md" "$ROOT"/assets/fonts/OFL-*.txt "$LIC/"
cp "$ROOT"/licenses/LGPL-3.0.txt "$ROOT"/licenses/GPL-3.0.txt "$LIC/"
for pkg in libgphoto2 libexif libusb libtool gettext-runtime libjpeg-turbo qt6-base \
           qt6-declarative qt6-svg qt6-imageformats gcc-libs; do
    src="$PREFIX/share/licenses/$pkg"
    [ -d "$src" ] && cp -r "$src" "$LIC/$pkg"
done
cp "$ROOT/packaging/windows/COMO-INSTALAR-USB.txt" "$APP/"
"$ROOT/packaging/copy-gphoto2-locale.sh" "$PREFIX/share/locale" "$APP/locale"
if [ -n "${TETHERSTUDIO_ZADIG:-}" ]; then
    cp "$TETHERSTUDIO_ZADIG" "$APP/zadig.exe"
    cp "${TETHERSTUDIO_GPL3:?Falta el texto de la GPL-3 para Zadig}" "$LIC/Zadig-GPL-3.0.txt"
else
    echo "   (sin Zadig: no se definió TETHERSTUDIO_ZADIG)"
fi

echo "== ZIP"
# MIG-01: la 0.6.x solo ve ZIP que terminan en -win64.zip y busca TetherStudio.exe dentro.
ZIP="$DIST/ReveluzCapture-$VERSION-win64.zip"
rm -f "$ZIP"
(cd "$DIST" && 7z a -tzip -mx=7 "$(basename "$ZIP")" ReveluzCapture >/dev/null)
echo "Listo: $ZIP"
