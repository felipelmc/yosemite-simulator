#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app=Yosemite.app
out="$(mktemp -d "/tmp/.park-XXXXXXXX")"
trap 'rm -rf "$out"' EXIT
bundle="$out/Yosemite.app/Contents"
assets="$bundle/Resources"
mkdir -p "$bundle/MacOS" "$assets"
clang++ -std=c++20 -arch arm64 -O3 -fobjc-arc -mmacosx-version-min=14.0 \
 -framework Cocoa -framework ImageIO -framework AVFoundation -framework QuartzCore -framework Metal -framework MetalKit -framework CoreGraphics \
 native/main.mm -o "$bundle/MacOS/Yosemite"
cp -X native/Info.plist "$bundle"
cp -X native/Park.icns public/fontes.txt "$assets"
./scripts/metal-source.sh > "$assets/Park.metal"
cp -X -R native/Land public/{audio,map,images,trail,licenses} "$assets/"
cat native/terrain/dem.gz.* | gzip -dc > "$assets/Land/granite.bin"
echo "0764c39193280caa75455132c4947bca5438fbba0b08e550712402c888d73f39  $assets/Land/granite.bin" | shasum -a 256 -c -
xattr -dr com.apple.FinderInfo "$out/$app" 2>/dev/null || true
codesign --force --sign - "$out/$app"
codesign --verify --strict "$out/$app"
if [[ -e "$app" ]]; then
 [[ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$app/Contents/Info.plist")" == br.felipelmc.yosemite ]]
 mv "$app" "$out/previous.app"
fi
mv "$out/$app" "$app"
echo "$PWD/$app"
