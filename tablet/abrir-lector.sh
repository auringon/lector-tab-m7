#!/bin/sh
# Abre KOReader al frente (dibuja directo en la pantalla)
export SDL_FULLSCREEN=1 SDL_VIDEO_DRIVER=x11 SDL_RENDER_DRIVER=software KO_TABLETA=1
touch /run/tableta/directo; sleep 0.05
cat /root/abriendo.raw > /dev/fb0; printf x > /run/tableta/pan
sh /opt/koreader/bin/koreader > /root/ko.txt 2>&1
