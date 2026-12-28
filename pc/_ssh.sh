# La clave del host (dropbear) se fija por adb en pc/ssh-clave.sh (known_hosts con alias "tableta"): no se acepta nada por la red.
# Para cargar con: . "$(dirname "$0")/_ssh.sh"  -> define TSSH (ssh a la tableta por WiFi, solo con clave) y TIP.
# Clave: ~/respaldos-tablet/ssh/tableta (la crea pc/ssh-clave.sh). IP: $TABLETA_IP, o la ultima conocida (~/respaldos-tablet/ssh/ip),
# o se busca en la red local (primer equipo con el puerto 22 abierto que acepte nuestra clave y se llame "tableta").
SSHD="${SSHD:-$HOME/respaldos-tablet/ssh}"
_probar() { ssh -i "$SSHD/tableta" -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=3 -o HostKeyAlias=tableta -o StrictHostKeyChecking=yes -o UserKnownHostsFile="$SSHD/known_hosts" "root@$1" hostname 2>/dev/null | grep -qx tableta; }
TIP="${TABLETA_IP:-$(cat "$SSHD/ip" 2>/dev/null || :)}"
if [ -z "$TIP" ] || ! _probar "$TIP"; then
  PREF=$(ip -4 route get 1.1.1.1 2>/dev/null | sed -n 's/.* src \([0-9]*\.[0-9]*\.[0-9]*\)\..*/\1/p' | head -1)
  TIP=""
  for i in $(seq 1 254); do ( nc -z -w1 "$PREF.$i" 22 2>/dev/null && echo "$PREF.$i" ) & done > "$SSHD/.cand" 2>/dev/null; wait
  for c in $(cat "$SSHD/.cand"); do _probar "$c" && { TIP=$c; break; }; done; rm -f "$SSHD/.cand"
  [ -n "$TIP" ] && echo "$TIP" > "$SSHD/ip"
fi
[ -n "$TIP" ] || { echo "no encuentro la tableta por SSH (¿WiFi apagado?)" >&2; return 1 2>/dev/null || exit 1; }
TSSH() { ssh -i "$SSHD/tableta" -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=8 -o HostKeyAlias=tableta -o StrictHostKeyChecking=yes -o UserKnownHostsFile="$SSHD/known_hosts" "root@$TIP" "$@"; }
