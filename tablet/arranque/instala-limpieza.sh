#!/system/bin/sh
set -e
# En la tablet (adb root): instala solo el lector.rc con el cierre limpio (on shutdown). Revertir: sh instala-limpieza.sh revertir
# Es un archivo de texto de init: si tuviera un error init ignora esa linea y el arranque sigue igual.
D=$(dirname "$0")
trap 'mount -o remount,ro / 2>/dev/null' EXIT
mount -o remount,rw / || exit 1
if [ "$1" = revertir ]; then cp /system/etc/init/lector.rc.bak /system/etc/init/lector.rc; else
  [ -e /system/etc/init/lector.rc.bak ] || cp -p /system/etc/init/lector.rc /system/etc/init/lector.rc.bak
  cp "$D/lector.rc" /system/etc/init/lector.rc.new; mv /system/etc/init/lector.rc.new /system/etc/init/lector.rc
fi
chown root:root /system/etc/init/lector.rc; chmod 644 /system/etc/init/lector.rc; chcon u:object_r:system_file:s0 /system/etc/init/lector.rc
sync; ls -lZ /system/etc/init/lector.rc
