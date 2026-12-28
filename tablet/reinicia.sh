# instala lo que hay en /data/linux/n y reinicia la sesion sin reiniciar la tablet
cd /data/linux; H=alpine/root; N=n
for p in $(ps -A -o PID,ARGS | grep -E 'lector-arranque|lector\.sh|sesion\.sh|tableta (arranque|sesion)' | grep -v grep | awk '{print $1}'); do kill -9 $p; done
for q in cage Xwayland android.hardware.graphics.composer@2.1-service udevd; do p=$(pidof $q) && kill -9 $p; done
cp $N/entrar.sh $N/lector.sh $N/respaldo/entrar-viejo.sh $N/respaldo/lector-viejo.sh .
cp $N/usuarios.sh $H/; chmod 755 $H/usuarios.sh; sh entrar.sh "sh /root/usuarios.sh" > /dev/null 2>&1
cp $N/papel.c $N/ventana.sh $N/abrir.sh $N/preajustes.lua $N/botones.c $N/novt.c $N/xorg.conf $N/sesion.sh $N/parche.lua $N/abrir-lector.sh $N/red.sh $N/red-evento.sh $N/musica.sh $N/sonido.sh $N/musica-mpv.lua $N/paquetes.sh $N/escritorio/teclado.sh $N/pk $N/respaldo/red-viejo.sh $N/respaldo/musica-viejo.sh $N/arranque/lector-arranque.c $N/tableta.c $N/tableta.h $N/t_*.c $N/barra.c $N/cabeceras.sh $N/escritorio/abriendo.raw $H/
chmod 755 $H/*.sh # desde Windows llegan sin permiso y el WiFi se quedaba sin direccion
mkdir -p alpine/usr/bin; cp $N/pk alpine/usr/bin/; chmod 755 alpine/usr/bin/pk
cp $N/escritorio/Xresources $H/.Xresources
mkdir -p $H/.local/share/applications $H/.icewm/themes/tablet $H/.config/gtk-3.0 $H/.config/pcmanfm/default $H/.config/libfm
cp $N/escritorio/aplicaciones/leer.desktop $H/.local/share/applications/; cp $N/escritorio/aplicaciones/mimeapps.list $H/.config/
cp -r $N/escritorio/icewm/* $H/.icewm/
cp $N/escritorio/gtk-3.0/* $H/.config/gtk-3.0/; cp $N/escritorio/pcmanfm/pcmanfm.conf $H/.config/pcmanfm/default/; cp $N/escritorio/libfm/* $H/.config/libfm/
cp -r $N/tableta.koplugin $N/simpleui.koplugin alpine/opt/koreader/lib/koreader/plugins/
mkdir -p alpine/usr/share/fonts/inter; cp $N/simpleui.koplugin/fonts/inter/Inter_18pt-Regular.ttf $N/simpleui.koplugin/fonts/inter/Inter_18pt-Bold.ttf alpine/opt/koreader/lib/koreader/fonts/nerdfonts/symbols.ttf alpine/usr/share/fonts/inter/; chmod 755 alpine/usr/share/fonts/inter; chmod 644 alpine/usr/share/fonts/inter/*; sh entrar.sh fc-cache # misma letra e iconos en todas las pantallas
mkdir -p $H/.config/koreader/patches; cp $N/patches/2-libros.lua $H/.config/koreader/patches/
[ -e alpine/dev/mtk_disp_mgr ] || mknod -m 600 alpine/dev/mtk_disp_mgr c 235 0
# Binarios compilados en la PC (pc/compilar-arm.sh) y copiados a $N/bin por pc/desplegar.sh: aqui NO se invoca gcc.
# Modo de respaldo: con $N/COMPILAR_EN_TABLETA (desplegar.sh con COMPILAR_EN_TABLETA=1) se compila aqui como antes.
LUA='/opt/koreader/lib/koreader/luajit parche.lua && /opt/koreader/lib/koreader/luajit -e "assert(loadfile(\"/opt/koreader/lib/koreader/plugins/tableta.koplugin/main.lua\")) for _, f in ipairs{ \"piezas\", \"wifi\", \"musica\", \"paquetes\" } do assert(loadfile(\"/opt/koreader/lib/koreader/plugins/tableta.koplugin/\" .. f .. \".lua\")) end"'
if [ -e $N/COMPILAR_EN_TABLETA ]; then
  sh entrar.sh "cd /root && gcc -O2 -Wall -static -o tableta.new tableta.c t_*.c && gcc -O2 -Wall -static -o lector-arranque lector-arranque.c && gcc -O2 -Wall -o botones.new botones.c && gcc -O2 -Wall -o papel papel.c && sh cabeceras.sh && gcc -O2 -Wall -o barra.new barra.c -I/root/inc -I/root/inc/freetype2 /usr/lib/libX11.so.6 /usr/lib/libXft.so.2 && gcc -O2 -shared -fPIC -o novt.new novt.c -ldl -lpthread && cp $N/arranque/dependencias.c . && gcc -O2 -Wall -o dependencias dependencias.c && $LUA"
else
  { cd $N/bin && sha256sum -c SHA256SUMS > /dev/null 2>&1; } && cd /data/linux \
    && cp $N/bin/tableta $H/tableta.new && cp $N/bin/botones $H/botones.new && cp $N/bin/barra $H/barra.new && cp $N/bin/novt.so $H/novt.new \
    && for b in lector-arranque papel dependencias; do cp $N/bin/$b $H/$b.new && chmod 755 $H/$b.new && mv $H/$b.new $H/$b || exit 1; done \
    && chmod 755 $H/tableta.new $H/botones.new $H/barra.new $H/novt.new \
    && { [ ! -e $N/bin/lector-c ] || { mkdir -p $H/lector-c && cp $N/bin/lector-c $H/lector-c/lector-c.new && chmod 755 $H/lector-c/lector-c.new && mv $H/lector-c/lector-c.new $H/lector-c/lector-c; }; } \
    && sh entrar.sh "cd /root && $LUA"
fi || { echo 'binarios faltantes o corruptos (o chequeo lua fallido): se relanza la sesion anterior'; cd /data/linux; setsid nohup sh /data/linux/lector.sh > /data/linux/lector.txt 2>&1 < /dev/null & exit 1; }
for q in luajit icewm pcmanfm badwolf svkbd-mobile-intl; do p=$(pidof $q) && kill $p; done; p=$(pidof barra) && kill $p; sleep 1; kill $(pidof botones) $(pidof Xorg); sleep 1
mv $H/tableta.new $H/tableta; mv $H/botones.new $H/botones; mv $H/barra.new $H/barra; mv $H/novt.new $H/novt.so
setsid nohup sh /data/linux/lector.sh > /data/linux/lector.txt 2>&1 < /dev/null &
i=0; while [ $i -lt 40 ] && ! { pidof luajit && [ -e alpine/run/tableta/pan ]; } > /dev/null; do sleep 1; i=$((i+1)); done; sleep 6; echo "lector: $i s"
ps -A -o RSS,NAME | grep -E 'Xorg|luajit|icewm|pcmanfm|botones|wpa|udhcpc'
cat $H/red.txt $H/papel.txt $H/preajustes.txt $H/icewm.txt $H/xorg.out $H/ko.txt | tail -30
