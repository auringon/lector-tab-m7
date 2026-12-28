#!/bin/sh
# Compila tablet/init/tinit.c (estatico, ARM) en el Alpine armv7 de ~/respaldos-tablet/alpine-armv7-build y deja el binario en build-arm/
set -e
B=${B:-$HOME/respaldos-tablet/alpine-armv7-build}; AQUI=$(cd "$(dirname "$0")/.." && pwd); T=$(mktemp -d); trap 'rm -rf -- "$T"' EXIT
cp "$AQUI/tablet/init/tinit.c" "$T/"; PUENTE=$T "$B/en.sh" sh -c 'cd /work && gcc -O2 -Wall -Wextra -static -no-pie -o tinit tinit.c && strip tinit'
mkdir -p "$HOME/respaldos-tablet/build-arm"; cp "$T/tinit" "$HOME/respaldos-tablet/build-arm/tinit"; ls -l "$HOME/respaldos-tablet/build-arm/tinit"
