#!/bin/sh
# Abre una ventana encima de KOReader y espera a que se cierre: ventana.sh navegador | archivos | terminal
unset LC_ALL LD_LIBRARY_PATH LD_PRELOAD SDL_FULLSCREEN SDL_VIDEO_DRIVER SDL_RENDER_DRIVER
export DISPLAY=:0; cd /root; rm -f /tmp/abrir
case "$1" in
  navegador)
    # Badwolf (WebKitGTK): sin sandbox (bwrap no funciona en este kernel) ni GL (no hay DRI3)
    WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 WEBKIT_DISABLE_COMPOSITING_MODE=1 WEBKIT_DISABLE_DMABUF_RENDERER=1 \
      GSETTINGS_BACKEND=memory XDG_RUNTIME_DIR=/tmp/run LANG=es_ES.UTF-8 badwolf https://html.duckduckgo.com/html > /root/navegador.txt 2>&1 & C=badwolf;;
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
