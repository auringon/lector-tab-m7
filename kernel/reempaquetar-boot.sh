#!/bin/sh
# Uso: reempaquetar-boot.sh ENTRADA.img SALIDA.img [opciones: --cmdline C | --agregar T | --ramdisk F | --extraer DIR | --tam N | --info]
# Ejemplo (cmdline silenciosa): reempaquetar-boot.sh boot-ANTES.img ~/respaldos-tablet/boot-nuevo.img --agregar "quiet loglevel=3"
# La SALIDA debe estar fuera del repositorio. Usa pc/rs (Rust, sin dependencias).
set -eu
aqui=$(cd "$(dirname "$0")" && pwd)
[ $# -ge 2 ] || { sed -n '2,4p' "$0"; exit 1; }
salida=$(readlink -f -- "$2") || exit 1
case "$salida" in "$aqui"/*|"$(dirname "$aqui")"/*) echo "No escribas la salida dentro del repositorio" >&2; exit 1;; esac
exec sh "$aqui/../pc/lector-pc.sh" reempaquetar "$@"
