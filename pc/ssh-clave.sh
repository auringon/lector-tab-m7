#!/bin/sh
# Prepara SSH a la tableta: (1) crea, si falta, el par ed25519 (la privada queda en ~/respaldos-tablet/ssh, nunca en el repo; desplegar.sh sube
# la publica a /root/.ssh/authorized_keys y dropbear solo acepta esa clave, sin contrasena); (2) FIJA la clave del host: la genera/lee en la
# tableta por adb (canal de confianza, USB) y la anota en known_hosts con el alias "tableta". Por red nunca se acepta una clave nueva.
# Uso: ADB=~/respaldos-tablet/adbt sh pc/ssh-clave.sh
set -e
umask 077
. "$(dirname "$0")/_comun.sh"
D="$HOME/respaldos-tablet/ssh"; mkdir -p "$D"; chmod 700 "$D"
[ -f "$D/tableta" ] || ssh-keygen -q -t ed25519 -N "" -C "pc-a-tableta" -f "$D/tableta"
chmod 600 "$D/tableta"; echo "clave publica: $D/tableta.pub"
K=$("$ADB" shell "sh /data/linux/entrar.sh 'mkdir -p /etc/dropbear; [ -s /etc/dropbear/dropbear_ed25519_host_key ] || dropbearkey -t ed25519 -f /etc/dropbear/dropbear_ed25519_host_key >/dev/null 2>&1; dropbearkey -y -f /etc/dropbear/dropbear_ed25519_host_key | grep ^ssh-'")
K=$(printf '%s' "$K" | tr -d '\r')
case "$K" in *'
'*) echo "respuesta de clave no valida" >&2; exit 1;; esac
case "$K" in ssh-ed25519\ *) printf 'tableta %s\n' "$K" > "$D/known_hosts"; echo "clave del host fijada en $D/known_hosts";; *) echo "no pude leer la clave del host por adb" >&2; exit 1;; esac
