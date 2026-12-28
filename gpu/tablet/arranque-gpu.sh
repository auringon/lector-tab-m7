#!/system/bin/sh
# Lado Android del modo GPU (lo llama lector.sh si existe /data/linux/modo-gpu).
# Devuelve 0 si la sesion GPU corrio y dejo escrito alpine/root/resultado; 1 si hay que usar la sesion normal (Xorg).
L=/data/linux; R=$L/alpine
COMP=/vendor/bin/hw/android.hardware.graphics.composer@2.1-service
HWC=
fallo() { echo "GPU: $*"; [ -n "$HWC" ] && kill -9 $HWC 2>/dev/null; exit 1; }
[ -x "$COMP" ] && [ -d "$L/hal-libs" ] && [ -x "$R/opt/wlr/bin/cage" ] && [ -r "$R/opt/hybris/env.sh" ] || fallo "faltan piezas (composer, hal-libs, wlr o hybris)"
# servicios de Android que necesita el HWC2
for s in logd servicemanager hwservicemanager; do
  start $s
  i=0; while [ "$(getprop init.svc.$s)" != running ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i+1)); done
  [ "$(getprop init.svc.$s)" = running ] || fallo "$s no arranco"
done
LD_LIBRARY_PATH=$L/hal-libs:/system/lib:/vendor/lib $COMP &
HWC=$!
sleep 4
kill -0 $HWC 2>/dev/null || fallo "el composer termino"
sh $L/entrar.sh true
montado() { grep -q " $1 " /proc/mounts; }
nodo() { [ -e "$2" ] || { set -- "$1" "$2" $(stat -c '%t %T' "$1"); mknod -m 666 "$2" c $((0x$3)) $((0x$4)); }; }
mkdir -p $R/dev/graphics $R/vendor $R/system $R/dev/__properties__ $R/dev/socket
for n in binder hwbinder vndbinder ashmem; do [ -e /dev/$n ] && nodo /dev/$n $R/dev/$n; done
for d in /vendor /system /dev/__properties__ /dev/socket; do montado $R$d || mount -o bind $d $R$d || fallo "no pude montar $d"; done
rm -f $R/root/resultado $R/root/gpu.txt
t0=$(cut -d. -f1 /proc/uptime)
sh $L/entrar.sh 'sh /root/sesion-gpu.sh' > $L/gpu-sesion.txt 2>&1
t1=$(cut -d. -f1 /proc/uptime)
kill -9 $HWC 2>/dev/null
res=$(cat $R/root/resultado 2>/dev/null)
# apagar/reiniciar pedidos por el usuario cuentan siempre, aunque sean rapidos
case "$res" in apagar|reiniciar) exit 0;; esac
[ $((t1 - t0)) -ge 15 ] && [ -n "$res" ] && exit 0
echo "GPU: la sesion duro $((t1 - t0)) s con resultado '$res': se usa el modo normal"
exit 1
