#!/bin/sh
# Copia tablet/ a la tableta (staging /data/linux/n) y relanza la sesion.
# Variables: ADB (por defecto adb)
. "$(dirname "$0")/_comun.sh"
SRC=$(nativa "$RAIZ/tablet")
"$ADB" shell rm -rf /data/linux/n
"$ADB" push "$SRC/." /data/linux/n/ | tail -1
"$ADB" push "$(nativa "$RAIZ/simpleui.koplugin")" /data/linux/n/ | tail -1
timeout 100 "$ADB" shell sh /data/linux/n/reinicia.sh
