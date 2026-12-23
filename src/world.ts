import { clamp, mapUV, mix } from './math'
import { places } from './places'

// Metres from the NW corner of the same Web Mercator mosaic used by the map.
export const W = 27080,
  D = (W * 5) / 7
const DX = W / 1792
export const inset = 70
export const spawns = places.map((p, i) => {
  const [u, v] = mapUV(p.lat, p.lon)
  // Move off the brink at Glacier Point, and onto the banks at the three river stops.
  const [dx, dz] = [
    [0, 0],
    [6, 0],
    [-15, 0],
    [0, 0],
    [-27, 0],
    [284, -60],
    [-32, 38],
  ][i]
  return { x: u * W + dx, z: v * D + dz, bearing: [72, 64, 344, 345, 52, 84, 51][i] }
})
export function hash(x: number, y: number, seed = 0) {
  let n = Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(seed, 1597334677)
  n = Math.imul(n ^ (n >>> 13), 1274126177)
  return ((n ^ (n >>> 16)) >>> 0) / 4294967296
}
export function smooth(a: number, b: number, v: number) {
  const t = clamp((v - a) / (b - a), 0, 1)
  return t * t * (3 - 2 * t)
}
export function valueNoise(x: number, z: number) {
  const i = Math.floor(x),
    j = Math.floor(z),
    a = smooth(0, 1, x - i),
    b = smooth(0, 1, z - j)
  return mix(mix(hash(i, j), hash(i + 1, j), a), mix(hash(i, j + 1), hash(i + 1, j + 1), a), b)
}
export function nearestPlace(x: number, z: number) {
  let index = 0,
    meters = Infinity
  spawns.forEach((p, i) => {
    const d = Math.hypot(p.x - x, p.z - z)
    if (d < meters) {
      index = i
      meters = d
    }
  })
  return { index, meters }
}
type Line = { x: number; z: number; dx: number; dz: number; inv: number; radius: number }
const cell = 32
export class World {
  private segments = new Map<number, Line[]>()
  private platforms: { x: number; z: number; y: number; r: number }[] = []
  trail = 100
  bank = 100
  wet = 0
  height = 0
  water = 0
  constructor(
    private field: Uint16Array,
    public routes: Uint16Array,
    private land?: Uint8ClampedArray,
  ) {
    for (let i = 0; i < routes.length;) {
      const width = routes[i++],
        n = routes[i++]
      for (let j = 1; j < n; j++) {
        const k = i + (j - 1) * 2
        const x = routes[k],
          z = routes[k + 1],
          x2 = routes[k + 2],
          z2 = routes[k + 3]
        const dx = x2 - x,
          dz = z2 - z,
          inv = 1 / (dx * dx + dz * dz)
        if (!isFinite(inv)) continue
        const radius = width === 6 && Math.hypot(x - spawns[4].x, z - spawns[4].z) < 165 ? 21 : width
        const pad = radius > 0 ? radius + 32 : 5
        const line = { x, z, dx, dz, inv, radius }
        for (
          let a = Math.floor((Math.min(x, x2) - pad) / cell);
          a <= Math.floor((Math.max(x, x2) + pad) / cell);
          a++
        ) {
          for (
            let b = Math.floor((Math.min(z, z2) - pad) / cell);
            b <= Math.floor((Math.max(z, z2) + pad) / cell);
            b++
          ) {
            const key = a + b * 1024
            if (!this.segments.has(key)) this.segments.set(key, [])
            this.segments.get(key)!.push(line)
          }
        }
      }
      i += n * 2
    }
    this.platforms = spawns.map(({ x, z }, i) => ({
      x,
      z,
      y: this.dem(x, z),
      r: [17, 6, 5, 6, 6, 8, 13][i],
    }))
  }
  dem(x: number, z: number) {
    const a = clamp(x / DX - 0.5, 0, 1790.999),
      b = clamp(z / DX - 0.5, 0, 1278.999)
    const p = (a | 0) + (b | 0) * 1792,
      tx = a % 1,
      tz = b % 1,
      f = this.field
    return 0.25 * mix(mix(f[p], f[p + 1], tx), mix(f[p + 1792], f[p + 1793], tx), tz)
  }
  lines(x: number, z: number) {
    this.trail = 100
    this.bank = 100
    const lines = this.segments.get(Math.floor(x / cell) + Math.floor(z / cell) * 1024)
    if (!lines) return
    for (let i = 0; i < lines.length; i++) {
      const l = lines[i],
        a = x - l.x,
        b = z - l.z
      const u = clamp((a * l.dx + b * l.dz) * l.inv, 0, 1)
      const d = Math.sqrt((a - u * l.dx) ** 2 + (b - u * l.dz) ** 2)
      if (l.radius > 0) this.bank = Math.min(this.bank, d - l.radius)
      else this.trail = Math.min(this.trail, d)
    }
  }
  // Sample once for elevation, trail, banks and foot contact. The renderer and
  // physics share this function, including the microrelief below DEM resolution.
  sample(x: number, z: number) {
    let y = this.dem(x, z)
    for (let j = 0; j < this.platforms.length; j++) {
      const p = this.platforms[j]
      if (Math.abs(x - p.x) < p.r * 2 && Math.abs(z - p.z) < p.r * 2) {
        const d = Math.hypot(x - p.x, z - p.z)
        y = mix(p.y, y, smooth(p.r * 0.66, p.r * 1.9, d))
      }
    }
    this.lines(x, z)
    const rough = smooth(0.5, 2, this.trail)
    const bump = (valueNoise(x / 7, z / 7) - 0.5) * 0.46 + (valueNoise(x / 2, z / 2) - 0.5) * 0.125
    this.wet = 1 - smooth(-3, 2, this.bank)
    this.height = y + bump * (0.28 + 0.72 * rough) - this.wet * 1.18
    this.water = y - 0.36 - Math.max(0, this.bank) * 0.16
    return this.height
  }
  slope(x: number, z: number) {
    const a = this.dem(x + 3, z) - this.dem(x - 3, z),
      b = this.dem(x, z + 3) - this.dem(x, z - 3)
    return Math.sqrt(a * a + b * b) / 6
  }
  // Aerial tone supplies local cover variation, with clearings around the overlooks.
  cover(x: number, z: number) {
    const i = clamp(Math.floor(z / DX), 0, 1279) * 1792 + clamp(Math.floor(x / DX), 0, 1791)
    const c = this.land
    const light = c ? (c[i * 4] + c[i * 4 + 1]) * 0.5 : 77
    const trees = (1 - smooth(65, 136, light)) * (0.48 + 0.65 * valueNoise(x / 89, z / 89))
    return clamp(trees, 0, 1)
  }
  overlook(x: number, z: number) {
    let factor = 1
    for (let j = 0; j < spawns.length; j++) {
      const p = spawns[j],
        dx = x - p.x,
        dz = z - p.z
      if (Math.abs(dx) > 175 || Math.abs(dz) > 175) continue
      const d = Math.hypot(dx, dz)
      const a = (p.bearing * Math.PI) / 180
      const front = (dx * Math.sin(a) - dz * Math.cos(a)) / Math.max(d, 0.01)
      const open = j === 2 || j === 3 ? 34 : j === 0 ? 8 : 12
      factor = Math.min(
        factor,
        smooth(open * 0.65, open * 1.35, d),
        1 - smooth(0.72, 0.95, front) * (1 - smooth(65, 150, d)),
      )
    }
    return factor
  }
  // Move a dropped pin to nearby usable ground if it hit a cliff face or deep water.
  landing(x: number, z: number) {
    x = clamp(x, inset, W - inset)
    z = clamp(z, inset, D - inset)
    let best = { x, z },
      score = Infinity
    for (let n = 0; n < 1700; n++) {
      const angle = n * 2.39996,
        d = 3.6 * Math.sqrt(n)
      const a = clamp(x + d * Math.cos(angle), inset, W - inset),
        b = clamp(z + d * Math.sin(angle), inset, D - inset)
      this.lines(a, b)
      const grade = this.slope(a, b)
      if (this.bank > 1.8 && grade < 0.48) return { x: a, z: b }
      const s = grade + d * 0.002 + (this.bank < 0 ? 1 : 0)
      if (s < score) {
        score = s
        best = { x: a, z: b }
      }
    }
    return best
  }
}
