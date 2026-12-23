// Sweep the measured terrain in the direction of the sun's shadow. On each
// row max(height + distance * slope) is the skyline seen from below. Each
// group processes an entire section of the valley independently of the camera.
float2 rangeUV(float2 world, constant Frame &f) {
  float2 d = world - size * .5;
  return .5 + float2(dot(d, f.solar.xy), dot(d, float2(-f.solar.y, f.solar.x))) / f.solar.w;
}
kernel void sweepRidges(constant Frame &f [[buffer(0)]], texture2d<float> dem [[texture(0)]],
                        texture2d<float, access::write> ridges [[texture(1)]],
                        uint3 row [[threadgroup_position_in_grid]],
                        uint lane [[thread_index_in_threadgroup]]) {
  constexpr uint chunk = 12, count = 256;
  threadgroup float2 scan[count * 2];
  float pitch = f.solar.w / float(ridges.get_width());
  float rise = f.solar.z * pitch;
  float2 right = f.solar.xy, across = float2(-right.y, right.x);
  float2 start = (size * .5 + across * ((float(row.y) + .5) * pitch - .5 * f.solar.w) +
                  right * ((float(lane * chunk) + .5) * pitch - .5 * f.solar.w)) /
                 size;
  float heights[chunk];
  float2 top = float2(-1e6, 0.);
  for (uint i = 0; i < chunk; i++) {
    float2 uv = start + right * (pitch * i) / size;
    float h = dem.sample(lin, uv, level(0)).r * 4095.9375;
    if (any(uv < 0.) || any(uv > 1.))
      h = -8192.;
    heights[i] = h;
    float x = float(lane * chunk + i);
    float s = h + x * rise;
    if (s > top.x)
      top = float2(s, x);
  }
  scan[lane] = top;
  uint offset = 0;
  for (uint span = 1; span < count; span *= 2) {
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float2 other = scan[offset + (lane >= span ? lane - span : lane)];
    if (other.x > top.x)
      top = other;
    offset = count - offset;
    scan[offset + lane] = top;
  }
  threadgroup_barrier(mem_flags::mem_threadgroup);
  top = lane == 0 ? float2(-1e6, 0.) : scan[offset + lane - 1];
  for (uint i = 0; i < chunk; i++) {
    uint x = lane * chunk + i;
    float h = heights[i];
    float ceiling = top.x - float(x) * rise;
    float travel = (float(x) - top.y) * pitch;
    float width = 3.8 + travel * .0054;
    float visibility = smoothstep(-width, width, h - ceiling + 2.4);
    ridges.write(float4(max(0., ceiling), visibility, width, h), uint2(x, row.y));
    float s = h + float(x) * rise;
    if (s > top.x)
      top = float2(s, x);
  }
}
// R stores the height where sunlight clears a ridge. G is ground visibility.
// B controls penumbra width; A distinguishes elevated surfaces from the ground.
float ridgeVisibility(float3 p, constant Frame &f, texture2d<float> ridges) {
  float4 rim = ridges.sample(lin, rangeUV(p.xz, f));
  float raised = smoothstep(-rim.z, rim.z, p.y - rim.x + 2.4);
  return mix(rim.y, raised, smoothstep(2., 18., p.y - rim.w));
}
float sunlightAt(float3 p, constant Frame &f, texture2d<float> relief, texture2d<float> ridges) {
  float farLight = ridgeVisibility(p, f, ridges);
  return mountainLight(p, farLight, f, relief);
}
// Integrate the sunlit part of a column of valley air. The surface at the
// end of a ray can be in shadow even when the air in front of it is bright.
float valleyAir(float3 ray, float distance, constant Frame &f, texture2d<float> ridges) {
  float d = min(distance, 14300.);
  if (d < 100. || f.exposure.z > .5)
    return 0.;
  float2 start = rangeUV(f.eye.xz, f), delta = rangeUV(f.eye.xz + ray.xz * d, f) - start;
  float light = 0.;
  for (int i = 0; i < 24; i++) {
    float t = (float(i) + .5) / 24.;
    float height = f.eye.y + ray.y * t * d;
    float4 rim = ridges.sample(lin, start + t * delta, level(0));
    float fwd = smoothstep(-rim.z - 18., rim.z + 18., height - rim.x);
    float layer = exp2(-max(0., height - 1300.) * .00185);
    light += fwd * layer * exp(-t * d * .00016);
  }
  float cosTheta = saturate(dot(ray, f.light.xyz));
  float phase = .21 + .43 * pow(cosTheta, 4.) + 1.31 * pow(cosTheta, 18.);
  return light * (d / 24.) * .000040 * phase * smoothstep(100., 260., d);
}
