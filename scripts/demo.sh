#!/bin/bash
# Capture the native renderer with a fixed simulation step. No screen recording permission needed.
set -euo pipefail
cd "$(dirname "$0")/.."
encoder="${FFMPEG:-ffmpeg}"
out="${1:-capturas/Yosemite-Simulator.mp4}"
hero="/System/Library/Fonts/Supplemental/Georgia.ttf"
sans="/System/Library/Fonts/Supplemental/Arial Bold.ttf"
video="scale=in_range=full:out_range=tv:out_color_matrix=bt709,format=yuv420p"
title() {
 local text="$1" start="$2" stop="$3" size="$4" x="$5" y="$6" font="$7" color="$8"
 video+=",drawtext=fontfile='$font':text='$text':fontsize=$size:x=$x:y=$y:fontcolor=$color:shadowcolor=black@0.66:shadowx=1:shadowy=2:alpha='clip((t-$start)*2.4,0,1)*clip(($stop-t)*2.4,0,1)'"
}
title "S I E R R A   N E V A D A     /     C A L I F O R N I A" 0.6 5.4 21 106 823 "$sans" ffe4bc
title "Yosemite Simulator" 0.8 5.4 93 100 862 "$hero" fff9ed
title "Yosemite Valley" 6.4 10.5 48 95 920 "$hero" fff9ed
title "Merced River" 12.4 16.5 48 95 920 "$hero" fff9ed
title "Curry Village" 18.4 22.5 48 95 920 "$hero" fff9ed
title "Vernal Fall" 24.4 28.5 48 95 920 "$hero" fff9ed
title "Mist Trail" 30.4 34.5 48 95 920 "$hero" fff9ed
title "Mirror Lake" 36.4 40.5 48 95 920 "$hero" fff9ed
title "Snow kept me from Yosemite. So I built a way in." 48.7 53.5 46 '(w-tw)/2' 920 "$hero" fff9ed
video+=",fade=t=in:d=0.65,fade=t=out:st=53:d=1"
mix="[1:a]volume=0.77[wind];
[2:a]volume=0.53,afade=in:d=0.4,afade=out:st=5:d=1,adelay=6000:all=1[steps];
[3:a]atrim=duration=7,volume=0.78,afade=in:d=1,afade=out:st=6:d=1,adelay=11500:all=1[river];
[4:a]atrim=duration=6,volume=0.15,afade=in:d=2,afade=out:st=5.4:d=0.6,adelay=18000:all=1[wheels];
[5:a]volume=0.19,adelay=20800:all=1[bell];
[6:a]atrim=duration=13.8,volume=1.56,afade=in:d=6,afade=out:st=12.4:d=1.4,adelay=22800:all=1[falls];
[7:a]atrim=duration=2.88,volume=0.29,afade=out:st=2.5:d=0.38,adelay=37800:all=1[bird];
[wind][steps][river][wheels][bell][falls][bird]amix=inputs=7:duration=first:normalize=0,volume=1.24,alimiter=limit=0.94,atrim=duration=54,afade=in:d=0.6,afade=out:st=52.1:d=1.9[mix]"
Yosemite.app/Contents/MacOS/Yosemite --film | "$encoder" -y -loglevel warning \
 -f rawvideo -pix_fmt bgra -video_size 1920x1080 -framerate 30 -i pipe:0 \
 -stream_loop 1 -i public/audio/wind.mp3 -i public/audio/steps.mp3 -i public/audio/stream.mp3 \
 -stream_loop 1 -i native/Land/coast.wav -i native/Land/bell.wav -i native/Land/waterfall.mp3 -i native/Land/thrush.mp3 \
 -filter_complex "$mix" -map 0:v -map '[mix]' -vf "$video" -c:v libx264 -preset fast -crf 17 -maxrate 10M -bufsize 12M \
 -colorspace bt709 -color_trc bt709 -color_primaries bt709 -c:a aac -b:a 192k -ar 48000 -ac 2 -movflags +faststart \
 -metadata title="Yosemite Simulator" -metadata artist="Felipe Lamarca" \
 -metadata comment="Rendered in Metal. CC BY-SA 4.0. Photos by Nitesh Aggerwal, Steffen Schmitz, Quentin Dr and Thomas Wolf (www.foto-tw.de). Wind by Robert EA Harvey. Field recordings by NPS. Full credits and licenses at https://github.com/felipelmc/yosemite-simulator/blob/main/public/fontes.txt" "$out"
