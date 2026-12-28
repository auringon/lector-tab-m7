#!/bin/sh
# Dentro de Alpine: Xorg + botones + KOReader como inicio. Las demas ventanas se abren desde el (ventana.sh)
hostname tableta; cd /root; export TZ='<-03>3' LANG=es_ES.UTF-8 XDG_RUNTIME_DIR=/tmp/run
mkdir -p -m 700 $XDG_RUNTIME_DIR
rm -f /run/tableta/pedido /run/tableta/directo /tmp/.X0-lock /tmp/.X11-unix/X0 /dev/input/tactil
rm -f /run/tableta/pan; mkfifo /run/tableta/pan
sh /root/musica.sh stop
# con 1 GB, matar el navegador/mpv a tiempo antes de que el sistema se congele
pidof earlyoom > /dev/null || earlyoom -m 6 -s 30 -r 0 --prefer '(badwolf|WebKit|mpv|xterm)' --avoid '(luajit|Xorg|cage|icewm)' > /root/earlyoom.txt 2>&1 &
/root/papel > /root/papel.txt 2>&1 # tono papel por hardware
[ -s .brillo ] && cat .brillo > /sys/class/leds/lcd-backlight/brightness
/root/botones ${REPOSO:-600} > /root/botones.txt 2>&1 &
B=$!
i=0; while [ ! -e /dev/input/tactil ] && [ $i -lt 20 ]; do sleep 0.2; i=$((i+1)); done
LD_PRELOAD=/root/novt.so /usr/libexec/Xorg :0 vt7 -nocursor -noreset -sharevts -novtswitch -keeptty -nolisten tcp -config /root/xorg.conf -logfile /root/xorg.log > /root/xorg.out 2>&1 &
X=$!
export DISPLAY=:0
i=0; while [ ! -S /tmp/.X11-unix/X0 ] && [ $i -lt 100 ]; do sleep 0.1; i=$((i+1)); done
[ -e /etc/wifi/apagado ] || sh /root/red.sh si > /root/red.txt 2>&1 &
xrdb -merge /root/.Xresources
( while kill -0 $X 2>/dev/null; do icewm; sleep 1; done ) > /root/icewm.txt 2>&1 &
[ -e /root/.config/koreader/.tablet-5 ] || ( cd /opt/koreader/lib/koreader && ./luajit /root/preajustes.lua ) > /root/preajustes.txt 2>&1
fallas=0; res=falla
while [ $fallas -lt 3 ]; do
  t0=$(date +%s)
  sh /root/abrir-lector.sh & K=$!
  while kill -0 $K 2>/dev/null && kill -0 $X 2>/dev/null && [ ! -f /run/tableta/pedido ]; do sleep 1; done
  if [ -f /run/tableta/pedido ]; then
    res=$(cat /run/tableta/pedido); L=$(pidof luajit); [ -n "$L" ] && kill -TERM $L && sleep 2; break
  fi
  kill -0 $X 2>/dev/null || break
  if [ $(( $(date +%s) - t0 )) -lt 20 ]; then fallas=$((fallas+1)); else fallas=0; fi
done
sh /root/musica.sh stop
kill $B $X 2>/dev/null; sleep 1; sync
echo "$res" > /root/resultado
