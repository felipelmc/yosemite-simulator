import * as T from 'three'
import { mix } from './math'
import { World } from './world'
import type { Textures, Uniforms } from './ground'

// Head and plunge zone in local metres, sampled from the creek profiles.
export const cascades = [
  [13579, 7350, 13553, 7423, 18], // Upper Yosemite
  [13566, 7961, 13558, 8024, 11], // Lower Yosemite
  [9218, 11840, 9131, 11781, 12], // Bridalveil
  [18255, 10613, 18202, 10630, 25], // Vernal
  [19163, 10910, 19046, 10880, 20], // Nevada
]
export function addCascades(scene: T.Scene, world: World, t: Textures, u: Uniforms) {
  const foam = new T.ShaderMaterial({
    uniforms: { time: u.time, foam: { value: t.field }, snow: u.snow },
    transparent: true,
    depthWrite: false,
    side: T.DoubleSide,
    forceSinglePass: true,
    vertexShader: `varying vec2 st;
     varying float dist;
     void main(){
      st=uv;
      vec4 p=modelViewMatrix*vec4(position,1.);
      dist=length(p.xyz);
      gl_Position=projectionMatrix*p;
     }`,
    fragmentShader: `uniform float time,snow;
     uniform sampler2D foam;
     varying vec2 st;
     varying float dist;
     void main(){
      float k=st.y;
      vec2 flow=vec2(st.x,sqrt(.025+k)-time*.104);
      float a=texture2D(foam,flow*vec2(.96,.86)).r;
      float b=texture2D(foam,flow*vec2(.32,1.1)+vec2(0.,time*.009)).g;
      float w=abs(st.x-.5+.035*sin(k*9.+time*.67)*k+.066*(a-b));
      float core=1.-smoothstep(.116,.23+.098*k,w);
      float mist=smoothstep(.28,.91,k)*(1.-smoothstep(.09,.49,w));
      float amount=(core*(.51+.94*a)+mist*(.17+b))*(1.-smoothstep(.83,1.,k));
      float fade=1.-smoothstep(900.,mix(9600.,2090.,snow),dist);
      gl_FragColor=vec4(mix(vec3(.56,.66,.73),vec3(1.),a+b),clamp(amount*fade,0.,.94));
      #include <colorspace_fragment>
     }`,
  })
  for (const [x, z, tx, tz, width] of cascades) {
    const h = world.dem(x, z),
      bottom = world.dem(tx, tz)
    const len = Math.hypot(tx - x, tz - z)
    for (let pass = 0; pass < 2; pass++) {
      const geo = new T.PlaneGeometry(1, 1, 4, 60)
      const { uv, position } = geo.attributes
      for (let i = 0; i < uv.count; i++) {
        const d = uv.getY(i)
        const along = Math.sqrt(d) * (0.97 + pass * 0.036)
        const lateral = (uv.getX(i) - 0.5) * width * (1.76 + d * 1.54)
        const a = mix(x, tx, along),
          b = mix(z, tz, along)
        const y = Math.max(mix(h, bottom, d), world.dem(a, b) + (1 - d) * 2)
        position.setXYZ(
          i,
          a + (lateral * (tz - z)) / len,
          y + pass * 0.2,
          b - (lateral * (tx - x)) / len,
        )
      }
      scene.add(new T.Mesh(geo, foam))
    }
  }
}
