#!/system/bin/sh
set -e
# En la tablet (adb root): quita del arranque de Android lo que no hace falta para el lector (reversible: "revertir").
#  - rw-system.sh y twrp.sh de la GSI de Phh (retoques de telefono; corrian en `post-fs` y costaban ~2,6 s)
# vndk-detect se deja: pone persist.sys.vndk, que usan los demonios de Android.
mount -o remount,rw / || exit 1
trap 'sync; mount -o remount,ro / 2>/dev/null' EXIT
if [ "$1" = revertir ]; then
  sed -i 's|^\t#exec - root -- /system/bin/rw-system.sh|\texec - root -- /system/bin/rw-system.sh|' /system/etc/init/vndk.rc
  sed -i 's|^\t#exec u:r:phhsu_daemon:s0 root -- /system/bin/twrp.sh|\texec u:r:phhsu_daemon:s0 root -- /system/bin/twrp.sh|' /system/etc/init/twrp.rc
else
  sed -i 's|^\texec - root -- /system/bin/rw-system.sh|\t#exec - root -- /system/bin/rw-system.sh|' /system/etc/init/vndk.rc
  sed -i 's|^\texec u:r:phhsu_daemon:s0 root -- /system/bin/twrp.sh|\t#exec u:r:phhsu_daemon:s0 root -- /system/bin/twrp.sh|' /system/etc/init/twrp.rc
fi
grep -n "exec" /system/etc/init/vndk.rc /system/etc/init/twrp.rc
