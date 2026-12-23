#!/bin/bash
# Present the five motion details at half speed. Keep one original frame
# per output frame, and crop in source pixels without resampling.
set -euo pipefail
cd "$(dirname "$0")/.."
film="${1:-capturas/Yosemite-2.9.1.mp4}"
out="${2:-capturas/Yosemite-2.9.1-details.mp4}"
"${FFMPEG:-ffmpeg}" -loglevel error -y \
  -ss 13.5 -t 2.4 -i "$film" -ss 21.6 -t 2.4 -i "$film" \
  -ss 27.6 -t 2.4 -i "$film" -ss 33.6 -t 2.4 -i "$film" -ss 38.6 -t 2.4 -i "$film" \
  -filter_complex "
    [0:v]crop=1600:900:160:46,setpts=PTS-STARTPTS[deer];
    [1:v]crop=1600:900:64:0,setpts=PTS-STARTPTS[oak];
    [2:v]crop=1600:900:0:0,setpts=PTS-STARTPTS[pine];
    [3:v]crop=1600:900:160:118,setpts=PTS-STARTPTS[creek];
    [4:v]crop=1600:900:218:80,setpts=PTS-STARTPTS[merced];
    [deer][oak][pine][creek][merced]concat=n=5:v=1:a=0,setpts=N/(30*TB)[slow]" \
  -map '[slow]' -map_metadata 0 -an -r 30 -c:v libx264 -crf 15 -preset fast -pix_fmt yuv420p \
  -movflags +faststart -metadata title="Yosemite Simulator · At Forest Pace · ½×" "$out"
