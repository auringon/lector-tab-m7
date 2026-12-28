#!/bin/sh
# Se ejecuta DENTRO de Alpine (la tableta no trae make). Uso: sh compilar.sh [prueba-doc|lector-c]
# Cabeceras en /root/inc-c (las deja cabeceras-c.sh).
cd /root/lector-c || exit 1
F="-O2 -Wall -Wno-unused-result -Wno-format-truncation -Wno-misleading-indentation -I/root/inc-c -I/root/inc-c/freetype2"
L="/usr/lib/libmupdf.so.28 /usr/lib/libX11.so.6 /usr/lib/libXext.so.6 /usr/lib/libfreetype.so.6 -lm"
case "${1:-lector-c}" in
  prueba-doc) gcc $F -o prueba-doc prueba-doc.c doc.c $L ;;
  lector-c) gcc $F -o lector-c.new $(ls *.c | grep -v prueba) $L 2>&1 && mv lector-c.new lector-c ;;
esac
