#!/bin/sh
# Copia tablet/ y los binarios compilados en la PC a la tableta (staging /data/linux/n) y relanza la sesion.
# Los binarios salen de ~/respaldos-tablet/build-arm (pc/compilar-arm.sh, se llama solo; no hace nada si estan al dia).
# Variables: ADB (por defecto adb); BUILD_ARM (carpeta de binarios). La tableta no compila nada.
. "$(dirname "$0")/_comun.sh"
SRC=$(nativa "$RAIZ/tablet")
BUILD_ARM="${BUILD_ARM:-$HOME/respaldos-tablet/build-arm}"
sh "$RAIZ/pc/compilar-arm.sh" || { echo "no pude compilar en la PC" >&2; exit 1; }
[ -f "$HOME/respaldos-tablet/ssh/known_hosts" ] || sh "$RAIZ/pc/ssh-clave.sh"
"$ADB" shell rm -rf /data/linux/n
"$ADB" push "$SRC/." /data/linux/n/ | tail -1
"$ADB" push "$(nativa "$RAIZ/lector-c/fuentes")" /data/linux/n/ | tail -1
[ -f "$HOME/respaldos-tablet/ssh/tableta.pub" ] && "$ADB" push "$HOME/respaldos-tablet/ssh/tableta.pub" /data/linux/n/authorized_keys | tail -1
"$ADB" push "$(nativa "$BUILD_ARM")/." /data/linux/n/bin/ | tail -1
timeout 100 "$ADB" shell sh /data/linux/n/reinicia.sh
