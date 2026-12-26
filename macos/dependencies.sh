#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export MACOSX_DEPLOYMENT_TARGET=14.0
(cd ../third_party && shasum -a 256 -c SHA256SUMS)
mkdir -p build
tar xzf ../third_party/libjpeg-turbo-3.1.3.tar.gz -C build
for arch in arm64 x86_64; do
  dir="$PWD/build/$arch"
  mkdir -p "$dir"
  cmake -S build/libjpeg-turbo-3.1.3 -B "$dir/jpeg" -DCMAKE_OSX_ARCHITECTURES="$arch" -DWITH_SIMD=OFF -DENABLE_SHARED=OFF -DCMAKE_BUILD_TYPE=Release
  cmake --build "$dir/jpeg" --target jpeg-static -j 8
  tar xzf ../third_party/LibRaw-0.22.3.tar.gz -C "$dir"
  raw="$dir/LibRaw-0.22.3"
  mkdir -p "$raw"/{object,lib}
  make -C "$raw" -f Makefile.dist -j 8 lib/libraw_r.a CXX=clang++ CFLAGS="-std=c++17 -arch $arch -O3 -I. -w -DUSE_ZLIB -DUSE_JPEG -I\"$dir/jpeg\" -I\"$PWD/build/libjpeg-turbo-3.1.3/src\""
done
