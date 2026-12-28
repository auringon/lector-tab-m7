#!/bin/sh
# Compila en la PC TODO lo que corre en la tableta (armv7 hard-float, musl, Alpine v3.25) y deja los binarios en
# ~/respaldos-tablet/build-arm/ con SHA256SUMS y MANIFIESTO. La tableta ya no necesita gcc.
#
# Entorno: rootfs Alpine armv7 (el mismo minirootfs de armar.sh, sha256 fijado) dentro de bubblewrap SIN root
# (bwrap + userns) y ejecutado con qemu-user via binfmt_misc. Es el mismo gcc/musl/cabeceras/librerias que la tableta,
# asi que el ABI coincide por construccion. Nada descargado se ejecuta fuera de ese sandbox; apk verifica las firmas.
# No hace falta sudo. Requisitos en la PC: bwrap, qemu-user (qemu-arm registrado en binfmt_misc), curl, sha256sum, readelf.
#
# Uso: sh pc/compilar-arm.sh            (idempotente: si las fuentes no cambiaron, no hace nada)
#      FORZAR=1 sh pc/compilar-arm.sh   recompila igual;  ACTUALIZAR=1 hace 'apk upgrade' antes (para igualar la tableta)
# Variables: ALPINE_BUILD (rootfs, por defecto ~/respaldos-tablet/alpine-armv7-build), BUILD_ARM (salida)
set -eu
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
B="${ALPINE_BUILD:-$HOME/respaldos-tablet/alpine-armv7-build}"
OUT="${BUILD_ARM:-$HOME/respaldos-tablet/build-arm}"
CACHE="${CACHE:-$RAIZ/cache}"
ALPINE_TGZ=alpine-minirootfs-3.25.1-armv7.tar.gz
ALPINE_URL=https://dl-cdn.alpinelinux.org/alpine/v3.25/releases/armv7/$ALPINE_TGZ
ALPINE_SHA=8613f913a130001b88e2477f6c032da5c170eb7854aff9a5f3e25c6225235469
PAQ="build-base musl-dev linux-headers libx11-dev libxft-dev libxext-dev freetype-dev fontconfig-dev libxrender-dev xorgproto mupdf-dev"

for c in bwrap curl sha256sum readelf; do command -v $c >/dev/null 2>&1 || { echo "falta $c" >&2; exit 1; }; done
[ -e /proc/sys/fs/binfmt_misc/qemu-arm ] || { echo "falta qemu-arm en binfmt_misc (apt: qemu-user-static binfmt-support)" >&2; exit 1; }

# ---- 1) rootfs (solo si falta) ----
mkdir -p "$B" "$CACHE"
if [ ! -e "$B/rootfs/etc/alpine-release" ]; then
  if [ ! -f "$CACHE/$ALPINE_TGZ" ]; then curl -fL --retry 3 -o "$CACHE/$ALPINE_TGZ.part" "$ALPINE_URL" && mv "$CACHE/$ALPINE_TGZ.part" "$CACHE/$ALPINE_TGZ"; fi
  [ "$(sha256sum "$CACHE/$ALPINE_TGZ" | cut -d' ' -f1)" = "$ALPINE_SHA" ] || { echo "sha256 del minirootfs no coincide" >&2; exit 1; }
  mkdir -p "$B/rootfs"
  tar -xzf "$CACHE/$ALPINE_TGZ" -C "$B/rootfs" --no-same-owner
fi
# en.sh: ejecuta un comando dentro del rootfs (uid 0 falso en un userns; red compartida; /work = carpeta PUENTE)
cat > "$B/en.sh" <<'EOS'
#!/bin/sh
B=$(cd "$(dirname "$0")" && pwd)
exec bwrap --unshare-user --unshare-pid --unshare-ipc --unshare-uts --die-with-parent --uid 0 --gid 0 \
  --bind "$B/rootfs" / --proc /proc --dev /dev --tmpfs /tmp --ro-bind /etc/resolv.conf /etc/resolv.conf \
  ${PUENTE:+--bind "$PUENTE" /work} --chdir / --clearenv --setenv PATH /usr/sbin:/usr/bin:/sbin:/bin --setenv HOME /root "$@"
EOS
chmod 755 "$B/en.sh"
en() { "$B/en.sh" "$@"; }
if [ "$(cat "$B/.paquetes" 2>/dev/null)" != "$PAQ" ] || [ "${ACTUALIZAR:-0}" = 1 ]; then
  echo "== apk: instalando paquetes de compilacion en el rootfs"
  en sh -c 'apk update -q && apk add --no-cache '"$PAQ"' 2>&1 | grep -v "trigger\|execve" | tail -3' || true
  [ "${ACTUALIZAR:-0}" = 1 ] && en sh -c 'apk upgrade --no-cache 2>&1 | tail -3'
  en gcc --version > /dev/null || exit 1
  printf '%s' "$PAQ" > "$B/.paquetes"
fi

# ---- 2) fuentes: hash para saber si hay algo que compilar ----
cd "$RAIZ"
FUENTES="tablet/botones.c tablet/papel.c tablet/novt.c tablet/barra.c tablet/tableta.c tablet/tableta.h $(ls tablet/t_*.c) tablet/arranque/dependencias.c tablet/arranque/lector-arranque.c pc/compilar-arm.sh"
LECTOR=""; [ -d lector-c/src ] && LECTOR=$(ls lector-c/src/*.c lector-c/src/*.h 2>/dev/null | grep -v prueba || true)
HASH=$(cat $FUENTES $LECTOR | sha256sum | cut -d' ' -f1)
if [ "${FORZAR:-0}" != 1 ] && [ -f "$OUT/MANIFIESTO" ] && grep -q "^fuentes-sha256: $HASH\$" "$OUT/MANIFIESTO" && [ -f "$OUT/SHA256SUMS" ] && (cd "$OUT" && sha256sum -c SHA256SUMS >/dev/null 2>&1); then
  echo "build-arm al dia (fuentes $HASH); nada que compilar"; exit 0
fi

# ---- 3) compilar dentro del rootfs ----
T=$(mktemp -d "$B/trabajo.XXXXXX"); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/out" "$T/lc"
cp tablet/botones.c tablet/papel.c tablet/novt.c tablet/barra.c tablet/tableta.c tablet/tableta.h tablet/t_*.c \
   tablet/arranque/dependencias.c tablet/arranque/lector-arranque.c "$T/"
[ -n "$LECTOR" ] && cp lector-c/src/*.c lector-c/src/*.h "$T/lc/"
cat > "$T/compilar.sh" <<'EOS'
# dentro del rootfs, en /work. Mismos flags que usaba reinicia.sh; -s solo quita simbolos de depuracion
cd /work || exit 1
W="-O2 -Wall -s"
mkdir -p st; t0=$(date +%s)
# en paralelo (qemu-user es lento por proceso, pero hay varios nucleos); cada trabajo deja un .ok si compila
job() { n=$1; shift; if "$@" > "/work/st/$n.log" 2>&1; then touch "/work/st/$n.ok"; fi; }
job tableta gcc $W -static -o out/tableta tableta.c t_*.c &
job lector-arranque gcc $W -static -o out/lector-arranque lector-arranque.c &
job botones gcc $W -o out/botones botones.c &
job papel gcc $W -o out/papel papel.c &
job barra gcc $W -o out/barra barra.c -I/usr/include/freetype2 /usr/lib/libX11.so.6 /usr/lib/libXft.so.2 &
job novt.so gcc $W -shared -fPIC -o out/novt.so novt.c -ldl -lpthread &
job dependencias gcc $W -o out/dependencias dependencias.c &
if ls lc/*.c >/dev/null 2>&1; then
  # lector-c (flags de lector-c/compilar.sh); un fallo aqui no tumba lo demas
  ( cd lc && job lector-c gcc -O2 -Wall -s -Wno-unused-result -Wno-format-truncation -Wno-misleading-indentation -I/usr/include/freetype2 \
      -o ../out/lector-c $(ls *.c | grep -v prueba) /usr/lib/libmupdf.so.28 /usr/lib/libX11.so.6 /usr/lib/libXext.so.6 /usr/lib/libfreetype.so.6 -lm ) &
fi
wait
for n in tableta lector-arranque botones papel barra novt.so dependencias lector-c; do
  [ -e "st/$n.ok" ] && echo "OK $n" || { [ "$n" = lector-c ] && ! ls lc/*.c >/dev/null 2>&1 && continue; echo "FALLA $n"; cat "st/$n.log"; }
done
echo "TIEMPO-TOTAL $(( $(date +%s)-t0 ))"
apk info -v 2>/dev/null | grep -E '^(musl|gcc|binutils|libx11|libxft|libxext|freetype|mupdf-libs|linux-headers|libxrender|fontconfig)-[0-9]' | sort > out/.versiones
EOS
echo "== compilando (gcc armv7 de Alpine bajo qemu-user)"
S0=$(date +%s)
PUENTE="$T" en sh /work/compilar.sh > "$T/log" 2>&1 || { cat "$T/log" >&2; echo "fallo la compilacion" >&2; exit 1; }
cat "$T/log"
S1=$(date +%s)
for f in tableta lector-arranque botones papel barra novt.so dependencias; do [ -s "$T/out/$f" ] || { echo "falta $f" >&2; exit 1; }; done

# ---- 4) verificar ABI ----
BIN=$(cd "$T/out" && ls)
for f in $BIN; do
  h=$(readelf -h "$T/out/$f"); a=$(readelf -A "$T/out/$f")
  echo "$h" | grep -q 'Machine: *ARM' && echo "$h" | grep -q 'ELF32' && echo "$a" | grep -q 'Tag_ABI_VFP_args: VFP registers' \
    && echo "$h" | grep -q 'Flags:.*Version5 EABI.*hard-float' \
    || { echo "ABI inesperado en $f" >&2; echo "$h" | grep -E 'Machine|Flags' >&2; exit 1; }
  echo "abi ok (ARM EABI5 hard-float): $f"
done

# ---- 5) publicar en build-arm/ (reemplazo por archivo, sin borrar carpetas) ----
mkdir -p "$OUT"
COMMIT=$(git -C "$RAIZ" rev-parse --short HEAD 2>/dev/null || echo desconocido)
SUCIO=$(git -C "$RAIZ" status --porcelain -- $FUENTES $LECTOR 2>/dev/null | wc -l)
for f in $BIN; do cp "$T/out/$f" "$OUT/$f.nuevo" && chmod 755 "$OUT/$f.nuevo" && mv "$OUT/$f.nuevo" "$OUT/$f"; done
[ -f "$T/out/lector-c" ] || rm -f "$OUT/lector-c"
( cd "$OUT" && sha256sum $(ls | grep -v -E '^(SHA256SUMS|MANIFIESTO)$') > SHA256SUMS )
{
  echo "compilado: $(date '+%Y-%m-%d %H:%M:%S')"
  echo "commit: $COMMIT (archivos fuente con cambios sin commitear: $SUCIO)"
  echo "fuentes-sha256: $HASH"
  echo "entorno: rootfs Alpine armv7 $(cat "$B/rootfs/etc/alpine-release") en bwrap + qemu-user, sin root"
  echo "tiempo-en-PC: $((S1-S0)) s (compilacion: $(grep TIEMPO-TOTAL "$T/log" | cut -d' ' -f2) s)"
  echo "paquetes:"; sed 's/^/  /' "$T/out/.versiones"
  echo "binarios:"; ( cd "$OUT" && file $(ls | grep -v -E '^(SHA256SUMS|MANIFIESTO)$') | sed 's/^/  /' | cut -c1-150 )
} > "$OUT/MANIFIESTO"
echo "listo: $OUT ($COMMIT, $((S1-S0)) s)"
