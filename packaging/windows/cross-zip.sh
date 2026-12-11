#!/usr/bin/env bash
# Construye dist-windows/ReveluzCapture-<versión>-win64.zip DESDE macOS (o Linux),
# sin Windows: compilación cruzada con MinGW-w64 y los paquetes de MSYS2 UCRT64.
#
# Variables (con valores por defecto para la Mac del estudio):
#   TETHERSTUDIO_WIN_SYSROOT  carpeta con ucrt64/ (paquetes de MSYS2 ya abiertos)
#   TETHERSTUDIO_MINGW_BIN    carpeta con x86_64-w64-mingw32-gcc
#   TETHERSTUDIO_QT_HOST      Qt de este equipo (misma versión mayor y menor)
#   TETHERSTUDIO_ZADIG        zadig.exe para incluir (por defecto, el de docs/ENTORNO.md si está)
#   TETHERSTUDIO_GPL3         texto de la GPL-3 que acompaña a Zadig (si se incluye)
#
# El resultado es la misma carpeta que arma make-zip.sh en MSYS2: TetherStudio.exe,
# Qt, libgphoto2 con sus controladores en libgphoto2/ y las licencias.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
export TETHERSTUDIO_WIN_SYSROOT="${TETHERSTUDIO_WIN_SYSROOT:-$ROOT/../work/msys2-ucrt64/sysroot}"
export TETHERSTUDIO_MINGW_BIN="${TETHERSTUDIO_MINGW_BIN:-$(dirname "$(command -v x86_64-w64-mingw32-gcc || echo /opt/homebrew/Cellar/mingw-w64/14.0.0_3/bin/x)")}"
export TETHERSTUDIO_QT_HOST="${TETHERSTUDIO_QT_HOST:-/opt/homebrew/opt/qt}"
# Zadig autorizado (P044, ver docs/ENTORNO.md): si está en su sitio, entra en el ZIP.
ZADIG_POR_DEFECTO="$HOME/Developer/ThirdParty/zadig/zadig-2.9.exe"
if [ -z "${TETHERSTUDIO_ZADIG:-}" ] && [ -f "$ZADIG_POR_DEFECTO" ]; then
    TETHERSTUDIO_ZADIG="$ZADIG_POR_DEFECTO"
    TETHERSTUDIO_GPL3="${TETHERSTUDIO_GPL3:-$ROOT/licenses/GPL-3.0.txt}"
fi
PREFIX="$TETHERSTUDIO_WIN_SYSROOT/ucrt64"
BUILD="$ROOT/build-wincross"
DIST="$ROOT/dist-windows"
APP="$DIST/ReveluzCapture"
OBJDUMP="$TETHERSTUDIO_MINGW_BIN/x86_64-w64-mingw32-objdump"

[ -d "$PREFIX/lib/cmake/Qt6" ] || { echo "No están los paquetes de MSYS2 en $PREFIX" >&2; exit 1; }

echo "== Icono (con la herramienta de esta Mac)"
cmake --build "$ROOT/build" --target tetherstudio-icon >/dev/null
"$ROOT/build/bin/tetherstudio-icon" "$BUILD/icon" >/dev/null

echo "== Compilación cruzada (Release)"
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DTETHERSTUDIO_WIN_ICON_DIR="$BUILD/icon" \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/packaging/windows/mingw-cross.cmake" \
    -DQT_NO_PACKAGE_VERSION_INCOMPATIBLE_WARNING=TRUE -DTETHERSTUDIO_DEV=OFF >/dev/null
cmake --build "$BUILD" --target tetherstudio tetherstudio-probe
VERSION="$(sed -n 's/^project(TetherStudio VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"

rm -rf "$DIST"
mkdir -p "$APP"
cp "$BUILD/bin/TetherStudio.exe" "$BUILD/bin/tetherstudio-probe.exe" "$APP/"
# Sin qt.conf, el Qt de MSYS2 busca sus módulos en ..\share\qt6\ y la ventana no abre.
cp "$ROOT/packaging/windows/qt.conf" "$APP/"

echo "== Controladores de libgphoto2 (PTP por USB y por Wi-Fi)"
mkdir -p "$APP/libgphoto2/camlibs" "$APP/libgphoto2/iolibs"
cp "$PREFIX"/lib/libgphoto2/*/ptp2.dll "$APP/libgphoto2/camlibs/"
cp "$PREFIX"/lib/libgphoto2_port/*/{usb1,ptpip}.dll "$APP/libgphoto2/iolibs/"

echo "== Complementos y módulos QML de Qt"
PLUGINS="$PREFIX/share/qt6/plugins"
mkdir -p "$APP/platforms" "$APP/imageformats" "$APP/iconengines"
cp "$PLUGINS/platforms/qwindows.dll" "$APP/platforms/"
for f in qjpeg qwebp qsvg qgif qico; do
    [ -f "$PLUGINS/imageformats/$f.dll" ] && cp "$PLUGINS/imageformats/$f.dll" "$APP/imageformats/"
done
cp "$PLUGINS/iconengines/qsvgicon.dll" "$APP/iconengines/"
mkdir -p "$APP/qml"
# Los que pide la app (comprobado con qmlimportscanner): QtQuick y los suyos, QML, y
# Qt.labs.folderlistmodel para el cuadro de elegir carpeta.
for module in QtQml QtQuick QtCore QML; do
    cp -R "$PREFIX/share/qt6/qml/$module" "$APP/qml/"
done
mkdir -p "$APP/qml/Qt/labs"
cp -R "$PREFIX/share/qt6/qml/Qt/labs/folderlistmodel" "$APP/qml/Qt/labs/"
# La app usa el estilo Basic con su propio diseño: fuera los demás.
for style in FluentWinUI3 Fusion Imagine Material Universal Windows designer; do
    rm -rf "$APP/qml/QtQuick/Controls/${style:?}"
done
# Lo que solo sirve para programar: fuera.
find "$APP/qml" \( -name '*.qmltypes' -o -name '*.dll.a' -o -name '*.prl' \) -delete

echo "== Bibliotecas de MSYS2 que hacen falta"
python3 -I "$ROOT/packaging/windows/collect-dlls.py" "$APP" "$PREFIX/bin" "$OBJDUMP"

echo "== Licencias y ayuda de USB"
LIC="$APP/licencias"
mkdir -p "$LIC"
cp "$ROOT/THIRD_PARTY.md" "$ROOT"/assets/fonts/OFL-*.txt "$LIC/"
cp "$ROOT"/licenses/LGPL-3.0.txt "$ROOT"/licenses/GPL-3.0.txt "$LIC/"
for pkg in libgphoto2 libexif libusb libltdl gettext-runtime libjpeg-turbo qt6-base \
           qt6-declarative qt6-svg qt6-imageformats qt6-httpserver qt6-websockets \
           libstdc++ libgcc libwinpthread; do
    src="$PREFIX/share/licenses/$pkg"
    [ -d "$src" ] && cp -R "$src" "$LIC/$pkg"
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
(cd "$DIST" && zip -qr -9 "$(basename "$ZIP")" ReveluzCapture)
du -sh "$APP" | sed 's/^/   carpeta: /'
ls -lh "$ZIP" | awk '{print "   zip: " $5}'
echo "Listo: $ZIP"
