// Local light transport independent of screen visibility. heightfield.r is the
// current ground level, .g the height below which the mountains hide the sun.
constant float3 extentGI = float3(100., 50., 100.);
constant float unitGI = 1.25;
kernel void valleyHorizon(constant Frame &f [[buffer(0)]], texture2d<float> dem [[texture(0)]],
                          texture2d<float> path [[texture(1)]],
                          texture2d<float, access::write> relief [[texture(2)]],
                          uint2 id [[thread_position_in_grid]]) {
  float2 p = f.field.xz + (float2(id) + .5) * unitGI;
  float2 water = path.sample(lin, p / size, level(0)).rg;
  float height = dem.sample(lin, p / size, level(0)).r * 4095.9375 - water.x * 1.26;
  float2 axis = normalize(f.light.xz);
  float slope = f.light.y / max(.05, length(f.light.xz));
  float rim = height - 7.;
  float d = 3.5;
  for (uint i = 0; i < 46; i++) {
    float alt = dem.sample(lin, (p + d * axis) / size, level(0)).r * 4095.9375;
    rim = max(rim, alt - d * slope);
    d *= 1.184;
  }
  relief.write(float4(height, rim, water), id);
}
float mountainLight(float3 p, float baked, constant Frame &f, texture2d<float> relief) {
  float3 local = (p - f.field.xyz) / extentGI;
  float edge = max(abs(local.x - .5), abs(local.z - .5));
  if (edge > .49)
    return baked;
  float rim = relief.sample(lin, local.xz).g;
  return mix(1. - smoothstep(-.94, 1.28, rim - p.y), baked, smoothstep(.31, .49, edge));
}
// Direct outgoing radiance, linear RGB. Empty air has zero opacity. Needle
// clusters transmit some light so the understory can still see the sky.
kernel void lightSurfaces(constant Frame &f [[buffer(0)]], texture2d<float> relief [[texture(0)]],
                          texture3d<uint, access::read> cells [[texture(1)]],
                          depth2d<float> sm [[texture(2)]], texture2d<float> field [[texture(3)]],
                          texture2d<float> soil [[texture(4)]], texture2d<float> canopy [[texture(5)]],
                          texture3d<float, access::write> flux [[texture(6)]],
                          uint3 id [[thread_position_in_grid]]) {
  float3 p = f.field.xyz + (float3(id) + .5) * unitGI;
  float4 site = relief.read(id.xz);
  float height = p.y - site.x;
  uint kind = cells.read(id).r;
  bool ground = height < .6;
  if (!ground && kind == 0) {
    flux.write(float4(0), id);
    return;
  }
  float3 n = float3(0, 1, 0);
  float3 diffuse = 0, emit = 0;
  float opacity = 1., ndl = 0.;
  if (ground) {
    float2 co = (float2(id.xz) + .5) / 80.;
    float2 a = float2(1. / 80., 0);
    n = normalize(float3(relief.sample(lin, co - a).r - relief.sample(lin, co + a).r, 2. * unitGI,
                         relief.sample(lin, co - a.yx).r - relief.sample(lin, co + a.yx).r));
    p.y = site.x;
    float under = canopy.sample(lin, .5 + (p.xz - f.anchor.xz) / 512.).r;
    float forest = saturate(under * 1.64 + site.w);
    float3 grass = field.sample(tile, p.xz * .246, level(7)).rgb;
    float3 duff = soil.sample(tile, p.xz * .318, level(8)).rgb;
    diffuse = mix(float3(.165, .195, .055) + grass * .35, float3(.117, .077, .04) + duff * .34, forest);
    diffuse = mix(diffuse, float3(.39, .345, .298), 1. - smoothstep(.36, .89, n.y));
    diffuse = mix(diffuse, float3(.031, .083, .085), smoothstep(.16, .68, site.z));
    ndl = saturate(dot(n, f.light.xyz));
  } else {
    ndl = .39;
    if (kind == 1) {
      diffuse = float3(.061, .105, .034);
      opacity = .36;
    }
    if (kind == 7) {
      diffuse = mix(float3(.101, .151, .042), float3(.15, .127, .105), f.exposure.z);
      opacity = mix(.31, .044, f.exposure.z);
    }
    if (kind == 2) {
      diffuse = float3(.151, .064, .026);
      opacity = .77;
    }
    if (kind == 3) {
      diffuse = float3(.33, .314, .29);
      ndl = .56;
    }
    if (kind == 4)
      diffuse = float3(.26, .12, .044);
    if (kind == 5)
      diffuse = float3(.62, .58, .47);
    if (kind == 6) {
      diffuse = float3(.10, .13, .147);
      emit = float3(2.44, 1.015, .265) * smoothstep(.54, .98, f.exposure.y);
    }
  }
  diffuse = mix(diffuse, float3(.72, .77, .80), f.exposure.z * (ground ? smoothstep(.35, .94, n.y) : .33));
  float shade = visibility(p, n, f, sm) * (1. - smoothstep(-1., 1.3, site.y - p.y));
  float3 sky = mix(float3(.35, .46, .61), float3(.29, .308, .438), f.exposure.y) * f.exposure.x;
  float3 energy = f.sun.rgb * ndl * shade + sky * (ground ? .73 : .50);
  flux.write(float4(diffuse * energy + emit, opacity), id);
}
// Project first-bounce rays onto positive and negative vertical lobes. Rays
// are world-locked. The camera, frame number and screen resolution never
// affect the direction set, preventing temporal speckle as the visitor moves.
kernel void gatherDiffuse(constant Frame &f [[buffer(0)]], texture3d<float> flux [[texture(0)]],
                          texture2d<float> relief [[texture(1)]],
                          texture3d<float, access::write> upper [[texture(2)]],
                          texture3d<float, access::write> lower [[texture(3)]],
                          uint3 id [[thread_position_in_grid]]) {
  float3 p = (float3(id) + .5) * 2.;
  float base = (relief.sample(lin, p.xz / 80.).x - f.field.y) / unitGI;
  if (p.y < base - 5.5) {
    upper.write(float4(0), id);
    lower.write(float4(0), id);
    return;
  }
  p.y = max(base + 1.09, p.y);
  float3 sky = mix(float3(.36, .47, .622), float3(.298, .338, .522), f.exposure.y) * f.exposure.x;
  float3 up = 0, down = 0;
  float2 axis = float2(.975, .2222);
  for (int i = 0; i < 32; i++) {
    float y = (float(i) + .5) / 16. - 1.;
    float2 h = axis * sqrt(1. - y * y);
    float3 ray = float3(h.x, y, h.y);
    axis = float2(-.737369 * axis.x - .67549 * axis.y, .67549 * axis.x - .737369 * axis.y);
    float transmit = 1.;
    float3 energy = 0.;
    float t = .9;
    for (int j = 0; j < 17; j++) {
      float3 q = (p + t * ray) / float3(80., 40., 80.);
      if (any(q < 0.) || any(q >= 1.))
        break;
      float4 hit = flux.read(uint3(q * float3(80., 40., 80.)));
      energy += hit.rgb * (transmit * hit.w);
      transmit *= 1. - hit.w;
      if (transmit < .055)
        break;
      t += .94 + float(j) * .056;
    }
    if (y > 0.) {
      energy +=
          transmit * (sky * (.92 + .12 * y) + f.sun.rgb * .11 * pow(saturate(dot(ray, f.light.xyz)), 6.));
      up += energy * y;
    } else {
      energy += transmit * float3(.09, .077, .06) * f.exposure.x;
      down -= energy * y;
    }
  }
  upper.write(float4(up * .125, 1.), id);
  lower.write(float4(down * .125, 1.), id);
}
float3 indirectAt(float3 p, float3 n, float3 ambient, constant Frame &f, texture3d<float> upper,
                  texture3d<float> lower) {
  if (f.field.w < .5)
    return ambient;
  float3 q = (p + .61 * n - f.field.xyz) / extentGI;
  // Fade by true visitor distance, not by the snapped cache origin.
  float d = max(length(p.xz - f.eye.xz), 1.83 * abs(p.y - f.eye.y));
  if (d > 41. || any(q <= 0.) || any(q >= 1.))
    return ambient;
  float4 sky = upper.sample(lin, q), reflected = lower.sample(lin, q);
  float hemi = saturate(.46 + .50 * n.y);
  float3 combined = (sky.rgb * hemi + reflected.rgb * (1.07 - hemi)) / max(.34, sky.w);
  float weight = (1. - smoothstep(22., 41., d)) * sky.w;
  return mix(ambient, ambient * .225 + combined * .95, weight);
}
