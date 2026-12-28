#!/system/bin/sh
# Lo llama lector-arranque.sh. El trabajo lo hace el binario "tableta arranque" (C, ver t_arranque.c);
# si no existe o falla antes de abrir la sesion, se usa el script viejo (respaldo/lector-viejo.sh -> /data/linux/lector-viejo.sh).
# Codigo de salida: 0 = apagar/reiniciar en curso, 1 = falla (lector-arranque.sh reintenta)
T=/data/linux/alpine/root/tableta
if [ -x $T ]; then
  $T arranque; r=$?
  [ $r -lt 2 ] && exit $r
  echo "tableta arranque fallo ($r): se usa el script viejo"
fi
exec sh /data/linux/lector-viejo.sh
