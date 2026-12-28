#!/bin/sh
# Junta capturas en una hoja: hoja.sh salida n1 n2 ...  -> capturas/salida.png
. "$(dirname "$0")/_comun.sh"
[ $# -ge 3 ] || { echo "uso: hoja.sh salida n1 n2 ..." >&2; exit 2; }
sh "$(dirname "$0")/lector-pc.sh" hoja "$CAPTURAS" "$@"
