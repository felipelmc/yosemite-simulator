import { Raptors } from './raptors'
import { addCascades } from './cascades'
import { media } from './media'
import * as T from 'three'
import { World, spawns } from './world'
import { Player } from './player'
import { Ground, skyDome, type Textures, type Uniforms } from './ground'
import { Forest } from './forest'
import type { Weather } from './places'

export class Trail {
  scene = new T.Scene()
  camera = new T.PerspectiveCamera(65, 1, 0.16, 21000)
  world!: World
  player!: Player
  relief!: HTMLImageElement
  private sun = new T.DirectionalLight()
  private ambient = new T.HemisphereLight()
  private ground!: Ground
  private forest!: Forest
  private birds!: Raptors
  private sky!: T.Mesh
  private uniforms!: Uniforms
  private textures: Textures = {}
  lens = 1
  private dirty = true
  private pending?: Promise<void>
  private dir = new T.Vector3()
  private fog = new T.Fog(0xb9cede, 170, 12200)
  load() {
    return (this.pending ??= this.init().catch((e) => {
      this.pending = undefined
      throw e
    }))
  }
  private async init() {
    const loader = new T.TextureLoader()
    const binary = async (k: string) =>
      new Uint16Array(await (await fetch(media('map/' + k + '.bin'))).arrayBuffer())
    const t = this.textures
    const [height, routes] = await Promise.all([
      binary('height'),
      binary('routes'),
      ...[
        'fir0',
        'fir1',
        'valley',
        'relief',
        'day',
        'sunset',
        'overcast',
        'cliff',
        'path',
        'rock',
        'grass',
        'pine',
        'twig',
        'lichen',
        'field',
      ].map(async (name) => {
        const tex = await loader.loadAsync(
          media((['valley', 'relief'].includes(name) ? 'map/' : 'trail/') + name + '.webp'),
        )
        tex.colorSpace = T.SRGBColorSpace
        tex.anisotropy = ['path', 'grass', 'field', 'rock', 'valley'].includes(name) ? 4 : 1
        if (name !== 'valley') tex.wrapS = tex.wrapT = T.RepeatWrapping
        t[name] = tex
      }),
    ])
    const cv = document.createElement('canvas')
    cv.width = 1792
    cv.height = 1280
    const ctx = cv.getContext('2d')!
    ctx.drawImage(t.valley.image as HTMLImageElement, 0, 0, cv.width, cv.height)
    this.relief = t.relief.image as HTMLImageElement
    this.world = new World(height, routes, ctx.getImageData(0, 0, cv.width, cv.height).data)
    this.player = new Player(this.world)
    const shade = new T.DataTexture(new Uint8Array(512 * 512), 512, 512, T.RedFormat)
    shade.minFilter = shade.magFilter = T.LinearFilter
    this.uniforms = {
      shade: { value: shade },
      origin: { value: new T.Vector2() },
      time: { value: 0 },
      sky: { value: t.day },
      snow: { value: 0 },
      az: { value: 0 },
    }
    this.scene.fog = this.fog
    this.sky = skyDome(this.uniforms)
    this.scene.add(this.sky, this.sun, this.sun.target, this.ambient)
    this.ground = new Ground(this.scene, t, this.uniforms)
    this.forest = new Forest(this.scene, t, this.uniforms)
    addCascades(this.scene, this.world, t, this.uniforms)
    this.birds = new Raptors(this.scene)
    this.sun.castShadow = true
    Object.assign(this.sun.shadow.camera, {
      left: -51,
      right: 51,
      top: 51,
      bottom: -51,
      near: 0.2,
      far: 245,
    })
    this.sun.shadow.camera.updateProjectionMatrix()
    this.sun.shadow.mapSize.set(2048, 2048)
    this.sun.shadow.bias = -0.00019
    this.sun.shadow.normalBias = 0.045
    this.sun.shadow.radius = 1.15
    this.sun.shadow.autoUpdate = false
  }
  climate(weather: Weather) {
    const dark = weather === 'dusk',
      snow = weather === 'snow'
    const az = ((dark ? 267 : 226) * Math.PI) / 180
    const alt = ((dark ? 12 : 48) * Math.PI) / 180
    this.dir.set(Math.cos(alt) * Math.sin(az), Math.sin(alt), -Math.cos(alt) * Math.cos(az))
    this.uniforms.sky.value = this.textures[snow ? 'overcast' : dark ? 'sunset' : 'day']
    this.uniforms.snow.value = snow ? 1 : 0
    this.uniforms.az.value = az
    this.fog.color.setHex(snow ? 0xd3dae3 : dark ? 0xb49999 : 0xb5cbdc)
    this.fog.far = snow ? 2400 : dark ? 10300 : 13300
    this.fog.near = snow ? 18 : 130
    this.sun.color.setHex(dark ? 0xffab6a : 0xffead1)
    this.sun.intensity = snow ? 0.26 : dark ? 3.42 : 3.68
    this.ambient.color.setHex(dark ? 0xb9c2e2 : 0xdbebff)
    this.ambient.groundColor.setHex(dark ? 0xa79087 : snow ? 0xe0e9fa : 0x899397)
    this.ambient.intensity = snow ? 2.67 : dark ? 1.44 : 1.87
    this.dirty = true
  }
  spawn(place: number) {
    const s = spawns[place]
    this.travel(s.x, s.z, s.bearing)
    this.player.pitch = [0.085, 0.125, 0.41, 0.225, 0.11, 0.3, 0.025][place]
  }
  travel(x: number, z: number, bearing: number) {
    const p = this.player
    this.lens = this.camera.zoom = 1
    this.camera.updateProjectionMatrix()
    p.spawn(x, z, bearing)
    this.dirty = true
    this.update(0, innerWidth / innerHeight, false, () => {})
    // Resolve trunks on arbitrary map landings before the first camera frame.
    p.advance(0.001, () => {})
    p.distance = 0
  }
  update(dt: number, aspect: number, animate: boolean, step: (i: number) => void) {
    const p = this.player,
      c = this.camera
    if (animate) this.uniforms.time.value += dt
    p.advance(dt, step)
    this.ground.update(this.world, p.x, p.z)
    this.birds.update(
      this.world,
      this.uniforms.time.value,
      p.x,
      p.z,
      animate && this.uniforms.snow.value === 0,
    )
    if (this.forest.update(p) || this.dirty) {
      this.dirty = false
      this.sun.target.position.set(p.x, p.y, p.z)
      this.sun.position.copy(this.sun.target.position).addScaledVector(this.dir, 120)
      this.sun.shadow.needsUpdate = true
    }
    if (c.aspect !== aspect || c.zoom !== this.lens) {
      c.zoom = animate ? c.zoom + (this.lens - c.zoom) * (1 - Math.exp(-16 * dt)) : this.lens
      if (Math.abs(c.zoom - this.lens) < 0.002) c.zoom = this.lens
      c.aspect = aspect
      c.fov = aspect < 1 ? 78 : 64
      c.updateProjectionMatrix()
    }
    c.position.set(p.x, p.y + 1.68 + (animate ? p.bob : 0), p.z)
    c.rotation.set(p.pitch, -p.yaw, animate ? p.roll : 0, 'YXZ')
    this.sky.position.copy(c.position)
  }
  render(renderer: T.WebGLRenderer) {
    const w = this.world,
      p = this.player
    w.sample(p.x, p.z)
    const bank = Math.max(0, w.bank)
    this.ground.river.reflect(
      renderer,
      this.scene,
      this.camera,
      w.water + bank * 0.16,
      bank < 34 && p.pitch < 0.59,
    )
    renderer.render(this.scene, this.camera)
  }
}
