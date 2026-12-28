# En la tablet (adb root): vuelve al lector-arranque.sh original
set -e
trap 'mount -o remount,ro / 2>/dev/null' EXIT
mount -o remount,rw /
[ -e /system/bin/lector-arranque.sh.bak ] || { echo "no hay .bak"; exit 1; }
cp -p /system/bin/lector-arranque.sh.bak /system/bin/lector-arranque.sh
chcon u:object_r:phhsu_exec:s0 /system/bin/lector-arranque.sh
sync; mount -o remount,ro /
ls -lZ /system/bin/lector-arranque.sh
