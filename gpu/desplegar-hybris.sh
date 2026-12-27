#!/bin/sh
# Lleva a la tableta el libhybris compilado (paquete de construir-hybris.sh/iterar.sh) y prueba la GPU desde Alpine.
# Uso: ADB="adb -s SERIAL" sh gpu/desplegar-hybris.sh   (necesita ndk para las .so de ion/hidlmemory o gpu/libs/)
# Pasos: 1) bionic de Halium 9 (fetch-halium.sh de brtwrs/lenovo-m7-linux), 2) paquete, 3) /vendor y /system dentro de Alpine, 4) prueba.
set -eu
ADB=${ADB:-adb}; PKG=${PKG:-/var/lib/hybris-alpine/salida/hybris-musl-armv7.tar.gz}
HAL=${HAL:?carpeta con libc.so libm.so libdl.so de Halium 9 (fetch-halium.sh)}; SHIM=${SHIM:?carpeta con libion.so y libhidlmemory.so (compilados con el NDK desde ion.c y hm.c)}
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
mkdir -p "$D/opt/hybris/android/lib" && tar -xzf "$PKG" -C "$D" && mv "$D/opt/hybris/include" "$D/inc" 2>/dev/null || true
cp "$HAL"/*.so "$SHIM"/libion.so "$SHIM"/libhidlmemory.so "$D/opt/hybris/android/lib/"
cat > "$D/opt/hybris/env.sh" <<'EOF'
export LD_LIBRARY_PATH=/opt/hybris/lib
export HYBRIS_LD_LIBRARY_PATH=/opt/hybris/android/lib:/vendor/lib/egl:/vendor/lib/hw:/vendor/lib:/system/lib
export EGL_PLATFORM=null
export LIBEGL=/vendor/lib/egl/libGLES_mali.so LIBGLESV2=/vendor/lib/egl/libGLES_mali.so LIBGLESV1=/vendor/lib/egl/libGLES_mali.so
EOF
$ADB shell "rm -rf /data/linux/alpine/opt/hybris; mkdir -p /data/linux/alpine/opt /data/linux/alpine/vendor /data/linux/alpine/system"
$ADB push "$D/opt/hybris" /data/linux/alpine/opt/ >/dev/null
$ADB shell 'R=/data/linux/alpine; grep -q " $R/vendor " /proc/mounts || mount -o bind /vendor $R/vendor; grep -q " $R/system " /proc/mounts || mount -o bind /system $R/system'
echo "Probar: adb shell sh /data/linux/entrar.sh '. /opt/hybris/env.sh; /root/gl/egl-test'  (ver prueba-egl-hybris.c)"
