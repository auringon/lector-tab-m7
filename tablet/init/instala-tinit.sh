#!/bin/sh
# En la PC: sh tablet/init/instala-tinit.sh [activar|desactivar]   (ADB=ruta al adb de la tablet, p. ej. ~/respaldos-tablet/adbt)
# activar: guarda las propiedades de Android, instala tinit en /system/bin y crea /cache/tinit.modo (+ tinit.adb: adb root sin auth)
# desactivar: borra los marcadores; la tablet arranca con el init de Android (tinit ya no hace nada mas que cederle el control)
# activar --adb-root: ademas crea /cache/tinit.adb = adb root SIN autenticacion por USB (ro.adb.secure no se aplica); por defecto NO hay adb
# Requisito: boot con `init=/system/bin/tinit` en la cmdline (kernel/reempaquetar-boot.sh --agregar "init=/system/bin/tinit").
set -e
A=${ADB:-adb}; AQUI=$(cd "$(dirname "$0")" && pwd)
case "$1:$2" in activar:|activar:--adb-root|desactivar:) ;; *) echo "uso: $0 activar [--adb-root] | desactivar" >&2; exit 2 ;; esac
ADBROOT=0; [ "$2" = --adb-root ] && ADBROOT=1
if [ "$1" = desactivar ]; then "$A" shell 'set -e; rm -f /cache/tinit.modo /cache/tinit.adb /cache/tinit.try; sync'; exit 0; fi
sh "$AQUI/../../pc/compilar-tinit.sh" || exit 1
"$A" push "$AQUI/../arranque/snapshot-props.sh" /data/local/tmp/sp.sh > /dev/null
"$A" push "$HOME/respaldos-tablet/build-arm/tinit" /data/local/tmp/tinit > /dev/null
"$A" shell 'set -e; sh /data/local/tmp/sp.sh; trap "mount -o remount,ro /" EXIT; mount -o remount,rw /; cat /data/local/tmp/tinit > /system/bin/tinit.new; chmod 755 /system/bin/tinit.new; mv /system/bin/tinit.new /system/bin/tinit; sync; mount -o remount,ro /; trap - EXIT; rm -f /data/local/tmp/sp.sh /data/local/tmp/tinit; echo 0 > /data/linux/intentos; rm -f /cache/tinit.try /cache/tinit.log; rm -f /cache/tinit.adb; [ '$ADBROOT' = 1 ] && echo 1 > /cache/tinit.adb; echo 1 > /cache/tinit.modo; sync; ls -l /system/bin/tinit /cache/tinit.modo'
