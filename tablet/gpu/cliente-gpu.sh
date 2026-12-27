#!/bin/sh
# Lo lanza cage: corre como cliente X11 (XWayland). Sin las variables de libhybris.
cd /root; export TZ='<-03>3' LANG=es_ES.UTF-8
unset LD_LIBRARY_PATH LD_PRELOAD HYBRIS_LD_LIBRARY_PATH LIBEGL LIBGLESV1 LIBGLESV2 EGL_PLATFORM WAYLAND_DISPLAY
export SDL_FULLSCREEN=1 SDL_VIDEO_DRIVER=x11 SDL_RENDER_DRIVER=software
xrdb -merge /root/.Xresources
( while [ ! -f /tmp/pedido ]; do icewm; sleep 1; done ) > /root/icewm.txt 2>&1 &
fallas=0
while [ $fallas -lt 3 ] && [ ! -f /tmp/pedido ]; do
  t0=$(date +%s)
  sh /opt/koreader/bin/koreader
  if [ $(( $(date +%s) - t0 )) -lt 20 ]; then fallas=$((fallas+1)); else fallas=0; fi
done
