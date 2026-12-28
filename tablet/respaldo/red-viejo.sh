#!/bin/sh
# WiFi sin Android: red.sh si | no
unset LC_ALL LD_LIBRARY_PATH LD_PRELOAD; chmod 755 /root/red-evento.sh
W="wpa_cli -p /run/wpa -i wlan0"
matar() { [ -s $1 ] && kill $(cat $1) 2>/dev/null; rm -f $1; }
matar /run/wpa_cli.pid; matar /run/udhcpc.pid; matar /run/wpa.pid; sleep 0.5
if [ "$1" = no ]; then ip addr flush dev wlan0; ip link set wlan0 down; touch /etc/wifi/apagado; exit 0; fi
rm -f /etc/wifi/apagado; mkdir -p /run/wpa; rm -f /run/wpa/wlan0
i=0; while [ ! -e /sys/class/net/wlan0 ] && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done # el chip se enciende en paralelo al arranque
ip link set wlan0 up || exit 1
# las reglas de Android rechazan todo lo que no arme su propio servicio de red
ip rule | grep -q '^1:' || ip rule add pref 1 lookup main
wpa_supplicant -B -P /run/wpa.pid -i wlan0 -D nl80211 -c /etc/wifi/redes.conf || exit 1
$W -B -P /run/wpa_cli.pid -a /root/red-evento.sh
