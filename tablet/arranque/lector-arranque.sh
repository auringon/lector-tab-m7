#!/system/bin/sh
# Lo ejecuta init (lector.rc). Si algo falla deja la tablet prendida con adb para repararla.
export PATH=/sbin:/system/sbin:/system/bin:/system/xbin:/vendor/bin:/vendor/xbin
L=/data/linux
exec > $L/arranque.txt 2>&1
date; cat /proc/uptime
setprop sys.usb.config adb
n=$(cat $L/intentos 2>/dev/null); n=$((${n:-0}+1)); echo "arranque $n"
# 3 reinicios seguidos sin llegar a 60 s de uso: este arranque no abre Linux
if [ $n -gt 3 ]; then echo 0 > $L/intentos; sync; echo "demasiadas fallas"; exit 1; fi
echo $n > $L/intentos; sync
( sleep 60; { pidof Xorg || pidof lector-c || pidof cage; } > /dev/null && echo 0 > $L/intentos; rm -f /cache/tinit.try; sync ) &
v=0
while [ $v -lt 3 ]; do
  sh $L/lector.sh && { sleep 60; exit 0; } # 0 = apagar o reiniciar en curso
  v=$((v+1)); echo "falla $v"; sleep 3
done
