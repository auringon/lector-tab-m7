#!/bin/sh
# Lo llama wpa_cli: wlan0 CONNECTED | DISCONNECTED
[ -s /run/udhcpc.pid ] && kill $(cat /run/udhcpc.pid) 2>/dev/null; rm -f /run/udhcpc.pid
if [ "$2" = CONNECTED ]; then
  udhcpc -b -i wlan0 -t 5 -T 2 -p /run/udhcpc.pid > /root/dhcp.txt 2>&1
  ( timeout 40 ntpd -n -q -p pool.ntp.org && hwclock -w -u -f /dev/rtc0 ) > /root/hora.txt 2>&1 &
else ip addr flush dev wlan0; fi
