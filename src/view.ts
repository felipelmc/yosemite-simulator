import * as THREE from 'three'
import fragmentShader from './landscape.frag?raw'
import type { Weather, Frame } from './places'
import { clamp, mix } from './math'

export class View {
  scene = new THREE.Scene()
  camera = new THREE.OrthographicCamera(-1, 1, 1, -1, 0, 2)
  frame!: Frame
  aspect = 1
  ratio = 1
  zoom = 1
  targetZoom = 1
  center = new THREE.Vector2()
  goal = new THREE.Vector2()
  rect = new THREE.Vector4()
  time = 0
  drift = true
  private texture?: THREE.Texture
  private uniforms = {
    photo: { value: null as THREE.Texture | null },
    rect: { value: this.rect },
    timer: { value: 0 },
    fall: { value: new THREE.Vector4() },
    bigFall: { value: false },
    water: { value: 2 },
    sky: { value: -1 },
    dusk: { value: 0 },
    winter: { value: 0 },
  }
  constructor() {
    const material = new THREE.ShaderMaterial({
      vertexShader: `varying vec2 coord; void main(){coord=vec2(uv.x,1.-uv.y);gl_Position=vec4(position.xy,0.,1.);}`,
      fragmentShader,
      uniforms: this.uniforms,
      depthTest: false,
      depthWrite: false,
    })
    this.scene.add(new THREE.Mesh(new THREE.PlaneGeometry(2, 2), material))
  }
  change(frame: Frame, weather: Weather, img: HTMLImageElement) {
    this.frame = frame
    this.time = 0
    this.ratio = img.naturalWidth / img.naturalHeight
    this.texture?.dispose()
    this.texture = new THREE.Texture(img)
    this.texture.needsUpdate = true
    this.texture.minFilter = THREE.LinearMipmapLinearFilter
    const u = this.uniforms
    u.photo.value = this.texture
    u.fall.value.set(...(frame.cascade ?? [0, 0, 0, 0]))
    u.water.value = frame.water ?? 2
    u.sky.value = frame.sky ?? -1
    u.bigFall.value = frame.image === 'vernal'
    u.winter.value = weather === 'snow' ? (frame.image.endsWith('-snow') ? 0.32 : 1) : 0
    u.dusk.value = weather === 'dusk' ? (frame.image.endsWith('-dusk') ? 0.36 : 1) : 0
    this.reset()
    this.center.copy(this.goal)
    this.zoom = this.targetZoom
  }
  reset() {
    this.goal.set(...this.frame.center)
    this.targetZoom = 1
  }
  private width(z: number) {
    const base = Math.min(this.frame.width, (0.958 * this.aspect) / this.ratio)
    return Math.min(
      base / z,
      (this.aspect / this.ratio) * 0.996,
      this.frame.image === 'tunnel' ? 0.923 : 0.996,
    )
  }
  private limit(v: THREE.Vector2, z: number) {
    const x = this.width(z) / 2,
      y = (x * this.ratio) / this.aspect
    const maxX = this.frame.image === 'tunnel' ? 0.926 : 1
    v.x = clamp(v.x, x, maxX - x)
    v.y = clamp(v.y, y, 1 - y)
  }
  scale(factor: number, x = 0.5, y = 0.5) {
    const prev = this.targetZoom
    this.targetZoom = clamp(prev * factor, 0.84, 3.5)
    const delta = this.width(prev) - this.width(this.targetZoom)
    this.goal.x += (x - 0.5) * delta
    this.goal.y += ((y - 0.5) * delta * this.ratio) / this.aspect
    this.limit(this.goal, this.targetZoom)
  }
  drag(dx: number, dy: number) {
    this.goal.x -= dx * this.rect.z
    this.goal.y -= dy * this.rect.w
    this.limit(this.goal, this.targetZoom)
  }
  update(dt: number, animate: boolean, tour: number | null) {
    if (animate) this.time += dt
    const t = this.time
    if (tour !== null) {
      const focus = this.frame.marks[0]
      const phase = 0.5 * (1 - Math.cos(tour * 2 * Math.PI))
      this.targetZoom = 1 + phase * 0.62
      this.goal.x =
        mix(this.frame.center[0], focus[1], phase * 0.7) + 0.046 * Math.sin(tour * 2 * Math.PI)
      this.goal.y = mix(this.frame.center[1], focus[2], phase * 0.7)
    }
    const f = animate ? 1 - Math.exp(-dt * 13) : 1
    this.limit(this.goal, this.targetZoom)
    this.zoom = mix(this.zoom, this.targetZoom, f)
    this.center.lerp(this.goal, f)
    const move = this.drift && animate
    const w = this.width(this.zoom) * (move ? 1 + 0.002 * Math.sin(t * 0.33) : 1)
    const h = (w * this.ratio) / this.aspect
    const cx = this.center.x + (move ? 0.0027 * Math.sin(0.28 * t) : 0)
    const cy = this.center.y + (move ? 0.0021 * Math.sin(0.56 * t) : 0)
    this.rect.set(
      clamp(cx - w / 2, 0, (this.frame.image === 'tunnel' ? 0.926 : 1) - w),
      clamp(cy - h / 2, 0, 1 - h),
      w,
      h,
    )
    this.uniforms.timer.value = t
  }
  position(x: number, y: number) {
    return [(x - this.rect.x) / this.rect.z, (y - this.rect.y) / this.rect.w]
  }
}

// A foreground layer keeps snow in motion independently of camera magnification.
export function snowfall(canvas: HTMLCanvasElement, t: number, shift: number) {
  const ctx = canvas.getContext('2d')!
  const w = canvas.width,
    h = canvas.height
  ctx.clearRect(0, 0, w, h)
  ctx.fillStyle = '#fff'
  for (let i = 0; i < Math.min(1050, (w * h) / 1100); i++) {
    const z = 0.15 + 0.85 * ((i * 71.31) % 1) ** 2
    const x =
      ((i * 839.31 + Math.sin(t * 1.35 + i) * 19 * z + t * 27 * z - shift * z + 5000) % (w + 40)) - 20
    const y = ((i * 721.76 + t * (24 + 112 * z)) % (h + 30)) - 15
    ctx.globalAlpha = 0.25 + 0.45 * (0.5 + 0.5 * Math.sin(i + t))
    ctx.beginPath()
    ctx.arc(x, y, 0.23 + z * z * 2.2, 0, Math.PI * 2)
    ctx.fill()
  }
}
