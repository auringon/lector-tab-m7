#!/bin/sh
# Toque o arrastre sintetico en la tablet (pruebas): toque.sh X Y  |  toque.sh X0 Y0 X1 Y1   (pantalla 600x1024)
. "$(dirname "$0")/_comun.sh"
"$ADB" shell "echo $* > /data/linux/alpine/run/tableta/toque"
