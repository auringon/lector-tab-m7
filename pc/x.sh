#!/bin/sh
# Ejecuta ordenes dentro del escritorio: x.sh "ordenes de shell"
# Variables: ADB (por defecto adb)
. "$(dirname "$0")/_comun.sh"
[ $# -ge 1 ] || { echo "uso: x.sh \"ordenes\"" >&2; exit 2; }
timeout 60 "$ADB" shell "sh /data/linux/entrar.sh 'export DISPLAY=:0 LANG=es_ES.UTF-8; $1'"
