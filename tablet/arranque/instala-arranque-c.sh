# En la tablet (adb root): reemplaza /system/bin/lector-arranque.sh por el binario C lector-arranque.c,
# dejando el script viejo como /system/bin/lector-arranque.sh.bak. Revertir: sh revierte-arranque.sh
# SIN PROBAR EN UN ARRANQUE REAL: probar primero con "setsid /system/bin/lector-arranque.sh" no sirve (lanza la sesion),
# asi que el primer reinicio real es la prueba; si falla, adb queda activo (el binario no cambia lo que hace init).
set -e
O=/data/linux/alpine/root/lector-arranque   # compilado por reinicia.sh
[ -x $O ] || { echo "falta $O (corre reinicia.sh)"; exit 1; }
trap 'mount -o remount,ro / 2>/dev/null' EXIT   # /system nunca queda escribible si algo falla
mount -o remount,rw /
[ -e /system/bin/lector-arranque.sh.bak ] || cp -p /system/bin/lector-arranque.sh /system/bin/lector-arranque.sh.bak
cp $O /system/bin/lector-arranque.new
chown root:shell /system/bin/lector-arranque.new; chmod 755 /system/bin/lector-arranque.new
chcon u:object_r:phhsu_exec:s0 /system/bin/lector-arranque.new
mv /system/bin/lector-arranque.new /system/bin/lector-arranque.sh
sync; mount -o remount,ro /
ls -lZ /system/bin/lector-arranque.sh /system/bin/lector-arranque.sh.bak
