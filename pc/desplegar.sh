#!/bin/sh
# Copia tablet/ y los binarios compilados en la PC a la tableta (staging /data/linux/n) y relanza la sesion.
# Los binarios salen de ~/respaldos-tablet/build-arm (pc/compilar-arm.sh, se llama solo; no hace nada si estan al dia).
# Variables: ADB (por defecto adb); COMPILAR_EN_TABLETA=1 = camino viejo (gcc en la tableta, hace falta gcc/musl-dev/linux-headers)
. "$(dirname "$0")/_comun.sh"
SRC=$(nativa "$RAIZ/tablet")
BUILD_ARM="${BUILD_ARM:-$HOME/respaldos-tablet/build-arm}"
if [ "${COMPILAR_EN_TABLETA:-0}" != 1 ]; then
  sh "$RAIZ/pc/compilar-arm.sh" || { echo "no pude compilar en la PC" >&2; exit 1; }
fi
"$ADB" shell rm -rf /data/linux/n
"$ADB" push "$SRC/." /data/linux/n/ | tail -1
"$ADB" push "$(nativa "$RAIZ/simpleui.koplugin")" /data/linux/n/ | tail -1
if [ "${COMPILAR_EN_TABLETA:-0}" = 1 ]; then
  "$ADB" shell touch /data/linux/n/COMPILAR_EN_TABLETA
else
  "$ADB" push "$(nativa "$BUILD_ARM")/." /data/linux/n/bin/ | tail -1
fi
timeout 100 "$ADB" shell sh /data/linux/n/reinicia.sh
