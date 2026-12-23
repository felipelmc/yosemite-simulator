import * as T from 'three'
import { spawns, World } from './world'

// Birds circle in thermals above the overlooks. The two sections of each wing
// have independent hinge angles so the tips lag behind during a downstroke.
function bird() {
  const body = new T.Group()
  const plumage = new T.MeshLambertMaterial({ color: 0x302b28, side: T.DoubleSide })
  const breast = new T.Mesh(new T.SphereGeometry(1, 9, 7), plumage)
  breast.scale.set(0.093, 0.095, 0.35)
  body.add(breast)
  const wings = [1, -1].map((side) => {
    const shoulder = new T.Group()
    const elbow = new T.Group()
    const geometry = (points: number[]) => {
      const g = new T.BufferGeometry()
      g.setAttribute('position', new T.Float32BufferAttribute(points, 3))
      const idx: number[] = []
      for (let i = 1; i < points.length / 3 - 1; i++) idx.push(0, i, i + 1)
      g.setIndex(idx)
      g.computeVertexNormals()
      return new T.Mesh(g, plumage)
    }
    shoulder.add(
      geometry([0, 0, -0.19, 0.37, 0.035, -0.2, 0.52, 0.04, -0.12, 0.52, 0.04, 0.136, 0, 0, 0.125]),
    )
    elbow.add(
      geometry([
        0, 0, -0.12, 0.24, -0.016, -0.102, 0.45, -0.028, -0.012, 0.51, -0.036, 0.124, 0.4, -0.03, 0.113,
        0.46, -0.03, 0.17, 0.26, -0.03, 0.154, 0, 0, 0.136,
      ]),
    )
    elbow.position.set(0.52, 0.04, 0)
    shoulder.add(elbow)
    shoulder.scale.x = side
    body.add(shoulder)
    return { shoulder, elbow, side }
  })
  return { body, wings }
}
export class Raptors {
  private birds = spawns.flatMap((s, i) => [0, 1].map((k) => ({ ...bird(), s, i, k })))
  constructor(scene: T.Scene) {
    for (const b of this.birds) scene.add(b.body)
  }
  update(w: World, t: number, x: number, z: number, active: boolean) {
    for (const { body, wings, s, i, k } of this.birds) {
      body.visible = active && Math.hypot(s.x - x, s.z - z) < 600
      if (!body.visible) continue
      const a = (s.bearing * Math.PI) / 180
      const r = 69 + 23 * k
      const phase = t * (0.17 - k * 0.027) + a + 0.52 + k * 0.45
      const px = s.x + Math.sin(a) * 104 + Math.cos(phase) * r
      const pz = s.z - Math.cos(a) * 104 + Math.sin(phase) * r
      const y = w.dem(s.x, s.z) + 39 + 12 * k + 7 * Math.sin(phase * 0.81 + i)
      body.position.set(px, Math.max(y, w.dem(px, pz) + 26), pz)
      body.rotation.set(-0.02, Math.PI - phase, -0.21 + 0.09 * Math.sin(phase * 2), 'YXZ')
      const effort = Math.max(0, Math.sin(t * 1.26 + i + 2 * k)) ** 5
      for (const { shoulder, elbow, side } of wings) {
        shoulder.rotation.z = side * (0.11 + effort * Math.sin(19 * t + i) * 0.64)
        elbow.rotation.z = -0.17 + effort * Math.sin(19 * t + i - 0.89) * 0.38
      }
    }
  }
}
