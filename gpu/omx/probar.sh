#!/bin/bash
# Prepara el chroot (nodos, binds) y ejecuta omxdec en la tableta.  uso: probar.sh in.h264 W H out.yuv|-
# Requiere adb root (~/respaldos-tablet/adbt) y el fuente omxdec.c en este directorio.
A=~/respaldos-tablet/adbt; D=$(dirname "$(readlink -f "$0")"); R=/data/linux/alpine
$A shell "sh /data/linux/entrar.sh 'mkdir -p /tmp/omx'; mkdir -p $R/vendor $R/system
grep -q ' $R/vendor ' /proc/mounts || mount -o bind /vendor $R/vendor
grep -q ' $R/system ' /proc/mounts || mount -o bind /system $R/system
for n in Vcodec mtk_cmdq mdp_sync; do [ -e $R/dev/\$n ] || { set -- \$(stat -c '%t %T' /dev/\$n); mknod -m 666 $R/dev/\$n c \$((0x\$1)) \$((0x\$2)); }; done"
$A push "$D/omxdec.c" $R/tmp/omx/omxdec.c >/dev/null; $A push "$1" $R/tmp/omx/entrada.h264 >/dev/null
[[ "$2" =~ ^[0-9]+$ && "$3" =~ ^[0-9]+$ && "$4" =~ ^[A-Za-z0-9_./-]+$ ]] || { echo "uso: probar.sh in.h264 W H out.yuv|-"; exit 1; }
T=$(mktemp); trap 'rm -f "$T"' EXIT
cat > "$T" <<'F'
. /opt/hybris/env.sh; cd /tmp/omx
[ omxdec.c -nt omxdec ] && gcc -O2 -o omxdec omxdec.c -L/opt/hybris/lib -lhybris-common -ldl -lpthread
timeout 60 ./omxdec "$@" 2>&1 | grep -vE '^Empty|^Fill|ion_client' | tail -40
F
$A push "$T" $R/tmp/omx/inner.sh >/dev/null
shift
$A shell "sh /data/linux/entrar.sh 'sh /tmp/omx/inner.sh /tmp/omx/entrada.h264 $*'; dmesg | grep -iE 'oops|panic|BUG:' | tail -3"
