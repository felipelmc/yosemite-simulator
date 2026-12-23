#!/bin/bash
# Supply native sources and the matching built bundle for one release.
set -euo pipefail
src="${1:?directory with Renderer.hpp}"
app="${2:?path to Yosemite.app}"
out="${3:?destination folder}"
tmp="$(mktemp -d "${TMPDIR:-/tmp}/yos-pairs.XXXXXXXX")"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$out"
clang++ -std=c++20 -arch arm64 -O3 -fobjc-arc -mmacosx-version-min=14.0 \
 -framework Cocoa -framework ImageIO -framework AVFoundation -framework QuartzCore -framework Metal -framework MetalKit -framework CoreGraphics \
 -I "$src" "$(dirname "$0")/pairs.mm" -o "$tmp/pairs"
"$tmp/pairs" "$app/Contents/Resources" "$out"
