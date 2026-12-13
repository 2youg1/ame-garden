#!/usr/bin/env bash
# Source bundle includes unmodified upstream release archives. Build with
# MinGW-w64 (GCC 14 posix variant), NASM 2.16, GNU Make and pkg-config.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
archives=${1:-$here}
output=${2:-$here/picture.exe}
(
  cd "$archives"
  sha256sum --check - <<'SUM'
de668509caf9e35e3cd162473441fdb29538c6d96ed080292b3cf9e6fc5d558f  ffmpeg_7.1.5.orig.tar.xz
41606cb8e788a7f8c4514290646d4ba5c7bc68d9e1ccd1a73f446a90546913eb  x264_0.164.3108+git31e19f9.orig.tar.gz
SUM
)
build=$(mktemp -d)
export CROSS=x86_64-w64-mingw32-
export CC=${CROSS}gcc-posix
export AR=${CROSS}ar
export RANLIB=${CROSS}ranlib
prefix=$build/static
flags="-O2 -ffile-prefix-map=$build=. -fno-ident"
ld="-static -static-libgcc -Wl,--no-insert-timestamp"
mkdir "$build/ffmpeg" "$build/x264"
tar --strip-components=1 -xf "$archives/ffmpeg_7.1.5.orig.tar.xz" -C "$build/ffmpeg"
tar --strip-components=1 -xf "$archives/x264_0.164.3108+git31e19f9.orig.tar.gz" -C "$build/x264"
(
  cd "$build/x264"
  ./configure --host=x86_64-w64-mingw32 --cross-prefix="$CROSS" --prefix="$prefix" \
    --enable-static --disable-cli --disable-opencl --bit-depth=10 --chroma-format=444 \
    --extra-cflags="$flags" --extra-ldflags="$ld"
  make -j"${JOBS:-3}" install-lib-static
)
(
  cd "$build/ffmpeg"
  ./configure --prefix="$prefix" --cc="$CC" --arch=x86_64 --target-os=mingw32 \
    --cross-prefix="$CROSS" --enable-cross-compile --disable-everything --disable-autodetect \
    --disable-doc --disable-programs --disable-network --disable-debug --disable-avdevice \
    --disable-avfilter --disable-avcodec --disable-avformat --disable-swresample \
    --disable-postproc --enable-static --enable-swscale --enable-avutil --disable-shared \
    --extra-cflags="$flags" --extra-ldflags="$ld" --enable-gpl
  make -j"${JOBS:-3}" install-libs install-headers
)
"$CC" -std=gnu11 -O2 -Wall -ffile-prefix-map="$build"=. -ffile-prefix-map="$here"=. \
  -Wl,--no-insert-timestamp -fno-ident -static -s -I"$prefix/include" "$here/picture.c" \
  -L"$prefix/lib" -lswscale -lavutil -lx264 -lbcrypt -lole32 -luuid -lwinmm -lws2_32 -lm -o "$output"
printf 'Built %s, temporary working tree %s\n' "$output" "$build"
