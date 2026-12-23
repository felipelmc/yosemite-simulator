import * as THREE from 'three'
import { World, hash, smooth, valueNoise } from './world'
import type { Player } from './player'
import type { Textures, Uniforms } from './ground'
let seed = 18
const r = () => (seed = (Math.imul(1664525, seed) + 1013904223) >>> 0) / 4294967296
const range = (a: number, b: number) => a + (b - a) * r()
const circle = () => range(0, 2 * Math.PI)
const rgb = (color: number) => new THREE.Color(color)

function branchSprite(twig: HTMLImageElement) {
  const canvas = document.createElement('canvas')
  canvas.width = canvas.height = 768
  const ctx = canvas.getContext('2d')!
  ctx.translate(384, 764)
  function branch(length: number, level: number) {
    ctx.strokeStyle = level === 1 ? '#544131' : '#594526'
    ctx.lineWidth = level === 1 ? 8 : 3
    ctx.beginPath()
    ctx.moveTo(0, 0)
    ctx.lineTo(0, -length)
    ctx.stroke()
    const groups = level === 1 ? 10 : 4
    for (let i = 1; i <= groups; i++) {
      for (const sign of [-1, 1]) {
        ctx.save()
        ctx.translate(0, (-(i - 0.6) * length) / groups)
        ctx.rotate(range(0.49, 1.27) * sign)
        const scale = (1 - (i / groups) * 0.72) * range(0.7, 1.14)
        if (level === 1) branch(318 * scale, 2)
        else ctx.drawImage(twig, 313, 413, 321, 384, -40 * scale, -103 * scale, 80 * scale, 111 * scale)
        ctx.restore()
      }
    }
    ctx.drawImage(twig, 313, 413, 321, 384, -55, -length - 87, 110, 123)
  }
  branch(658, 1)
  const t = new THREE.CanvasTexture(canvas)
  t.colorSpace = THREE.SRGBColorSpace
  return t
}

class Batch extends THREE.InstancedMesh {
  dummy = new THREE.Object3D()
  constructor(
    scene: THREE.Scene,
    g: THREE.BufferGeometry,
    m: THREE.Material,
    n: number,
    shadows = true,
  ) {
    super(g, m, n)
    this.count = 0
    this.frustumCulled = false
    this.receiveShadow = this.castShadow = shadows
    this.instanceMatrix.setUsage(THREE.DynamicDrawUsage)
    scene.add(this)
  }
  addInstance(
    x: number,
    y: number,
    z: number,
    w: number,
    h: number,
    d: number,
    rx: number,
    ry: number,
    rz: number,
    tint: THREE.Color,
  ) {
    if (this.count >= this.instanceMatrix.count) return
    const ob = this.dummy
    ob.position.set(x, y, z)
    ob.scale.set(w, h, d)
    ob.rotation.set(rx, ry, rz, 'YXZ')
    ob.updateMatrix()
    this.setMatrixAt(this.count, ob.matrix)
    this.setColorAt(this.count++, tint)
  }
  done() {
    for (const att of [this.instanceMatrix, this.instanceColor]) {
      if (!att) continue
      att.clearUpdateRanges()
      if (this.count) att.addUpdateRange(0, this.count * att.itemSize)
      att.needsUpdate = true
    }
  }
}

export class Forest {
  private ridge: Batch
  private border = ''
  private near: Batch
  private crown: Batch
  private far: Batch[]
  private boulders: Batch
  private blades: Batch
  private location = ''
  private tint = rgb(0xffffff)
  constructor(
    scene: THREE.Scene,
    t: Textures,
    private u: Uniforms,
  ) {
    seed = 84
    t.pine.repeat.set(1, 7)
    this.near = new Batch(
      scene,
      new THREE.CylinderGeometry(0.065, 0.41, 1, 11, 4).translate(0, 0.46, 0),
      new THREE.MeshLambertMaterial({ map: t.pine }),
      1900,
    )
    const branch = new THREE.PlaneGeometry(1, 1, 2, 2).translate(0, 0.5, 0)
    const pts = branch.attributes.position
    for (let i = 0; i < pts.count; i++) {
      const x = pts.getX(i),
        y = pts.getY(i)
      pts.setZ(i, 0.39 * y * (1 - y) + x * x * 0.62)
    }
    branch.computeVertexNormals()
    const sprite = branchSprite(t.twig.image as HTMLImageElement)
    const spruce = new THREE.MeshLambertMaterial({
      map: sprite,
      side: THREE.DoubleSide,
      alphaTest: 0.42,
    })
    spruce.onBeforeCompile = (s) => {
      s.uniforms.snow = u.snow
      s.uniforms.time = u.time
      s.vertexShader =
        'uniform float time;\n' +
        s.vertexShader.replace(
          '#include <begin_vertex>',
          `
      vec3 transformed=position;
      transformed.z+=position.y*position.y*.034*sin(time*1.85+instanceMatrix[3].x*.52+instanceMatrix[3].z*.36+instanceMatrix[3].y*.23);
     `,
        )
      s.fragmentShader =
        'uniform float snow;\n' +
        s.fragmentShader.replace(
          '#include <color_fragment>',
          `
       #include <color_fragment>
       diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.77,.82,.86),snow*smoothstep(.025,.146,diffuseColor.g)*.81);
     `,
        )
    }
    this.crown = new Batch(scene, branch, spruce, 34000)
    this.crown.receiveShadow = false
    this.far = [t.fir0, t.fir1].map((map) => {
      const distant = new THREE.MeshLambertMaterial({ map, side: THREE.DoubleSide, alphaTest: 0.21 })
      distant.onBeforeCompile = (s) => {
        s.uniforms.snow = u.snow
        s.fragmentShader =
          'uniform float snow;\n' +
          s.fragmentShader.replace(
            '#include <color_fragment>',
            `
        #include <color_fragment>
        float ice=smoothstep(.028,.132,diffuseColor.g);
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.46,.51,.56),snow*ice*.71);
       `,
          )
      }
      return new Batch(
        scene,
        new THREE.PlaneGeometry(1, 1).translate(0, 0.455, 0),
        distant,
        23500,
        false,
      )
    })
    this.ridge = new Batch(
      scene,
      new THREE.PlaneGeometry(1, 1).translate(0, 0.42, 0),
      new THREE.MeshLambertMaterial({ map: t.fir0, alphaTest: 0.12, side: THREE.DoubleSide }),
      42000,
      false,
    )
    const stone = new THREE.IcosahedronGeometry(1, 2)
    const v = stone.attributes.position
    for (let i = 0; i < v.count; i++) {
      const x = v.getX(i),
        y = v.getY(i),
        z = v.getZ(i)
      const f = 1 + 0.12 * Math.sin(x * 7 + y * 4 - z * 4) + 0.046 * Math.sin(x * 17 - z * 13)
      v.setXYZ(i, x * f, y * f, z * f)
    }
    stone.computeVertexNormals()
    this.boulders = new Batch(scene, stone, new THREE.MeshLambertMaterial({ map: t.lichen }), 1500)

    const blade = new THREE.PlaneGeometry(0.039, 1, 1, 2).translate(0, 0.5, 0)
    const a = blade.attributes.position
    for (let i = 0; i < a.count; i++) {
      const y = a.getY(i)
      a.setX(i, a.getX(i) * (1 - y * 0.98))
      a.setZ(i, y * y * 0.23)
    }
    const mat = new THREE.MeshLambertMaterial({ side: THREE.DoubleSide })
    mat.onBeforeCompile = (s) => {
      s.uniforms.time = u.time
      s.uniforms.snow = u.snow
      s.vertexShader =
        'uniform float time,snow;\n' +
        s.vertexShader.replace(
          '#include <begin_vertex>',
          `
       vec3 transformed=position;
       transformed.x+=position.y*position.y*.054*sin(time*1.72+instanceMatrix[3].z*.67+instanceMatrix[3].x);
       transformed.y*=1.-snow*.62;
       vColor.xyz=mix(vColor.xyz,vec3(.75,.8,.86),snow*.77)*(.34+position.y*.95);
      `,
        )
    }
    this.blades = new Batch(scene, blade, mat, 70000, false)
    this.blades.receiveShadow = true
  }
  update(p: Player) {
    const x = Math.round(p.x / 12) * 12,
      z = Math.round(p.z / 12) * 12
    const key = x + '|' + z
    if (this.location === key) return false
    this.location = key
    const batches = [this.near, this.crown, ...this.far, this.boulders, this.blades]
    for (const b of batches) b.count = 0
    p.obstacles = []
    this.u.origin.value.set(x, z)
    this.u.shade.value.image.data!.fill(0)
    this.skyline(p.world, Math.round(p.x / 144) * 144, Math.round(p.z / 144) * 144)
    this.trees(p, x, z)
    this.u.shade.value.needsUpdate = true
    this.floor(p, x, z)
    for (const b of batches) b.done()
    return true
  }
  // A coarser layer anchors the distant woods on the shoulders of the valley.
  private skyline(w: World, cx: number, cz: number) {
    const key = cx + ',' + cz
    if (this.border === key) return
    this.border = key
    const batch = this.ridge
    batch.count = 0
    for (let i = cx - 2376; i <= cx + 2376; i += 18)
      for (let j = cz - 2376; j <= cz + 2376; j += 18) {
        const x = i + hash(i, j, 8) * 17,
          z = j + hash(i, j, 9) * 17
        const d = Math.sqrt((x - cx) ** 2 + (z - cz) ** 2)
        if (d < 398 || d > 2340 || hash(i, j, 2) > w.cover(x, z) * 1.14 || w.slope(x, z) > 0.72) continue
        const size = (15 + hash(i, j, 99) * 27) * (1 - smooth(1890, 2340, d))
        batch.addInstance(
          x,
          w.dem(x, z) - 3.1,
          z,
          size * 0.65,
          size,
          1,
          0,
          hash(i, j, 7) * 3.14,
          0,
          this.tint.setHex(0xc6d1c9).multiplyScalar(0.5 + hash(i, j, 50) * 0.65),
        )
      }
    batch.done()
  }
  private shadow(x: number, z: number, radius: number, amount: number) {
    const a = this.u.shade.value.image.data!
    const ix = Math.round(x) + 256,
      iz = Math.round(z) + 256
    const rad = Math.ceil(radius)
    for (let z = -rad; z <= rad; z++)
      for (let x = -rad; x <= rad; x++) {
        const alpha = 1 - (x * x + z * z) / (rad * rad)
        if (alpha <= 0) continue
        const k = ix + x + (iz + z) * 512
        a[k] = Math.min(255, a[k] + amount * alpha * alpha)
      }
  }
  private trees(p: Player, cx: number, cz: number) {
    const w = p.world,
      t = this.tint
    for (let j = cz - 570; j <= cz + 570; j += 6)
      for (let i = cx - 570; i <= cx + 570; i += 6) {
        const x = i + 5 * hash(i, j, 1),
          z = j + 5 * hash(i, j, 2)
        const d = Math.sqrt((cx - x) ** 2 + (cz - z) ** 2)
        if (d > 565 || hash(i, j, 3) > w.cover(x, z) * 0.74 * w.overlook(x, z) || w.slope(x, z) > 0.81)
          continue
        const y = w.sample(x, z)
        if (w.bank < 1.5 || w.trail < 2.1) continue
        seed = hash(i, j, 52) * 4294967296
        const h = range(8, 22) + valueNoise(x / 50, z / 50) * 12
        const width = h * range(0.03, 0.05),
          angle = circle(),
          shade = range(0.5, 1.08)
        if (d < 245) {
          this.shadow(x - cx, z - cz, h * 0.28, 142)
          this.shadow(x - cx + h * 0.32, z - cz - h * 0.32, h * 0.31, 112)
        }
        if (d > 47) {
          t.setHex(0xd7e1ea).multiplyScalar(shade * 1.42)
          const scale = h * (1 - smooth(425, 565, d))
          const width = h * range(0.37, 0.68)
          const kind = Number(r() < 0.47)
          for (let j = 0; j < (d < 243 ? 2 : 1); j++)
            this.far[(kind + j) % 2].addInstance(
              x,
              y - 0.3,
              z,
              width,
              scale,
              h,
              0,
              angle + j * 1.57,
              0,
              t,
            )
          continue
        }
        this.near.addInstance(x, y - 0.12, z, width, h, width, 0, angle, 0, t.setScalar(shade))
        if (d < 37) p.obstacles.push({ x, z, r: width * 0.39 })
        const base = range(0.14, 0.42),
          breadth = range(0.154, 0.216)
        const branches = d < 28 ? 106 : 73
        for (let b = 0; b < branches; b++) {
          const k = b / branches
          const level = base + (1 - base) * k
          const length = h * breadth * range(0.69, 1.08) * Math.pow(1 - k, 0.58) + 0.32
          this.crown.addInstance(
            x,
            y + h * level,
            z,
            length * range(0.85, 1.21),
            length,
            length,
            range(1.01, 2.07) - 0.23 * k,
            b * 2.4 + angle + range(-0.45, 0.45),
            range(-0.25, 0.25),
            t.setHex(0xb7cbbb).multiplyScalar(shade * (0.88 + level * 1.06) * range(0.7, 1.25)),
          )
        }
      }
  }
  private floor(p: Player, cx: number, cz: number) {
    const w: World = p.world,
      t = this.tint
    for (let i = cx - 48; i < cx + 48; i += 2)
      for (let j = cz - 48; j < cz + 48; j += 2) {
        seed = hash(i, j, 76) * 4294967296
        const x = i + r() * 2,
          z = j + r() * 2,
          y = w.sample(x, z)
        if (w.slope(x, z) > 1.03) continue
        const dist = Math.hypot(x - cx, z - cz)
        const shore = w.bank,
          trail = w.trail
        const cluster = valueNoise(x * 0.09, z * 0.09)
        if (r() < 0.19 + 0.24 * cluster + (shore < 3 ? 0.42 : 0)) {
          const size =
            trail < 1.4 || cluster < 0.43
              ? range(0.03, 0.14)
              : 0.07 + r() ** 4 * (shore < 3 ? 1.36 : 1.05)
          if (size > 0.25) this.shadow(x - cx, z - cz, size * 2, 168)
          if (size > 0.41 && dist < 35) p.obstacles.push({ x, z, r: 0.85 * size })
          this.boulders.addInstance(
            x,
            y - size * 0.23,
            z,
            size,
            size * range(0.56, 1.05),
            size * range(0.62, 1.42),
            range(-0.3, 0.3),
            circle(),
            range(-0.24, 0.24),
            t.setHex(0xdce1eb).multiplyScalar(range(1.15, 2.45)),
          )
        }
      }
    for (let i = cx - 30; i < cx + 30; i++)
      for (let j = cz - 30; j < cz + 30; j++) {
        const d = Math.hypot(i - cx, j - cz)
        if (d > 30 || w.slope(i, j) > 0.76) continue
        const tuft = valueNoise(i / 5, j / 5),
          gold = valueNoise(i / 14, j / 14)
        const amount = d > 20 ? 2 : 6
        seed = hash(i, j, 50) * 4294967296
        for (let n = 0; n < amount; n++) {
          const x = i + r(),
            z = j + r(),
            y = w.sample(x, z)
          if (w.bank < 0.3 || w.trail < range(0.8, 1.4)) continue
          const length = (0.13 + 0.58 * tuft) * range(0.59, 1.25)
          t.setHex(0x687936)
            .lerp(amber, Math.min(1, gold * 0.68 + r() * 0.16))
            .multiplyScalar(range(0.73, 1.38))
          for (let k = 0; k < 7; k++) {
            this.blades.addInstance(
              x + range(-0.13, 0.13),
              y - 0.046,
              z + range(-0.12, 0.12),
              range(0.4, 0.94),
              length * range(0.56, 1.16),
              length,
              range(-0.61, 0.65),
              circle(),
              range(-0.64, 0.61),
              t,
            )
          }
        }
      }
  }
}
const amber = rgb(0xe5bc62)
