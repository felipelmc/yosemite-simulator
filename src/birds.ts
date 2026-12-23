import type { View } from './view'

// Distant birds alternate gliding with brief, offset bursts of flapping.
export function flight(view: View, context: CanvasRenderingContext2D) {
  const w = context.canvas.width,
    h = context.canvas.height
  const phase = view.time % 39
  const dusk = view.frame.image.endsWith('dusk')
  const y0 = view.frame.image === 'glacier' ? 0.172 : dusk ? 0.248 : 0.348
  for (let i = 0; i < 3; i++) {
    const p = (phase - 3 - i * 1.42) / 13
    if (p < 0 || p > 1) continue
    const [x, y] = view.position(0.016 + p * 0.97, y0 - 0.059 * Math.sin(p * 4.1 + i * 0.49) + i * 0.018)
    const size = Math.max(6, Math.min(w, 1700) * 0.007) * view.zoom * (1 - i * 0.14)
    const t = view.time + i * 4
    const flap = Math.sin(t * 19) * Math.max(0, Math.cos(t * 1.4)) ** 4
    const wing = -0.22 + flap * 0.85
    context.save()
    context.translate(w * x, h * y)
    context.rotate(-0.22 * Math.cos(p * 4.1 + i * 0.49))
    context.scale(size, size)
    context.globalAlpha = 0.79 * Math.min(1, p * 16, (1 - p) * 16)
    context.fillStyle = '#202524'
    context.beginPath()
    context.moveTo(-0.9, wing * 0.74 - 0.13)
    context.quadraticCurveTo(-0.51, wing - 0.22, -0.09, -0.065)
    context.lineTo(0.08, -0.11)
    context.lineTo(0.17, -0.06)
    context.quadraticCurveTo(0.56, wing - 0.23, 1, wing * 0.9 - 0.06)
    context.quadraticCurveTo(0.55, wing - 0.12, 0.08, 0.064)
    context.lineTo(-0.16, 0.1)
    context.quadraticCurveTo(-0.47, wing - 0.08, -0.9, wing * 0.74 - 0.13)
    context.fill()
    context.restore()
  }
}
