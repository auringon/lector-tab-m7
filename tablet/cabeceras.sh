#!/bin/sh
# Deja en /root/inc las cabeceras de X11/Xft/freetype para compilar barra.c, sin instalar los paquetes -dev
# (libxcb-dev depende de xcb-proto y este de python3, que la tableta ya no lleva). Lo usa reinicia.sh.
[ -e /root/inc/X11/Xft/Xft.h ] && exit 0
T=$(mktemp -d /root/.cabeceras.XXXXXX) || exit 1; trap 'rm -rf "$T"' EXIT; mkdir -p /root/inc; cd "$T" || exit 1
apk fetch -q -o $T libx11-dev libxft-dev xorgproto freetype-dev fontconfig-dev libxrender-dev || exit 1
for f in $T/*.apk; do tar -xzf $f -C $T usr/include 2>/dev/null; done
cp -r $T/usr/include/* /root/inc/; rm -rf $T
