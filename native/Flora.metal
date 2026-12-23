
// Foliage uses continuous, closed silhouettes, without texture cutouts.
// The same displacement runs for the visible, reflection and shadow passes.
struct FloraVertex {
  float4 point, normal, pigment;
};
vertex Out floraVertex(uint id [[vertex_id]], uint idx [[instance_id]], constant Frame &f [[buffer(0)]],
                       device const Instance *plants [[buffer(1)]],
                       device const FloraVertex *mesh [[buffer(3)]]) {
  Instance plant = plants[idx];
  float3 root = plant.pos.xyz;
  float d = distance(root.xz, f.visitor.xy);
  if (d > 36. || (f.params.x != 2. && dot(root - f.eye.xyz, f.forward.xyz) < -2.5))
    return {float4(0, 0, 0, 1), root, float3(0, 1, 0), float4(0), float2(0), -1};
  FloraVertex v = mesh[id];
  float a = plant.info.x, spread = plant.info.y, seed = plant.info.z, type = plant.info.w;
  bool flower = type < 2.5 || type == 7., shrub = type == 5., sedge = type == 3.;
  float h = plant.pos.w;
  float winter = f.exposure.z;
  float distant = smoothstep(24., 36., d);
  float3 q = v.point.xyz;
  float2x2 rot = float2x2(cos(a), sin(a), -sin(a), cos(a));
  q.xz = rot * q.xz * spread;
  float3 n = v.normal.xyz;
  n.xz = rot * n.xz / spread;
  float t = f.eye.w * (3.23 + seed) + dot(root.xz, float2(1.51, .93));
  float gust = gustAt(root.xz, f, shrub ? .23 : .07);
  float ripple = sin(t + q.x * 1.37 + q.z * 2.18 + q.y);
  float flexibility = (shrub ? .15 : sedge ? .47 : flower ? .35 : .24) * (.72 + .41 * seed);
  float2 push = f.flow.xy * (f.flow.z * flexibility * (.12 + gust * (.92 + .19 * ripple)));
  float2 pressure = d < 5. ? partGrass(root.xz, f) : float2(0.);
  push += pressure * (shrub ? .32 : .76);
  float y = q.y;
  q.xz += push * y * y + rot * float2(.133 * (seed - .5), .065 * sin(2. * a)) * y;
  q.y *= 1. - y * (.34 * dot(push, push) + .18 * length(pressure));
  n.y -= dot(push, n.xz) * y * 1.5;
  q.y *= 1. - winter * (shrub ? .17 : .57);
  q.y -= 1.48 * distant;
  q.xz *= 1. - smoothstep(.72, 1., distant);
  float3 p = root + h * q;
  float3 c = v.pigment.rgb;
  float bloom = v.pigment.w;
  float dry = saturate((seed - .48) * 1.64) * (1. - bloom);
  c *= mix(float3(.91, 1.02, .96), float3(1.61, 1.10, .81), dry);
  c *= mix(float3(1.), float3(1.15, .82, .87), bloom * seed);
  c *= 1. - .37 * bloom * smoothstep(12., 30., d);
  c *= mix(.73, 1.08, seed) * (.52 + .48 * smoothstep(.02, .43, y));
  return {project(p, f), p, n, float4(c, bloom), float2(v.point.w, v.normal.w), clipPlane(p, f)};
}
fragment half4 floraFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                             texture2d<float> baked [[texture(3)]], depth2d<float> sm [[texture(16)]],
                             texture3d<float> upper [[texture(32)]], texture3d<float> lower [[texture(33)]],
                             texture2d<float> reliefGI [[texture(34)]],
                             texture2d<float> ridges [[texture(36)]]) {
  float3 p = in.world, view = normalize(f.eye.xyz - p), n = normalize(in.n);
  float bloom = in.color.w;
  float3 c = in.color.rgb;
  // Filter the midrib and oblique veins once their screen footprint
  // approaches a pixel. Stem vertices use a negative longitudinal UV.
  float width = fwidth(in.uv.x);
  float vein = in.uv.y * 7.5 - abs(in.uv.x) * 1.46;
  float footprint = fwidth(vein);
  float rib = (1. - smoothstep(.015, .055 + width, abs(in.uv.x))) * (1. - smoothstep(.05, .24, width));
  float ribs = cos(vein * 6.283) * (.053 * (1. - smoothstep(.08, .48, footprint)));
  c *= 1. + (in.uv.y >= 0. ? (.25 * rib + ribs) * (1. - bloom) : 0.);
  float3 aux = baked.sample(tex, p.xz / size).rgb;
  float sun = sunlightAt(p, f, reliefGI, ridges);
  float shade = sun * visibility(p, n.y > 0. ? n : -n, f, sm);
  float3 front = dot(n, view) > 0. ? n : -n;
  float angle = dot(front, f.light.xyz);
  float transmission = saturate(-angle) * (.48 + .57 * pow(saturate(dot(-view, f.light.xyz)), 3.));
  float3 ambient = indirectAt(p, n, float3(.325, .403, .495) * f.exposure.x, f, upper, lower);
  float3 direct = f.sun.rgb * shade * (.13 + .74 * saturate(angle) + transmission * float3(.94, 1., .67));
  float snow = f.exposure.z * smoothstep(.22, .74, n.y);
  c = mix(c, float3(.76, .83, .89), snow);
  float sheen = pow(saturate(dot(front, normalize(view + f.light.xyz))), 22.);
  float3 lit = c * (ambient + direct) * (.74 + .37 * aux.r) + .048 * sheen * shade * f.sun.rgb;
  return half4(half3(fogged(lit, p, f)), 1);
}
