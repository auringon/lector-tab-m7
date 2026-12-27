#!/bin/sh
# Sin root: baja wlroots (fork de Droidian) y cage fijados por SHA y aplica los parches de brtwrs.
# Uso: sh gpu/bajar-wlr.sh CARPETA   (antes hay que correr bajar-fuentes.sh con la misma CARPETA: usa CARPETA/m7 para los parches)
set -eu
D=${1:?uso: bajar-wlr.sh CARPETA}
AQUI=$(cd "$(dirname "$0")" && pwd)
WLR=599e4aa4febb1a9b1f2f8cd907f9117e5ad315e8   # droidian/wlroots, rama bookworm
CAGE=aa91af32a5a2bf0aaa83b1768e868808447c9936  # cage-kiosk/cage 0.1.3
fijar() { # url sha destino
  [ -d "$3/.git" ] || { mkdir -p "$3" && git -C "$3" init -q && git -C "$3" remote add origin "$1"; }
  git -C "$3" fetch -q --depth 1 origin "$2" && git -C "$3" checkout -q --detach FETCH_HEAD
  [ "$(git -C "$3" rev-parse HEAD)" = "$2" ] || { echo "HEAD de $3 no es $2" >&2; exit 1; }
  git -C "$3" checkout -q . && git -C "$3" clean -fdq
}
mkdir -p "$D/wlr"
fijar https://github.com/droidian/wlroots.git "$WLR" "$D/wlr/wlroots"
fijar https://github.com/cage-kiosk/cage.git "$CAGE" "$D/wlr/cage"
printf '%s  %s\n%s  %s\n' \
  7c91d040ef3dfa4a5e5f996e119e1cf8e32b503c015aa232eca9f914070cdcb2 "$D/m7/patches/wlroots.diff" \
  62fee28faad9e084692665314b1d618828ab85af601dc3d7e6bdd404de0cfd41 "$D/m7/patches/cage.diff" | sha256sum -c -
git -C "$D/wlr/wlroots" apply "$D/m7/patches/wlroots.diff"
git -C "$D/wlr/cage" apply "$D/m7/patches/cage.diff"
git -C "$D/wlr/cage" apply "$AQUI/cage-reposo.diff" || { echo "no pude aplicar cage-reposo.diff"; exit 1; }
git -C "$D/wlr/wlroots" apply "$AQUI/wlroots-sin-unpack.diff" || { echo "no pude aplicar wlroots-sin-unpack.diff"; exit 1; }
# Mali-400 via libhybris: eglSetDamageRegionKHR siempre falla -> permitir desactivar partial_update
sed -i 's|if (check_egl_ext(display_exts_str, "EGL_KHR_partial_update")) {|if (!getenv("WLR_NO_PARTIAL_UPDATE") \&\& check_egl_ext(display_exts_str, "EGL_KHR_partial_update")) {|' "$D/wlr/wlroots/render/egl.c"
# XWayland avisa con SIGUSR1; los hilos de Android no lo bloquean y matan a cage. Bloquearlo en main() lo hereda todo hilo.
sed -i '/^main(int argc, char \*argv\[\])$/{n;s|^{$|{\n\tsigset_t m_usr1; sigemptyset(\&m_usr1); sigaddset(\&m_usr1, SIGUSR1); pthread_sigmask(SIG_BLOCK, \&m_usr1, NULL);|}' "$D/wlr/cage/cage.c"
grep -q m_usr1 "$D/wlr/cage/cage.c" || { echo "no pude parchar cage.c"; exit 1; }
grep -q WLR_NO_PARTIAL_UPDATE "$D/wlr/wlroots/render/egl.c" || { echo "no pude parchar egl.c"; exit 1; }
echo "wlroots y cage listos en $D/wlr"
