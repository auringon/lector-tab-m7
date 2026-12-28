mkdir -p /etc/doas.d; echo 'permit persist :wheel as root' > /etc/doas.d/wheel.conf.n && chmod 600 /etc/doas.d/wheel.conf.n && mv /etc/doas.d/wheel.conf.n /etc/doas.d/wheel.conf#!/bin/sh
# Dentro de Alpine (idempotente): usuarios root y emax. emax usa doas CON su clave (permit persist, sin nopass); la clave se
# pone con passwd (nunca va en el repo). Sin clave la cuenta queda bloqueada y doas no sirve: el acceso root sigue siendo adb root.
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
# navegador: usuario sin privilegios para Badwolf (sin wheel/doas, sin grupos extra); perfil y cookies en su home
id navegador > /dev/null 2>&1 || adduser -D -u 1001 -s /bin/sh navegador
# Android (kernel con paranoid network): sin el grupo aid_inet (3003) no hay sockets de red; es el unico grupo extra
grep -q '^aid_inet:' /etc/group || addgroup -g 3003 aid_inet
addgroup navegador aid_inet 2> /dev/null
mkdir -p /home/navegador; chown navegador:navegador /home/navegador; chmod 700 /home/navegador
