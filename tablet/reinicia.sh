# instala lo que hay en /data/linux/n y reinicia la sesion (con tinit, reinicia la tablet de forma limpia)
set -e
cd /data/linux; H=alpine/root; N=n
(cd "$N/bin" && sha256sum -c SHA256SUMS >/dev/null) || { echo 'binarios faltantes o corruptos'; exit 1; }
for b in tableta botones lector-arranque papel dependencias lector-c; do [ -s "$N/bin/$b" ] || exit 1; done
for p in $(ps -A -o PID,ARGS | grep -E 'lector-arranque|lector\.sh|tableta (arranque|sesion)' | grep -v grep | awk '{print $1}'); do kill -9 "$p" || :; done
cp $N/entrar.sh $N/lector.sh .
cp $N/red.sh $N/musica.sh $N/paquetes.sh $H/; chmod 755 $H/*.sh
mkdir -p alpine/usr/bin; cp $N/pk alpine/usr/bin/; chmod 755 alpine/usr/bin/pk
mkdir -p alpine/usr/share/fonts/inter; cp $N/fuentes/*.ttf alpine/usr/share/fonts/inter/; chmod 755 alpine/usr/share/fonts/inter; chmod 644 alpine/usr/share/fonts/inter/*
[ -e alpine/dev/mtk_disp_mgr ] || mknod -m 600 alpine/dev/mtk_disp_mgr c 235 0
# clave publica para SSH (la genera pc/ssh-clave.sh); sin ella dropbear no se abre
[ -e $N/authorized_keys ] && { mkdir -p -m 700 $H/.ssh; cp $N/authorized_keys $H/.ssh/authorized_keys; chmod 600 $H/.ssh/authorized_keys; }
# Binarios compilados en la PC (pc/compilar-arm.sh) y copiados a $N/bin por pc/desplegar.sh: aqui NO se invoca gcc.
cp $N/bin/tableta $H/tableta.new && cp $N/bin/botones $H/botones.new && chmod 755 $H/tableta.new $H/botones.new \
  && for b in lector-arranque papel dependencias; do cp $N/bin/$b $H/$b.new && chmod 755 $H/$b.new && mv $H/$b.new $H/$b || exit 1; done \
  && { mkdir -p $H/lector-c && cp $N/bin/lector-c $H/lector-c/lector-c.new && chmod 755 $H/lector-c/lector-c.new && mv $H/lector-c/lector-c.new $H/lector-c/lector-c; } \
  || { echo 'binarios faltantes o corruptos: no se instala nada'; exit 1; }
mv $H/tableta.new $H/tableta; mv $H/botones.new $H/botones
# usuario sin privilegios para el navegador (w3m): uid 1001; aid_inet (3003) es el grupo que Android exige para tener red
sh entrar.sh 'set -e; id navegador >/dev/null 2>&1 || adduser -D -u 1001 -s /bin/sh navegador; grep -q "^aid_inet:" /etc/group || addgroup -g 3003 aid_inet; id -Gn navegador | tr " " "\n" | grep -qx aid_inet || addgroup navegador aid_inet; mkdir -p /home/navegador; chown 1001:1001 /home/navegador; chmod 700 /home/navegador' > /dev/null 2>&1
# con tinit no hay servicio que relance la sesion: reinicio limpio y arranca con los archivos nuevos
if [ "$(tr '\0' ' ' < /proc/1/cmdline)" = "/system/bin/tinit " ]; then
  echo "tinit: reinicio limpio"; sync; $H/tableta limpiar > /dev/null 2>&1; sync; echo u > /proc/sysrq-trigger; echo b > /proc/sysrq-trigger; exit 0
fi
kill $(pidof botones) $(pidof lector-c) || :; sleep 1
setsid nohup sh /data/linux/lector.sh > /data/linux/lector.txt 2>&1 < /dev/null &
i=0; while [ $i -lt 40 ] && ! pidof lector-c > /dev/null; do sleep 1; i=$((i+1)); done; sleep 3; echo "lector: $i s"
ps -A -o RSS,NAME | grep -E 'lector-c|botones|wpa|udhcpc|dropbear'
cat $H/red.txt $H/papel.txt $H/lector-c.txt | tail -20
