#!/usr/bin/env bash
# Reveluz Capture para Linux: instala dependencias, compila e instala solo.
# Uso:   ./instalar-linux.sh            (pide sudo para paquetes y la regla udev)
#        PREFIX=/usr/local ./instalar-linux.sh   (otro destino; por defecto ~/.local)
# Soporta Debian/Ubuntu (apt), Fedora (dnf) y Arch (pacman).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
[ -f "$ROOT/CMakeLists.txt" ] || ROOT="$(cd "$ROOT/../.." && pwd)"   # también sirve desde packaging/linux
BUILD="$ROOT/build-linux"
PREFIX="${PREFIX:-$HOME/.local}"
QT_VERSION="${QT_VERSION:-6.12.1}"
QT_MIN="6.12"
SUDO=""; [ "$(id -u)" -ne 0 ] && SUDO="sudo"

say() { printf '\n\033[1m==> %s\033[0m\n' "$*"; }
version_ge() { [ "$(printf '%s\n%s\n' "$2" "$1" | sort -V | head -n1)" = "$2" ]; }

say "1/5 Dependencias del sistema"
if command -v apt-get >/dev/null; then
  $SUDO apt-get update
  $SUDO apt-get install -y build-essential cmake ninja-build pkg-config git curl python3 python3-venv \
    libgphoto2-dev libexif-dev libgl1-mesa-dev libxkbcommon-dev libxkbcommon-x11-0 libxcb-cursor0 \
    libegl1 libfontconfig1 libdbus-1-3 qt6-base-dev qt6-declarative-dev qt6-svg-dev || true
elif command -v dnf >/dev/null; then
  $SUDO dnf install -y gcc-c++ cmake ninja-build pkgconf-pkg-config git curl python3 \
    libgphoto2-devel libexif-devel mesa-libGL-devel libxkbcommon-devel \
    qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtsvg-devel qt6-qthttpserver-devel || true
elif command -v pacman >/dev/null; then
  $SUDO pacman -Sy --needed --noconfirm base-devel cmake ninja pkgconf git curl python \
    libgphoto2 libexif qt6-base qt6-declarative qt6-svg qt6-httpserver qt6-imageformats
else
  echo "Distribución no reconocida: instala a mano cmake, ninja, g++, libgphoto2-dev, libexif-dev y Qt $QT_MIN+." >&2
fi

say "1b/5 Compilador con C++23 (std::expected: gcc 13 o superior)"
gcc_major() { "$1" -dumpversion 2>/dev/null | cut -d. -f1; }
CXX_BIN=""
for c in g++-14 g++-13 g++-15 g++; do
  if command -v "$c" >/dev/null && [ "$(gcc_major "$c")" -ge 13 ] 2>/dev/null; then CXX_BIN="$(command -v "$c")"; break; fi
done
if [ -z "$CXX_BIN" ] && command -v apt-get >/dev/null; then
  $SUDO apt-get install -y g++-13 gcc-13 2>/dev/null || {
    echo "Tu repositorio no trae gcc 13. Se puede añadir el PPA ubuntu-toolchain-r/test (Ubuntu/Mint)."
    read -r -p "¿Añadirlo ahora? [s/N] " r
    if [ "$r" = "s" ] || [ "$r" = "S" ]; then
      $SUDO apt-get install -y software-properties-common
      $SUDO add-apt-repository -y ppa:ubuntu-toolchain-r/test
      $SUDO apt-get update
      $SUDO apt-get install -y g++-13 gcc-13
    fi
  }
  command -v g++-13 >/dev/null && CXX_BIN="$(command -v g++-13)"
fi
if [ -z "$CXX_BIN" ]; then
  echo "ERROR: hace falta g++ 13 o superior (tienes $(gcc_major g++)). Instálalo y vuelve a ejecutar." >&2; exit 1
fi
CC_BIN="${CXX_BIN%++*}cc"; [ -x "$CC_BIN" ] || CC_BIN="$(command -v gcc)"
echo "Compilador: $CXX_BIN ($("$CXX_BIN" -dumpversion))"

say "2/5 Qt $QT_MIN o superior"
CMAKE_QT=()
sys_qt="$( (qmake6 -query QT_VERSION || qmake -query QT_VERSION) 2>/dev/null | head -n1 || true)"
if [ -n "$sys_qt" ] && version_ge "$sys_qt" "$QT_MIN" && \
   find /usr -name 'Qt6HttpServerConfig.cmake' 2>/dev/null | grep -q .; then
  echo "Qt del sistema $sys_qt (con HttpServer): se usa."
else
  echo "Qt del sistema ausente, antiguo (<$QT_MIN) o sin HttpServer: se descarga Qt $QT_VERSION con aqtinstall."
  QTDIR="$HOME/Qt/$QT_VERSION/gcc_64"
  if [ ! -d "$QTDIR" ]; then
    VENV="$HOME/.cache/tetherstudio-aqt"
    rm -rf "$VENV"   # un venv a medias (sin python3-venv) deja una carpeta rota
    if python3 -m venv "$VENV" 2>/dev/null && [ -x "$VENV/bin/pip" ]; then
      "$VENV/bin/pip" install --quiet aqtinstall; AQT="$VENV/bin/aqt"
    else
      echo "python3-venv no disponible: se usa pip --user."
      python3 -m pip install --user --quiet aqtinstall; AQT="python3 -m aqt"
    fi
    mkdir -p "$HOME/Qt"
    $AQT install-qt linux desktop "$QT_VERSION" linux_gcc_64 \
      -O "$HOME/Qt" -m qthttpserver qtwebsockets qtimageformats qtquick3d qtshadertools
  fi
  if [ ! -d "$QTDIR" ]; then
    echo "ERROR: no se encontró $QTDIR tras instalar Qt. Contenido de ~/Qt:" >&2; ls -R "$HOME/Qt" 2>&1 | head -20 >&2; exit 1
  fi
  CMAKE_QT=(-DCMAKE_PREFIX_PATH="$QTDIR")
  export LD_LIBRARY_PATH="$QTDIR/lib:${LD_LIBRARY_PATH:-}"
fi

say "3/5 Compilando"
if [ -f "$BUILD/CMakeCache.txt" ] && ! grep -q "CMAKE_CXX_COMPILER:.*=$CXX_BIN$" "$BUILD/CMakeCache.txt"; then
  rm -rf "$BUILD"   # el compilador cambió: configurar de cero
fi
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_C_COMPILER="$CC_BIN" -DCMAKE_CXX_COMPILER="$CXX_BIN" -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX="$PREFIX" ${CMAKE_QT[@]+"${CMAKE_QT[@]}"}
cmake --build "$BUILD" --target tetherstudio tetherstudio-icon

say "4/5 Instalando en $PREFIX"
mkdir -p "$PREFIX/bin" "$PREFIX/share/applications" "$PREFIX/share/icons/hicolor/512x512/apps"
install -m755 "$BUILD/bin/tetherstudio" "$PREFIX/bin/ReveluzCapture"
"$BUILD/bin/tetherstudio-icon" "$BUILD/icon" >/dev/null
install -m644 "$BUILD/icon/tetherstudio.png" "$PREFIX/share/icons/hicolor/512x512/apps/tetherstudio.png"
sed "s|^Exec=.*|Exec=$PREFIX/bin/ReveluzCapture|" "$ROOT/packaging/linux/tetherstudio.desktop" \
  > "$PREFIX/share/applications/tetherstudio.desktop"
if [ -n "${QTDIR:-}" ] && [ ${#CMAKE_QT[@]} -gt 0 ]; then
  # Qt descargado: el lanzador necesita encontrar sus bibliotecas.
  mv "$PREFIX/bin/ReveluzCapture" "$PREFIX/bin/ReveluzCapture.bin"
  printf '#!/bin/sh\nexport LD_LIBRARY_PATH="%s/lib:$LD_LIBRARY_PATH"\nexport QT_PLUGIN_PATH="%s/plugins"\nexport QML_IMPORT_PATH="%s/qml"\nexec "%s/bin/ReveluzCapture.bin" "$@"\n' \
    "$QTDIR" "$QTDIR" "$QTDIR" "$PREFIX" > "$PREFIX/bin/ReveluzCapture"
  chmod +x "$PREFIX/bin/ReveluzCapture"
fi

say "5/5 Regla udev (cámara USB sin ser root)"
$SUDO install -m644 "$ROOT/packaging/linux/60-tetherstudio.rules" /etc/udev/rules.d/60-tetherstudio.rules
$SUDO udevadm control --reload && $SUDO udevadm trigger || true

cat <<MSG

Listo. Ejecuta:  $PREFIX/bin/ReveluzCapture
Vuelve a conectar la cámara (modo «PC Remote» / control remoto) tras instalar la regla udev.
Si falla al abrir la cámara, cierra gvfs/otros que la monten:  gio mount -u gphoto2://  (o desmóntala en el gestor de archivos).
MSG
