#!/bin/sh
# Uso: verificar-boot.sh ORIGINAL.img NUEVO.img
# Comprueba: magic, tamano <= 16 MiB, cabecera (version, page, offsets) y kernel+DTB identicos. Usa pc/rs (Rust).
set -eu
[ $# -eq 2 ] || { sed -n '2,3p' "$0"; exit 1; }
exec sh "$(dirname "$0")/../pc/lector-pc.sh" verificar "$1" "$2"
