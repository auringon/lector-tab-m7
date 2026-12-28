#!/system/bin/sh
set -e
# En la tablet con Android arrancado (adb root): guarda una copia de las propiedades de Android en /data/linux/props.
# tinit etapa 1 (sin init de Android) la restaura en /dev/__properties__ para que los demonios de Android
# (adbd, wmt_*, wlan_assistant) lean sus propiedades como siempre. No va al repo: tiene serie/IMEI.
umask 077
rm -rf /data/linux/props.n; mkdir -p /data/linux/props.n || exit 1
cp -p /dev/__properties__/* /data/linux/props.n/ || exit 1
rm -rf /data/linux/props; mv /data/linux/props.n /data/linux/props; sync; ls /data/linux/props | wc -l
