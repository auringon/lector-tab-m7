#!/bin/sh
# Junta capturas en una hoja: hoja.sh salida n1 n2 ...  -> capturas/salida.png
. "$(dirname "$0")/_comun.sh"
[ $# -ge 3 ] || { echo "uso: hoja.sh salida n1 n2 ..." >&2; exit 2; }
python -I -c "
import sys
from PIL import Image
d, salida, nombres = sys.argv[1], sys.argv[2], sys.argv[3:]
o = Image.new('RGB', (410 * len(nombres), 683), 'red')
for i, n in enumerate(nombres):
    o.paste(Image.open(d + '/' + n + '.png').resize((400, 683)), (i * 410, 0))
o.save(d + '/' + salida + '.png')
" "$(nativa "$CAPTURAS")" "$@"
