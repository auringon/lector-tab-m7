#!/bin/sh
# Guarda /data/linux por USB, sin archivos temporales en la tableta.
set -eu
umask 077
export MSYS_NO_PATHCONV=1
ADB=${ADB:-adb}
destino=$HOME/respaldos-tablet
sin_libros=
uso() {
    printf 'Uso: %s [--sin-libros] [--destino DIRECTORIO]\n' "$0"
}
while [ "$#" -gt 0 ]; do
    case "$1" in
        --sin-libros) sin_libros='--exclude=linux/alpine/root/libros'; shift;;
        --destino)
            [ "$#" -ge 2 ] && [ -n "$2" ] || { uso >&2; exit 2; }
            destino=$2; shift 2;;
        -h|--help) uso; exit 0;;
        *) uso >&2; exit 2;;
    esac
done

mkdir -p -- "$destino"
cd -- "$destino"
prefijo=linux-$(date -u +%Y%m%dT%H%M%SZ)
temporal=$(mktemp -d ".$prefijo.XXXXXX")
trap 'rm -rf -- "$temporal"' EXIT
trap 'exit 1' HUP INT TERM

# Un bind no recursivo de /data/linux no arrastra proc, sys, dev ni tmp: se ven sus
# carpetas vacias. Los libros son otro bind y se agregan aparte (salvo --sin-libros).
# Nunca borrar recursivamente la carpeta de montaje: solo umount y rmdir.
orden='set -e
[ "$(id -u)" = 0 ] || { echo "El respaldo requiere adb root." >&2; exit 1; }
base=/data/local/tmp/respaldo.$$
r=$base/linux
mkdir -p $r
soltar() { umount $r/alpine/root/libros 2>/dev/null || true; umount $r 2>/dev/null || true; rmdir $r $base 2>/dev/null || true; }
trap soltar EXIT
trap "exit 1" HUP INT TERM
mount -o bind /data/linux $r
[ -n "'"$sin_libros"'" ] || { ! grep -q " /data/linux/alpine/root/libros " /proc/mounts || mount -o bind /data/linux/alpine/root/libros $r/alpine/root/libros; }
cd $base
/data/linux/alpine/lib/ld-musl-armhf.so.1 /data/linux/alpine/bin/busybox tar -czf - '"$sin_libros"' linux'
# shell -T preserva los bytes, separa stderr y propaga el estado remoto (ADB shell v2).
"$ADB" shell -T "$orden" > "$temporal/linux.tar.gz"
(
    cd "$temporal"
    chmod 600 linux.tar.gz
    tar --ignore-zeros -tzf linux.tar.gz > /dev/null
    sha256sum linux.tar.gz > SHA256SUMS
    sha256sum -c SHA256SUMS
)
publicado=${temporal#.}
mv -T --no-clobber -- "$temporal" "$publicado"
[ ! -d "$temporal" ] || { echo "El destino ya existe: $publicado" >&2; exit 1; }
printf 'Respaldo verificado: %s/%s\n' "$(pwd -P)" "$publicado"
