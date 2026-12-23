// Offline stereo mix. Each frame spans 800 or 1,600 samples at 48 kHz.
import { execFileSync } from "node:child_process";
import { readFileSync, writeFileSync } from "node:fs";

const motion = process.argv[4] === "--motion-reel";
const fps = motion ? 60 : 30, hz = 48000, span = hz / fps;
const rows = readFileSync(process.argv[2], "utf8").trim().split("\n")
  .map(line => line.split(" ").map(Number));
const sierra = motion || process.argv[4] === "--sierra-reel";
if (rows.length !== (sierra ? 54 : 36) * fps || rows.some(row => row.length !== 8 || !row.every(Number.isFinite)))
  throw Error("Incomplete weather capture");
function decode(file) {
  const pcm = execFileSync(process.env.FFMPEG || "ffmpeg",
    ["-loglevel","error","-i",file,"-ac","1","-ar",String(hz),"-f","f32le","pipe:1"],
    { maxBuffer: 33554432 });
  return new Float32Array(pcm.buffer, pcm.byteOffset, pcm.length / 4);
}
const wind = decode("public/audio/wind.mp3"), water = decode("public/audio/stream.mp3");
const shoes = decode("public/audio/steps.mp3"), roar = decode("native/Land/waterfall.mp3");
const hiss = decode("native/Land/spray.mp3");
const tire = motion ? decode("native/Land/coast.wav") : null;
let rolling = 0, playhead = 0;
const clamp = x => Math.max(0, Math.min(1, x));
const smooth = x => clamp(x) ** 2 * (3 - 2 * clamp(x));
const n = rows.length * span, output = new Float32Array(n * 2);
const streamLevel = motion ? [0, 0, 0, .23, 0, .37, .40, 0, 0] : sierra ? [0, 0, 0, .23, 0, .37, .43, 0, .39] : process.argv[4] === "--living-reel" ? [0, 0, 0, 0, .23, 0] : [0, 0, .56, .42, .23, 0];
const offsets = [.88, 2.2, 2.92, 3.53, 4.21, 4.91];
let breeze = 0, falls = 0, mist = 0, river = 0, balance = 0, foot = -hz;
for (const [i, row] of rows.entries()) {
  const [shot, gust, d, facing, spray, pan, k, wet] = row;
  const pressure = (.47 * Math.exp(-d * .0037) + .51 * (1 - smooth((d - 20) / 130))) * (.78 + .19 * facing);
  const flow = streamLevel[shot];
  // On the pine ride each 38 cm of travel increments the contact counter.
  // Average the last third of a second to recover speed without wheel clicks.
  const ride = motion && shot === 4;
  const previous = rows[i - 20];
  const speed = ride ? .38 * fps * (k - (previous?.[0] === shot ? previous[6] : 0)) / 20 : 0;
  if (rows[i - 1]?.[0] !== shot) foot = -hz;
  else if (k > 0 && k !== rows[i - 1][6] && (!ride || wet)) foot = i * span;
  for (let j = i * span; j < (i + 1) * span; ++j) {
    breeze += (.34 + .68 * gust - breeze) * .000088;
    falls += (pressure - falls) * .000079;
    mist += (spray * (.29 + .71 * facing) - mist) * .00018;
    balance += (pan - balance) * .00018;
    river += (flow - river) * .00011;
    const envelope = smooth(j / (hz * .6)) * smooth((n - j) / (hz * 1.3));
    rolling += (smooth((speed - .15) / 11.85) - rolling) * .00029;
    let wheel = 0;
    if (tire && rolling > .0001) {
      playhead = (playhead + .72 + .65 * rolling) % tire.length;
      const index = Math.floor(playhead);
      wheel = .22 * rolling * (tire[index] +
        (tire[(index + 1) % tire.length] - tire[index]) * (playhead - index));
    }
    const age = j - foot;
    const stride = wet ? water[(j + k * 7351) % water.length] * .66 :
      shoes[(Math.round(offsets[k % 6] * hz) + age) % shoes.length] * .36;
    const step = stride * smooth(age / 240) * (1 - smooth(age / (hz * .43)));
    for (let c = 0; c < 2; ++c) {
      const side = c * 2 - 1;
      const x = breeze * wind[(j + c * 3400) % wind.length]
        + river * water[(j + c * 2111) % water.length]
        + falls * roar[(j + c * 912) % roar.length] * (1 + side * .69 * balance)
        + mist * hiss[(j + c * 1592) % hiss.length] * (1 + side * .44 * balance)
        + wheel + step * (1 + side * (k % 2 ? .17 : -.17));
      output[j * 2 + c] = Math.tanh(x * 1.48) * envelope;
    }
  }
}
writeFileSync(process.argv[3], Buffer.from(output.buffer));
