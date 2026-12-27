# instala lo que hay en /data/linux/n y reinicia la sesion sin reiniciar la tablet
cd /data/linux; H=alpine/root; N=n
for p in $(ps -A -o PID,ARGS | grep -E 'lector-arranque|lector\.sh|sesion\.sh|sesion-gpu|arranque-gpu' | grep -v grep | awk '{print $1}'); do kill -9 $p; done
for q in cage Xwayland android.hardware.graphics.composer@2.1-service udevd; do p=$(pidof $q) && kill -9 $p; done
cp $N/entrar.sh $N/lector.sh .
cp $N/usuarios.sh $H/; chmod 755 $H/usuarios.sh; sh entrar.sh "sh /root/usuarios.sh" > /dev/null 2>&1
mkdir -p gpu; cp $N/gpu/arranque-gpu.sh gpu/; cp $N/gpu/sesion-gpu.sh $N/gpu/cliente-gpu.sh alpine/root/; chmod 755 alpine/root/sesion-gpu.sh alpine/root/cliente-gpu.sh
cp $N/papel.c $N/ventana.sh $N/abrir.sh $N/preajustes.lua $N/botones.c $N/novt.c $N/xorg.conf $N/sesion.sh $N/parche.lua $N/abrir-lector.sh $N/red.sh $N/red-evento.sh $N/musica.sh $N/sonido.sh $N/musica-mpv.lua $N/paquetes.sh $N/escritorio/teclado.sh $N/pk $N/yt $N/escritorio/tablet.py $N/escritorio/abriendo.raw $H/
chmod 755 $H/*.sh # desde Windows llegan sin permiso y el WiFi se quedaba sin direccion
mkdir -p alpine/usr/bin; cp $N/pk $N/yt alpine/usr/bin/; chmod 755 alpine/usr/bin/pk alpine/usr/bin/yt
cp $N/escritorio/Xresources $H/.Xresources
mkdir -p $H/.local/share/applications $H/.icewm/themes/tablet $H/.config/gtk-3.0 $H/.config/pcmanfm/default $H/.config/libfm
cp $N/escritorio/aplicaciones/leer.desktop $H/.local/share/applications/; cp $N/escritorio/aplicaciones/mimeapps.list $H/.config/
cp -r $N/escritorio/icewm/* $H/.icewm/
cp $N/escritorio/gtk-3.0/* $H/.config/gtk-3.0/; cp $N/escritorio/pcmanfm/pcmanfm.conf $H/.config/pcmanfm/default/; cp $N/escritorio/libfm/* $H/.config/libfm/; mkdir -p $H/.config/netsurf; cp $N/escritorio/netsurf/Choices $H/.config/netsurf/
mkdir -p $H/.mozilla/lector/chrome alpine/usr/lib/firefox-esr/distribution; cp $N/escritorio/firefox/user.js $H/.mozilla/lector/; cp $N/escritorio/firefox/chrome/userChrome.css $H/.mozilla/lector/chrome/; cp $N/escritorio/firefox/policies.json $N/escritorio/firefox/idioma/langpack-es-AR.xpi alpine/usr/lib/firefox-esr/distribution/
cp -r $N/tableta.koplugin $N/simpleui.koplugin alpine/opt/koreader/lib/koreader/plugins/
mkdir -p alpine/usr/share/fonts/inter; cp $N/simpleui.koplugin/fonts/inter/Inter_18pt-Regular.ttf $N/simpleui.koplugin/fonts/inter/Inter_18pt-Bold.ttf alpine/opt/koreader/lib/koreader/fonts/nerdfonts/symbols.ttf alpine/usr/share/fonts/inter/; sh entrar.sh fc-cache # misma letra e iconos en todas las pantallas
mkdir -p $H/.config/koreader/patches; cp $N/patches/2-libros.lua $H/.config/koreader/patches/
[ -e alpine/dev/mtk_disp_mgr ] || mknod -m 666 alpine/dev/mtk_disp_mgr c 235 0
sh entrar.sh 'cd /root && gcc -O2 -Wall -o botones.new botones.c && gcc -O2 -Wall -o papel papel.c && gcc -O2 -shared -fPIC -o novt.new novt.c -ldl -lpthread && /opt/koreader/lib/koreader/luajit parche.lua && /opt/koreader/lib/koreader/luajit -e "assert(loadfile(\"/opt/koreader/lib/koreader/plugins/tableta.koplugin/main.lua\")) for _, f in ipairs{ \"piezas\", \"wifi\", \"musica\", \"paquetes\" } do assert(loadfile(\"/opt/koreader/lib/koreader/plugins/tableta.koplugin/\" .. f .. \".lua\")) end"' || { echo 'compilacion fallida: se relanza la sesion anterior'; setsid nohup sh /data/linux/lector.sh > /data/linux/lector.txt 2>&1 < /dev/null & exit 1; }
for q in luajit icewm pcmanfm netsurf firefox-esr svkbd-mobile-intl; do p=$(pidof $q) && kill $p; done; for p in $(ps -A -o PID,ARGS | grep "tablet\.py" | grep -v grep | awk "{print \$1}"); do kill $p; done; sleep 1; kill $(pidof botones) $(pidof Xorg); sleep 1
mv $H/botones.new $H/botones; mv $H/novt.new $H/novt.so
setsid nohup sh /data/linux/lector.sh > /data/linux/lector.txt 2>&1 < /dev/null &
i=0; while [ $i -lt 40 ] && ! { pidof luajit && [ -e alpine/tmp/pan ]; } > /dev/null; do sleep 1; i=$((i+1)); done; sleep 6; echo "lector: $i s"
ps -A -o RSS,NAME | grep -E 'Xorg|luajit|icewm|pcmanfm|botones|wpa|udhcpc'
cat $H/red.txt $H/papel.txt $H/preajustes.txt $H/icewm.txt $H/xorg.out $H/ko.txt | tail -30
