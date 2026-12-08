#!/bin/bash
# Puesto de prueba para Selección (Android): abre TetherStudio con la cámara simulada,
# una sesión de 40 fotos de muestra en una carpeta temporal y el servicio de puesto en
# 127.0.0.1 con una clave fija de prueba. Nada toca los ajustes ni las sesiones reales.
#
#   tools/puesto-prueba.sh              abre la app (Ctrl+C la cierra y borra la carpeta)
#   tools/puesto-prueba.sh --comprobar  sin ventana: pregunta /peer/v1/hello y sale
#
# En el móvil, por USB:   adb reverse tcp:8481 tcp:8481
# y en Selección:         servidor 127.0.0.1, la clave de abajo.
set -euo pipefail
cd "$(dirname "$0")/.."

PUERTO=8481
FOTOS=40
# Clave de prueba (base32, 52 letras). Solo vale en este bucle local: nunca en un estudio.
CLAVE="PUESTODEPRUEBAPARASELECCIONMOVILTETHERSTUDIOLOCALAAA"
ESPERA_MAX=20  # segundos hasta que el servicio conteste

usage() {
    echo "Uso: tools/puesto-prueba.sh [--comprobar]" >&2
    exit 2
}

COMPROBAR=0
case "${1:-}" in
    "") ;;
    --comprobar) COMPROBAR=1 ;;
    *) usage ;;
esac

APP="build/bin/tetherstudio"
DEMO="build/bin/tetherstudio-demo"
for b in "$APP" "$DEMO"; do
    [[ -x "$b" ]] || { echo "Falta $b: compila antes con ./comprobar.sh" >&2; exit 1; }
done
# Un TetherStudio real comparte en su dirección de Tailscale (100.x): no estorba.
if lsof -nP -iTCP:"$PUERTO" -sTCP:LISTEN 2>/dev/null | grep -Eq "(127\.0\.0\.1|\*):$PUERTO "; then
    echo "El puerto $PUERTO ya está en uso en 127.0.0.1 (¿otro puesto de prueba?)." >&2
    exit 1
fi

CARPETA="$(mktemp -d -t puesto-prueba)"
PID=""
limpiar() {
    [[ -n "$PID" ]] && kill "$PID" 2>/dev/null && wait "$PID" 2>/dev/null
    rm -rf "$CARPETA"
}
trap limpiar EXIT

# La sesión de muestra: la cámara simulada dispara $FOTOS veces (JPEG y algún RAW).
"$DEMO" --source mock --root "$CARPETA/sesiones" --name "Prueba móvil" \
    --seconds 1 --capture "$FOTOS" >/dev/null
SESION="$(find "$CARPETA/sesiones" -maxdepth 2 -name session.json -exec dirname {} \; | head -1)"
[[ -n "$SESION" ]] || { echo "No se pudo crear la sesión de muestra." >&2; exit 1; }
echo "Sesión de muestra: $SESION ($(ls "$SESION/photos" | wc -l | tr -d ' ') archivos)"

# Vecinos vacíos y clave: comparte desde el arranque (ver AppController).
export TETHERSTUDIO_STATION_TEST="$PUERTO::$CLAVE"
if [[ $COMPROBAR == 1 ]]; then
    QT_QPA_PLATFORM=offscreen "$APP" --source mock --root "$CARPETA/sesiones" \
        --open "$SESION" >/dev/null 2>&1 &
    PID=$!
    for ((i = 0; i < ESPERA_MAX * 2; i++)); do
        if RESPUESTA="$(curl -sf -H "Authorization: Bearer $CLAVE" \
                "http://127.0.0.1:$PUERTO/peer/v1/hello")"; then
            echo "$RESPUESTA"
            if grep -Eq '"features": *\[[^]]*"mobile"' <<<"$RESPUESTA"; then
                echo "Bien: el puesto de prueba sirve al móvil (features: mobile)."
                exit 0
            fi
            echo "El puesto contestó, pero sin la marca del móvil en features." >&2
            exit 1
        fi
        kill -0 "$PID" 2>/dev/null || { echo "La app se cerró al arrancar." >&2; exit 1; }
        sleep 0.5
    done
    echo "El puesto no contestó en $ESPERA_MAX s." >&2
    exit 1
fi

cat <<EOF

Puesto de prueba en http://127.0.0.1:$PUERTO
Clave: $CLAVE

Comprobar desde otra terminal:
  curl -H 'Authorization: Bearer $CLAVE' http://127.0.0.1:$PUERTO/peer/v1/hello
En el móvil por USB:
  adb reverse tcp:$PUERTO tcp:$PUERTO

Cierra la ventana o pulsa Ctrl+C para terminar (la carpeta temporal se borra).
EOF
"$APP" --source mock --root "$CARPETA/sesiones" --open "$SESION" &
PID=$!
wait "$PID"
PID=""
