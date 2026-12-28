#!/system/bin/sh
# Entra a Alpine: sh /data/linux/entrar.sh 'comando'   (sin comando: shell interactivo). Lo hace "tableta entrar" (C, t_arranque.c).
exec /data/linux/alpine/root/tableta entrar "$@"
