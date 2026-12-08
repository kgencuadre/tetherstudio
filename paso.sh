#!/bin/bash
# Muestra solo lo necesario para ejecutar un paso del plan y lleva el avance.
#   ./paso.sh                siguiente paso pendiente
#   ./paso.sh P045           un paso concreto
#   ./paso.sh hecho P045     marcarlo como terminado y ver el siguiente
#   (- [-] en PROGRESS.md: paso saltado, sigue pendiente; ver docs/BLOQUEOS.md)
#   ./paso.sh estado         avance por versión
#   ./paso.sh seccion E      una sección de 01_TIPOS_Y_CONVENCIONES.md
#   ./paso.sh mapa [texto]   archivos del código, con sus líneas y para qué sirven
set -euo pipefail
cd "$(dirname "$0")"
PLAN="docs/PLAN"
PROG="$PLAN/PROGRESS.md"
MAX_LINEAS=260   # líneas de interfaces que se imprimen solas

siguiente() { awk '/^- \[ \] P[0-9]+[a-z]? / { print $4; exit }' "$PROG"; }
valida() { [[ "$1" =~ ^P[0-9]{3}[a-z]?$ ]] || { echo "Paso no válido: $1" >&2; exit 1; }; }
avance() {
  local hechos total
  hechos=$(grep -cE '^- \[x\] P' "$PROG" || true)
  total=$(grep -cE '^- \[[ x-]\] P' "$PROG" || true)
  saltados=$(grep -cE '^- \[-\] P' "$PROG" || true)
  local extra=""
  [ "$saltados" -gt 0 ] && extra=", $saltados saltados pendientes"
  echo "AVANCE: $hechos de $total pasos ($((hechos * 100 / total)) %)$extra"
}
mapa() {
  local f nota
  find src tools tests packaging -type f \
    \( -name '*.h' -o -name '*.qml' -o -name '*.sh' -o -name '*.py' -o -name '*.cmake' -o -name 'CMakeLists.txt' -o -name '*.cpp' \) |
    sort | while IFS= read -r f; do
      # De los .cpp con header al lado basta el header.
      if [[ "$f" == *.cpp && -f "${f%.cpp}.h" ]]; then
        printf '%5d  %s\n' "$(wc -l < "$f")" "$f"
        continue
      fi
      nota=$(grep -m1 -E '^[[:space:]]*(///?|# )[[:space:]]*[A-ZÁÉÍÓÚ«]' "$f" | sed -E 's/^[[:space:]]*(\/\/\/?|#)[[:space:]]*//' | cut -c1-90 || true)
      printf '%5d  %s%s\n' "$(wc -l < "$f")" "$f" "${nota:+  · $nota}"
    done | grep -i -- "${1:-}" || echo "Nada coincide con «${1:-}»."
}

case "${1:-}" in
  estado)
    avance
    awk '/^## / { if (v != "") printf "%3d/%-3d  %s\n", h, t, v; v = substr($0, 4); h = 0; t = 0 }
         /^- \[x\] P/ { h++; t++ } /^- \[[ -]\] P/ { t++ }
         END { if (v != "") printf "%3d/%-3d  %s\n", h, t, v }' "$PROG"
    exit 0 ;;
  seccion)
    awk -v s="## §${2:?Falta la letra} " 'index($0, s) == 1 { on = 1; print; next } on && /^## / { exit } on' \
      "$PLAN/01_TIPOS_Y_CONVENCIONES.md"
    exit 0 ;;
  mapa) mapa "${2:-}"; exit 0 ;;
  hecho)
    id="${2:?Falta el paso}"; valida "$id"
    grep -qE "^- \[[ -]\] $id " "$PROG" || { echo "$id no está pendiente." >&2; exit 1; }
    sed -i.tmp -E "s/^- \[[ -]\] $id /- [x] $id /" "$PROG" && rm -f "$PROG.tmp"
    echo "Hecho: $id"; avance
    n="$(siguiente)"
    if [ -n "$n" ]; then grep -E "^- \[ \] $n " "$PROG" | sed 's/^- \[ \] /Siguiente: /'; else echo "Plan completo."; fi
    exit 0 ;;
esac

STEP="${1:-$(siguiente)}"
[ -n "$STEP" ] || { echo "No quedan pasos pendientes."; exit 0; }
valida "$STEP"
FILE=$(grep -lE "^### $STEP · " "$PLAN"/V[0-9]*.md | head -1 || true)
[ -n "$FILE" ] || { echo "El paso $STEP no existe." >&2; exit 1; }
LINE=$(grep -nE "^### $STEP · " "$FILE" | head -1 | cut -d: -f1)
BLOQUE=$(awk -v s="$LINE" 'NR < s { next } NR > s && /^##/ { exit } { print }' "$FILE")

avance
echo "===== VERSIÓN ($FILE) ====="
awk '/^### / { exit } { print }' "$FILE"
echo "===== PASO ====="
echo "$BLOQUE"

# Interfaces citadas en la línea 📄 (rutas desde la raíz del proyecto).
REFS=$(echo "$BLOQUE" | grep '^📄' | grep -oE '`[^`]+`' | tr -d '`' || true)
if [ -n "$REFS" ]; then
  total=0
  for r in $REFS; do if [ -f "$r" ]; then total=$((total + $(wc -l < "$r"))); fi; done
  if [ "$total" -gt 0 ] && [ "$total" -le "$MAX_LINEAS" ]; then
    for r in $REFS; do if [ -f "$r" ]; then echo "===== $r ====="; cat "$r"; fi; done
  else
    echo "===== INTERFACES (leer solo lo que toque) ====="
    for r in $REFS; do if [ -f "$r" ]; then echo "$r"; fi; done
  fi
fi
