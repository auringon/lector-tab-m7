#!/system/bin/sh
set -e
# En la tablet (adb root): pone en /vendor una politica SELinux precompilada (la que el kernel tiene cargada ahora) y el hash del
# sistema actual. Asi la primera etapa de init no recompila la politica (ahorra ~2 s por arranque).
# Hay que repetirlo si cambia /system/etc/selinux (otra GSI). Revertir: sh instala-sepolicy.sh revertir
V=/vendor/etc/selinux
mount -o remount,rw /vendor || exit 1
trap 'sync; mount -o remount,ro /vendor 2>/dev/null' EXIT
if [ "$1" = revertir ]; then
  cp -p $V/precompiled_sepolicy.orig $V/precompiled_sepolicy; cp -p $V/precompiled_sepolicy.plat_and_mapping.sha256.orig $V/precompiled_sepolicy.plat_and_mapping.sha256
else
  [ -e $V/precompiled_sepolicy.orig ] || cp -p $V/precompiled_sepolicy $V/precompiled_sepolicy.orig
  [ -e $V/precompiled_sepolicy.plat_and_mapping.sha256.orig ] || cp -p $V/precompiled_sepolicy.plat_and_mapping.sha256 $V/precompiled_sepolicy.plat_and_mapping.sha256.orig
  cat /sys/fs/selinux/policy > $V/precompiled_sepolicy.new; mv $V/precompiled_sepolicy.new $V/precompiled_sepolicy
  cp /system/etc/selinux/plat_and_mapping_sepolicy.cil.sha256 $V/precompiled_sepolicy.plat_and_mapping.sha256
fi
chmod 644 $V/precompiled_sepolicy $V/precompiled_sepolicy.plat_and_mapping.sha256
chcon u:object_r:vendor_configs_file:s0 $V/precompiled_sepolicy $V/precompiled_sepolicy.plat_and_mapping.sha256
ls -lZ $V | grep precompiled
