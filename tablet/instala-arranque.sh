# en la tablet: pone el arranque automatico en /system (que vuelve a quedar solo lectura)
set -e
cd /data/linux/n/arranque
trap 'mount -o remount,ro / 2>/dev/null' EXIT   # /system nunca queda escribible si algo falla
mount -o remount,rw /
cp lector.rc /system/etc/init/lector.rc; cp lector-arranque.sh /system/bin/lector-arranque.sh
chown root:root /system/etc/init/lector.rc; chmod 644 /system/etc/init/lector.rc
chown root:shell /system/bin/lector-arranque.sh; chmod 755 /system/bin/lector-arranque.sh
chcon u:object_r:system_file:s0 /system/etc/init/lector.rc; chcon u:object_r:phhsu_exec:s0 /system/bin/lector-arranque.sh
sync; mount -o remount,ro /
ls -lZ /system/etc/init/lector.rc /system/bin/lector-arranque.sh
