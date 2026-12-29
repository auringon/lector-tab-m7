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

# Conservar los directorios de montaje vacíos al copiar un sistema activo.
# El bind de los libros se recorre normalmente.
orden='set -e
[ "$(id -u)" = 0 ] || { echo "El respaldo requiere adb root." >&2; exit 1; }
cd /data
montajes=$(cat /proc/self/mountinfo)
for ruta in dev proc sys tmp run/tableta; do
    case "$montajes" in
        *" /data/linux/alpine/$ruta "*) set -- "$@" "--exclude=linux/alpine/$ruta/*";;
    esac
done
exec tar -czf - "$@" '"$sin_libros"' linux'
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
