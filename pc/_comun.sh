# Variables comunes de las herramientas de PC. Se carga con: . "$(dirname "$0")/_comun.sh"
ADB="${ADB:-adb}"
export MSYS_NO_PATHCONV=1
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
CAPTURAS="${CAPTURAS:-$RAIZ/capturas}"
mkdir -p "$CAPTURAS"
# Ruta para programas nativos de Windows (python de Windows, etc.)
nativa() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s' "$1"; fi; }
