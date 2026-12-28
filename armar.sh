#!/bin/sh
# Arma el sistema completo en armado/ desde cero: descarga, verifica sha256 y copia.
# No incluye binarios descargados en el repo (armado/ esta en .gitignore).
# Uso: ./armar.sh            (requiere curl, tar, xz; host Linux recomendado)
set -eu
RAIZ=$(CDPATH= cd -P "$(dirname "$0")" && pwd -P)
ARMADO="${ARMADO:-$RAIZ/armado}"
CACHE="${CACHE:-$RAIZ/cache}"
# Solo limpiar un armado propio. Un destino nuevo tambien puede estar vacio.
[ ! -L "$ARMADO" ] || { echo "destino de armado enlazado" >&2; exit 1; }
ARMADO=$(realpath -m -- "$ARMADO")
CACHE=$(realpath -m -- "$CACHE")
for protegida in "$RAIZ" "$CACHE" "$HOME"; do
    case "$protegida/" in "$ARMADO/"*) echo "destino de armado inseguro" >&2; exit 1;; esac
done
[ "$ARMADO" != / ] || exit 1
if [ -e "$ARMADO" ] && [ ! -f "$ARMADO/.armado-lector" ] &&
   ! { [ "$ARMADO" = "$RAIZ/armado" ] && [ -f "$ARMADO/n/reinicia.sh" ] && [ -d "$ARMADO/alpine" ]; }; then
    contenido=$(find "$ARMADO" -mindepth 1 -maxdepth 1 -printf x -quit)
    [ -d "$ARMADO" ] && [ -z "$contenido" ] || { echo "destino de armado ocupado" >&2; exit 1; }
fi
mkdir -p "$CACHE"

ALPINE_URL=https://dl-cdn.alpinelinux.org/alpine/v3.25/releases/armv7/alpine-minirootfs-3.25.1-armv7.tar.gz
ALPINE_SHA=8613f913a130001b88e2477f6c032da5c170eb7854aff9a5f3e25c6225235469

sha256_de() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }

# descargar <url> <sha256> <destino>: baja si falta y verifica; si no coincide, falla.
descargar() {
    if [ ! -f "$3" ]; then curl -fL --retry 3 -o "$3.part" "$1" && mv "$3.part" "$3"; fi
    got=$(sha256_de "$3")
    if [ "$got" != "$2" ]; then echo "sha256 no coincide: $3 ($got)" >&2; rm -f "$3"; exit 1; fi
    echo "ok sha256: $(basename "$3")"
}

descargar "$ALPINE_URL" "$ALPINE_SHA" "$CACHE/alpine-minirootfs-3.25.1-armv7.tar.gz"

# Sistema base (extraido en su propia carpeta)
rm -rf -- "$ARMADO"
mkdir -p "$ARMADO/alpine" "$ARMADO/n"
: > "$ARMADO/.armado-lector"
tar -xzf "$CACHE/alpine-minirootfs-3.25.1-armv7.tar.gz" -C "$ARMADO/alpine" --no-same-owner

# Archivos propios (mismo diseno que reinicia.sh)
T="$RAIZ/tablet"
cp -r "$T/." "$ARMADO/n/"
cp -r "$RAIZ/lector-c/fuentes" "$ARMADO/n/fuentes"
mkdir -p "$ARMADO/alpine/usr/share/fonts/inter"; cp "$RAIZ"/lector-c/fuentes/*.ttf "$ARMADO/alpine/usr/share/fonts/inter/"
for f in red.sh musica.sh paquetes.sh; do
    cp "$T/$f" "$ARMADO/alpine/root/"
done

# Binarios: se compilan en la PC (pc/compilar-arm.sh, rootfs Alpine armv7 + qemu-user) y se copian al armado; la tableta no lleva gcc.
sh "$RAIZ/pc/compilar-arm.sh"
BA="${BUILD_ARM:-$HOME/respaldos-tablet/build-arm}"
mkdir -p "$ARMADO/n/bin"; for f in tableta botones papel lector-arranque dependencias lector-c SHA256SUMS MANIFIESTO; do cp "$BA/$f" "$ARMADO/n/bin/"; done
for f in tableta botones papel lector-arranque dependencias; do cp "$BA/$f" "$ARMADO/alpine/root/$f"; done
mkdir -p "$ARMADO/alpine/root/lector-c"; cp "$BA/lector-c" "$ARMADO/alpine/root/lector-c/lector-c"
cp "$T/entrar.sh" "$T/lector.sh" "$ARMADO/"
chmod 755 "$ARMADO"/*.sh "$ARMADO"/alpine/root/*.sh

# Paquetes Alpine: requiere qemu-arm-static para ejecutar apk dentro del chroot armv7.
if command -v qemu-arm-static >/dev/null 2>&1; then
    cp "$(command -v qemu-arm-static)" "$ARMADO/alpine/usr/bin/"
    pkgs=$(sed '/^#/d' "$RAIZ/paquetes.txt")
    set -f
    # Sin -it: el chroot de armado no tiene tty; resolucion de paquetes por apk.
    chroot "$ARMADO/alpine" /usr/bin/qemu-arm-static /sbin/apk add --no-cache -- $pkgs
else
    echo "AVISO: falta qemu-arm-static; los paquetes NO se instalaron."
    echo "En la tableta: sh entrar.sh 'apk add --no-cache $(grep -v '^#' "$RAIZ/paquetes.txt" | tr '\n' ' ')'"
fi
echo "armado listo en $ARMADO"
