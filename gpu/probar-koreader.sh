#!/system/bin/sh
# Prueba: KOReader (cliente X11 via XWayland) dentro de cage con la GPU. Como probar-cage.sh; la captura queda en /root/captura.png
# Prueba en la tableta (shell de Android, root): cage + foot con la GPU a traves de hwcomposer.
# Detiene el lector (pantalla), arranca los servicios minimos de Android y corre cage ~25 s. Al terminar: reiniciar el lector con `start lector`.
# Uso: adb shell sh /data/local/tmp/probar-cage.sh   (copiar antes con adb push)
R=/data/linux/alpine
stop lector
sleep 2
start logd; start servicemanager
start hwservicemanager
# el servicio de init no encuentra librerias que la limpieza de /system borro: se lanza a mano con las de /data/linux/hal-libs
stop vendor.hwcomposer-2-1
LD_LIBRARY_PATH=/data/linux/hal-libs:/system/lib:/vendor/lib /vendor/bin/hw/android.hardware.graphics.composer@2.1-service > /data/local/tmp/hwc.log 2>&1 &
sleep 4
echo "hwcomposer: $(ps -A | grep -c composer@2.1) hwservicemanager: $(getprop init.svc.hwservicemanager)"
sh /data/linux/entrar.sh true
mkdir -p $R/dev/graphics $R/vendor $R/system
nodo() { [ -e "$2" ] || { set -- "$1" "$2" $(stat -c '%t %T' "$1"); mknod -m 666 "$2" c $((0x$3)) $((0x$4)); }; }
nodo /dev/graphics/fb0 $R/dev/graphics/fb0
for n in binder hwbinder vndbinder ion mali mali0 ashmem; do [ -e /dev/$n ] && nodo /dev/$n $R/dev/$n; done
grep -q " $R/vendor " /proc/mounts || mount -o bind /vendor $R/vendor
grep -q " $R/system " /proc/mounts || mount -o bind /system $R/system
# propiedades de Android (hwservicemanager.ready, etc.): sin esto libhidltransport espera para siempre
mkdir -p $R/dev/__properties__
grep -q " $R/dev/__properties__ " /proc/mounts || mount -o bind /dev/__properties__ $R/dev/__properties__
mkdir -p $R/dev/input
for e in /dev/input/event*; do nodo $e $R$e; done
mkdir -p $R/dev/socket
grep -q " $R/dev/socket " /proc/mounts || mount -o bind /dev/socket $R/dev/socket
sh /data/linux/entrar.sh '
mkdir -p /tmp/xdg && chmod 700 /tmp/xdg
. /opt/hybris/env.sh
export LD_LIBRARY_PATH=/opt/wlr/lib:/opt/hybris/lib XDG_RUNTIME_DIR=/tmp/xdg
# libinput descubre los dispositivos por la base de datos de udev
mkdir -p /run/udev; pidof udevd >/dev/null || udevd --daemon
udevadm trigger --action=add --subsystem-match=input; udevadm settle -t 5
export EGL_PLATFORM=hwcomposer WLR_BACKENDS=hwcomposer,libinput LIBSEAT_BACKEND=noop WLR_NO_HARDWARE_CURSORS=1 WLR_NO_PARTIAL_UPDATE=1
( sleep 30; ls -la /tmp/xdg > /root/xdg.txt 2>&1; env -i PATH=/usr/bin:/bin XDG_RUNTIME_DIR=/tmp/xdg WAYLAND_DISPLAY=wayland-0 DISPLAY= grim /root/captura.png > /root/grim.log 2>&1 ) &
timeout -s KILL 60 /opt/wlr/bin/cage -- /bin/sh -c "unset LD_LIBRARY_PATH LIBEGL LIBGLESV1 LIBGLESV2 EGL_PLATFORM HYBRIS_LD_LIBRARY_PATH; export SDL_FULLSCREEN=1 SDL_VIDEO_DRIVER=x11 SDL_RENDER_DRIVER=software; sleep 2; exec /bin/sh /opt/koreader/bin/koreader" > /root/cage.log 2>&1
echo "cage rc=$?" >> /root/cage.log'
kill $(ps -A | grep composer@2.1 | awk "{print \$2}") 2>/dev/null
echo "fin de la prueba; log en $R/root/cage.log"
