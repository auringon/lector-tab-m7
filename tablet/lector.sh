#!/system/bin/sh
# Detiene los servicios de fabrica que sobran y abre el lector. Al salir: apagar | reiniciar | falla
A=/data/linux/alpine
echo falla > $A/root/resultado
stop
for s in cameraserver camerahalserver media mediacodec mediadrm mediaextractor mediametrics drm incidentd statsd storaged perfprofd audioserver mnld bluetooth-1-0 wificond wpa_supplicant installd vr_hwc gatekeeperd vendor.drm-widevine-hal-1-1 vendor.drm-clearkey-hal-1-1 vendor.cas-hal-1-0 sensors-hal-1-0 bootanim vendor.hwcomposer-2-1 \
  keystore vendor.keymaster-3-0 vendor.gatekeeper-1-0 vendor.audio-hal-4-0 vendor.configstore-hal light-hal-2-0 vendor.usb-hal-1-1 vendor.wifi_hal_legacy \
  merged_hal_service dms-hal-1-0 nvram-hidl-1-1 pq-2-1 netdagent netd thermalservice hidl_memory health-hal-2-0 tombstoned istorageproxyd storage_proinfo \
  lmkd vold vndservicemanager hwservicemanager servicemanager logd; do stop $s; done

mkdir -p /data/media/0/Libros
sh /data/linux/entrar.sh true
mkdir -p $A/root/libros
grep -q " $A/root/libros " /proc/mounts || mount -o bind /data/media/0/Libros $A/root/libros
echo 0 > /sys/class/graphics/fb0/blank
echo 150 > /sys/class/leds/lcd-backlight/brightness
# Rendimiento (por defecto): los 4 nucleos siempre encendidos (sin latencia de hotplug), frecuencia minima 1.0 GHz,
# swap en zram agresivo y cache de archivos. Con /data/linux/modo-ahorro vuelve al ajuste anterior (mas bateria).
if [ -f /data/linux/modo-ahorro ]; then
  echo 3 > /proc/hps/num_base_perf_serv
  echo 1001000 > /sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq
else
  echo 4 > /proc/hps/num_base_perf_serv
  echo 1105000 > /sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq
  echo 40 > /proc/hps/up_threshold
  echo 100 > /proc/sys/vm/swappiness
  echo 50 > /proc/sys/vm/vfs_cache_pressure
  echo 8192 > /proc/sys/vm/min_free_kbytes
  echo 0 > /proc/sys/vm/page-cluster
  echo noop > /sys/block/mmcblk0/queue/scheduler
fi
echo 512 > /sys/block/mmcblk0/queue/read_ahead_kb
for l in $(cat /sys/power/wake_lock); do echo $l > /sys/power/wake_unlock; done
# al arrancar sin Android nadie enciende el chip WiFi
# si el WiFi esta apagado por el usuario no se espera al chip (ahorra hasta 15 s de arranque)
i=0; if [ ! -e $A/etc/wifi/apagado ]; then while [ ! -e /sys/class/net/wlan0 ] && [ $i -lt 15 ]; do echo 1 > /dev/wmtWifi; sleep 1; i=$((i+1)); done; fi
echo "wifi: $i intentos"
# modo GPU (opcional): existe /data/linux/modo-gpu. Si falla vuelve solo a la sesion normal y borra la marca
if [ -f /data/linux/modo-gpu ] && [ -r /data/linux/gpu/arranque-gpu.sh ]; then
  sh /data/linux/gpu/arranque-gpu.sh || { rm -f /data/linux/modo-gpu; for s in hwservicemanager servicemanager logd; do stop $s; done; sh /data/linux/entrar.sh 'sh /root/sesion.sh'; }
else
  sh /data/linux/entrar.sh 'sh /root/sesion.sh'
fi
r=$(cat $A/root/resultado); echo "resultado: $r"
chown -R media_rw:media_rw /data/media/0/Libros
sync
case "$r" in
  apagar) setprop sys.powerctl shutdown;;
  reiniciar) setprop sys.powerctl reboot;;
  *) exit 1;; # lector-arranque.sh reintenta
esac
