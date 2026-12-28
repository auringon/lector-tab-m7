#!/bin/sh
# Motor de musica: musica.sh start|stop. Lo hace "tableta musica" (C, t_musica.c: lanza mpv y el demonio que guarda
# posiciones); si falta el binario queda musica-viejo.sh (mpv con musica-mpv.lua).
T=/root/tableta
[ -x $T ] && exec $T musica "$@"
exec sh /root/musica-viejo.sh "$@"
