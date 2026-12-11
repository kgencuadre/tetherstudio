#!/usr/bin/env bash
# Construye dist-windows/ReveluzCapture-<versión>-windows-pruebas.zip DESDE macOS: las
# pruebas tst_*.exe compiladas para Windows, con las DLL, complementos y módulos QML
# del ZIP de la app, sus datos y pruebas.cmd, que las corre una a una y guarda
# resultado.txt. Sirve para probar en un puesto real sin CI.
#
# Necesita la carpeta dist-windows/ReveluzCapture de cross-zip.sh (la hace si falta).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="$ROOT/build-wincross"
DIST="$ROOT/dist-windows"
APP="$DIST/ReveluzCapture"
OUT="$DIST/ReveluzCapture-pruebas"

[ -x "$APP/TetherStudio.exe" ] || "$ROOT/packaging/windows/cross-zip.sh"
# Las mismas variables que dejó cross-zip.sh (sysroot y MinGW).
export TETHERSTUDIO_WIN_SYSROOT="${TETHERSTUDIO_WIN_SYSROOT:-$ROOT/../work/msys2-ucrt64/sysroot}"
TETHERSTUDIO_MINGW_BIN="${TETHERSTUDIO_MINGW_BIN:-$(dirname "$(command -v x86_64-w64-mingw32-gcc || echo /opt/homebrew/Cellar/mingw-w64/14.0.0_3/bin/x)")}"
PREFIX="$TETHERSTUDIO_WIN_SYSROOT/ucrt64"
OBJDUMP="$TETHERSTUDIO_MINGW_BIN/x86_64-w64-mingw32-objdump"

# Las pruebas que registra tests/CMakeLists.txt, en su orden.
TESTS=()
while IFS= read -r t; do TESTS+=("$t"); done < <(
    sed -n 's/^tetherstudio_test(\(tst_[a-z_0-9]*\))$/\1/p' "$ROOT/tests/CMakeLists.txt")
[ "${#TESTS[@]}" -gt 0 ] || { echo "No se encontraron pruebas en tests/CMakeLists.txt" >&2; exit 1; }

echo "== Compilación cruzada de ${#TESTS[@]} pruebas"
cmake --build "$BUILD" --target "${TESTS[@]}"

echo "== Carpeta de pruebas (la app como base)"
rm -rf "$OUT"
cp -R "$APP" "$OUT"
rm -f "$OUT/zadig.exe"
for t in "${TESTS[@]}"; do
    cp "$BUILD/tests/$t.exe" "$OUT/"
done
cp -R "$ROOT/tests/data" "$OUT/data"
# Las pruebas usan la plataforma sin ventana (offscreen), que la app no lleva.
cp "$PREFIX/share/qt6/plugins/platforms/qoffscreen.dll" "$OUT/platforms/"
python3 -I "$ROOT/packaging/windows/collect-dlls.py" "$OUT" "$PREFIX/bin" "$OBJDUMP"

echo "== pruebas.cmd"
{
    printf '@echo off\r\n'
    printf 'rem Corre las pruebas de Reveluz Capture y guarda resultado.txt en esta carpeta.\r\n'
    printf 'cd /d "%%~dp0"\r\n'
    printf 'set QT_QPA_PLATFORM=offscreen\r\n'
    printf 'set FALLOS=0\r\n'
    printf 'echo Pruebas de Reveluz Capture %%DATE%% %%TIME%% > resultado.txt\r\n'
    for t in "${TESTS[@]}"; do
        printf 'echo == %s\r\n' "$t"
        printf 'echo == %s >> resultado.txt\r\n' "$t"
        printf '%s.exe >> resultado.txt 2>&1\r\n' "$t"
        printf 'if errorlevel 1 (set /a FALLOS+=1 & echo    FALLA & echo    FALLA >> resultado.txt)\r\n'
    done
    printf 'echo. >> resultado.txt\r\n'
    printf 'echo Pruebas con fallos: %%FALLOS%% de %s >> resultado.txt\r\n' "${#TESTS[@]}"
    printf 'echo.\r\n'
    printf 'echo Pruebas con fallos: %%FALLOS%% de %s. Detalle en resultado.txt\r\n' "${#TESTS[@]}"
    printf 'pause\r\n'
} > "$OUT/pruebas.cmd"

echo "== ZIP"
VERSION="$(sed -n 's/^project(TetherStudio VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
ZIP="$DIST/ReveluzCapture-$VERSION-windows-pruebas.zip"
rm -f "$ZIP"
(cd "$DIST" && zip -qr -9 "$(basename "$ZIP")" "$(basename "$OUT")")
ls -lh "$ZIP" | awk '{print "   zip: " $5}'
echo "$ZIP"
