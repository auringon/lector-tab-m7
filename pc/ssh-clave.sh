#!/bin/sh
# Crea (si falta) el par de claves ed25519 para entrar a la tableta por SSH. La privada queda en ~/respaldos-tablet/ssh (nunca en el repo);
# desplegar.sh sube la publica a la tableta (/root/.ssh/authorized_keys) y dropbear solo acepta esa clave (sin contrasena).
D="$HOME/respaldos-tablet/ssh"; mkdir -p "$D"; chmod 700 "$D"
[ -f "$D/tableta" ] || ssh-keygen -q -t ed25519 -N "" -C "pc-a-tableta" -f "$D/tableta"
chmod 600 "$D/tableta"; echo "clave publica: $D/tableta.pub"
