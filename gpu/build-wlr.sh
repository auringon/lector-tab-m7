#!/bin/sh
# Corre DENTRO del chroot, con el uid del usuario (lo lanza compilar-wlr.sh). Instala en /opt/wlr (= CARPETA/out/opt/wlr).
set -e
export PKG_CONFIG_PATH=/opt/hybris/lib/pkgconfig
export LDFLAGS="-L/opt/hybris/lib -Wl,-rpath-link,/opt/hybris/lib"
export CFLAGS="-I/wlr-hdr -D_GNU_SOURCE -include errno.h -include /mnt/work/src/hybris/include/hybris/common/musl_extra.h" CXXFLAGS="-I/wlr-hdr"
cd /mnt/work/wlr/wlroots
[ -d build ] || meson setup build --prefix=/opt/wlr -Dexamples=false -Dxwayland=disabled -Dx11-backend=disabled
ninja -C build install
echo WLROOTS_OK
cd /mnt/work/wlr/cage
export PKG_CONFIG_PATH=/opt/wlr/lib/pkgconfig:/opt/hybris/lib/pkgconfig
[ -d build ] || meson setup build --prefix=/opt/wlr -Dxwayland=false
ninja -C build install
echo CAGE_OK
