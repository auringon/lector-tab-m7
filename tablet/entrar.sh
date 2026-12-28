#!/system/bin/sh
# Entra a Alpine: sh /data/linux/entrar.sh 'comando'   (sin comando: shell interactivo)
# Lo hace "tableta entrar" (C, t_arranque.c); si falta el binario queda el script viejo como respaldo.
T=/data/linux/alpine/root/tableta
[ -x $T ] && exec $T entrar "$@"
exec sh /data/linux/entrar-viejo.sh "$@"
