#!/bin/sh
# Enciende o apaga la salida de audio (ampli del altavoz o de auriculares). Uso: sonido.sh on|off
# Sin reproduccion el ampli queda apagado.
unset LC_ALL LD_LIBRARY_PATH LD_PRELOAD
f() { amixer -c0 cset name="$1" "$2" >/dev/null 2>&1; }
case "$1" in
on)
  h=$(cat /sys/class/switch/h2w/state 2>/dev/null)
  # Ruta "receiver_output" de /vendor/etc/audio_device.xml: el altavoz de la M7 suena por el ampli EXTERNO
  # (con Speaker_Amp_Switch solo no sale nada: verificado grabando con el microfono)
  f Speaker_Amp_Switch Off
  f Audio_Amp_L_Switch On
  f Audio_Amp_R_Switch On
  if [ "${h:-0}" != "0" ]; then
    f Ext_Speaker_Amp_Switch Off
  else
    f Ext_Speaker_Amp_Switch On
  fi
  f Headset_PGAL_GAIN 6
  f Headset_PGAR_GAIN 6 ;;
off)
  f Speaker_Amp_Switch Off
  f Ext_Speaker_Amp_Switch Off
  f Audio_Amp_L_Switch Off
  f Audio_Amp_R_Switch Off ;;
esac
