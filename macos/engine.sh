#!/bin/bash
set -eu
cd "$(dirname "$0")"
for arch in arm64 x86_64; do
  dir="build/$arch"
  raw="$dir/LibRaw-0.22.3"
  clang++ -arch "$arch" -mmacosx-version-min=14.0 -std=c++17 -O2 -fobjc-arc -I"$raw" Engine.mm "$raw/lib/libraw_r.a" "$dir/jpeg/libjpeg.a" -lz -framework CoreImage -framework CoreGraphics -framework Foundation -framework ImageIO -o "$dir/convert"
done
lipo -create build/{arm64,x86_64}/convert -output build/convert
