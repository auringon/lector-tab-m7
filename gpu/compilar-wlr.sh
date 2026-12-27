#!/bin/sh
# Compila wlroots+cage en el chroot Alpine armv7.
# Uso: pkexec sh gpu/compilar-wlr.sh CARPETA   (CARPETA preparada con bajar-fuentes.sh y bajar-wlr.sh; antes iterar.sh debe haber generado el paquete de libhybris)
# Root solo monta, extrae el libhybris ya compilado y corre apk; meson/ninja corren con tu uid. Log: /var/log/hybris-wlr.log
set -u
[ "$(id -u)" = 0 ] || { echo "correr como root" >&2; exit 1; }
D=$(cd "${1:?uso: compilar-wlr.sh CARPETA}" && pwd)
W=${W:-/var/lib/hybris-alpine}
AQUI=$(cd "$(dirname "$0")" && pwd)
OWN=${PKEXEC_UID:-${SUDO_UID:-0}}
[ "$OWN" != 0 ] || { echo "lanzar con pkexec o sudo desde un usuario normal" >&2; exit 1; }
[ "$(stat -c %u "$D")" = "$OWN" ] && [ -d "$D/wlr/wlroots" ] && [ -d "$W/bin" ] && [ -f "$W/salida/hybris-musl-armv7.tar.gz" ] \
  || { echo "faltan fuentes, chroot o paquete de libhybris" >&2; exit 1; }
LOG=/var/log/hybris-wlr.log
exec > "$LOG" 2>&1
chmod 644 "$LOG"
# root no escribe ni hace chown dentro de carpetas del usuario: la carpeta de salida la crea el usuario
setpriv --reuid="$OWN" --regid="$OWN" --clear-groups mkdir -p "$D/out/opt/wlr" || { echo "no pude crear $D/out"; exit 1; }
mkdir -p "$W/mnt/work"
# solo se monta UNA carpeta del usuario; el resto son enlaces dentro del chroot (root) que se resuelven con el uid del usuario
# nombres exclusivos de este script; nada de rm -rf: solo se borran enlaces, y se aborta si hay un directorio o un montaje
for l in "$W/wlr-hdr" "$W/opt/wlr"; do
  if [ -L "$l" ]; then rm -f "$l"
  elif [ -e "$l" ]; then
    mountpoint -q "$l" && { echo "RESULTADO: $l es un punto de montaje"; exit 1; }
    rmdir "$l" || { echo "RESULTADO: $l existe y no es un enlace"; exit 1; }
  fi
done
ln -s /mnt/work/android-headers "$W/wlr-hdr"
ln -s /mnt/work/out/opt/wlr "$W/opt/wlr"
install -o root -g root -m 755 "$AQUI/build-wlr.sh" "$W/build-wlr.sh"
cleanup() { for d in "$W/mnt/work" "$W/dev" "$W/proc"; do umount -R "$d" 2>/dev/null || umount -l "$d" 2>/dev/null; done; }
trap cleanup EXIT
mount -t proc proc "$W/proc" && mount -t tmpfs -o mode=755 tmpfs "$W/dev" \
  && for n in null zero urandom random tty; do cp -a /dev/$n "$W/dev/$n"; done \
  && mount -o bind,nosuid,nodev "$D" "$W/mnt/work" \
  || { echo "RESULTADO: no pude montar"; exit 1; }
en() { chroot "$W" /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/root sh -c "$1"; }
enu() { chroot --userspec="$OWN:$OWN" "$W" /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/tmp sh -c "$1"; }
echo "== dependencias (apk antes de desempaquetar contenido del usuario)"
en 'apk add --no-cache meson ninja pkgconf wayland-dev wayland-protocols pixman-dev libxkbcommon-dev libinput-dev eudev-dev libdrm-dev mesa-dev hwdata-dev libseat-dev xcb-util-wm-dev xcb-util-renderutil-dev xcb-util-image-dev xcb-util-errors-dev libxcb-dev xwayland-dev 2>&1 | tail -3'
echo "== libhybris dentro del chroot (solo ./opt/hybris, con tu uid)"
rm -rf "$W/opt/hybris"
install -d -o "$OWN" -g "$OWN" -m 755 "$W/opt/hybris" || exit 1
enu 'tar -xzf /salida/hybris-musl-armv7.tar.gz -C / ./opt/hybris' || { echo "RESULTADO: no pude extraer libhybris"; exit 1; }
echo "== meson/ninja"
ML=$(mktemp) || exit 1
enu 'sh /build-wlr.sh' > "$ML" 2>&1
rc=$?
grep -E 'error|ERROR|WLROOTS_OK|CAGE_OK|not found' "$ML" | sort -u | head -40
tail -15 "$ML"
rm -f "$ML"
if [ "$rc" = 0 ]; then echo "RESULTADO: wlroots y cage compilan"; else echo "RESULTADO: fallo (rc=$rc)"; fi
