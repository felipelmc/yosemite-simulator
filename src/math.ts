export const clamp = (x: number, lo: number, hi: number) => Math.max(lo, Math.min(hi, x))
export const mix = (a: number, b: number, t: number) => a + (b - a) * t
export function mapUV(lat: number, lon: number) {
  return [
    (((180 + lon) * 8192) / 360 - 1371) / 7,
    ((1 - Math.asinh(Math.tan((lat * Math.PI) / 180)) / Math.PI) * 4096 - 3165) / 5,
  ]
}
