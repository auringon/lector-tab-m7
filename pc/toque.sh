#!/bin/sh
# Toque o arrastre sintetico en la tablet (pruebas): toque.sh X Y  |  toque.sh X0 Y0 X1 Y1   (pantalla 600x1024)
. "$(dirname "$0")/_comun.sh"
case $# in 2|4) ;; *) exit 2;; esac
for coord do case "$coord" in ''|*[!0-9]*) exit 2;; esac; done
"$ADB" shell "echo $* > /data/linux/alpine/run/tableta/toque"
