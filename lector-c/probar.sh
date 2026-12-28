#!/bin/sh
# Copia lector-c/src a la tableta (/root/lector-c) y compila alli. Uso: sh lector-c/probar.sh [objetivo]   (por defecto: todo)
ADB="${ADB:-$HOME/respaldos-tablet/adbt}"
D=$(cd "$(dirname "$0")" && pwd)
R=/data/linux/alpine/root/lector-c
"$ADB" shell "mkdir -p $R" || exit 1
"$ADB" push "$D/cabeceras-c.sh" $R/ > /dev/null; "$ADB" shell "sh /data/linux/entrar.sh 'sh /root/lector-c/cabeceras-c.sh'"
for f in "$D"/src/* "$D"/compilar.sh; do "$ADB" push "$f" $R/ > /dev/null || exit 1; done
"$ADB" shell "sh /data/linux/entrar.sh 'cd /root/lector-c && nice -n 5 sh /root/lector-c/compilar.sh ${1:-prueba-doc} 2>&1 | tail -40'"
