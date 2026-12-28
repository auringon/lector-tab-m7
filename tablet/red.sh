#!/bin/sh
# WiFi sin Android: red.sh si | no. Lo hace "tableta red" (C, t_red.c); si falta el binario queda red-viejo.sh.
T=/root/tableta
[ -x $T ] && exec $T red "$@"
exec sh /root/red-viejo.sh "$@"
