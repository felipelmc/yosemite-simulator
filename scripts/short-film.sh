#!/bin/bash
# A thirty-second, phone-friendly edit made only from native captures.
set -euo pipefail
cd "$(dirname "$0")/.."
encoder="${FFMPEG:-ffmpeg}"
tmp="$(mktemp -d "${TMPDIR:-/tmp}/yos-film.XXXXXXXX")"
trap 'rm -rf "$tmp"' EXIT
forest="${1:-$tmp/forest.mp4}"
park="${2:-$tmp/park.mp4}"
out="${3:-capturas/Yosemite-2.9.1-short.mp4}"
if [[ $# -eq 0 ]]; then
  ./scripts/weather-reel.sh --motion --clean "$forest"
  ./scripts/weather-reel.sh --clean "$park"
elif [[ $# -lt 2 || $# -gt 3 ]]; then
  echo "Usage: $0 [forest.mp4 park.mp4 [output.mp4]]" >&2
  exit 2
fi

# Cut on the original 30 Hz grid. Keep 100 ms of ambience on either
# side of each cut for a stereo crossfade without shifting the picture.
inputs=()
graph=""
clips=""
n=0
take() {
  local lead=100 tail=100
  if (( n == 0 )); then lead=0; fi
  if [[ "${4:-}" == last ]]; then tail=0; fi
  inputs+=(-threads 2 -ss "$(($2 - lead))ms" -t "$(($3 + lead + tail))ms" -i "$1")
  graph+="[$n:v]fps=30,trim=start_frame=$((lead*3/100)):end_frame=$(((lead+$3)*3/100)),setpts=PTS-STARTPTS,scale=1280:720:flags=lanczos[v$n];"
  clips+="[v$n]"
  graph+="[$n:a]atrim=end_sample=$((($3+lead+tail)*48)),asetpts=PTS-STARTPTS[a$n];"
  if (( n > 0 )); then
    graph+="[$mix][a$n]acrossfade=ns=9600:c1=qsin:c2=qsin[m$n];"
    mix="m$n"
  else
    mix=a0
  fi
  n=$((n+1))
}

# Start and duration in milliseconds.
take "$park"   31500 3400  # Footprints in Curry Village
take "$forest"  1900 4000  # El Capitan
take "$forest"  9700 1900  # The buck
take "$forest" 13500 2400  # The herd breaks into a run
take "$forest" 24100 3500  # On the bike
take "$park"   12100 1900  # Mirror Lake
take "$park"   26400 3400  # Vernal Fall
take "$forest" 33400 2500  # The bear
take "$forest" 42100 2000  # The squirrel
take "$forest" 48800 5000 last  # Half Dome at sunset

fonts=/System/Library/Fonts/Supplemental
type="fontcolor=fff9ed:shadowcolor=black@0.70:shadowx=1:shadowy=2:alpha='clip((t-25.5)*1.7,0,1)'"
graph+="$clips concat=n=$n:v=1:a=0,format=yuv420p,fade=in:d=0.45,"
graph+="drawtext=fontfile='$fonts/Georgia.ttf':text=Yosemite:fontsize=78:x=66:y=516:$type,"
graph+="drawtext=fontfile='$fonts/Futura.ttc':text='S I M U L A T O R   ·   2.9.1':fontsize=20:x=72:y=611:$type,"
graph+="fade=out:st=29.15:d=0.85[video];"
graph+="[$mix]afade=in:d=0.4,afade=out:st=28.8:d=1.2[audio]"

# Two passes give the forest and moving water more of the file budget.
encode() {
  "$encoder" -hide_banner -loglevel error -y "${inputs[@]}" \
    -filter_complex "$graph" -map '[video]' -map '[audio]' \
    -c:v libx264 -preset slow -b:v 2400k -pix_fmt yuv420p -g 60 \
    -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
    -c:a aac -b:a 128k -ar 48000 -ac 2 -passlogfile "$tmp/rate" "$@"
}
encode -pass 1 -f null /dev/null
encode -pass 2 -movflags +faststart -metadata title="Yosemite Simulator · 2.9.1" \
  -metadata artist="Felipe Lamarca" \
  -metadata comment="Native Metal capture. CC BY-SA 4.0. Landscape imagery by Nitesh Aggerwal, Steffen Schmitz, Jarek Tuszyński, Quentin Dr and Thomas Wolf (www.foto-tw.de). Wind by Robert EA Harvey. Field recordings by NPS. Credits and licenses at https://github.com/felipelmc/yosemite-simulator/blob/main/public/fontes.txt" "$out"
