#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ ! -f build/x86_64/LibRaw-0.22.3/lib/libraw_r.a ]]; then bash dependencies.sh; fi
bash engine.sh
target=build/cqdsraw.app
bin="$target/Contents/MacOS"
res="$target/Contents/Resources"
mkdir -p "$bin" "$res" build/icon.iconset
for size in 16 32 128 256 512; do
    sips -s format png -Z "$size" icon.png --out "build/icon.iconset/icon_${size}x${size}.png" >/dev/null
    sips -s format png -Z "$((size*2))" icon.png --out "build/icon.iconset/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns build/icon.iconset -o "$res/icon.icns"
cp mark.png landscape.png "$res"
cp Info.plist "$target/Contents"
cp build/convert "$bin/"
raw="build/arm64/LibRaw-0.22.3"
jpeg="build/libjpeg-turbo-3.1.3"
mkdir -p "$res/Licenses"
cp "$raw/COPYRIGHT" "$raw/LICENSE.CDDL" "$jpeg/README.ijg" "$jpeg/LICENSE.md" "$res/Licenses/"
cp ../third_party/LibRaw-0.22.3.tar.gz "$res/Licenses/"
echo 'This software is based in part on the work of the Independent JPEG Group.
LibRaw 0.22.3 is provided under CDDL 1.0. Corresponding source is included in this folder.' > "$res/Licenses/NOTICE.txt"
for arch in arm64 x86_64; do
    swiftc -O -target "$arch-apple-macosx14.0" Batch.swift App.swift Export.swift Queue.swift -o "build/$arch/app"
done
lipo -create build/{arm64,x86_64}/app -output "$bin/cqdsraw"
codesign --force --sign - "$bin/convert"
codesign --force --sign - "$target"
codesign --verify --strict --deep "$target"
