import { media } from './media'
import * as THREE from 'three'
import { clamp, mapUV, mix } from './math'
import { places } from './places'

// Web Mercator ground distance at the valley's latitude. World units are km.
const W = 27.08,
  D = (W * 5) / 7
const columns = 1792,
  rows = 1280
const v = new THREE.Vector3()
export class Terrain {
  scene = new THREE.Scene()
  camera = new THREE.PerspectiveCamera(43, 1, 0.04, 65)
  private pitch = 0.86
  private yaw = -0.24
  private distance = 16.5
  private target = new THREE.Vector3(-0.6, 1.4, 0.2)
  private pins: { pos: THREE.Vector3; button: HTMLButtonElement }[] = []
  private track = new THREE.CatmullRomCurve3()
  flying = false
  private clock = 0
  private blend = 0
  private scan = new THREE.Vector3()
  private look = new THREE.Vector3()
  private loaded = false

  async load(select: (i: number) => void) {
    if (this.loaded) return
    const [height, texture, rock] = await Promise.all([
      fetch(media('map/height.bin')).then((r) => r.arrayBuffer()),
      new THREE.TextureLoader().loadAsync(media('map/valley.webp')),
      new THREE.TextureLoader().loadAsync(media('trail/rock.webp')),
    ])
    const field = new Uint16Array(height)
    const elevation = (x: number, y: number) =>
      field[Math.round(y * (rows - 1)) * columns + Math.round(x * (columns - 1))] / 4000
    const surface = new THREE.PlaneGeometry(W, D, 896, 640).rotateX(-Math.PI / 2)
    const { position, uv } = surface.attributes
    for (let i = 0; i < position.count; i++) {
      position.setY(i, elevation(uv.getX(i), 1 - uv.getY(i)))
    }
    surface.computeVertexNormals()
    texture.colorSpace = THREE.SRGBColorSpace
    texture.anisotropy = 4
    this.scene.background = new THREE.Color(0xd2e1eb)
    this.scene.fog = new THREE.FogExp2(0xcddcea, 0.028)
    const sky = new THREE.Mesh(
      new THREE.SphereGeometry(55, 32, 18),
      new THREE.ShaderMaterial({
        vertexShader: `varying vec3 dir;void main(){dir=position;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}`,
        fragmentShader: `varying vec3 dir;void main(){
        vec3 ray=normalize(dir);
        vec3 sky=mix(vec3(.78,.852,.91),vec3(.116,.405,.673),smoothstep(-.03,.4,ray.y));
        gl_FragColor=vec4(sky,1.);
      }`,
        side: THREE.BackSide,
        depthWrite: false,
      }),
    )
    sky.renderOrder = -1
    sky.onBeforeRender = () => {
      sky.position.copy(this.camera.position)
      sky.updateMatrixWorld()
    }
    this.scene.add(sky)
    // On a cliff face, satellite pixels represent long vertical strips.
    // Add vertically projected granite detail where the surface is steep.
    rock.colorSpace = THREE.SRGBColorSpace
    rock.wrapS = rock.wrapT = THREE.RepeatWrapping
    const ground = new THREE.MeshLambertMaterial({ map: texture })
    ground.onBeforeCompile = (s) => {
      s.uniforms.rock = { value: rock }
      s.vertexShader =
        'varying vec3 loc,dir;\n' +
        s.vertexShader.replace(
          '#include <begin_vertex>',
          `vec3 transformed=position;loc=position;dir=normal;`,
        )
      s.fragmentShader =
        'uniform sampler2D rock;varying vec3 loc,dir;\n' +
        s.fragmentShader.replace(
          '#include <map_fragment>',
          `
        #include <map_fragment>
        vec2 uvRock=vec2(loc.x+loc.z,loc.y)*2.87;
        float luma=texture2D(rock,uvRock).r+texture2D(rock,uvRock*3.2).r*.42;
        float slope=1.-smoothstep(.07,.61,abs(dir.y));
        vec3 tone=vec3(.65,.69,.76)*luma;
        diffuseColor.rgb=mix(diffuseColor.rgb,tone,.48*slope);
      `,
        )
    }
    this.scene.add(new THREE.Mesh(surface, ground))
    const light = new THREE.DirectionalLight(0xffedce, 2.12)
    light.position.set(-5, 6, 4)
    this.scene.add(light, new THREE.HemisphereLight(0xf3faff, 0xbad3eb, 2.05))
    this.pins = places.map((place, i) => {
      const [x, y] = mapUV(place.lat, place.lon)
      const button = document.createElement('button')
      button.className = 'pin'
      button.textContent = place.name
      button.onclick = () => select(i)
      document.getElementById('pins')!.append(button)
      return { button, pos: new THREE.Vector3((x - 0.5) * W, elevation(x, y) + 0.09, (y - 0.5) * D) }
    })
    this.track.points = [
      [37.706, -119.694, 2.42],
      [37.7156, -119.6769, 1.93],
      [37.718, -119.657, 1.66],
      [37.721, -119.642, 1.59],
      [37.725, -119.626, 1.55],
      [37.736, -119.608, 1.61],
      [37.741, -119.595, 1.89],
      [37.741, -119.578, 2.21],
      [37.739, -119.561, 2.63],
      [37.742, -119.549, 2.96],
      [37.748, -119.535, 3.15],
      [37.751, -119.517, 3.4],
    ].map(([lat, lon, alt]) => {
      const [x, y] = mapUV(lat, lon)
      return new THREE.Vector3((x - 0.5) * W, Math.max(elevation(x, y) + 0.27, alt), (y - 0.5) * D)
    })
    this.loaded = true
    this.reset()
  }
  reset() {
    this.yaw = innerWidth < innerHeight ? -1.02 : -0.24
    this.pitch = 0.86
    this.distance = 16.5
    this.target.set(-0.6, 1.45, 0.25)
    this.flying = false
    this.clock = 0
    this.blend = 0
    this.scan.set(0, 0, 0)
  }
  startFlight() {
    this.clock = 0
    this.flying = true
  }
  scale(factor: number) {
    this.distance = clamp(this.distance / factor, 2.8, 23)
  }
  drag(dx: number, dy: number, move: boolean) {
    if (move) {
      const pan = new THREE.Vector3(-dx, 0, -dy)
        .multiplyScalar(this.distance)
        .applyAxisAngle(new THREE.Vector3(0, 1, 0), this.yaw)
      this.target.add(pan)
      this.target.x = clamp(this.target.x, -6, 6)
      this.target.z = clamp(this.target.z, -3, 3)
    } else if (this.flying) {
      this.scan.x = clamp(this.scan.x + dx * 4, -1.45, 1.45)
      this.scan.y = clamp(this.scan.y + dy * 1.8, -0.6, 0.6)
    } else {
      this.yaw -= dx * 3.2
      this.pitch = clamp(this.pitch + dy * 1.9, 0.28, 1.54)
    }
  }
  update(dt: number, aspect: number, selected: number) {
    this.camera.aspect = aspect
    this.camera.updateProjectionMatrix()
    if (this.flying) {
      this.clock += dt
      if (this.clock > 58) this.flying = false
    }
    const amount = this.flying ? 1 : 0
    this.blend = mix(this.blend, amount, 1 - Math.exp(-dt * 2.4))
    const dist = Math.min(23, this.distance * Math.max(1, 1.14 / aspect))
    const xz = dist * Math.cos(this.pitch)
    const cam = this.camera
    if (this.scene.fog instanceof THREE.FogExp2) this.scene.fog.density = 0.024 + this.blend * 0.044
    cam.position
      .set(Math.sin(this.yaw) * xz, dist * Math.sin(this.pitch), Math.cos(this.yaw) * xz)
      .add(this.target)
    this.look.copy(this.target)
    if (this.blend > 0.0001) {
      const f = Math.min(0.895, this.clock / 65)
      const pos = this.track.getPointAt(f)
      const ahead = this.track.getPointAt(f + 0.096)
      ahead
        .sub(pos)
        .normalize()
        .multiplyScalar(3)
        .applyAxisAngle(new THREE.Vector3(0, 1, 0), this.scan.x)
      ahead.y += this.scan.y * 3 + 0.13
      cam.position.lerp(pos, this.blend)
      this.look.lerp(ahead.add(pos), this.blend)
    }
    cam.lookAt(this.look)
    cam.updateMatrixWorld()
    const taken: { x: number; y: number; w: number }[] = []
    this.pins.forEach(({ pos, button }, i) => {
      v.copy(pos).project(cam)
      const x = ((1 + v.x) * innerWidth) / 2
      let y = ((1 - v.y) * innerHeight) / 2
      button.hidden =
        this.blend > 0.1 || Math.abs(v.x) > 1.1 || Math.abs(v.z) > 1 || y > innerHeight - 96 || y < 72
      if (button.hidden) return
      button.classList.toggle('active', i === selected)
      const w = button.offsetWidth
      let lift = 26
      if (innerWidth < 620) lift = 15
      const left = clamp(x - w / 2, 6, innerWidth - w - 6)
      while (taken.some((t) => left < t.x + t.w + 4 && left + w + 4 > t.x && Math.abs(t.y - y) < 40))
        y -= 42
      taken.push({ x: left, y, w })
      button.style.transform = 'translate(' + left + 'px,' + (y - lift - button.offsetHeight) + 'px)'
      button.style.setProperty('--pinHeight', ((1 - v.y) * innerHeight) / 2 - y + lift + 'px')
      button.style.setProperty('--pinLeft', clamp(x - left, 5, w - 5) + 'px')
    })
  }
}
