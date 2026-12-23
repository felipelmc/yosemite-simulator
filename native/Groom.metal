// Reconstruct a tapered clump on the deformed parent triangle. The same
// sequence always picks the same point in barycentric coordinates, even
// during a turn. The UV gradient gives a tangent running along the animal.
struct Strand {
  float4 position [[position]];
  float3 world;
  half3 n, tangent, pigment;
  half tip;
};
float3 safeUnit(float3 v) { return v * rsqrt(max(1.e-15, dot(v, v))); }
vertex Strand strandVertex(uint id [[vertex_id]], constant Frame &f [[buffer(0)]],
                           device const Detail *mesh [[buffer(1)]], device const uint *keys [[buffer(2)]]) {
  uint key = keys[id / 3], species = key >> 30, face = ((key >> 10) & 0xfffff) * 3, corner = id % 3;
  Detail a = mesh[face], b = mesh[face + 1], c = mesh[face + 2];
  bool bear = species == 1, rodent = species == 2;
  float sampleID = float((key & 1023) + 1);
  float2 pick = fract(.5 + float2(.754877666, .569840291) * sampleID);
  if (pick.x + pick.y > 1.)
    pick = 1. - pick;
  float3 w = float3(1. - pick.x - pick.y, pick);
  float3 n = safeUnit(a.normal.xyz * w.x + b.normal.xyz * w.y + c.normal.xyz * w.z);
  float4 e1 = b.pos - a.pos, e2 = c.pos - a.pos;
  float2 circum = float2(b.normal.w, c.normal.w) - a.normal.w;
  float2 uv = float2(a.pos.w + dot(pick, float2(e1.w, e2.w)), a.normal.w + dot(pick, circum));
  float side = sign(e1.w * circum.y - e2.w * circum.x);
  float3 axis = safeUnit((e1.xyz * circum.y - e2.xyz * circum.x) * side);
  float3 dir = -axis;
  float band = floor(uv.y * .5);
  bool shortCoat = band == 1. || band == 3.;
  // Nearby follicles agree on the parting but not on the exact direction,
  // brightness or length. The fall of long guard hairs follows gravity.
  float scale = rodent ? 5.3 : bear ? .83 : 1.34;
  float2 field = uv * scale;
  float grouping = noise2(field * float2(24., 65.));
  float cowlick = noise2(field * float2(8., 16.));
  float jitter = hash2(pick * 43.74 + 2.);
  float spread = hash2(pick * 19.71 + 5.3);
  float lift = hash2(pick * 27.9 + 7.4);
  float3 fall = float3(0, -1, 0) + n.y * n;
  dir += fall * ((shortCoat ? .15 : bear ? .98 : .64) + 1.74 * smoothstep(.48, .92, -axis.y));
  dir = safeUnit(dir - dot(dir, n) * n);
  float3 crosswise = safeUnit(cross(n, dir));
  float turn = (cowlick - .5) * .92 + (grouping - .5) * .50 + (spread - .5) * .55;
  float3 tangent = safeUnit(dir + crosswise * turn + n * (.15 + lift * .46));
  float reach = (rodent ? .0067 : bear ? .052 : .022) * (shortCoat ? .23 : 1.);
  reach *= .51 + .55 * jitter + .49 * grouping;
  float3 v = (a.pos.xyz - f.eye.xyz) + e1.xyz * pick.x + e2.xyz * pick.y;
  float3 view = safeUnit(-v);
  float3 blade = safeUnit(cross(view, tangent));
  float width = (rodent ? .00026 : bear ? .00142 : .00082) * (.44 + spread * .60);
  float tip = corner == 2 ? 1. : 0.;
  v += tip * tangent * reach + (corner == 0 ? width : corner == 1 ? -width : 0.) * blade - n * width * .36;
  float3 pigment = a.material.rgb * w.x + b.material.rgb * w.y + c.material.rgb * w.z;
  float strandTone = hash2(33.7 * pick + 4.);
  float fleck = smoothstep(.954, 1., strandTone);
  pigment *= mix(.66, 1.46, tip) * (.72 + .62 * strandTone + .47 * (grouping - .45));
  pigment += float3(.051, .046, .041) * fleck * tip;
  n = safeUnit(n + crosswise * (.36 * turn + .41 * (jitter - .5)));
  // Project a camera-relative offset. A millimetre is close to the ULP of
  // an absolute position in the east of the valley.
  float4 clip =
      float4(dot(v, f.right.xyz) * f.right.w, dot(v, f.up.xyz) * f.up.w, .14, dot(v, f.forward.xyz));
  return {clip, f.eye.xyz + v, half3(n), half3(tangent), half3(pigment), half(tip)};
}
fragment half4 strandFragment(Strand in [[stage_in]], constant Frame &f [[buffer(0)]],
                              texture3d<float> upper [[texture(32)]], texture3d<float> lower [[texture(33)]],
                              texture2d<float> reliefGI [[texture(34)]],
                              texture2d<float> ridges [[texture(36)]], depth2d<float> sm [[texture(16)]],
                              depth2d<float> hairShadow [[texture(39)]]) {
  float3 p = in.world, n = float3(in.n), v = normalize(f.eye.xyz - p), L = f.light.xyz;
  float3 T = float3(in.tangent);
  float tip = in.tip;
  float shade =
      visibility(p, n, f, sm) * sunlightAt(p, f, reliefGI, ridges) * animalLight(p, n, f, hairShadow);
  float3 sky = indirectAt(p, n, float3(.35, .41, .54) * (.76 + .39 * n.y) * f.exposure.x, f, upper, lower);
  float ndl = saturate(dot(n, L) * .83 + .17);
  float3 pigment = float3(in.pigment);
  float3 H = normalize(v + L);
  float x = dot(T, H) - .095;
  float shine = exp2(-37. * x * x) * (.17 + .83 * tip);
  float back = pow(saturate(dot(-v, L)), 5.) * pow(1. - abs(dot(n, v)), 2.);
  float3 lit = pigment * sky +
               f.sun.rgb * shade * (pigment * ndl + (.016 * shine * ndl + .065 * back) * (.52 + .48 * tip));
  return half4(half3(fogged(lit, p, f)), 1.);
}
