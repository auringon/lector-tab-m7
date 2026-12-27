#!/system/bin/sh
# Entra a Alpine: sh /data/linux/entrar.sh 'comando'
# Usa dispositivos propios (tmpfs + mknod), no los reales de Android.
R=/data/linux/alpine
montado() { grep -q " $1 " /proc/mounts; }
nodo() { # origen destino
  set -- "$1" "$2" $(stat -c '%t %T' "$1")
  mknod -m 666 "$2" c $((0x$3)) $((0x$4))
}
# /data se monta nosuid: el rootfs se monta sobre si mismo con suid para que doas/su funcionen
montado $R || { mount --bind $R $R && mount -o remount,bind,suid $R; }
montado $R/proc || mount -t proc proc $R/proc
montado $R/sys || mount -t sysfs sysfs $R/sys
montado $R/tmp || mount -t tmpfs tmpfs $R/tmp
if ! montado $R/dev; then
  mount -t tmpfs -o mode=755 tmpfs $R/dev
  mkdir -p $R/dev/pts $R/dev/shm $R/dev/input $R/dev/snd
  mount -t devpts devpts $R/dev/pts
  for n in null zero full random urandom tty ptmx; do nodo /dev/$n $R/dev/$n; done
  nodo /dev/graphics/fb0 $R/dev/fb0
  nodo /dev/mali $R/dev/mali; nodo /dev/ion $R/dev/ion; nodo /dev/rtc0 $R/dev/rtc0; nodo /dev/mtk_disp_mgr $R/dev/mtk_disp_mgr
  for n in /dev/input/event*; do nodo $n $R/dev/input/${n##*/}; done
  for n in /dev/snd/controlC* /dev/snd/pcm* /dev/snd/timer; do nodo $n $R/dev/snd/${n##*/}; done
  ln -s /proc/self/fd $R/dev/fd
fi
exec env -i HOME=/root TERM=linux PATH=/usr/sbin:/usr/bin:/sbin:/bin chroot $R /bin/sh -c "$1"
