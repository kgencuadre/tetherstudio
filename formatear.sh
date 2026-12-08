#!/bin/bash
# Da formato al C++ con clang-format y el estilo de .clang-format.
#   ./formatear.sh               formatea src, tools y tests en el sitio
#   ./formatear.sh --comprobar   no cambia nada; sale con 1 si algún archivo no cumple
set -euo pipefail
cd "$(dirname "$0")"

usage() {
    echo "Uso: ./formatear.sh [--comprobar]" >&2
    exit 2
}

CHECK=0
case "${1:-}" in
    "") ;;
    --comprobar) CHECK=1 ;;
    *) usage ;;
esac
[ "$#" -le 1 ] || usage

if command -v clang-format >/dev/null 2>&1; then
    CLANG_FORMAT="clang-format"
elif xcrun --find clang-format >/dev/null 2>&1; then
    CLANG_FORMAT="$(xcrun --find clang-format)"
else
    echo "No se encontró clang-format." >&2
    exit 1
fi

FILES=()
while IFS= read -r -d '' f; do FILES+=("$f"); done < <(
    find src tools tests -type f \( -name '*.cpp' -o -name '*.h' \) -print0 | sort -z)
[ "${#FILES[@]}" -gt 0 ] || { echo "No hay archivos que formatear." >&2; exit 1; }

if [ "$CHECK" -eq 1 ]; then
    if ! "$CLANG_FORMAT" --dry-run --Werror "${FILES[@]}" 2>/dev/null; then
        echo "== Sin formato (arreglar con ./formatear.sh):"
        for f in "${FILES[@]}"; do
            "$CLANG_FORMAT" --dry-run --Werror "$f" >/dev/null 2>&1 || echo "   $f"
        done
        exit 1
    fi
    echo "Formato correcto en ${#FILES[@]} archivos."
else
    "$CLANG_FORMAT" -i "${FILES[@]}"
    echo "Formateados ${#FILES[@]} archivos."
fi
