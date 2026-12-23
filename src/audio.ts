import { cascades } from './cascades'
import { media } from './media'
import type { Place, Weather } from './places'

/** Keep loops independent. The first and last two seconds overlap at the loop point. */
function seamless(ctx: AudioContext, buffer: AudioBuffer) {
  const overlap = Math.min(2 * buffer.sampleRate, Math.floor(buffer.length / 4))
  const size = buffer.length - overlap
  const loop = ctx.createBuffer(buffer.numberOfChannels, size, buffer.sampleRate)
  for (let i = 0; i < buffer.numberOfChannels; i++) {
    const target = loop.getChannelData(i),
      src = buffer.getChannelData(i)
    target.set(src.subarray(0, size))
    for (let j = 0; j < overlap; j++) {
      const theta = (j / overlap) * Math.PI * 0.5
      target[j] = src[j] * Math.sin(theta) + src[size + j] * Math.cos(theta)
    }
  }
  return loop
}

export class Soundscape {
  private ctx?: AudioContext
  private master?: GainNode
  private levels: GainNode[] = []
  private falls?: StereoPannerNode
  private steps?: AudioBuffer
  private stream?: AudioBuffer
  footstep(i: number, wet: number, weather: Weather, trail: number) {
    if (!this.ctx || !this.active || !this.steps) return
    const step = this.ctx.createBufferSource()
    const splash = wet > 0.34 && this.stream
    step.buffer = splash || this.steps
    step.playbackRate.value =
      (splash ? 1.26 : weather === 'snow' ? 0.77 : trail < 1.2 ? 1 : 0.89) + Math.random() * 0.1
    const pan = this.ctx.createStereoPanner(),
      gain = this.ctx.createGain()
    pan.pan.value = i % 2 ? 0.15 : -0.15
    gain.gain.value = splash ? 0.69 : trail < 1.2 ? 0.36 : 0.27
    gain.gain.setTargetAtTime(0, this.ctx.currentTime + 0.32, 0.054)
    const filter = this.ctx.createBiquadFilter()
    filter.type = 'lowpass'
    filter.frequency.value = splash ? 9200 : weather === 'snow' ? 1850 : trail < 1.2 ? 11000 : 3180
    step.connect(filter).connect(pan).connect(gain).connect(this.master!)
    step.start(
      0,
      splash ? Math.random() * (splash.duration - 0.75) : [0.88, 2.2, 2.92, 3.53, 4.21, 4.91][i % 6],
      0.58,
    )
  }
  private desired = [0.5, 0.4, 0, 0]
  active = false
  volume = 0.72

  private async start() {
    const ctx = (this.ctx = new AudioContext())
    this.master = ctx.createGain()
    this.master.gain.value = 0
    this.master.connect(ctx.destination)
    this.levels = Array.from({ length: 4 }, () => ctx.createGain())
    this.falls = ctx.createStereoPanner()
    this.falls.connect(this.master)
    this.levels.forEach((layer, i) => {
      layer.gain.value = this.desired[i]
      layer.connect(i === 3 ? this.falls! : this.master!)
    })
    // Broad, low waterfall roar. Independent filtered noise in each ear.
    const noise = ctx.createBuffer(2, ctx.sampleRate * 6, ctx.sampleRate)
    for (let i = 0; i < 2; i++) {
      const ch = noise.getChannelData(i)
      let v = 0
      for (let j = 0; j < ch.length; j++) {
        v = 0.969 * v + 0.041 * (Math.random() - 0.5)
        ch[j] = v + 0.05 * (Math.random() - 0.5)
      }
    }
    const src = ctx.createBufferSource()
    src.loop = true
    src.buffer = noise
    src.connect(this.levels[3])
    src.start()
    fetch(media('audio/steps.mp3'))
      .then((r) => r.arrayBuffer())
      .then((b) => ctx.decodeAudioData(b))
      .then((b) => (this.steps = b))
      .catch(() => {})
    await Promise.all(
      ['wind', 'birds', 'stream'].map(async (key, i) => {
        const response = await fetch(media('audio/' + key + '.mp3'))
        const loop = ctx.createBufferSource()
        loop.buffer = seamless(ctx, await ctx.decodeAudioData(await response.arrayBuffer()))
        if (key === 'stream') this.stream = loop.buffer
        loop.loop = true
        loop.connect(this.levels[i])
        loop.start()
      }),
    )
  }

  async toggle() {
    this.active = !this.active
    try {
      if (!this.ctx) await this.start()
      if (this.active) await this.ctx!.resume()
      this.setLevel()
    } catch (error) {
      this.active = false
      this.setLevel()
      await this.ctx?.close()
      this.ctx = undefined
      this.master = undefined
      this.levels = []
      throw error
    }
  }
  setLevel() {
    this.master?.gain.setTargetAtTime(
      this.active && !document.hidden ? this.volume : 0,
      this.ctx!.currentTime,
      0.12,
    )
  }
  move(place: Place, weather: Weather, flying = false) {
    const [wind, bird, river, waterfall] = place.sound
    this.desired = flying
      ? [0.74, 0.12, 0, 0.07]
      : [
          weather === 'snow' ? wind * 1.3 : wind,
          weather === 'snow' ? 0 : bird * (weather === 'sun' ? 1 : 0.58),
          river,
          waterfall,
        ]
    this.levels.forEach((gain, i) =>
      gain.gain.setTargetAtTime(this.desired[i], this.ctx!.currentTime, 0.52),
    )
  }
  explore(y: number, bank: number, weather: Weather, x: number, z: number, yaw: number) {
    const high = Math.min(1, Math.max(0, (y - 1200) / 1350))
    const snow = weather === 'snow'

    let close = 0
    for (const [, , fx, fz] of cascades) {
      const dx = fx - x,
        dz = fz - z
      const level = Math.exp(-Math.hypot(dx, dz) / 502)
      if (level > close) {
        close = level
        this.pan(Math.sin(Math.atan2(dx, -dz) - yaw))
      }
    }
    this.desired = [
      0.29 + 0.5 * high + (snow ? 0.17 : 0),
      snow ? 0 : (weather === 'sun' ? 0.55 : 0.22) * (1 - high * 0.76),
      0.84 * Math.exp(-Math.max(bank, 0) / 22),
      close * 0.86,
    ]
    this.levels.forEach((g, i) => g.gain.setTargetAtTime(this.desired[i], this.ctx!.currentTime, 0.34))
  }
  pan(x: number) {
    if (this.active && this.falls)
      this.falls.pan.setTargetAtTime(Math.max(-0.9, Math.min(0.9, x)), this.ctx!.currentTime, 0.18)
  }
}
