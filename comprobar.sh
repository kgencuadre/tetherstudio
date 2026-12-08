#!/bin/bash
# Compila y prueba con una sola orden. La salida de la compilación solo aparece si falla.
#   ./comprobar.sh                 todo en build/, con los avisos como errores
#   ./comprobar.sh tst_x           compila esa prueba y la ejecuta
#   ./comprobar.sh asan [tst_x]    lo mismo en build-asan/ con AddressSanitizer y UBSan
#   ./comprobar.sh cobertura       todas las pruebas en build-cov/ e informe de src/core
set -euo pipefail
cd "$(dirname "$0")"

PREFIX="${HOMEBREW_PREFIX:-/opt/homebrew}"
LINEAS_DE_ERROR=40

usage() {
    echo "Uso: ./comprobar.sh [tst_x | asan [tst_x] | cobertura]" >&2
    exit 2
}

LOG="$(mktemp -t comprobar)"
trap 'rm -f "$LOG"' EXIT

# Ejecuta sin mostrar nada; si falla, enseña el final de la salida y sale con su código.
quiet() {
    local status=0
    "$@" >"$LOG" 2>&1 || status=$?
    if [ "$status" -ne 0 ]; then
        echo "== FALLÓ: $*"
        tail -n "$LINEAS_DE_ERROR" "$LOG"
        exit "$status"
    fi
}

BUILD="build"
TEST=""
COVERAGE=0
FLAGS=(-DTETHERSTUDIO_WERROR=ON -DTETHERSTUDIO_SANITIZE=OFF -DTETHERSTUDIO_COVERAGE=OFF)

case "${1:-}" in
    asan)
        BUILD="build-asan"
        FLAGS=(-DTETHERSTUDIO_WERROR=ON -DTETHERSTUDIO_SANITIZE=ON -DTETHERSTUDIO_COVERAGE=OFF)
        TEST="${2:-}"
        [ "$#" -le 2 ] || usage ;;
    cobertura)
        BUILD="build-cov"
        FLAGS=(-DTETHERSTUDIO_WERROR=ON -DTETHERSTUDIO_SANITIZE=OFF -DTETHERSTUDIO_COVERAGE=ON)
        COVERAGE=1
        [ "$#" -eq 1 ] || usage ;;
    *)
        TEST="${1:-}"
        [ "$#" -le 1 ] || usage ;;
esac
[[ -z "$TEST" || "$TEST" =~ ^tst_[a-z0-9_]+$ ]] || usage

# Siempre el canal de desarrollo: probar nunca toca los ajustes ni las sesiones reales.
quiet cmake -S . -B "$BUILD" -G Ninja -DCMAKE_PREFIX_PATH="$PREFIX" -DTETHERSTUDIO_DEV=ON \
    "${FLAGS[@]}"
quiet cmake --build "$BUILD" ${TEST:+--target "$TEST"}

# Los perfiles de una vuelta anterior falsearían el informe.
[ "$COVERAGE" -eq 0 ] || rm -rf "$BUILD/coverage"

CTEST=(ctest --test-dir "$BUILD" --output-on-failure --no-tests=error)
[ -z "$TEST" ] || CTEST+=(-R "^${TEST}\$")
"${CTEST[@]}"

[ "$COVERAGE" -eq 1 ] || exit 0

quiet xcrun llvm-profdata merge -sparse "$BUILD"/coverage/*.profraw -o "$BUILD/coverage/todo.profdata"
OBJECTS=()
for bin in "$BUILD"/tests/tst_*; do
    # Las carpetas *_autogen también son «ejecutables»: solo valen los archivos.
    if [ -f "$bin" ] && [ -x "$bin" ]; then OBJECTS+=(-object "$bin"); fi
done
# El primer binario va sin «-object»; el resto, con él.
xcrun llvm-cov report "${OBJECTS[1]}" "${OBJECTS[@]:2}" \
    -instr-profile="$BUILD/coverage/todo.profdata" \
    -ignore-filename-regex="(^|/)($BUILD|tests|src/app|tools)/"
