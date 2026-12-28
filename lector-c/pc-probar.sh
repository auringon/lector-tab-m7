#!/bin/sh
# PC: compila el lector SIN X (-DSIN_X, dibuja en memoria) y ejecuta un guion de toques, guardando capturas PNG.
# Uso: sh lector-c/pc-probar.sh guion.txt     Variables: PRUEBA (carpeta de trabajo, por defecto ~/.cache/lector-c-prueba, privada 0700)
# Necesita: gcc, libfreetype-dev y MuPDF (libmupdf-dev; sin root: apt-get download + dpkg -x, ver DISENO.md), fuentes en $PRUEBA/fuentes
D=$(cd "$(dirname "$0")" && pwd)
P=${PRUEBA:-${XDG_CACHE_HOME:-$HOME/.cache}/lector-c-prueba}
umask 077; mkdir -p -m 700 "$P" || exit 1
# carpeta propia y sin permisos para grupo/otros
[ -d "$P" ] && [ ! -L "$P" ] && [ "$(stat -c %u "$P")" = "$(id -u)" ] && [ "$(stat -c %a "$P" | cut -c2-3)" = "00" ] || { echo "$P no es privada (dueno propio, modo 0700)" >&2; exit 1; }
MU=${MUPDF:-$P/mu/root}; ARQ=$MU/usr/lib/x86_64-linux-gnu
guion=${1:-}
case "$guion" in ''|/*) ;; *) guion="$PWD/$guion";; esac
set --
for fuente in "$D"/src/*.c; do
  case "${fuente##*/}" in *prueba*) continue;; esac
  set -- "$@" "$fuente"
done
gcc -O1 -g -Wall -Wno-unused-result -Wno-format-truncation -Wno-misleading-indentation -DSIN_X -I"$MU/usr/include" $(pkg-config --cflags freetype2) \
  -o "$P/lector-c-pc" "$@" -L"$ARQ" -l:libmupdf.so.27.0 $(pkg-config --libs freetype2) -lm -Wl,-rpath,"$ARQ" || exit 1
[ -n "$guion" ] || exit 0
cd "$P" && env ${LECTOR_SIN_CSS_DOC:+LECTOR_SIN_CSS_DOC=1} LECTOR_POS="$P/pos.tsv" LECTOR_HORA="${LECTOR_HORA:-21:47}" LECTOR_BAT="${LECTOR_BAT:-86}" LECTOR_FUENTES_LECTURA="$P/fuentes" LECTOR_GUION="$guion" LECTOR_LIBROS="$P/libros" LECTOR_CONF="$P/conf" LECTOR_FUENTES="$P/fuentes" LD_LIBRARY_PATH="$ARQ" "$P/lector-c-pc"
