#!/usr/bin/env bash
# Compila libgphoto2 y lo que necesita (libusb, libexif, libltdl, libintl) para que la app
# de Mac funcione desde macOS 14. Las de Homebrew piden el macOS de esta Mac.
#
# Fuentes (ya descargadas, con su SHA-256 en sums.txt) en $DEPS/src;
# el resultado queda en $DEPS/prefix, que make-app.sh usa en vez de Homebrew.
#
# Uso: packaging/macos/build-deps.sh
set -euo pipefail

DEPS="${TETHERSTUDIO_DEPS:-$HOME/Developer/deps-macos14}"
SRC="$DEPS/src"
PREFIX="$DEPS/prefix"
WORK="$DEPS/work"
MIN_MACOS="14.0"   # el mismo mínimo que el Qt oficial 6.12

export MACOSX_DEPLOYMENT_TARGET="$MIN_MACOS"
export CFLAGS="-O2 -arch arm64 -mmacosx-version-min=$MIN_MACOS"
export LDFLAGS="-arch arm64 -mmacosx-version-min=$MIN_MACOS -L$PREFIX/lib"
export CPPFLAGS="-I$PREFIX/include"
# Solo lo compilado aquí: que configure no encuentre nada de Homebrew.
export PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"
export PKG_CONFIG_PATH=""
export PATH="/usr/bin:/bin:/usr/sbin:/sbin:/opt/homebrew/bin"

(cd "$SRC" && shasum -a 256 -c sums.txt)
rm -rf "$WORK" "$PREFIX"
mkdir -p "$WORK" "$PREFIX"

construir() {   # construir <archivo> <carpeta>[/subcarpeta] [opciones de configure…]
  local archivo="$1" carpeta="$2"; shift 2
  echo "== $carpeta"
  [ -d "$WORK/${carpeta%%/*}" ] || tar -xf "$SRC/$archivo" -C "$WORK"
  (cd "$WORK/$carpeta" &&
     ./configure --prefix="$PREFIX" --disable-static --enable-shared "$@" >/dev/null &&
     make -j"$(sysctl -n hw.ncpu)" >/dev/null &&
     make install >/dev/null)
}

# libintl, para que libgphoto2 dé sus mensajes en español.
construir gettext-1.0.tar.gz gettext-1.0/gettext-runtime \
  --disable-java --disable-csharp --disable-libasprintf --without-emacs
construir libtool-2.6.2.tar.xz   libtool-2.6.2   --enable-ltdl-install
# pipe2 solo existe desde macOS 27: con el SDK nuevo configure lo encuentra y libusb se
# cae al arrancar en macOS más antiguos (visto en macOS 26.5).
construir libusb-1.0.30.tar.bz2  libusb-1.0.30   ac_cv_func_pipe2=no
construir libexif-0.6.26.tar.bz2 libexif-0.6.26  --disable-nls --disable-docs
construir libgphoto2-2.5.34.tar.bz2 libgphoto2-2.5.34 \
  --with-libintl-prefix="$PREFIX" --with-camlibs=ptp2 --with-libxml-2.0=no --with-gdlib=no \
  --with-libcurl=no --with-libtiff-4=no --without-jpeg --with-libexif=auto

# Ninguna función del sistema puede quedar como opcional («weak»): en un macOS más
# antiguo que no la tenga, la llamada salta a la dirección 0.
debiles=$(find "$PREFIX/lib" -type f \( -name '*.dylib' -o -name '*.so' \) -print0 |
  xargs -0 nm -m 2>/dev/null | grep 'undefined.*weak external' || true)
if [ -n "$debiles" ]; then
  echo "ERROR: funciones que no existen en macOS $MIN_MACOS:"; echo "$debiles"; exit 1
fi

echo "== Listo en $PREFIX"
