#!/bin/sh
# Arma en la PC un chroot Alpine armv7 (qemu) con las herramientas para compilar libhybris. Luego: bajar-fuentes.sh e iterar.sh.
# No toca la tableta. Hace falta root: sudo sh gpu/construir-hybris.sh
# Variables: W (carpeta de trabajo, por defecto /var/lib/hybris-alpine; el log va a $W.log), ALPINE (rama, por defecto v3.25)
# Salida: todo va a $W.log. Cada etapa escribe "== ETAPA ..." y al final "RESULTADO: ...".
set -u
[ "$(id -u)" = 0 ] || { echo "correr como root" >&2; exit 1; }
W=${W:-/var/lib/hybris-alpine}
ALPINE=${ALPINE:-v3.25}
MIRROR=https://dl-cdn.alpinelinux.org/alpine
case "$W" in /?*) [ "$W" != / ] || { echo "W no puede ser /" >&2; exit 1; };; *) echo "W debe ser una ruta absoluta" >&2; exit 1;; esac
# el directorio debe ser de root, no ser un enlace y no ser escribible por otros
if [ -e "$W" ] || [ -L "$W" ]; then
  [ ! -L "$W" ] && [ -d "$W" ] && [ "$(stat -c %u "$W")" = 0 ] && [ -z "$(find "$W" -maxdepth 0 -perm /022)" ] || { echo "$W no es un directorio seguro de root" >&2; exit 1; }
else
  mkdir -m 755 "$W" || exit 1
fi
LOG=/var/log/$(basename "$W").log
T=$(mktemp -d) || exit 1
exec > "$LOG" 2>&1
chmod 644 "$LOG"
say() { echo; echo "== $*"; }
fin() { echo; echo "RESULTADO: $*"; exit "${2:-1}"; }

say "1. paquetes de la PC"
if ! { command -v qemu-arm-static || command -v qemu-arm; } >/dev/null 2>&1 || [ ! -e /proc/sys/fs/binfmt_misc/qemu-arm ]; then
  A="apt-get -o DPkg::Lock::Timeout=600 install -y"
  $A qemu-user qemu-user-binfmt curl git ca-certificates || $A qemu-user-static curl git ca-certificates || fin "fallo apt (etapa 1)"
fi
[ -e /proc/sys/fs/binfmt_misc/qemu-arm ] || fin "binfmt qemu-arm no esta registrado (etapa 1)"

say "2. raiz Alpine armv7 ($ALPINE)"
mkdir -p "$W" && cd "$W" || fin "no puedo crear $W"
if [ ! -e "$W/.extraido" ]; then
  curl -fsSL "$MIRROR/$ALPINE/releases/armv7/latest-releases.yaml" -o $T/lr.yaml || fin "no baje latest-releases.yaml"
  F=$(awk '/file: alpine-minirootfs-.*armv7.tar.gz/{print $2; exit}' $T/lr.yaml)
  S=$(awk -v f="$F" '/^- /{g=0} $0 ~ "file: "f {g=1} g && /sha256:/ {print $2; exit}' $T/lr.yaml)
  [ -n "$F" ] && [ -n "$S" ] || fin "no pude leer archivo/sha256 del yaml"
  curl -fsSL "$MIRROR/$ALPINE/releases/armv7/$F" -o $T/$F || fin "fallo la descarga de $F"
  echo "$S  $T/$F" | sha256sum -c - || fin "sha256 de $F no coincide"
  tar -xzf $T/$F -C "$W" || fin "no pude extraer $F"
  touch "$W/.extraido"
fi
Q=$(command -v qemu-arm-static || command -v qemu-arm) || fin "falta qemu-arm"
cp "$Q" "$W/usr/bin/qemu-arm-static" && cp "$Q" "$W/usr/bin/qemu-arm"
cp /etc/resolv.conf "$W/etc/resolv.conf" || fin "no copie resolv.conf"
printf '%s\n%s\n' "$MIRROR/$ALPINE/main" "$MIRROR/$ALPINE/community" > "$W/etc/apk/repositories"

montar() { mount -t proc proc "$W/proc" && mount -t tmpfs -o mode=755 tmpfs "$W/dev" && for n in null zero urandom random tty; do cp -a /dev/$n "$W/dev/$n"; done; }
desmontar() { for d in dev proc; do umount -R "$W/$d" 2>/dev/null || umount -l "$W/$d" 2>/dev/null; done; rm -rf "$T"; }
trap desmontar EXIT
montar || fin "no pude montar proc/dev (etapa 2)"
en() { chroot "$W" /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/root sh -c "$1"; }
en 'uname -m; apk --version' || fin "el chroot armv7 no arranca (etapa 2)"

say "3. dependencias de compilacion"
en 'apk update && apk add --no-cache build-base git curl autoconf automake libtool pkgconf cmake meson ninja linux-headers wayland-dev wayland-protocols mesa-dev libx11-dev libunwind-dev libffi-dev openssl-dev gtest-dev patch' || fin "fallo apk add (etapa 3)"

say "fin de la preparacion"
fin "chroot listo en $W. Siguiente: sh gpu/bajar-fuentes.sh ~/hybris-musl && pkexec sh gpu/iterar.sh ~/hybris-musl/src configure" 0
