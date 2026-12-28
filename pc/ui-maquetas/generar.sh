#!/bin/sh
# Genera maquetas PNG y lector-c/DISENO-UI.md. Solo en la PC. Sin Python.
# Fuentes: las de la tableta (Inter, DejaVu Serif, NotoSans Nerd Font/symbols.ttf), bajadas por adb a un directorio temporal fuera del repo.
set -eu
AQUI=$(cd "$(dirname "$0")" && pwd); RAIZ=$(cd "$AQUI/../.." && pwd)
FUENTES=${FUENTES:-${XDG_CACHE_HOME:-$HOME/.cache}/lector-ui-fuentes}
mkdir -p "$FUENTES" "$RAIZ/lector-c/maquetas"

ADBT=${ADBT:-$HOME/respaldos-tablet/adbt}
for f in inter/Inter_18pt-Regular.ttf inter/Inter_18pt-Bold.ttf inter/symbols.ttf dejavu/DejaVuSerif.ttf dejavu/DejaVuSerif-Bold.ttf; do
    [ -s "$FUENTES/${f##*/}" ] && continue
    "$ADBT" pull "/data/linux/alpine/usr/share/fonts/$f" "$FUENTES/${f##*/}.part" >/dev/null
    mv "$FUENTES/${f##*/}.part" "$FUENTES/${f##*/}"
done
T=$(mktemp -d); trap 'rm -rf -- "$T"' EXIT
BIN="$T/maquetas"
gcc -O2 -Wall $(pkg-config --cflags freetype2 libpng) -o "$BIN" "$AQUI/maquetas.c" $(pkg-config --libs freetype2 libpng) -lm
"$BIN" "$FUENTES" "$RAIZ/lector-c/maquetas" "$AQUI/cabecera.md" "$RAIZ/lector-c/DISENO-UI.md"
