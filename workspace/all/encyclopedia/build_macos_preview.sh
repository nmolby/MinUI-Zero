#!/bin/sh
# Bundle the same RGB565 reader as a local macOS preview.
set -eu
cd "$(dirname "$0")"
if [ "$#" -ne 1 ]; then
    echo "Usage: $0 /absolute/path/to/Preview.app" >&2
    exit 2
fi
case "$1" in
    /*.app) bundle=$1 ;;
    *) echo "Specify an absolute .app path." >&2; exit 2 ;;
esac

prefix=$(brew --prefix)
contents="$bundle/Contents"
resources="$contents/Resources"
mkdir -p build "$contents/MacOS" "$resources/portraits" "$resources/trek/sound"
python3 build_catalog.py build/catalog.h

clang -O2 -std=gnu99 -DUSE_SDL2 -DTREK_MAC_PREVIEW '-DPLATFORM="macos"' \
    -Ibuild -I../common -I../../macos/platform -I"$prefix/include" \
    -Wno-tautological-constant-out-of-range-compare -Wno-asm-operand-widths \
    encyclopedia.c preview_macos.c ../common/api.c ../common/utils.c ../common/scaler.c \
    ../../macos/platform/platform.c -L"$prefix/lib" -lSDL2 -lSDL2_image -lSDL2_ttf -lm -lz \
    -o "$contents/MacOS/EncyclopediaPreview"

cp ../../../skeleton/SYSTEM/res/BPreplayBold-unhinted.otf "$resources/"
cp portraits/*.jpg "$resources/portraits/"
cp art/*.jpg art/*.ttf art/*.txt "$resources/trek/"
cp art/sound/*.wav "$resources/trek/sound/"
cat > "$contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleIdentifier</key><string>org.minuizero.trek-preview</string>
    <key>CFBundleExecutable</key><string>EncyclopediaPreview</string>
    <key>CFBundleName</key><string>Star Trek Handheld Preview</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleVersion</key><string>1</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
