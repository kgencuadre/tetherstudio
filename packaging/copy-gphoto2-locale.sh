#!/usr/bin/env bash
# Copia las traducciones de libgphoto2 (libgphoto2-6.mo y libgphoto2_port-12.mo de
# cada idioma) a un paquete. La app las indica a libgphoto2 al arrancar
# (GphotoBackend::useBundledTranslations).
#   copy-gphoto2-locale.sh <carpeta locale de origen> <carpeta locale del paquete>
set -euo pipefail

[ "$#" -eq 2 ] || { echo "Uso: copy-gphoto2-locale.sh <origen> <destino>" >&2; exit 2; }
SRC="$1"
DEST="$2"

count=0
for mo in "$SRC"/*/LC_MESSAGES/libgphoto2-6.mo "$SRC"/*/LC_MESSAGES/libgphoto2_port-12.mo; do
    [ -f "$mo" ] || continue
    lang="$(basename "$(dirname "$(dirname "$mo")")")"
    mkdir -p "$DEST/$lang/LC_MESSAGES"
    cp -L "$mo" "$DEST/$lang/LC_MESSAGES/"
    count=$((count + 1))
done
[ -f "$DEST/es/LC_MESSAGES/libgphoto2-6.mo" ] || {
    echo "Falta la traducción al español de libgphoto2 en $SRC" >&2
    exit 1
}
echo "   $count traducciones de libgphoto2"
