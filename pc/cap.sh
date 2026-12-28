#!/bin/sh
# Captura de pantalla de la tableta: cap.sh nombre  -> capturas/nombre.png
# Variables: ADB (por defecto adb), CAPTURAS (carpeta de salida)
set -e
. "$(dirname "$0")/_comun.sh"
[ $# -ge 1 ] || { echo "uso: cap.sh nombre" >&2; exit 2; }
tmp=$(mktemp "${TMPDIR:-/tmp}/cap.XXXXXX") || exit 1
trap 'rm -f "$tmp"' EXIT
"$ADB" exec-out "head -c 2490368 /dev/graphics/fb0" > "$tmp"
sh "$(dirname "$0")/lector-pc.sh" cap "$tmp" "$CAPTURAS/$1.png" || exit 1
echo "$CAPTURAS/$1.png"
