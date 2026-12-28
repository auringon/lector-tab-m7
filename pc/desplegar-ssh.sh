#!/bin/sh
# Como desplegar.sh pero por SSH (WiFi), sin cable ni adb: copia los binarios y archivos de Alpine y reinicia la tableta de forma limpia.
# No actualiza lo que vive fuera de Alpine (entrar.sh, lector.sh, tinit, /system): eso sigue necesitando adb o instala-tinit.sh.
set -e
. "$(dirname "$0")/_comun.sh"
. "$(dirname "$0")/_ssh.sh" || exit 1
BUILD_ARM="${BUILD_ARM:-$HOME/respaldos-tablet/build-arm}"
sh "$RAIZ/pc/compilar-arm.sh"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/n/fuentes"
cp "$BUILD_ARM"/tableta "$BUILD_ARM"/botones "$BUILD_ARM"/papel "$BUILD_ARM"/dependencias "$BUILD_ARM"/lector-arranque "$BUILD_ARM"/lector-c "$T/n/"
cp "$RAIZ"/tablet/red.sh "$RAIZ"/tablet/musica.sh "$RAIZ"/tablet/paquetes.sh "$T/n/"
cp "$RAIZ"/lector-c/fuentes/*.ttf "$T/n/fuentes/"
( cd "$T/n" && sha256sum tableta botones papel dependencias lector-arranque lector-c > SHA256SUMS )
tar -C "$T/n" -cf "$T/carga.tar" .
TSSH 'D=$(mktemp -d /root/despliegue.XXXXXX) || exit 1
  trap "rm -rf -- \"\$D\"" EXIT
  cd "$D" && tar -xf - && sha256sum -c SHA256SUMS >/dev/null && chmod 755 * && \
  for b in tableta botones papel dependencias lector-arranque; do cp $b /root/$b.new && mv /root/$b.new /root/$b || exit 1; done && \
  mkdir -p /root/lector-c && cp lector-c /root/lector-c/lector-c.new && mv /root/lector-c/lector-c.new /root/lector-c/lector-c && \
  cp red.sh musica.sh paquetes.sh /root/ && chmod 755 /root/*.sh && \
  mkdir -p /usr/share/fonts/inter && cp fuentes/*.ttf /usr/share/fonts/inter/ && \
  echo reiniciar > /run/tableta/pedido && echo "instalado; reinicio limpio en curso"' < "$T/carga.tar"
