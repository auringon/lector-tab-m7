#!/bin/sh
# Captura de pantalla de la tableta: cap.sh nombre  -> capturas/nombre.png
# Variables: ADB (por defecto adb), CAPTURAS (carpeta de salida)
. "$(dirname "$0")/_comun.sh"
[ $# -ge 1 ] || { echo "uso: cap.sh nombre" >&2; exit 2; }
tmp=$(mktemp "${TMPDIR:-/tmp}/cap.XXXXXX") || exit 1
trap 'rm -f "$tmp"' EXIT
"$ADB" exec-out "head -c 2490368 /dev/graphics/fb0" > "$tmp"
python -I -c "
import sys
from PIL import Image
b = open(sys.argv[1], 'rb').read()
Image.frombuffer('RGBX', (608, 1024), b[:2490368], 'raw', 'RGBX', 0, 1).crop((0, 0, 600, 1024)).convert('RGB').save(sys.argv[2])
" "$(nativa "$tmp")" "$(nativa "$CAPTURAS/$1.png")"
echo "$CAPTURAS/$1.png"
