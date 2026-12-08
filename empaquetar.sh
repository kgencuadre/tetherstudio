#!/bin/bash
# Construye los dos paquetes (DMG de Mac y ZIP de Windows) desde esta Mac.
#   ./empaquetar.sh
# Muestra solo las etapas; si algo falla, el final de la salida. Las variables
# TETHERSTUDIO_ZADIG y TETHERSTUDIO_GPL3, si están definidas, llegan a cross-zip.sh
# (sin ellas, cross-zip.sh usa el Zadig anotado en docs/ENTORNO.md).
set -euo pipefail

# Sin «cd»: las rutas relativas de esas variables valen desde donde se llame.
ROOT="$(cd "$(dirname "$0")" && pwd)"
LINEAS_DE_ERROR=40

LOG="$(mktemp -t empaquetar)"
INICIO="$(mktemp -t empaquetar-inicio)"
trap 'rm -f "$LOG" "$INICIO"' EXIT

# Ejecuta un guion mostrando sus etapas («== …»); si falla, el final de la salida.
run() {
    local status=0
    "$@" 2>&1 | tee "$LOG" | { grep --line-buffered '^== ' || true; } || status=$?
    if [ "$status" -ne 0 ]; then
        echo "== FALLÓ: ${1#"$ROOT"/}"
        tail -n "$LINEAS_DE_ERROR" "$LOG"
        exit "$status"
    fi
}

# Ruta, tamaño y SHA-256 del único paquete que cumple el patrón, recién hecho.
describe() {
    local found=("$@")
    if [ "${#found[@]}" -ne 1 ] || [ ! -f "${found[0]}" ] || [ ! "${found[0]}" -nt "$INICIO" ]; then
        echo "No se generó un paquete nuevo y único: $*" >&2
        exit 1
    fi
    echo "${found[0]}"
    echo "   tamaño:  $(du -h "${found[0]}" | awk '{print $1}')"
    echo "   SHA-256: $(shasum -a 256 "${found[0]}" | awk '{print $1}')"
}

echo "######## Mac"
run "$ROOT/packaging/macos/make-app.sh"
echo "######## Windows"
run "$ROOT/packaging/windows/cross-zip.sh"

echo "######## Paquetes"
describe "$ROOT"/dist/*.dmg
describe "$ROOT"/dist-windows/*.zip
