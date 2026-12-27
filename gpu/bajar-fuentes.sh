#!/bin/sh
# Baja (como usuario normal, sin root) las fuentes de libhybris y las cabeceras de Android fijadas por SHA, y aplica libhybris-musl.diff.
# Uso: sh gpu/bajar-fuentes.sh CARPETA     -> CARPETA/src (libhybris parcheado), CARPETA/android-headers, CARPETA/m7 (scripts de brtwrs)
set -eu
D=${1:?uso: bajar-fuentes.sh CARPETA}
AQUI=$(cd "$(dirname "$0")" && pwd)
LIBHYBRIS=7079712a42ea2754adf747e70c6cc75764c8596e
HEADERS=00543b4ff3f56a9f96be336df276365aef46f8a2      # Halium/android-headers, rama halium-9.0
M7=b785c577c35a80768d97ca2aaf7f333c49b82d19            # brtwrs/lenovo-m7-linux (fetch-halium.sh, simg2img.py)
fijar() { # url sha destino
  [ -d "$3/.git" ] || { mkdir -p "$3" && git -C "$3" init -q && git -C "$3" remote add origin "$1"; }
  git -C "$3" fetch -q --depth 1 origin "$2" && git -C "$3" checkout -q --detach FETCH_HEAD
  [ "$(git -C "$3" rev-parse HEAD)" = "$2" ] || { echo "HEAD de $3 no es $2" >&2; exit 1; }
}
mkdir -p "$D"
fijar https://github.com/libhybris/libhybris "$LIBHYBRIS" "$D/src"
fijar https://github.com/Halium/android-headers.git "$HEADERS" "$D/android-headers"
fijar https://github.com/brtwrs/lenovo-m7-linux "$M7" "$D/m7"
git -C "$D/src" checkout -q . && git -C "$D/src" clean -fdq
git -C "$D/src" apply --check "$AQUI/libhybris-musl.diff" && git -C "$D/src" apply "$AQUI/libhybris-musl.diff" && echo "fuentes listas en $D (libhybris parcheado para musl)"
