#!/bin/sh
# Enciende o apaga la salida de audio (ampli del altavoz o de auriculares). Uso: sonido.sh on|off
# Sin reproduccion el ampli queda apagado.
unset LC_ALL LD_LIBRARY_PATH LD_PRELOAD
f() { amixer -c0 cset name="$1" "$2" >/dev/null 2>&1; }
case "$1" in
on)
  h=$(cat /sys/class/switch/h2w/state 2>/dev/null)
  if [ "${h:-0}" != "0" ]; then
    f Speaker_Amp_Switch Off
    f Audio_Amp_L_Switch On
    f Audio_Amp_R_Switch On
  else
    f Audio_Amp_L_Switch Off
    f Audio_Amp_R_Switch Off
    f Speaker_Amp_Switch On
  fi ;;
off)
  f Speaker_Amp_Switch Off
  f Audio_Amp_L_Switch Off
  f Audio_Amp_R_Switch Off ;;
esac
