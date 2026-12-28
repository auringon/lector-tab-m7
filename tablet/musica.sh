#!/bin/sh
# Motor de musica: mpv sin video, salida ALSA hw:0,0 en s16 (con S32 va a mitad de velocidad). Uso: musica.sh start|stop
unset LC_ALL LD_LIBRARY_PATH LD_PRELOAD
S=/tmp/musica.sock
P=/tmp/musica.pid
case "$1" in
start)
  if [ -f $P ] && kill -0 "$(cat $P)" 2>/dev/null; then exit 0; fi
  rm -f $S
  # Formato de salida FIJO (48k estereo s16) y gapless: mpv no reabre ni resetea el AFE entre temas de distinta
  # frecuencia (antes cada cambio dejaba un hueco de 30-70 ms = "golpecito"; medido con el loopback DL1_AWB: 2 huecos -> 0).
  # nice -5: el hilo de audio compite con el navegador/KOReader; el buffer del driver MT6580 esta topado en 4096 frames (85 ms).
  nice -n -5 mpv --no-video --no-terminal --idle=yes --really-quiet --ao=alsa --audio-device=alsa/hw:0,0 \
    --audio-format=s16 --audio-samplerate=48000 --audio-channels=stereo --gapless-audio=yes --audio-buffer=0.5 \
    --alsa-buffer-time=170000 --alsa-periods=4 --volume=50 --script=/root/musica-mpv.lua --input-ipc-server=$S >/tmp/musica.err 2>&1 &
  echo $! > $P ;;
stop)
  if [ -f $P ]; then kill "$(cat $P)" 2>/dev/null; fi
  rm -f $P $S /tmp/sonando; sh /root/sonido.sh off ;;
esac
