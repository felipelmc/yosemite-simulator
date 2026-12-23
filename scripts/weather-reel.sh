#!/bin/bash
# Fixed-step takes from the game. The level file connects the audio to each frame.
set -euo pipefail
cd "$(dirname "$0")/.."
encoder="${FFMPEG:-ffmpeg}"
mode=--weather-reel
version=2.3
title='Light in the valley'
end=35
fps=30
maxrate=10M
buffer=14M
if [[ "${1:-}" == "--motion" ]]; then
  shift
  mode=--motion-reel
  version=2.9.1
  title='At Forest Pace'
  end=53
  fps=60
  maxrate=18M
  buffer=28M
elif [[ "${1:-}" == "--sierra" ]]; then
  shift
  mode=--sierra-reel
  version=2.5
  title='Wild Yosemite'
  end=53
elif [[ "${1:-}" == "--living" ]]; then
  shift
  mode=--living-reel
  version=2.4
  title='A living valley'
fi
# Clean takes for the short edit, without titles or picture fades.
clean=false
if [[ "${1:-}" == "--clean" ]]; then
  shift
  clean=true
  : "${1:?Specify the path for the clean take}"
  maxrate=42M
  buffer=64M
fi
out="${1:-capturas/Yosemite-$version.mp4}"
tmp="$(mktemp -d "${TMPDIR:-/tmp}/yos-reel.XXXXXXXX")"
trap 'rm -rf "$tmp"' EXIT
hero="/System/Library/Fonts/Supplemental/Georgia.ttf"
video="scale=in_range=full:out_range=tv:out_color_matrix=bt709,format=yuv420p"
base="$video"
caption() {
  video+=",drawtext=fontfile='$hero':text='$1':fontsize=$4:x=90:y=913:fontcolor=fff9ed:shadowcolor=black@0.75:shadowx=1:shadowy=2:alpha='clip((t-$2)*2,0,1)*clip(($3-t)*2,0,1)'"
}
caption "Yosemite Simulator   ·   $version" 0.65 4.7 70
if [[ "$mode" == "--motion-reel" ]]; then
  caption 'El Capitan Meadow' 6.4 9.6 46
  caption 'Yosemite Creek' 18.5 21.6 46
  caption 'Pinheiral de Tunnel View' 24.4 27.5 46
  caption 'Yosemite Falls' 30.4 33.5 46
  caption 'Rio Merced' 36.4 38.4 46
  caption 'Glacier Point' 49.5 53 46
elif [[ "$mode" == "--sierra-reel" ]]; then
  caption 'El Capitan Meadow' 6.4 9.6 46
  caption 'Yosemite Creek' 18.5 21.6 46
  caption 'Pinheiral de Tunnel View' 24.4 27.5 46
  caption 'Yosemite Falls' 30.4 33.5 46
  caption 'Rio Merced' 37.8 41.5 46
  caption 'Glacier Point' 42.4 45.6 46
  caption 'Valley View' 49.5 53 46
elif [[ "$mode" == "--living-reel" ]]; then
  caption 'El Capitan Meadow' 6.4 9.8 46
  caption 'Pinheiral de Tunnel View' 18.4 21.8 46
else
  caption 'Mirror Lake' 12.4 15.8 46
  caption 'Mist Trail' 18.4 21.8 46
fi
if [[ "$mode" != "--sierra-reel" && "$mode" != "--motion-reel" ]]; then
  caption 'Vernal Fall' 24.4 27.8 46
  caption 'Curry Village' 31.6 35 46
fi
video+=",fade=t=in:d=0.65,fade=t=out:st=$end:d=1"
if "$clean"; then video="$base"; fi
Yosemite.app/Contents/MacOS/Yosemite "$mode" "$tmp/levels.txt" | "$encoder" -y -loglevel error \
  -f rawvideo -pixel_format bgra -video_size 1920x1080 -framerate "$fps" -i pipe:0 -vf "$video" \
  -c:v libx264 -preset fast -crf 16 -maxrate "$maxrate" -bufsize "$buffer" -pix_fmt yuv420p \
  -colorspace bt709 -color_trc bt709 -color_primaries bt709 -an "$tmp/video.mp4"
FFMPEG="$encoder" node scripts/mix-weather.mjs "$tmp/levels.txt" "$tmp/mix.f32" "$mode"
"$encoder" -y -loglevel error -i "$tmp/video.mp4" -f f32le -ar 48000 -ac 2 -i "$tmp/mix.f32" \
  -c:v copy -c:a aac -b:a 192k -movflags +faststart -metadata title="Yosemite Simulator · $title" \
  -metadata artist="Felipe Lamarca" \
  -metadata comment="Native Metal capture. CC BY-SA 4.0. Landscape photo sources include Nitesh Aggerwal, Jarek Tuszyński and Quentin Dr. Wind by Robert EA Harvey. Field recordings by NPS. Credits and licenses at https://github.com/felipelmc/yosemite-simulator/blob/main/public/fontes.txt" "$out"
