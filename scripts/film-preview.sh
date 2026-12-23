#!/bin/bash
# Start in the middle of the last shot to keep the title on the first
# frame. The sunset resumes at that exact point around the loop.
set -euo pipefail
cd "$(dirname "$0")/.."
film="${1:-capturas/Yosemite-2.9.1-short.mp4}"
out="${2:-capturas/v2.9.1/preview.webp}"
mkdir -p "$(dirname "$out")"
"${FFMPEG:-ffmpeg}" -v error -y -i "$film" -filter_complex "
  [0:v]split=5[s1][b][d][f][s2];
  [s1]trim=start=27.4:duration=1.6,setpts=PTS-STARTPTS[title];
  [b]trim=start=11.7:duration=1.6,setpts=PTS-STARTPTS[bike];
  [d]trim=start=9.6:duration=1.6,setpts=PTS-STARTPTS[deer];
  [f]trim=start=18.8:duration=1.6,setpts=PTS-STARTPTS[falls];
  [s2]trim=start=25.8:duration=1.6,setpts=PTS-STARTPTS[sunset];
  [title][bike][deer][falls][sunset]concat=n=5:v=1:a=0,fps=15,scale=832:468:flags=lanczos:out_color_matrix=bt601[cover]" \
  -map '[cover]' -an -c:v libwebp_anim -quality 64 -loop 0 "$out"
