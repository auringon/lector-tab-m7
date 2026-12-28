#!/bin/sh
# Ejecuta una orden dentro de Alpine en la tableta, por SSH:  pc/tab.sh 'ps; free -m'
. "$(dirname "$0")/_ssh.sh" || exit 1
TSSH "$@"
