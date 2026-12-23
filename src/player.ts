import { W, D, inset, World } from './world'
import { clamp, mix } from './math'

export type Obstacle = { x: number; z: number; r: number }
export class Player {
  x = 0
  z = 0
  y = 0
  yaw = 0
  pitch = 0
  ground = 0
  private vx = 0
  private vz = 0
  private vy = 0
  private stride = 0
  private step = 0
  private jumpQueued = false
  private keys = new Set<string>()
  stickX = 0
  stickY = 0
  distance = 0
  speed = 0
  wet = 0
  grounded = true
  edge = false
  obstacles: Obstacle[] = []
  constructor(public world: World) {}
  spawn(x: number, z: number, bearing: number) {
    this.stop()
    this.x = x
    this.z = z
    this.yaw = (bearing * Math.PI) / 180
    this.pitch = 0.065
    this.y = this.ground = this.world.sample(x, z)
    this.speed = this.distance = this.vy = this.step = this.stride = 0
    this.grounded = true
    this.wet = this.world.wet
    this.edge = false
  }
  press(code: string, on: boolean) {
    if (code === 'Space' && on && !this.keys.has(code)) this.jumpQueued = true
    if (on) this.keys.add(code)
    else this.keys.delete(code)
  }
  stop() {
    this.keys.clear()
    this.stickX = this.stickY = this.vx = this.vz = this.speed = 0
    this.jumpQueued = false
  }
  look(dx: number, dy: number) {
    this.yaw += dx
    this.pitch = clamp(this.pitch - dy, -1.48, 1.48)
  }
  get bearing() {
    return ((((this.yaw * 180) / Math.PI) % 360) + 360) % 360
  }
  get jog() {
    return (
      this.keys.has('ShiftLeft') ||
      this.keys.has('ShiftRight') ||
      Math.hypot(this.stickX, this.stickY) > 1.12
    )
  }
  get bob() {
    return this.grounded ? Math.sin(this.stride * Math.PI * 2) * 0.031 * Math.min(1, this.speed / 2) : 0
  }
  get roll() {
    return this.grounded ? Math.cos(this.stride * Math.PI) * 0.005 * Math.min(1, this.speed / 2) : 0
  }
  advance(dt: number, step: (i: number) => void) {
    const count = Math.ceil(dt * 90)
    for (let i = 0; i < count; i++) this.integrate(dt / count, step)
  }
  private integrate(dt: number, step: (i: number) => void) {
    const key = (code: string) => Number(this.keys.has(code))
    this.look(
      (key('ArrowRight') - key('ArrowLeft')) * 1.73 * dt,
      (key('PageDown') - key('PageUp')) * 1.24 * dt,
    )
    const f = key('KeyW') - key('KeyS') + key('ArrowUp') - key('ArrowDown') + this.stickY
    const r = key('KeyD') - key('KeyA') + this.stickX
    const sin = Math.sin(this.yaw),
      cos = Math.cos(this.yaw)
    const speed = ((this.jog ? 6.6 : 2.15) * (1 - 0.53 * this.wet)) / Math.max(1, Math.hypot(f, r))
    const accel = 1 - Math.exp(-dt * (this.grounded ? 15 : 4))
    this.vx = mix(this.vx, (sin * f + cos * r) * speed, accel)
    this.vz = mix(this.vz, (-cos * f + sin * r) * speed, accel)
    if (this.jumpQueued && this.grounded) {
      this.vy = 5.45
      this.grounded = false
    }
    this.jumpQueued = false
    let x = this.x + this.vx * dt,
      z = this.z + this.vz * dt
    // Reject the normal component on steep walls while retaining motion along them.
    let h = this.world.sample(x, z)
    const dx = x - this.x,
      dz = z - this.z
    if (h - this.ground > Math.hypot(dx, dz) * 1.16) {
      const gx = this.world.sample(this.x + 0.1, this.z) - this.world.sample(this.x - 0.1, this.z)
      const gz = this.world.sample(this.x, this.z + 0.1) - this.world.sample(this.x, this.z - 0.1)
      const dot = (gx * dx + gz * dz) / (gx * gx + gz * gz + 1e-8)
      if (dot > 0) {
        x -= gx * dot
        z -= gz * dot
      }
    }
    for (const o of this.obstacles) {
      const a = x - o.x,
        b = z - o.z,
        rad = o.r + 0.26
      if (Math.abs(a) > rad || Math.abs(b) > rad || a * a + b * b >= rad * rad) continue
      const norm = Math.hypot(a, b) || 0.00001
      x = o.x + (rad * a) / norm
      z = o.z + (rad * b) / norm
    }
    this.edge = x < inset || z < inset || x > W - inset || z > D - inset
    x = clamp(x, inset, W - inset)
    z = clamp(z, inset, D - inset)
    h = this.world.sample(x, z)
    const travel = Math.hypot(this.x - x, this.z - z)
    this.x = x
    this.z = z
    this.distance += travel
    this.speed = mix(this.speed, travel / dt, accel)
    this.wet = this.world.wet
    if (this.grounded && this.ground - h < 0.18) this.y = h
    else {
      this.vy = Math.max(-22, this.vy - 13.5 * dt)
      this.y += this.vy * dt
      this.grounded = false
      if (this.y <= h) {
        this.y = h
        this.vy = 0
        this.grounded = true
      }
    }
    this.ground = h
    if (this.grounded) {
      this.stride += travel / mix(0.86, 1.74, clamp((this.speed - 2.15) / 4.45, 0, 1))
      if (Math.floor(this.stride) > this.step) {
        this.step = Math.floor(this.stride)
        step(this.step)
      }
    }
  }
}
