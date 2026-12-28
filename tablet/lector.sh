#!/system/bin/sh
# Lo llama lector-arranque.sh. El trabajo lo hace el binario "tableta arranque" (C, ver t_arranque.c).
# Codigo de salida: 0 = apagar/reiniciar en curso, 1 = falla (lector-arranque.sh reintenta)
exec /data/linux/alpine/root/tableta arranque
