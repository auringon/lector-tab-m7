#!/bin/sh
# Compila el lector. Pensado para el rootfs Alpine armv7 de pc/compilar-arm.sh (con mupdf-dev, libx11-dev, libxext-dev,
# freetype-dev), pero sirve en cualquier Alpine/Linux con esos paquetes. Uso: sh lector-c/compilar.sh [salida]
# La tableta NO compila: el binario resultante se copia ya hecho.
D=$(cd "$(dirname "$0")" && pwd)
SAL=${1:-lector-c}
CC=${CC:-gcc}
$CC -O2 -Wall -Wno-unused-result -Wno-format-truncation -Wno-misleading-indentation \
  -I/usr/include/freetype2 -o "$SAL" $(ls "$D"/src/*.c | grep -v prueba) -lmupdf -lX11 -lXext -lfreetype -lm
