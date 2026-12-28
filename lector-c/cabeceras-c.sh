#!/bin/sh
# Dentro de Alpine: deja en /root/inc-c las cabeceras que necesita el lector (mupdf, Xlib, XShm, freetype) sin instalar
# paquetes -dev (sus dependencias traen python3). Carpeta propia: tablet/cabeceras.sh maneja /root/inc. Idempotente.
[ -e /root/inc-c/mupdf/fitz.h ] && [ -e /root/inc-c/X11/extensions/XShm.h ] && [ -e /root/inc-c/freetype2/ft2build.h ] && exit 0
umask 077
T=$(mktemp -d /root/.cabeceras-c.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
mkdir -p /root/inc-c; cd "$T" || exit 1
apk fetch -q -o "$T" mupdf-dev libx11-dev libxext-dev xorgproto freetype-dev || exit 1
for f in "$T"/*.apk; do
  [ -f "$f" ] || continue
  apk verify "$f" > /dev/null 2>&1 || { echo "apk no verificado: $f" >&2; exit 1; }
  tar -xzf "$f" -C "$T" usr/include 2>/dev/null
done
[ -d "$T/usr/include" ] || exit 1
cp -r "$T"/usr/include/* /root/inc-c/
chmod -R a+rX /root/inc-c
