#!/bin/sh
# Prueba de viabilidad: compilar libhybris (con parche de musl) dentro de un chroot Alpine armv7, en la PC.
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

montar() { mount -t proc proc "$W/proc" && mount --rbind /sys "$W/sys" && mount --make-rslave "$W/sys" && mount --rbind /dev "$W/dev" && mount --make-rslave "$W/dev"; }
desmontar() { for d in dev sys proc; do umount -R "$W/$d" 2>/dev/null || umount -l "$W/$d" 2>/dev/null; done; rm -rf "$T"; }
trap desmontar EXIT
montar || fin "no pude montar proc/sys/dev (etapa 2)"
en() { chroot "$W" /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/root sh -c "$1"; }
en 'uname -m; apk --version' || fin "el chroot armv7 no arranca (etapa 2)"

say "3. dependencias de compilacion"
en 'apk update && apk add --no-cache build-base git curl autoconf automake libtool pkgconf cmake meson ninja linux-headers wayland-dev wayland-protocols mesa-dev libx11-dev libunwind-dev libffi-dev openssl-dev gtest-dev patch' || fin "fallo apk add (etapa 3)"

say "4. fuentes: libhybris, parche de musl, parches de brtwrs y cabeceras de Android"
mkdir -p "$W/root/src"
en 'cd /root/src && { [ -d libhybris ] || git clone --depth 1 https://github.com/libhybris/libhybris; }' || fin "no pude clonar libhybris (etapa 4)"
en 'cd /root/src && { [ -d m7 ] || git clone --depth 1 https://github.com/brtwrs/lenovo-m7-linux m7; }' || echo "AVISO: no pude clonar brtwrs/lenovo-m7-linux"
en 'ls /root/src/m7/patches 2>/dev/null; cat /root/src/m7/patches/README.md 2>/dev/null | head -60'
P=$W/root/src/musl.patch
curl -fsSL -m 60 "https://gitlab.postmarketos.org/postmarketOS/pmaports/-/raw/05358f9a5f34b0f5b4055657e760719bd34df4dd/hybris/libhybris/0001-Make-libhybris-compile-with-musl.patch" -o "$P" || echo "AVISO: no pude bajar el parche de musl de postmarketOS"
en 'cd /root/src && { [ -d android-headers ] || git clone --depth 1 -b halium-9.0 https://github.com/Halium/android-headers.git; }' || fin "no pude clonar android-headers (etapa 4)"
en 'cd /root/src/libhybris && git log -1 --oneline'

say "5. parches (base 7079712): musl de postmarketOS y libhybris.diff de brtwrs"
if [ -s "$P" ]; then
  en 'cd /root/src/libhybris && git checkout -q . && git clean -fdq && patch -p1 -N --no-backup-if-mismatch < /root/src/musl.patch'
  echo "RECHAZOS_MUSL: $(cd "$W/root/src/libhybris" && find . -name '*.rej' | tr '\n' ' ')"
  for r in $(cd "$W/root/src/libhybris" && find . -name '*.rej'); do echo "--- $r"; cat "$W/root/src/libhybris/$r"; done
fi
en 'cd /root/src/libhybris && git apply --check /root/src/m7/patches/libhybris.diff && git apply /root/src/m7/patches/libhybris.diff' && echo PARCHE_BRTWRS_OK || echo PARCHE_BRTWRS_NO_APLICA

say "6. configurar y compilar libhybris"
en 'cd /root/src/libhybris/hybris && ./autogen.sh --prefix=/opt/hybris --enable-arch=arm --enable-mali-quirks --enable-wayland --disable-tests --with-android-headers=/root/src/android-headers --with-default-egl-platform=x11 --with-default-hybris-ld-library-path=/vendor/lib/egl:/vendor/lib/hw:/vendor/lib:/system/lib > /root/configure.log 2>&1; echo $? > /root/configure.rc; ls Makefile >/dev/null 2>&1 && echo 0 > /root/makefile.rc || echo 1 > /root/makefile.rc'
tail -15 "$W/root/configure.log"
[ "$(cat "$W/root/makefile.rc")" = 0 ] && echo CONFIGURE_OK || { echo CONFIGURE_FALLO; fin "configure no genero Makefile" 1; }
en 'cd /root/src/libhybris/hybris && make -j4 > /root/make.log 2>&1; echo $? > /root/make.rc'
grep -E 'error|Error' "$W/root/make.log" | head -30; tail -15 "$W/root/make.log"
[ "$(cat "$W/root/make.rc")" = 0 ] && echo MAKE_OK || { echo MAKE_FALLO; fin "make fallo" 1; }
en 'cd /root/src/libhybris/hybris && make install DESTDIR=/root/out > /root/install.log 2>&1; tail -3 /root/install.log'

say "7. paquete para la tableta"
mkdir -p "$W/salida"
tar -C "$W/root/out" -czf "$W/salida/hybris-musl-armv7.tar.gz" . && ls -la "$W/salida" && echo EMPAQUETADO_OK
fin "terminado; mirar PARCHE_*, CONFIGURE_*, MAKE_*, EMPAQUETADO_OK. Paquete: $W/salida/hybris-musl-armv7.tar.gz" 0
