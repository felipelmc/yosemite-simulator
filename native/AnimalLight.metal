// Blend an animal-sized sun projection into the coarser landscape shadow.
// Radius is folded into subject.w. Stay in centimetre-scale coordinates
// until after the world-space subtraction to preserve thin highlights.
float animalLight(float3 p, float3 n, constant Frame &f, depth2d<float> depth) {
  if (f.subject.w <= 0.)
    return 1.;
  float3 d = (p - f.subject.xyz) * f.subject.w;
  float3 L = f.light.xyz;
  float along = dot(d, L);
  if (abs(along) > 1.93)
    return 1.;
  d += n * .0031;
  float2 uv = .5 + float2(dot(d, f.shadowX.xyz), -dot(d, f.shadowY.xyz)) * 42.;
  float edge = max(abs(uv.x - .5), abs(uv.y - .5));
  if (edge >= .5)
    return 1.;
  constexpr sampler pc(coord::normalized, address::clamp_to_edge, filter::linear, compare_func::less_equal);
  float z = .49919 - .25 * dot(d, L);
  float result = depth.sample_compare(pc, uv, z, int2(-1, -1)) +
                 depth.sample_compare(pc, uv, z, int2(1, -1)) + depth.sample_compare(pc, uv, z, int2(-1, 1)) +
                 depth.sample_compare(pc, uv, z, int2(1, 1));
  return mix(.25 * result, 1., max(smoothstep(.42, .5, edge), smoothstep(1.51, 1.93, abs(along))));
}

// Occlusion of diffuse skylight at a shoulder, inside an elbow and below
// the muzzle. Probe an outward-facing fan above the surface. Only the soft
// component of the light changes here. The sun has its own depth map.
float coatSky(float3 p, float3 n, constant Frame &f, depth2d<float> top) {
  if (f.subject.w <= 0.)
    return 1.;
  float3 d = (p - f.subject.xyz) * f.subject.w;
  float outer = max(max(abs(d.x), abs(d.z)), abs(d.y) * .65);
  if (outer > .94)
    return 1.;
  constexpr sampler test(coord::normalized, address::clamp_to_edge, filter::linear, compare_func::less_equal);
  float2 uv = .5 + .5 * d.xz + .026 * n.xz;
  float z = .5 - .25 * (d.y + .031 + .041 * saturate(n.y));
  float2 side = float2(-n.z, n.x) * .022;
  float sky = top.sample_compare(test, uv - side, z) + top.sample_compare(test, uv + side, z) +
              top.sample_compare(test, uv + .031 * n.xz, z - .008) +
              top.sample_compare(test, uv - .011 * n.xz, z + .003);
  float cavity = 1. - .25 * sky;
  return mix((1. - .34 * cavity) * (.97 + .086 * n.y), 1., smoothstep(.79, .94, outer));
}

// Ground contact uses the lowest surface, not the top-down outline. The
// narrow part vanishes as a foot lifts while the wider penumbra persists.
// Project in metres relative to the animal's radius so hooves stay fine.
float pawContact(float3 p, constant Frame &f, depth2d<float> base) {
  float3 q = (p - f.subject.xyz) * f.subject.w;
  float edge = max(abs(q.x), abs(q.z));
  if (edge > .96)
    return 1.;
  constexpr sampler test(coord::normalized, address::clamp_to_edge, filter::linear, compare_func::greater);
  float2 uv = .5 + .5 * q.xz;
  float z = .5 + .25 * q.y;
  float hard = base.sample_compare(test, uv, z + .0035);
  float soft = 0.;
  float2 axis = float2(.0037, .0023);
  for (int i = 0; i < 9; i++) {
    float r = float(i) * .89 + 1.;
    soft += base.sample_compare(test, uv + axis * r, z + .005 + .0032 * r);
    axis = float2(-.737369 * axis.x - .67549 * axis.y, .67549 * axis.x - .737369 * axis.y);
  }
  return 1. - (.22 * hard + .053 * soft) * (1. - smoothstep(.76, .96, edge));
}

// Diffuse skylight reflected by the cuticle. The broad grazing lobe follows
// the local muscle normal, including when a ridge blocks the direct sun.
// Weight by the sky hemisphere reflected towards the camera, so it cannot
// draw a bright rim along the belly or under the feet.
float3 coatReflection(float3 v, float3 n, float3 sky) {
  float facing = saturate(dot(n, v));
  float upper = smoothstep(-.36, .85, reflect(-v, n).y);
  float grazing = (1. - facing) * (1. - facing);
  return sky * float3(.94, .94, .87) * (.003 + .019 * upper + .028 * upper * grazing) *
         smoothstep(-.51, .44, n.y + .14);
}
