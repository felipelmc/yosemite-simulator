import * as T from 'three'
import { World, smooth, W, D } from './world'
import { mix } from './math'

export type Textures = Record<string, T.Texture>
export type Uniforms = {
  shade: { value: T.DataTexture }
  origin: { value: T.Vector2 }
  sky: { value: T.Texture }
  time: { value: number }
  snow: { value: number }
  az: { value: number }
}

const sampleSky = `
uniform sampler2D sky;
uniform float az;
vec3 skyColor(vec3 dir){
  vec2 uv=vec2(.6+(atan(dir.x,-dir.z)-az)/6.283185,.5+asin(clamp(dir.y,-1.,1.))/3.141593);
  return texture2D(sky,uv).rgb;
}
`

export function skyDome(u: Uniforms) {
  const mesh = new T.Mesh(
    new T.SphereGeometry(17500, 48, 24),
    new T.ShaderMaterial({
      uniforms: u,
      side: T.BackSide,
      depthWrite: false,
      vertexShader: `varying vec3 ray;
      void main(){ray=position;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}`,
      fragmentShader:
        sampleSky +
        `
      varying vec3 ray;
      void main(){
        vec3 d=normalize(ray);
        gl_FragColor=vec4(skyColor(normalize(vec3(d.x,max(.006,d.y),d.z))),1.);
        #include <colorspace_fragment>
      }`,
    }),
  )
  mesh.renderOrder = 10
  return mesh
}

function groundMaterial(t: Textures, u: Uniforms) {
  const mat = new T.MeshLambertMaterial({ vertexColors: true })
  mat.onBeforeCompile = (s) => {
    Object.assign(s.uniforms, { snow: u.snow, shade: u.shade, origin: u.origin })
    for (const name of ['valley', 'path', 'cliff', 'field', 'grass', 'rock'])
      s.uniforms[name] = { value: t[name] }
    s.vertexShader =
      'varying vec3 loc,grade;\n' +
      s.vertexShader.replace(
        '#include <begin_vertex>',
        `
    vec3 transformed=position;
    loc=position;grade=normal;
    `,
      )
    s.fragmentShader =
      `
    varying vec3 loc,grade;
    uniform vec2 origin;
    uniform sampler2D shade,valley,path,cliff,field,grass,rock;
    uniform float snow;
    float gray(vec3 x){return dot(x,vec3(.32,.55,.13));}
    ` +
      s.fragmentShader
        .replace(
          '#include <color_fragment>',
          `
    vec2 p=loc.xz;
    vec3 n=normalize(grade);
    float dist=distance(cameraPosition,loc);
    vec3 aerial=texture2D(valley,vec2(loc.x/27080.,1.-loc.z/19342.857)).rgb;
    float cover=smoothstep(.03,.37,gray(aerial));
    vec2 jj=loc.xz+loc.y*.58;
    float flecks=texture2D(cliff,jj*.031).g;
    float grit=texture2D(rock,jj*.005).g;
    float lichen=texture2D(cliff,loc.xz*.015).g;
    float woods=smoothstep(.043,.14,aerial.g-aerial.r*.55);
    vec3 mountain=(aerial*vec3(.84,.94,.90)+vec3(.009,.014,.016))*(.40+flecks*1.84+grit*.88+lichen*1.32);
    mountain=mix(mountain,mountain*vec3(.52,.63,.47),woods*(1.-cover));
    vec3 land=mountain;
    if(dist<460.){
      vec3 meadow=texture2D(field,p*.26).rgb;
      vec3 dirt=texture2D(path,p*.295).rgb;
      vec3 straw=texture2D(grass,p*.078).rgb;
      float tufts=smoothstep(.21,.64,straw.g*.61+meadow.g*.32);
      vec3 turf=mix(meadow*vec3(.44,.71,.36),straw*vec3(.45,.63,.39),tufts);
      vec3 soil=mix(turf,dirt*vec3(.9,.85,.83),smoothstep(.23,.83,vColor.r+meadow.g*.6-.06));
      soil=mix(soil,texture2D(rock,p*.25).rgb*vec3(.9,.98,1.09),vColor.g*.73);
      soil*=.69+.47*cover;
      float stoneShelf=smoothstep(1730.,2170.,loc.y)*.9;
      soil=mix(soil,texture2D(rock,p*.12).rgb*vec3(.92,.94,.97),stoneShelf);
      soil=mix(soil,soil*.56+vec3(.013,.019,.012),smoothstep(.2,.76,vColor.g));
      land=mix(soil,mountain,smoothstep(63.,455.,dist));
    }
    float stone=1.-smoothstep(.48,.88,n.y+.08*(1.-cover));
    stone=max(stone,(1.-smoothstep(.5,.92,n.y))*vColor.g);
    stone=max(stone,(1.-smoothstep(.67,.93,n.y))*.68*(1.-smoothstep(160.,420.,dist)));
    if(stone>.001){
      vec2 uv=vec2(loc.x*.008+loc.z*.009,loc.y*.004);
      float grain=gray(texture2D(cliff,uv).rgb);
      float crags=gray(texture2D(rock,vec2(p.x*.002-p.y*.004,loc.y*.0015)).rgb);
      vec2 wall=vec2(dot(p,vec2(.78,.63)),loc.y);
      float fine=gray(texture2D(rock,wall*.075).rgb);
      float lightness=.012+.65*grain+.49*crags+.63*fine;
      float seams=texture2D(cliff,vec2(loc.x-loc.z,loc.y)*vec2(.004,.001)).g;
      lightness*=.75+1.84*seams;
      vec3 granite=vec3(.96,.945,.925)*lightness;
      land=mix(land,granite*(.72+.44*cover),stone*.82);
    }
    float powder=snow*smoothstep(.19,.81,n.y+gray(land)*.62);
    land=mix(land,vec3(.60,.67,.75)+land*.48,powder*(1.-.38*vColor.r));
    vec2 uvShade=(p-origin)/512.+.5;
    float canopy=texture2D(shade,uvShade).r*(1.-smoothstep(197.,249.,dist));
    land*=1.-canopy*.83;
    diffuseColor.rgb=land;
    `,
        )
        .replace(
          '#include <fog_fragment>',
          `
       #ifdef USE_FOG
        float air=1.-exp(-1.41*vFogDepth/fogFar);
        gl_FragColor.rgb=mix(gl_FragColor.rgb,fogColor,air);
       #endif
    `,
        )
  }
  return mat
}

// A reflection camera, clipped to the local river surface. The mesh still
// follows the grade of each channel, including the higher tributaries.
export class River {
  private target = new T.WebGLRenderTarget(640, 360, { type: T.HalfFloatType })
  private mirror = new T.PerspectiveCamera()
  private mvp = new T.Matrix4()
  private level = { value: 0 }
  private mirrorOK = { value: 0 }
  private mat: T.ShaderMaterial
  group = new T.Group()
  constructor(u: Uniforms, t: Textures) {
    this.mat = new T.ShaderMaterial({
      uniforms: {
        ...u,
        reflection: { value: this.target.texture },
        mirrorMatrix: { value: this.mvp },
        level: this.level,
        mirrorOK: this.mirrorOK,
        noiseMap: { value: t.rock },
      },
      vertexShader: `varying vec3 loc;varying float depth;
      attribute float waterline;
      void main(){
        loc=position;depth=waterline-loc.y;loc.y=waterline;
        gl_Position=projectionMatrix*modelViewMatrix*vec4(loc,1.);
      }`,
      fragmentShader:
        sampleSky +
        `
      varying vec3 loc;
      varying float depth;
      uniform float time,level,mirrorOK;
      uniform sampler2D reflection,noiseMap;
      uniform mat4 mirrorMatrix;
      void main(){
        if(depth<=.0)discard;
        vec2 p=loc.xz;
        vec3 v=normalize(cameraPosition-loc);
        vec2 n=texture2D(noiseMap,p*vec2(.21,.35)+time*vec2(.033,-.024)).rg;
        n+=texture2D(noiseMap,p*vec2(.63,1.37)+time*vec2(-.04,.08)).gr;
        float f=sin(2.37*p.x+3.86*p.y+1.82*time)+.5*sin(9.2*p.x+2.8*p.y-2.8*time);
        vec2 wave=(n-vec2(.51,.43))*.043+vec2(.005,.013)*f;
        vec3 normal=normalize(vec3(wave.x,1.,wave.y));
        vec3 r=reflect(-v,normal);
        float sheen=pow(1.-clamp(dot(v,normal),0.,1.),3.);
        vec3 face=normalize(cross(dFdx(loc),dFdy(loc)));
        float race=smoothstep(.04,.62,1.-abs(face.y));
        float rapids=texture2D(noiseMap,vec2(.15*(loc.x+loc.z),.075*loc.y+time*.72)).r;
        vec3 reflected=skyColor(r)*.76;
        if(mirrorOK>.5){
          vec4 q=mirrorMatrix*vec4(loc.x,level,loc.z,1.);
          vec2 uv=.5+.5*q.xy/q.w+wave*vec2(.38,.56);
          float inside=min(min(uv.x,uv.y),min(1.-uv.x,1.-uv.y));
          reflected=mix(reflected,texture2D(reflection,uv).rgb,smoothstep(0.,.04,inside));
        }
        vec3 emerald=mix(vec3(.12,.135,.091),vec3(.012,.082,.073),smoothstep(.01,.7,depth))*(.71+n.x*.67);
        vec3 pool=mix(emerald,reflected,.12+.74*sheen);
        vec3 foam=mix(vec3(.07,.155,.16),vec3(.94,.96,1.),smoothstep(.08,.53,rapids+.29*n.r));
        gl_FragColor=vec4(mix(pool,foam,race),1.);
        #include <colorspace_fragment>
      }`,
    })
  }
  add(geo: T.BufferGeometry) {
    const water = new T.Mesh(geo, this.mat)
    this.group.add(water)
    return water
  }
  reflect(
    renderer: T.WebGLRenderer,
    scene: T.Scene,
    cam: T.PerspectiveCamera,
    level: number,
    near: boolean,
  ) {
    this.mirrorOK.value = 0
    if (!near || cam.position.y <= level) return
    const c = this.mirror
    c.position.copy(cam.position)
    c.position.y = 2 * level - cam.position.y
    const d = cam.getWorldDirection(new T.Vector3())
    d.y *= -1
    c.up.set(0, 1, 0).applyQuaternion(cam.quaternion)
    c.up.y *= -1
    c.lookAt(d.add(c.position))
    c.updateMatrixWorld()
    c.projectionMatrix.copy(cam.projectionMatrix)
    this.mvp.multiplyMatrices(c.projectionMatrix, c.matrixWorldInverse)
    const plane = new T.Plane(new T.Vector3(0, 1, 0), -level + 0.14).applyMatrix4(c.matrixWorldInverse)
    const clip = new T.Vector4(plane.normal.x, plane.normal.y, plane.normal.z, plane.constant)
    const m = c.projectionMatrix.elements
    const q = new T.Vector4(
      (Math.sign(clip.x) + m[8]) / m[0],
      (Math.sign(clip.y) + m[9]) / m[5],
      -1,
      (1 + m[10]) / m[14],
    )
    clip.multiplyScalar(2 / clip.dot(q))
    m[2] = clip.x
    m[6] = clip.y
    m[10] = clip.z + 1
    m[14] = clip.w
    this.level.value = level
    this.group.visible = false
    const save = renderer.getRenderTarget()
    renderer.setRenderTarget(this.target)
    renderer.render(scene, c)
    renderer.setRenderTarget(save)
    this.group.visible = true
    this.mirrorOK.value = 1
  }
}

// Nested, world-anchored grids. Each ring exactly matches the previous rim,
// and collapses odd perimeter vertices onto the coarser grid to avoid cracks.
const N = 64,
  side = 2 * N + 1
class Ring {
  private geo = new T.BufferGeometry()
  private center = ''
  private water?: T.Mesh
  private mesh: T.Mesh
  constructor(
    scene: T.Scene,
    material: T.Material,
    private step: number,
    river: River,
  ) {
    for (const [key, k] of [
      ['position', 3],
      ['color', 3],
      ['waterline', 1],
    ] as const) {
      this.geo.setAttribute(key, new T.BufferAttribute(new Float32Array(side * side * k), k))
    }
    const idx = []
    for (let z = -N; z < N; z++)
      for (let x = -N; x < N; x++) {
        if (step > 1 && x >= -N / 2 && x < N / 2 && z >= -N / 2 && z < N / 2) continue
        const a = (z + N) * side + x + N
        idx.push(a, a + side, a + 1, a + 1, a + side, a + side + 1)
      }
    this.geo.setIndex(idx)
    this.mesh = new T.Mesh(this.geo, material)
    this.mesh.receiveShadow = step <= 2
    scene.add(this.mesh)
    if (step <= 8) this.water = river.add(this.geo)
  }
  update(world: World, px: number, pz: number) {
    const step = this.step
    const snap = (x: number, d: number) => Math.round(x / Math.max(16, d)) * Math.max(16, d)
    const ax = snap(px, step),
      az = snap(pz, step),
      bx = snap(px, 2 * step),
      bz = snap(pz, 2 * step)
    const key = [ax, az, bx, bz].join()
    if (this.center === key) return
    this.center = key
    const { position, color, waterline } = this.geo.attributes
    let wet = false
    for (let j = -N; j <= N; j++)
      for (let i = -N; i <= N; i++) {
        const r = Math.max(Math.abs(i), Math.abs(j))
        if (step > 1 && r < N / 2) continue
        const f = smooth(N / 2, N, r)
        const x = mix(ax, bx, f) + (Math.abs(j) === N ? i - (i % 2) : i) * step
        const z = mix(az, bz, f) + (Math.abs(i) === N ? j - (j % 2) : j) * step
        const k = (j + N) * side + i + N
        let y = world.dem(x, z),
          water = y - 5,
          trail = 0,
          bank = 0
        if (step <= 8) {
          const alpha = step === 8 ? 1 - f : 1
          y = mix(y, world.sample(x, z), alpha)
          water = mix(water, world.water, alpha)
          if (water > y) wet = true
          trail = (1 - smooth(0.48, 1.97, world.trail)) * alpha
          bank = (1 - smooth(0, 5, world.bank)) * alpha
        }
        const edge = Math.min(x, W - x, z, D - z)
        if (edge < 0) {
          y -= Math.min(2000, -edge * 0.32)
          water = y - 10
        }
        position.setXYZ(k, x, y, z)
        waterline.setX(k, water)
        color.setXYZ(k, trail, bank, 1)
      }
    if (this.water) this.water.visible = wet
    color.needsUpdate = waterline.needsUpdate = position.needsUpdate = true
    this.geo.computeVertexNormals()
    // Unused vertices in each hole are at the origin.
    this.geo.boundingSphere = new T.Sphere(new T.Vector3(px, world.dem(px, pz), pz), step * N * 3 + 1800)
  }
}
export class Ground {
  readonly river: River
  private rings: Ring[] = []
  constructor(scene: T.Scene, t: Textures, u: Uniforms) {
    this.river = new River(u, t)
    scene.add(this.river.group)
    const mat = groundMaterial(t, u)
    for (let step = 1; step <= 256; step *= 2) this.rings.push(new Ring(scene, mat, step, this.river))
  }
  update(w: World, x: number, z: number) {
    this.rings.forEach((r) => r.update(w, x, z))
  }
}
