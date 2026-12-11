#!/usr/bin/env bash
# Construye dist/ReveluzCapture-<versión>-x86_64.AppImage en Linux (probado en CI con
# Ubuntu 24.04). Necesita: Qt 6.12+ (qmake6 en PATH), libgphoto2-dev, libexif-dev,
# cmake, ninja, y linuxdeploy + linuxdeploy-plugin-qt (se descargan si faltan).
#
# Los controladores de libgphoto2 (ptp2, usb1, ptpip) viajan dentro, en
# usr/lib/libgphoto2-drivers; la app los encuentra sola (GphotoBackend::useBundledDrivers).
# La regla udev no puede instalarla el AppImage: va junto a él (60-tetherstudio.rules).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="$ROOT/build-appimage"
DIST="$ROOT/dist"
APPDIR="$BUILD/AppDir"
TOOLS="$BUILD/tools"

cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
      -DTETHERSTUDIO_DEV=OFF
cmake --build "$BUILD" --target tetherstudio tetherstudio-icon
VERSION="$(grep -oP 'project\(TetherStudio VERSION \K[0-9.]+' "$ROOT/CMakeLists.txt")"

rm -rf "$APPDIR" && mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/share/applications" \
    "$APPDIR/usr/share/icons/hicolor/512x512/apps" "$APPDIR/usr/share/doc/tetherstudio"
cp "$BUILD/bin/tetherstudio" "$APPDIR/usr/bin/ReveluzCapture"
"$BUILD/bin/tetherstudio-icon" "$BUILD/icon" >/dev/null
cp "$BUILD/icon/tetherstudio.png" "$APPDIR/usr/share/icons/hicolor/512x512/apps/tetherstudio.png"
cp "$ROOT/packaging/linux/tetherstudio.desktop" "$APPDIR/usr/share/applications/"

# Controladores de libgphoto2: solo PTP (USB y red).
DRIVERS="$APPDIR/usr/lib/libgphoto2-drivers"
mkdir -p "$DRIVERS/camlibs" "$DRIVERS/iolibs"
cp "$(pkg-config --variable=driverdir libgphoto2)/ptp2.so" "$DRIVERS/camlibs/"
cp "$(pkg-config --variable=driverdir libgphoto2_port)"/{usb1,ptpip}.so "$DRIVERS/iolibs/"

# Licencias y regla udev dentro y fuera del paquete.
cp "$ROOT/THIRD_PARTY.md" "$ROOT"/assets/fonts/OFL-*.txt "$ROOT"/licenses/LGPL-3.0.txt \
    "$ROOT"/licenses/GPL-3.0.txt "$APPDIR/usr/share/doc/tetherstudio/"
for pkg in libgphoto2-6t64 libgphoto2-6 libexif12 libusb-1.0-0; do
    [ -f "/usr/share/doc/$pkg/copyright" ] && cp "/usr/share/doc/$pkg/copyright" \
        "$APPDIR/usr/share/doc/tetherstudio/$pkg.copyright"
done
# Ubuntu guarda las traducciones aparte (language-pack-es). Si no están, el paquete se
# hace igual: solo quedan en inglés los mensajes propios de libgphoto2.
LOCALE_SRC=/usr/share/locale
[ -f "$LOCALE_SRC/es/LC_MESSAGES/libgphoto2-6.mo" ] || LOCALE_SRC=/usr/share/locale-langpack
"$ROOT/packaging/copy-gphoto2-locale.sh" "$LOCALE_SRC" "$APPDIR/usr/share/locale" ||
    echo "AVISO: el AppImage va sin las traducciones de libgphoto2"
cp "$ROOT/packaging/linux/60-tetherstudio.rules" "$APPDIR/usr/share/doc/tetherstudio/"

mkdir -p "$TOOLS"
fetch() { [ -x "$TOOLS/$1" ] || { curl -fsSL -o "$TOOLS/$1" "$2"; chmod +x "$TOOLS/$1"; }; }
fetch linuxdeploy-x86_64.AppImage \
  https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
fetch linuxdeploy-plugin-qt-x86_64.AppImage \
  https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage

LIBS=()
for so in "$DRIVERS"/*/*.so; do LIBS+=(--library "$so"); done
export QML_SOURCES_PATHS="$ROOT/src/app/qml"
export EXTRA_QT_MODULES="svg"
export APPIMAGE_EXTRACT_AND_RUN=1
export OUTPUT="$DIST/ReveluzCapture-$VERSION-x86_64.AppImage"
mkdir -p "$DIST"
# --library copia las dependencias de los controladores; los .so ya están en su sitio.
"$TOOLS/linuxdeploy-x86_64.AppImage" --appdir "$APPDIR" "${LIBS[@]}" \
    --desktop-file "$APPDIR/usr/share/applications/tetherstudio.desktop" \
    --icon-file "$APPDIR/usr/share/icons/hicolor/512x512/apps/tetherstudio.png" \
    --plugin qt --output appimage
rm -f "$APPDIR"/usr/lib/{ptp2,usb1,ptpip}.so  # copias sueltas que deja --library
cp "$ROOT/packaging/linux/60-tetherstudio.rules" "$DIST/"
echo "Listo: $OUTPUT"
