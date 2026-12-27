#!/bin/sh
# Abre una ventana encima de KOReader y espera a que se cierre: ventana.sh navegador | archivos
unset LC_ALL LD_LIBRARY_PATH LD_PRELOAD SDL_FULLSCREEN SDL_VIDEO_DRIVER SDL_RENDER_DRIVER
export DISPLAY=:0; cd /root; rm -f /tmp/abrir
case "$1" in
  navegador)
    N=$(cat /root/.navegador 2>/dev/null)
    case "${N:-firefox}" in
      firefox) ALSA_CONFIG_PATH=/root/firefox-asound.conf MOZ_USE_XINPUT2=1 MOZ_CRASHREPORTER_DISABLE=1 LANG=es_ES.UTF-8 firefox-esr --profile /root/.mozilla/lector > /root/navegador.txt 2>&1 & C=firefox;;
      *) netsurf & C=netsurf;;
    esac;;
  archivos) pcmanfm /root/libros & C=pcmanfm;;
  terminal) ( sleep 2; sh /root/teclado.sh ) &
    xterm -fa 'DejaVu Sans Mono' -fs 10 -e su -l emax -s /bin/bash & C=xterm;;
  *) exit 1;;
esac
P=$!
python3 /root/tablet.py $P $C & B=$!
wait $P
kill $B $(pidof svkbd-mobile-intl) 2>/dev/null
exit 0
