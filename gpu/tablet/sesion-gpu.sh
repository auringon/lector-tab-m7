#!/bin/sh
# Dentro de Alpine: cage (compositor con la GPU, via hwcomposer) + XWayland + KOReader/IceWM como clientes.
hostname tableta; cd /root; export TZ='<-03>3' LANG=es_ES.UTF-8 XDG_RUNTIME_DIR=/tmp/run
mkdir -p -m 700 $XDG_RUNTIME_DIR
rm -f /tmp/pedido /tmp/directo
sh /root/musica.sh stop
# con 1 GB, matar firefox/mpv a tiempo antes de que el sistema se congele
pidof earlyoom > /dev/null || earlyoom -m 6 -s 30 -r 0 --prefer '(firefox|mpv|xterm)' --avoid '(luajit|Xorg|cage|icewm)' > /root/earlyoom.txt 2>&1 &
/root/papel > /root/papel.txt 2>&1
[ -s .brillo ] && cat .brillo > /sys/class/leds/lcd-backlight/brightness
# libinput descubre el tactil por la base de datos de udev
mkdir -p /run/udev; pidof udevd > /dev/null || udevd --daemon
udevadm trigger --action=add --subsystem-match=input; udevadm settle -t 5
[ -e /etc/wifi/apagado ] || sh /root/red.sh si > /root/red.txt 2>&1 &
[ -e /root/.config/koreader/.tablet-5 ] || ( cd /opt/koreader/lib/koreader && ./luajit /root/preajustes.lua ) > /root/preajustes.txt 2>&1
. /opt/hybris/env.sh
export LD_LIBRARY_PATH=/opt/wlr/lib:/opt/hybris/lib
export EGL_PLATFORM=hwcomposer WLR_BACKENDS=hwcomposer,libinput LIBSEAT_BACKEND=noop WLR_NO_HARDWARE_CURSORS=1 WLR_NO_PARTIAL_UPDATE=1
/opt/wlr/bin/cage -- sh /root/cliente-gpu.sh > /root/cage.txt 2>&1 &
C=$!
res=falla
while kill -0 $C 2>/dev/null; do
  if [ -f /tmp/pedido ]; then res=$(cat /tmp/pedido); L=$(pidof luajit); [ -n "$L" ] && kill -TERM $L; sleep 2; kill $C; break; fi
  sleep 1
done
wait $C 2>/dev/null
sh /root/musica.sh stop
sync
echo "$res" > /root/resultado
