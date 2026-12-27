#!/bin/sh
# Compila libhybris (fuentes en una carpeta TUYA) dentro del chroot Alpine armv7 que arma construir-hybris.sh.
# Sirve para iterar: editas las fuentes como usuario normal y solo la compilacion corre como root.
#   pkexec sh gpu/iterar.sh /ruta/a/libhybris [configure]
# "configure" fuerza volver a configurar. Log: /var/log/hybris-iter.log (legible por todos).
set -u
[ "$(id -u)" = 0 ] || { echo "correr como root" >&2; exit 1; }
SRC=${1:?uso: iterar.sh /ruta/a/libhybris [configure]}
W=${W:-/var/lib/hybris-alpine}
HDR=${HDR:-$(dirname "$SRC")/android-headers}
OWN=${PKEXEC_UID:-${SUDO_UID:-0}}
[ -d "$SRC/hybris" ] && [ -d "$HDR" ] && [ -d "$W/bin" ] || { echo "faltan $SRC/hybris, $HDR o el chroot $W (correr construir-hybris.sh antes)" >&2; exit 1; }
[ "$(stat -c %u "$SRC")" = "$OWN" ] || { echo "$SRC debe ser del usuario que lanza" >&2; exit 1; }
LOG=/var/log/hybris-iter.log
MLOG=$(mktemp) || exit 1
exec > "$LOG" 2>&1
chmod 644 "$LOG"
mkdir -p "$W/mnt/src" "$W/mnt/hdr"
cleanup() { rm -f "$MLOG"; for d in "$W/mnt/src" "$W/mnt/hdr" "$W/dev" "$W/sys" "$W/proc"; do umount -R "$d" 2>/dev/null || umount -l "$d" 2>/dev/null; done; chown -R "$OWN" "$SRC" 2>/dev/null; }
trap cleanup EXIT
mount -t proc proc "$W/proc" && mount --rbind /sys "$W/sys" && mount --make-rslave "$W/sys" && mount --rbind /dev "$W/dev" && mount --make-rslave "$W/dev" \
  && mount --bind "$SRC" "$W/mnt/src" && mount --bind "$HDR" "$W/mnt/hdr" || { echo "RESULTADO: no pude montar"; exit 1; }
en() { chroot "$W" /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/root sh -c "$1"; }
X='-O2 -D_GNU_SOURCE -D_LARGEFILE64_SOURCE -include errno.h -include /mnt/src/hybris/include/hybris/common/musl_extra.h'
en 'apk add --no-cache bsd-compat-headers >/dev/null 2>&1'
if [ "${2:-}" = configure ] || [ ! -f "$SRC/hybris/Makefile" ]; then
  echo "== configure"
  en "cd /mnt/src/hybris && CFLAGS='$X' CXXFLAGS='$X' ./autogen.sh --prefix=/opt/hybris --enable-arch=arm --enable-mali-quirks --enable-wayland --disable-tests --with-android-headers=/mnt/hdr --with-default-egl-platform=x11 --with-default-hybris-ld-library-path=/vendor/lib/egl:/vendor/lib/hw:/vendor/lib:/system/lib" | tail -8
fi
echo "== make -k"
en 'cd /mnt/src/hybris && make -k -j4 2>&1' > "$MLOG"
grep -E ' error|Error [0-9]|undefined reference|fatal error' "$MLOG" | grep -v '^make' | sort -u | head -60
grep -c ' error' "$MLOG" | sed 's/^/ERRORES: /'
if en 'cd /mnt/src/hybris && make -j4 >/dev/null 2>&1'; then
  rm -rf "$W/root/out"; en 'cd /mnt/src/hybris && make install DESTDIR=/root/out >/dev/null 2>&1'
  mkdir -p "$W/salida"; tar -C "$W/root/out" -czf "$W/salida/hybris-musl-armv7.tar.gz" . && echo "RESULTADO: COMPILA. paquete en $W/salida/hybris-musl-armv7.tar.gz"
else
  echo "RESULTADO: aun no compila"
fi
