#!/bin/sh
# Arma el sistema completo en armado/ desde cero: descarga, verifica sha256 y copia.
# No incluye binarios descargados en el repo (armado/ esta en .gitignore).
# Uso: ./armar.sh            (requiere curl, tar, xz; host Linux recomendado)
set -eu
RAIZ=$(cd "$(dirname "$0")" && pwd)
ARMADO="${ARMADO:-$RAIZ/armado}"
CACHE="${CACHE:-$RAIZ/cache}"
mkdir -p "$CACHE"

ALPINE_URL=https://dl-cdn.alpinelinux.org/alpine/v3.25/releases/armv7/alpine-minirootfs-3.25.1-armv7.tar.gz
ALPINE_SHA=8613f913a130001b88e2477f6c032da5c170eb7854aff9a5f3e25c6225235469
KOREADER_URL=https://github.com/koreader/koreader/releases/download/v2026.07.1/koreader-linux-armhf-v2026.07.1.tar.xz
KOREADER_SHA=4a5f010dc2f6c70c3fa46acd23a1f665720d3a4f3692882f4995c2029a56fa73
LANGPACK_URL=https://ftp.mozilla.org/pub/firefox/releases/153.9.0esr/linux-x86_64/xpi/es-AR.xpi
LANGPACK_SHA=9eb1eb5ac9b43272530b4098316b55d7bda1e6c32b1ebe9c95be3913276224dc

sha256_de() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }

# descargar <url> <sha256> <destino>: baja si falta y verifica; si no coincide, falla.
descargar() {
    if [ ! -f "$3" ]; then curl -fL --retry 3 -o "$3.part" "$1" && mv "$3.part" "$3"; fi
    got=$(sha256_de "$3")
    if [ "$got" != "$2" ]; then echo "sha256 no coincide: $3 ($got)" >&2; rm -f "$3"; exit 1; fi
    echo "ok sha256: $(basename "$3")"
}

descargar "$ALPINE_URL" "$ALPINE_SHA" "$CACHE/alpine-minirootfs-3.25.1-armv7.tar.gz"
descargar "$KOREADER_URL" "$KOREADER_SHA" "$CACHE/koreader-linux-armhf-v2026.07.1.tar.xz"
descargar "$LANGPACK_URL" "$LANGPACK_SHA" "$CACHE/langpack-es-AR.xpi"

# Sistema base y KOReader (extraidos en su propia carpeta)
rm -rf "$ARMADO" && mkdir -p "$ARMADO/alpine/opt/koreader" "$ARMADO/n"
tar -xzf "$CACHE/alpine-minirootfs-3.25.1-armv7.tar.gz" -C "$ARMADO/alpine" --no-same-owner
tar -xJf "$CACHE/koreader-linux-armhf-v2026.07.1.tar.xz" -C "$ARMADO/alpine/opt/koreader" --no-same-owner

# Archivos propios (mismo diseno que reinicia.sh)
T="$RAIZ/tablet"
cp -r "$T/." "$ARMADO/n/"
for f in papel.c ventana.sh abrir.sh preajustes.lua botones.c novt.c xorg.conf sesion.sh \
         parche.lua abrir-lector.sh red.sh red-evento.sh musica.sh musica-mpv.lua sonido.sh paquetes.sh escritorio/teclado.sh \
         escritorio/tablet.py escritorio/abriendo.raw; do
    cp "$T/$f" "$ARMADO/alpine/root/"
done
cp "$T/entrar.sh" "$T/lector.sh" "$ARMADO/"
chmod 755 "$ARMADO"/*.sh "$ARMADO"/alpine/root/*.sh
cp "$T/escritorio/Xresources" "$ARMADO/alpine/root/.Xresources"
mkdir -p "$ARMADO/alpine/usr/lib/firefox-esr/distribution"
cp "$T/escritorio/firefox/policies.json" "$ARMADO/alpine/usr/lib/firefox-esr/distribution/"
cp "$CACHE/langpack-es-AR.xpi" "$ARMADO/alpine/usr/lib/firefox-esr/distribution/"
cp -r "$T/tableta.koplugin" "$T/../simpleui.koplugin" "$ARMADO/alpine/opt/koreader/lib/koreader/plugins/"

# Paquetes Alpine: requiere qemu-arm-static para ejecutar apk dentro del chroot armv7.
if command -v qemu-arm-static >/dev/null 2>&1; then
    cp "$(command -v qemu-arm-static)" "$ARMADO/alpine/usr/bin/"
    pkgs=$(grep -v '^#' "$RAIZ/paquetes.txt" | tr '\n' ' ')
    # Sin -it: el chroot de armado no tiene tty; resolucion de paquetes por apk.
    chroot "$ARMADO/alpine" /usr/bin/qemu-arm-static /bin/sh -c "apk add --no-cache $pkgs"
else
    echo "AVISO: falta qemu-arm-static; los paquetes NO se instalaron."
    echo "En la tableta: sh entrar.sh 'apk add --no-cache $(grep -v '^#' "$RAIZ/paquetes.txt" | tr '\n' ' ')'"
fi
echo "armado listo en $ARMADO"
