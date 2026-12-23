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
