#!/bin/sh
# Compila en la PC un mpv SOLO DE AUDIO (ffmpeg minimo enlazado estatico) para la tableta, en el mismo rootfs Alpine armv7 de compilar-arm.sh.
# El mpv de Alpine arrastra LLVM, mesa, X, libplacebo y todos los codecs de video (~300 MB en disco y mucha RAM al reproducir); este
# solo trae mp3/aac/m4a/flac/ogg/opus/wav y salida ALSA. Salida: ~/respaldos-tablet/build-arm/mpv-audio (se instala como /usr/local/bin/mpv).
# Fuentes oficiales (sha256 fijado): ffmpeg 8.0.1 y mpv 0.42.0. Tarda ~30-60 min bajo qemu-user; correr una vez.
set -eu
B="${ALPINE_BUILD:-$HOME/respaldos-tablet/alpine-armv7-build}"; OUT="${BUILD_ARM:-$HOME/respaldos-tablet/build-arm}"
S="$HOME/respaldos-tablet/mpv-src"; mkdir -p "$S" "$OUT"
FF_URL=https://ffmpeg.org/releases/ffmpeg-8.0.1.tar.xz; FF_SHA=05ee0b03119b45c0bdb4df654b96802e909e0a752f72e4fe3794f487229e5a41
MPV_URL=https://github.com/mpv-player/mpv/archive/refs/tags/v0.42.0.tar.gz; MPV_SHA=bcfebbfa2b65a6d88dc97ea18117831072373e38b5785a2afb874ed4df5070dd
baja() { [ -f "$3" ] || curl -fsSL -o "$3" "$1"; [ "$(sha256sum "$3" | cut -d' ' -f1)" = "$2" ] || { echo "sha256 no coincide: $3" >&2; rm -f "$3"; exit 1; }; }
baja "$FF_URL" "$FF_SHA" "$S/ffmpeg.tar.xz"; baja "$MPV_URL" "$MPV_SHA" "$S/mpv.tar.gz"
"$B/en.sh" sh -c 'apk add --no-cache meson ninja pkgconf alsa-lib-dev zlib-dev python3 perl make >/dev/null 2>&1; true'
cat > "$S/construir.sh" <<'EOS'
set -e
cd /work
if [ ! -f inst/lib/libavcodec.a ]; then
  rm -rf ffmpeg-src && mkdir ffmpeg-src && tar -xf ffmpeg.tar.xz -C ffmpeg-src --strip-components=1 && cd ffmpeg-src
  ./configure --prefix=/work/inst --disable-everything --disable-programs --disable-doc --disable-network --disable-autodetect \
    --disable-shared --enable-static --disable-debug --enable-pic \
    --enable-avcodec --enable-avformat --enable-avutil --enable-swresample --enable-swscale --enable-avfilter --disable-avdevice \
    --enable-decoder=mp3,mp3float,aac,aac_latm,flac,vorbis,opus,alac,pcm_s16le,pcm_s24le,pcm_s32le,pcm_f32le,pcm_u8,wavpack \
    --enable-demuxer=mp3,mov,flac,ogg,wav,aac,matroska,ape,wv \
    --enable-parser=mpegaudio,aac,aac_latm,flac,vorbis,opus \
    --enable-protocol=file,pipe \
    --enable-filter=aresample,atempo,aformat,anull,anullsrc,anullsink,abuffer,abuffersink,volume,acopy
  make -j4 && make install
  cd /work
fi
rm -rf mpv-src build && mkdir mpv-src && tar -xf mpv.tar.gz -C mpv-src --strip-components=1 && cd mpv-src
export PKG_CONFIG_PATH=/work/inst/lib/pkgconfig
meson setup /work/build -Dauto_features=disabled -Dalsa=enabled -Dzlib=enabled -Dcplayer=true -Dlibmpv=false -Dgpl=false -Dtests=false \
  -Dbuildtype=release -Dstrip=true --prefer-static
ninja -C /work/build
cp /work/build/mpv /work/mpv-audio
EOS
cp "$S/ffmpeg.tar.xz" "$S/mpv.tar.gz" "$S/construir.sh" "$S/" 2>/dev/null || true
PUENTE="$S" "$B/en.sh" sh /work/construir.sh
readelf -h "$S/mpv-audio" | grep -q ARM && cp "$S/mpv-audio" "$OUT/mpv-audio" && ls -l "$OUT/mpv-audio"
