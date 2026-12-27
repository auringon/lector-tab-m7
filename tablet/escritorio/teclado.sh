#!/bin/sh
# muestra u oculta el teclado
P=$(pidof svkbd-mobile-intl) && { kill $P; exit; }
exec svkbd-mobile-intl -d -fn 'Inter 18pt:pixelsize=24' -g 600x330+0+605
