#!/bin/sh
# Dentro de Alpine (idempotente): usuarios root y emax. emax puede usar doas sin clave; las claves se ponen con passwd.
apk info -e doas > /dev/null || apk add --no-cache doas > /dev/null
id emax > /dev/null 2>&1 || adduser -D -s /bin/bash -G users emax
for g in wheel audio video input; do
  grep -q "^$g:" /etc/group || addgroup -S $g
  addgroup emax $g 2> /dev/null
done
echo 'permit nopass :wheel' > /etc/doas.d/wheel.conf 2> /dev/null || { mkdir -p /etc/doas.d; echo 'permit nopass :wheel' > /etc/doas.d/wheel.conf; }
chmod 600 /etc/doas.d/wheel.conf
mkdir -p /home/emax; chown emax:users /home/emax
[ -e /home/emax/.profile ] || printf '%s\n' 'export PATH=$PATH:/usr/local/bin' 'export EDITOR=nano' "alias apk='doas apk'" "alias pk='doas pk'" > /home/emax/.profile
chown emax:users /home/emax/.profile
# libros accesibles para emax
[ -e /home/emax/libros ] || ln -s /root/libros /home/emax/libros
echo tableta > /etc/hostname
