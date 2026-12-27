#!/bin/sh
# Compila libhybris (fuentes en una carpeta TUYA) dentro del chroot Alpine armv7 que arma construir-hybris.sh.
# Sirve para iterar: editas las fuentes como usuario normal; root solo monta y corre apk, la compilacion corre con tu uid.
#   pkexec sh gpu/iterar.sh /ruta/a/libhybris [configure]
# "configure" fuerza volver a configurar. Log: /var/log/hybris-iter.log (legible por todos).
set -u
[ "$(id -u)" = 0 ] || { echo "correr como root" >&2; exit 1; }
SRC=${1:?uso: iterar.sh /ruta/a/libhybris [configure]}
W=${W:-/var/lib/hybris-alpine}
HDR=${HDR:-$(dirname "$SRC")/android-headers}
OWN=${PKEXEC_UID:-${SUDO_UID:-0}}
[ "$OWN" != 0 ] || { echo "lanzar con pkexec o sudo desde un usuario normal" >&2; exit 1; }
[ -d "$SRC/hybris" ] && [ -d "$HDR" ] && [ -d "$W/bin" ] || { echo "faltan $SRC/hybris, $HDR o el chroot $W (correr construir-hybris.sh antes)" >&2; exit 1; }
[ "$(stat -c %u "$SRC")" = "$OWN" ] || { echo "$SRC debe ser del usuario que lanza" >&2; exit 1; }
LOG=/var/log/hybris-iter.log
MLOG=$(mktemp) || exit 1
exec > "$LOG" 2>&1
chmod 644 "$LOG"
mkdir -p "$W/mnt/src" "$W/mnt/hdr"
cleanup() { rm -f "$MLOG"; for d in "$W/mnt/src" "$W/mnt/hdr" "$W/dev" "$W/proc"; do umount -R "$d" 2>/dev/null || umount -l "$d" 2>/dev/null; done; }
trap cleanup EXIT
# /dev minimo (sin el del equipo) y sin /sys; fuentes y cabeceras montadas desde carpetas del usuario
mount -t proc proc "$W/proc" && mount -t tmpfs -o mode=755 tmpfs "$W/dev" \
  && for n in null zero urandom random tty; do cp -a /dev/$n "$W/dev/$n"; done \
  && mount --bind "$SRC" "$W/mnt/src" && mount --bind "$HDR" "$W/mnt/hdr" || { echo "RESULTADO: no pude montar"; exit 1; }
# root solo para apk; la compilacion corre con el uid del usuario que lanza
en() { chroot "$W" /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/root sh -c "$1"; }
enu() { chroot --userspec="$OWN:$OWN" "$W" /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/tmp sh -c "$1"; }
X='-O2 -D_GNU_SOURCE -D_LARGEFILE64_SOURCE -include errno.h -include /mnt/src/hybris/include/hybris/common/musl_extra.h'
en 'apk add --no-cache bsd-compat-headers >/dev/null 2>&1'
if [ "${2:-}" = configure ] || [ ! -f "$SRC/hybris/Makefile" ]; then
  echo "== configure"
  enu "cd /mnt/src/hybris && CFLAGS='$X' CXXFLAGS='$X' ./autogen.sh --prefix=/opt/hybris --enable-arch=arm --enable-mali-quirks --enable-wayland --disable-tests --with-android-headers=/mnt/hdr --with-default-egl-platform=x11 --with-default-hybris-ld-library-path=/vendor/lib/egl:/vendor/lib/hw:/vendor/lib:/system/lib" | tail -8
fi
if [ "${2:-}" = configure ]; then echo "== make clean (objetos de una configuracion anterior quedarian obsoletos)"; enu 'cd /mnt/src/hybris && make clean >/dev/null 2>&1'; fi
echo "== make -k"
enu 'cd /mnt/src/hybris && make -k -j4 2>&1' > "$MLOG"
grep -E ' error|Error [0-9]|undefined reference|fatal error' "$MLOG" | grep -v '^make' | sort -u | head -60
grep -c ' error' "$MLOG" | sed 's/^/ERRORES: /'
if enu 'cd /mnt/src/hybris && make -j4 >/dev/null 2>&1'; then
  # carpeta de salida nueva, dentro de un directorio de root; el usuario solo es dueno de la carpeta fresca
  mkdir -p "$W/stage" && chmod 755 "$W/stage" && chown 0:0 "$W/stage"
  OUT=$(mktemp -d "$W/stage/out.XXXXXX") && chown "$OWN" "$OUT" || { echo "RESULTADO: no pude crear la carpeta de salida"; exit 1; }
  OUTC=/stage/$(basename "$OUT")
  if enu "cd /mnt/src/hybris && make install DESTDIR=$OUTC >/dev/null 2>&1"; then
    mkdir -p "$W/salida"
    # tar corre con el uid del usuario dentro del chroot: los enlaces no se resuelven en el equipo con privilegios de root
    if enu "tar -C $OUTC -czf - ." > "$W/salida/hybris-musl-armv7.tar.gz.tmp" && mv "$W/salida/hybris-musl-armv7.tar.gz.tmp" "$W/salida/hybris-musl-armv7.tar.gz"; then
      chmod 644 "$W/salida/hybris-musl-armv7.tar.gz"; echo "RESULTADO: COMPILA. paquete en $W/salida/hybris-musl-armv7.tar.gz"
    else echo "RESULTADO: compila pero fallo el empaquetado"; fi
  else echo "RESULTADO: compila pero make install fallo"; fi
  rm -rf "$OUT"
else
  echo "RESULTADO: aun no compila"
fi
