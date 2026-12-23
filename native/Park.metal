#include <metal_stdlib>
using namespace metal;
constant float PI = 3.14159265;
constant float2 size = float2(27080., 19342.8571);
constexpr sampler tile(coord::normalized, address::repeat, filter::linear, mip_filter::linear,
                       max_anisotropy(4));
constexpr sampler tex(coord::normalized, address::clamp_to_edge, filter::linear, mip_filter::linear);
constexpr sampler lin(coord::normalized, address::clamp_to_edge, filter::linear);
struct Frame {
  float4 eye, forward, right, up, light, haze, sun, photo, exposure, params, shadowX, shadowY, shadowZ,
      anchor;
};
struct Instance {
  float4 pos, info;
};
struct Out {
  float4 position [[position]];
  float3 world;
  float3 n;
  float4 color;
  float2 uv;
  float clip [[clip_distance]];
};
struct Screen {
  float4 position [[position]];
  float2 uv;
};
float3 shadowCoord(float3 p, constant Frame &f) {
  float3 d = p - f.anchor.xyz;
  return float3(dot(f.shadowX.xyz, d), dot(f.shadowY.xyz, d), dot(f.shadowZ.xyz, d));
}
float4 project(float3 p, constant Frame &f) {
  if (f.params.x == 2.) {
    float3 q = shadowCoord(p, f);
    return float4(q.xy, q.z + .5, 1);
  }
  float3 v = p - f.eye.xyz;
  float z = dot(v, f.forward.xyz);
  return float4(dot(v, f.right.xyz) * f.right.w, dot(v, f.up.xyz) * f.up.w, .14, z);
}
float clipPlane(float3 p, constant Frame &f) { return f.params.x == 1. ? p.y - f.params.y + .18 : 1.; }
float visibility(float3 p, float3 n, constant Frame &f, depth2d<float> sm) {
  float3 tc = shadowCoord(p + n * .085, f);
  float edge = smoothstep(.78, .995, max(abs(tc.x), abs(tc.y)));
  if (edge >= 1.)
    return 1.;
  constexpr sampler pc(coord::normalized, address::clamp_to_edge, filter::linear, compare_func::less_equal);
  float2 uv = tc.xy * float2(.5, -.5) + .5;
  float z = tc.z + .49978;
  float a = sm.sample_compare(pc, uv, z, int2(-1, -1)) + sm.sample_compare(pc, uv, z, int2(1, -1)) +
            sm.sample_compare(pc, uv, z, int2(-1, 1)) + sm.sample_compare(pc, uv, z, int2(1, 1));
  return mix(a * .25, 1., edge);
}
float hash2(float2 v) {
  float3 p = fract(v.xyx * float3(.1031, .103, .0973));
  p += dot(p, p.yzx + 33.33);
  return fract((p.x + p.y) * p.z);
}
float noise2(float2 p) {
  float2 q = floor(p), v = fract(p);
  v = v * v * (3. - 2. * v);
  return mix(mix(hash2(q), hash2(q + float2(1, 0)), v.x), mix(hash2(q + float2(0, 1)), hash2(q + 1), v.x),
             v.y);
}
float luma(float3 c) { return dot(c, float3(.258, .651, .091)); }
float3 fogged(float3 rgb, float3 p, constant Frame &f, float atten = 1.) {
  float3 v = p - f.eye.xyz;
  float dist = length(v);
  float3 dir = v / max(1., dist);
  float mu = clamp(dot(dir, f.light.xyz), 0., 1.);
  float thick = clamp(exp2((1450. - .5 * (f.eye.y + p.y)) * .00082), .4, 1.35);
  float3 haze = f.haze.rgb + f.sun.rgb * pow(mu, 9.) * .12;
  return mix(rgb, haze, 1. - exp(-dist * thick * f.haze.w * atten * float3(.82, .99, 1.23)));
}
float3 environment(float3 d, constant Frame &f, texture2d<float> sky) {
  float2 uv = float2(.6 + (atan2(d.x, -d.z) - f.light.w) / (2 * PI), .5 - asin(clamp(d.y, 0., 1.)) / PI);
  float3 cloud = sky.sample(tile, uv).rgb;
  float a = clamp(dot(d, f.light.xyz), 0., 1.);
  float3 glow = (pow(a, 100.) * .13 + pow(a, 800.) * .38 + smoothstep(.999935, .999989, a) * 3.2) * f.sun.rgb;
  return mix(f.haze.rgb, cloud * 1.22, smoothstep(-.065, .154, d.y)) + glow;
}
vertex Screen fullscreen(uint id [[vertex_id]]) {
  float2 uv = float2((id << 1) & 2, id & 2);
  return {float4(uv * float2(2, -2) + float2(-1, 1), 0, 1), uv};
}
fragment half4 skyFragment(Screen in [[stage_in]], constant Frame &f [[buffer(0)]],
                           texture2d<float> sky [[texture(13)]]) {
  float2 ndc = (in.uv - .5) * float2(2, -2);
  float3 d = normalize(f.forward.xyz + f.right.xyz * (ndc.x / f.right.w) + f.up.xyz * (ndc.y / f.up.w));
  return half4(half3(environment(d, f, sky)), 1);
}
float altitude(float2 p, texture2d<float> dem, texture2d<float> path) {
  return dem.sample(lin, p / size, level(0)).r * 4095.9375 - path.sample(lin, p / size, level(0)).r * 1.26;
}
vertex Out landVertex(uint id [[vertex_id]], constant Frame &f [[buffer(0)]],
                      device const float4 *grid [[buffer(1)]], texture2d<float> dem [[texture(0)]],
                      texture2d<float> path [[texture(1)]]) {
  float4 g = grid[id];
  float s = g.z;
  float2 c = f.anchor.xz;
  float2 co = floor(c / (2. * s)) * 2. * s, ci = floor(c / s) * s;
  float2 p = mix(co, ci, g.w) + g.xy * s;
  float2 uv = p / size;
  float low = dem.sample(lin, uv, level(0)).r * 4095.9375;
  float2 rg = path.sample(lin, uv, level(0)).rg;
  float edge = min(min(p.x, p.y), min(size.x - p.x, size.y - p.y));
  float h = low - rg.x * 1.26 - clamp(-edge * .47, 0., 2500.);
  if (f.params.z > .5)
    h = low - .49 - max(0., .44 - rg.x) * 2;
  float2 dx = float2(2, 0), dy = dx.yx;
  float3 n = normalize(float3(altitude(p - dx, dem, path) - altitude(p + dx, dem, path), 4.,
                              altitude(p - dy, dem, path) - altitude(p + dy, dem, path)));
  float3 world = float3(p.x, h, p.y);
  return {project(world, f), world, n, float4(rg, low, edge), uv, clipPlane(world, f)};
}
fragment half4 landFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                            texture2d<float> ortho [[texture(2)]], texture2d<float> baked [[texture(3)]],
                            texture2d<float> meadow [[texture(4)]], texture2d<float> path [[texture(5)]],
                            texture2d<float> cliff [[texture(6)]], texture2d<float> rock [[texture(7)]],
                            texture2d<float> photo [[texture(14)]], texture2d<float> guide [[texture(15)]],
                            depth2d<float> shadow [[texture(16)]], texture2d<float> straw [[texture(20)]],
                            texture2d<float> canopy [[texture(24)]], texture2d<float> earth [[texture(25)]],
                            texture2d<float> earthN [[texture(26)]],
                            texture2d<float> litter [[texture(27)]]) {
  float3 p = in.world, n = normalize(in.n);
  float2 q = p.xz;
  float d = distance(p, f.eye.xyz);
  float3 aux = baked.sample(tex, in.uv).rgb;
  float sun = mix(aux.g, aux.b, f.exposure.y);
  float ao = clamp(.48 + aux.r, .36, 1.18);
  float3 orth = ortho.sample(tex, in.uv).rgb;
  float tone = luma(orth);
  float3 land = orth * float3(.89, .96, .88) + float3(.006, .009, .005);
  float wall = 1. - smoothstep(.49, .895, n.y);
  float2 side = float2(p.x * .81 + p.z * .69, -p.y);
  float crag = cliff.sample(tile, side * float2(.009, .002)).g;
  float2 belt = float2(p.x * .006 - p.z * .007, -p.y * .003);
  float line = rock.sample(tile, belt * float2(2.5, .49)).g;
  float relief = cliff.sample(tile, belt * float2(1.5, .33)).g;
  float grain = rock.sample(tile, side * float2(.045, .023)).g;
  float patina = rock.sample(tile, float2(p.x * .47 - p.z, -p.y) * float2(.0017, .00085)).r;
  float macro = clamp(.34 + crag * 1.95 + grain * 1.28 + patina * .59, .24, 1.96);
  land *= macro;
  float aoTree = canopy.sample(lin, .5 + (p.xz - f.anchor.xz) / 512.).r * (1. - smoothstep(180., 222., d));
  if (d < 460.) {
    float2 uv = q * .246;
    float3 green = meadow.sample(tile, uv).rgb;
    float3 dirt = path.sample(tile, uv * .82).rgb;
    float3 dry = straw.sample(tile, q * .18).rgb;
    float tuft = noise2(q * .14) * .75 + noise2(q * .73) * .28;
    float cover = smoothstep(.012, .24, tone);
    float3 soil =
        mix(green * float3(.44, .57, .32), dry * float3(.46, .445, .28), smoothstep(.26, .94, tuft));
    soil = mix(soil, dirt * float3(.81, .72, .61), smoothstep(.18, .74, in.color.y + .23 * dirt.g));
    soil *= .58 + .55 * cover;
    // Fixed world-space texture coordinates. Where the canopy closes, grass gives way to leaf litter.
    if (d < 125.) {
      float near = 1. - smoothstep(52., 124., d);
      float2 st = q / 3.15;
      float speckle = noise2(q * .52) * .63 + noise2(q * 1.37) * .25 + noise2(q * 3.91) * .12;
      float2 angle = float2(.8 * q.x - .6 * q.y, .6 * q.x + .8 * q.y);
      float patch = smoothstep(.23, .84, speckle + .22 * tuft - .09);
      float3 debris = litter.sample(tile, angle * .432).rgb;
      debris = mix(debris, float3(luma(debris)), .46) * float3(.72, .76, .73);
      float3 base = earth.sample(tile, st).rgb;
      float trail = smoothstep(.05, .68, in.color.y + .14 * speckle);
      float trees = smoothstep(.015, .415, aoTree + .12 * (1. - cover));
      float3 loam = mix(base, debris, patch * .78 * (1. - trail));
      loam *= .65 + .42 * tuft + .31 * trail;
      float dirtMask = clamp(max(trail, trees) * .85 + .14 + speckle * .19, 0., 1.);
      soil = mix(soil, loam, dirtMask * near);
      float3 relief = earthN.sample(tile, st).rgb * 2. - 1.;
      float2 grad = relief.xy * (.54 + .43 * dirtMask);
      n = normalize(n + float3(grad.x, 0., -grad.y) * near * (1. - wall) * (1. - .92 * f.exposure.z));
      soil *= .81 + .22 * relief.z;
    }
    float bank = smoothstep(.005, .51, in.color.x);
    float shelf = smoothstep(1700., 2350., p.y);
    float3 granite = rock.sample(tile, q * .165).rgb * float3(.83, .91, 1.05);
    soil = mix(soil, granite * (.48 + .34 * shelf), max(bank, shelf));
    land = mix(soil, land, smoothstep(57., 430., d));
    if (d < 80.) {
      float2 du = float2(.004, 0);
      float v = path.sample(tile, uv).g;
      float2 bump = float2(path.sample(tile, uv + du).g - v, path.sample(tile, uv + du.yx).g - v);
      n = normalize(n - float3(bump.x, 0, bump.y) * (.95 * (1. - smoothstep(6., 76., d))));
    }
  }
  float3 stone = mix(float3(.26, .25, .232), float3(.39, .387, .383), smoothstep(.04, .34, tone)) * macro;
  if (d < 180.)
    stone *= .37 + 2.35 * rock.sample(tile, side * .172).g;
  stone *= clamp(.58 + line * .98 + relief * 1.47, .42, 1.38);
  land = mix(land, stone, wall * .89);
  float snow = f.exposure.z * smoothstep(.36, .91, n.y + .18 * crag + .13 * grain);
  land = mix(land, float3(.68, .745, .799) * (.83 + .26 * macro), snow * (1. - .31 * in.color.y));
  float ndl = saturate(dot(n, f.light.xyz));
  float shade = visibility(p, n, f, shadow);

  ao *= 1. - aoTree * .55;
  shade *= 1. - aoTree * .70 * smoothstep(48., 83., d);
  float3 direct = f.sun.rgb * (sun * ndl * shade);
  float3 hemi = float3(.35, .45, .59) * (.55 + .45 * n.y) * f.exposure.x;
  float3 rgb = land * (direct + hemi) * ao;
  if (f.exposure.y > .01 && abs(p.x - 15740) < 110. && abs(p.z - 9473.) < 32.) {
    // Pools of light cast by the front porches.
    float a = floor((p.x - 15668. + 6.) / 15.);
    float side = sign(p.z - 9473.);
    float x = 15669.5 + 15. * a;
    float2 delta = p.xz - float2(x, 9473. + side * 10.);
    if (a >= 0. && a < 10. && a != 6.)
      rgb += land * float3(1., .439, .11) * exp(-dot(delta, delta) * .082) * 1.53;
  }
  // The lookup registers angular coordinates to a measured ridge. Only
  // exposed rock and distant forest receive photographic detail, never the sky.
  float3 v = p - f.photo.xyz;
  float a = atan2(v.x, -v.z) - f.photo.w;
  a = atan2(sin(a), cos(a));
  float3 eyeOffset = f.eye.xyz - f.photo.xyz;
  float dist = length(v);
  float weight = f.forward.w * (1. - smoothstep(90., min(1850., 245. + dist * .20), length(eyeOffset))) *
                 smoothstep(92., 365., dist);
  if (f.params.w > 0 && weight > .001 && abs(a) < 1.133) {
    float4 lookup = guide.sample(lin, float2(.5 + a / 2.27067, (f.exposure.w + .5) / 7.)).rgba;
    float u = lookup.x;
    float v0 = lookup.y + (lookup.z - asin(clamp(v.y / dist, -1., 1.))) * lookup.w;
    float limit = f.params.w;
    if (f.exposure.w == 0.)
      weight *= smoothstep(.17, .33, u) * (1. - smoothstep(.77, .92, u));
    if (f.exposure.w == 3.)
      limit -= .202 * smoothstep(.52, .66, u);
    if (f.exposure.w == 2.)
      limit -= .068 * smoothstep(.22, .32, u);
    if (f.exposure.w == 6.)
      weight *= smoothstep(.07, .18, u);
    if (f.exposure.w == 4.)
      weight *= .63;
    float modulation = clamp(.22 * (macro - 1.) + .098 * (aux.r - .5), -.083, .084);
    limit += modulation;
    float rim = smoothstep(.012, .159, min(u, 1. - u)) * smoothstep(.003, .082, v0) *
                (1. - smoothstep(limit - .184, limit + .025, v0));
    float3 albedo = photo.sample(tex, float2(u, v0)).rgb;
    float neutral = 1. - smoothstep(.046, .205, albedo.b - albedo.r);
    float3 detail = albedo * (.78 + .23 * ao) * (.84 + .17 * macro);
    float3 lit = detail * mix(float3(1.09, 1.05, .995),
                              mix(float3(.24, .30, .49), float3(1.19, .55, .26), sun), f.exposure.y);
    float opacity = weight * rim * neutral * (1. - f.exposure.z * .81) * .94;
    opacity *= mix(.62, 1., smoothstep(.01, .09, luma(albedo)));
    rgb = mix(rgb, lit, opacity);
    return half4(half3(fogged(rgb, p, f, 1. - opacity * .65)), 1);
  }
  return half4(half3(fogged(rgb, p, f)), 1);
}

constant float2 corners[6] = {{0, 0}, {0, 1}, {1, 0}, {1, 0}, {0, 1}, {1, 1}};
vertex Out foliageVertex(uint id [[vertex_id]], uint idx [[instance_id]], constant Frame &f [[buffer(0)]],
                         device const Instance *objects [[buffer(1)]],
                         device const Instance *vertices [[buffer(3)]], constant uint &kind [[buffer(2)]]) {
  Instance ob = objects[idx];
  float3 base = ob.pos.xyz, p = base;
  float4 seed = ob.info;
  float h = ob.pos.w, t = f.eye.w;
  float2 uv = corners[id % 6];
  float a = seed.x;
  float d = length(f.eye.xz - base.xz);
  float3 n = float3(0, 1, 0);
  float4 tint = float4(1);
  if (kind == 0) {
    // Three world-locked planes. Only the distant crown follows the view.
    float angle = a + float(id / 6) * 1.0472;
    if (id < 6) {
      float relative = atan2(f.eye.x - base.x, f.eye.z - base.z) - a;
      angle += atan2(sin(relative), cos(relative)) * smoothstep(120., 182., d);
    }
    float width = h * (.35 + seed.y * .264);
    float2 wind = float2(sin(t * 1.18 + base.z * .08), cos(t * .86 + base.x * .07)) * uv.y * uv.y * h * .0038;
    p.xz += float2(cos(angle), -sin(angle)) * (uv.x - .5) * width + wind;
    p.y += h * (uv.y * 1.062 - .066) - min(17., d * .0027);
    float cut = 1. - smoothstep(5100., 7500., d);
    if (seed.w > .52)
      cut *= 1. - smoothstep(660., 1360., d);
    else if (seed.w > .225)
      cut *= 1. - smoothstep(1570., 2790., d);
    cut *= mix(.24 + .76 * uv.y, 1., smoothstep(18., 57., d));
    if (id >= 6)
      cut *= 1. - smoothstep(88., 180., d);
    if (d > 300. && cut < .002)
      p = base;
    n = normalize(float3((uv.x - .5) * cos(angle), .56 + .27 * uv.y, -(uv.x - .5) * sin(angle)));
    tint = float4(seed.z, .68 + seed.y * .71, cut, uv.y);
  } else if (kind == 1) {
    float theta = (float(id / 6 % 16) + uv.x) * PI * .125 + a;
    float ring = float(id / 96) + uv.y;
    float level = ring < .5    ? -.93
                  : ring < 1.5 ? .08
                  : ring < 2.5 ? .59
                  : ring < 3.5 ? 1.48
                  : ring < 4.5 ? h * .48
                               : h * .93;
    float flare = 1. - smoothstep(-.15, 1.25, level);
    float ridges = .5 + .5 * cos(theta * 6. + seed.y * 24.);
    float w = h * (.0116 + .008 * seed.z) * (1. - level / h * .83) *
              (1. + flare * (.32 + .87 * ridges) + .06 * sin(3. * theta));
    w *= 1. - smoothstep(90., 139., d);
    n = normalize(float3(cos(theta), flare * .33, sin(theta)));
    p += float3(w * n.x, level, w * n.z);
    uv = float2(theta / PI, level * .53);
    tint = float4(1., .67 + seed.y * .48, 1., 1.);
  } else if (kind == 2) {
    float u = ((id / 6) % 9 + uv.x) / 9.;
    float v = ((id / 54) + uv.y) / 6.;
    float theta = u * 6.283;
    n = float3(sin(PI * v) * cos(theta), -cos(PI * v), sin(PI * v) * sin(theta));
    float r =
        h * (.93 + .086 * sin(n.x * 6. + n.y * 7.4 + n.z * 5. + a) + .09 * sin(n.z * 4. - n.y * 6. + a));
    p += r * n * float3(1., seed.y, seed.z) * (1. - smoothstep(46., 80., d));
    tint = float4(.8 + seed.w * .52, 1, 1, 1);
  } else if (kind == 3) {
    h *= 1. - (seed.w >= 1. ? smoothstep(12., 21., d) : smoothstep(24., 41., d));
    seed.w = fract(seed.w);
    float sw = sin(t * 1.92 + base.z * .7 + base.x * .42) * .16;
    float bend = (seed.y + sw) * uv.y * uv.y;
    p.xz += float2(cos(a), sin(a)) * (uv.x - .5) * (.013 + seed.w * .026) * (1. - uv.y * .95) +
            float2(-sin(a), cos(a)) * bend * h;
    p.y += uv.y * h * (1. - f.exposure.z * .76);
    n = normalize(float3(-sin(a), .76, cos(a)));
    tint = float4(seed.z, .21 + uv.y * .96, 1., uv.y);
  } else if (kind == 4) {
    float spread = h * uv.y;
    float across = h * (uv.x - .5) * .84;
    p.xz += float2(cos(a), sin(a)) * spread + float2(-sin(a), cos(a)) * across;
    p.y += h * uv.y * (seed.y + uv.y * .26 + .046 * sin(t * 2. + base.z)) + abs(across) * .25;
    n = normalize(float3(cos(a) * .52, .76, sin(a) * .52));
    tint = float4(seed.z, seed.w, 1. - smoothstep(31., 55., d), uv.y);
  } else if (kind == 8) {
    float3 axis = normalize(seed.xyz - base);
    float3 left = normalize(cross(axis, float3(0, 1, 0))), up = cross(axis, left);
    float theta = (float(id / 6) + uv.x) * PI * .25;
    n = left * cos(theta) + up * sin(theta);
    float r = mix(h, h * seed.w, uv.y) * (1. - smoothstep(26., 39., d));
    p = mix(base, seed.xyz, uv.y) + r * n;
    uv = float2(theta * .159, uv.y * distance(seed.xyz, base) * .58);
    tint = float4(1., .72, 1., 1.);
  } else {
    Instance mesh = vertices[id];
    float3 local = mesh.pos.xyz;
    uv = float2(mesh.pos.w, mesh.info.w);
    float2x2 rot = float2x2(cos(a), sin(a), -sin(a), cos(a));
    n = mesh.info.xyz;
    n.xz = rot * n.xz;
    if (kind == 5) {
      local *= 1. - smoothstep(56., 80., d);
      local.x += .1;
      local *= float3(1.27, seed.y * 1.27, seed.z * 1.11);
      tint = float4(.88 + .48 * seed.w, 1, 1, 1);
    } else if (kind == 9) {
      local.x += .018 * local.y * sin(p.x * .85 + 1.22 * t + local.y);
      local *= 1. - smoothstep(26., 39., d);
      tint = float4(seed.w, .76 + .6 * seed.z, 1., local.y);
    } else {
      local.x += local.y * local.y * .25 * sin(t * 2. + base.x * .6 + base.z * .74);
      local *= 1. - smoothstep(23., 38., d);
      local.y *= 1. - .5 * f.exposure.z;
      tint = float4(seed.w, seed.z, 1., local.y);
    }
    local.xz = rot * local.xz;
    p += h * local;
  }
  return {project(p, f), p, n, tint, uv, clipPlane(p, f)};
}
float4 leaves(Out in, uint kind, texture2d<float> pineA, texture2d<float> pineB, texture2d<float> sprig) {
  float2 uv = float2(in.uv.x, 1. - in.uv.y);
  float4 raw;
  if (kind == 4)
    raw = sprig.sample(tex, float2(.309 + .312 * uv.x, .405 + .367 * uv.y));
  else if (in.color.x > .56)
    raw = pineA.sample(tex, uv);
  else
    raw = pineB.sample(tex, uv);
  float noise = hash2(floor(in.uv * float2(48, 150)));
  if (raw.a < .23 + .14 * noise + .58 * (1. - in.color.z) || in.color.z < .02)
    discard_fragment();
  return raw;
}
fragment void shadowFragment(Out in [[stage_in]], constant uint &kind [[buffer(2)]],
                             texture2d<float> pineA [[texture(10)]], texture2d<float> pineB [[texture(11)]],
                             texture2d<float> sprig [[texture(12)]], texture2d<float> fern [[texture(22)]],
                             texture2d<float> grass [[texture(23)]],
                             texture2d<float> sapling [[texture(30)]]) {
  if (kind == 9 && in.uv.x > -1. && sapling.sample(tex, in.uv).a < .34)
    discard_fragment();
  if (kind == 6 && fern.sample(tex, in.uv).a < .48)
    discard_fragment();
  if (kind == 7 && grass.sample(tex, in.uv).a < .4)
    discard_fragment();
  if (kind == 0 || kind == 4)
    leaves(in, kind, pineA, pineB, sprig);
}
fragment half4 foliageFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                               constant uint &kind [[buffer(2)]], texture2d<float> ortho [[texture(2)]],
                               texture2d<float> baked [[texture(3)]], texture2d<float> rock [[texture(7)]],
                               texture2d<float> bark [[texture(8)]], texture2d<float> moss [[texture(9)]],
                               texture2d<float> pineA [[texture(10)]], texture2d<float> pineB [[texture(11)]],
                               texture2d<float> sprig [[texture(12)]],
                               texture2d<float> boulder [[texture(21)]],
                               texture2d<float> fern [[texture(22)]], texture2d<float> grass [[texture(23)]],
                               depth2d<float> sm [[texture(16)]], texture2d<float> barkN [[texture(28)]],
                               texture2d<float> sapling [[texture(30)]]) {
  float3 p = in.world, n = normalize(in.n), c;
  float3 aux = baked.sample(tex, p.xz / size).rgb;
  float sun = mix(aux.g, aux.b, f.exposure.y);
  float3 dir = normalize(p - f.eye.xyz);
  float d = length(p - f.eye.xyz);
  float bright = saturate(dot(n, f.light.xyz));
  float trans = 0;
  if (kind == 0 || kind == 4) {
    float4 albedo = leaves(in, kind, pineA, pineB, sprig);
    c = albedo.rgb * float3(.80, .88, .84) * in.color.y;
    if (kind == 0)
      c *= .54 + .71 * in.color.w;
    float frost = smoothstep(.02, .135, c.g) * f.exposure.z;
    c = mix(c, float3(.46, .52, .60), frost * .79);
    bright = .24 + .48 * bright;
    trans = pow(saturate(dot(dir, f.light.xyz)), 4.) * .84;
  } else if (kind == 5) {
    float3 weight = pow(abs(n), float3(3.));
    weight /= max(.001, weight.x + weight.y + weight.z);
    float3 grains = weight.x * moss.sample(tile, p.zy * .55).rgb +
                    weight.y * moss.sample(tile, p.xz * .55).rgb +
                    weight.z * moss.sample(tile, p.xy * .55).rgb;
    c = (grains * .60 + rock.sample(tile, float2(p.x + .73 * p.z, -p.y + .5 * p.z) * .65).rgb * .36 +
         boulder.sample(tex, in.uv).rgb * .116) *
        in.color.x;
    c = mix(c, float3(luma(c)), .44);
    c = mix(c, float3(.76, .81, .9), f.exposure.z * smoothstep(.28, .85, n.y));
  } else if (kind == 9) {
    if (in.uv.x < -1.)
      c = float3(.075, .046, .028);
    else {
      float4 albedo = sapling.sample(tex, in.uv);
      if (albedo.a < .34)
        discard_fragment();
      c = albedo.rgb * in.color.y * (.59 + .61 * in.color.w);
      c = mix(c, float3(.49, .54, .58), f.exposure.z * smoothstep(.0, .67, n.y));
      bright = .24 + .63 * abs(dot(n, f.light.xyz));
      trans = pow(saturate(dot(dir, f.light.xyz)), 3.) * .7;
    }
  } else if (kind == 6 || kind == 7) {
    float4 plant = kind == 6 ? fern.sample(tex, in.uv) : grass.sample(tex, in.uv);
    if (plant.a < .39 + .6 * (1. - in.color.z))
      discard_fragment();
    c = plant.rgb * mix(float3(.89, 1., .81), float3(1.23, .81, .44), in.color.x) * (.45 + .51 * in.color.y) *
        (.58 + in.color.w);
    c = mix(c, float3(.45, .5, .55), f.exposure.z * .78);
    bright = .29 + .61 * abs(dot(n, f.light.xyz));
    trans = pow(saturate(dot(dir, f.light.xyz)), 4.) * .7;
  } else if (kind == 1 || kind == 8) {
    float2 knots = barkN.sample(tile, in.uv).rg * 2. - 1.;
    n = normalize(n + .76 * (float3(-n.z, 0, n.x) * knots.x + float3(0, -knots.y, 0)));
    bright = saturate(dot(n, f.light.xyz));
    c = bark.sample(tile, in.uv).rgb * in.color.y * (.52 + .41 * smoothstep(.06, 1.21, in.uv.y));
    c *= mix(1., .64, smoothstep(.36, .81, noise2(p.xz * 3.1 + p.y * .85)));
  } else if (kind == 2) {
    n = normalize(cross(dfdx(p), dfdy(p)));
    if (dot(n, dir) > 0)
      n = -n;
    bright = saturate(dot(n, f.light.xyz));
    float2 a = float2(p.x + p.z * .31, -p.y + p.z * .85);
    c = mix(moss.sample(tile, a * .43).rgb, rock.sample(tile, a * .22).rgb, .47) * in.color.x;
    c = mix(c, float3(.62, .71, .81), smoothstep(.51, .92, n.y) * f.exposure.z);
  } else {
    if (in.color.z < hash2(floor(in.position.xy)))
      discard_fragment();
    c = mix(float3(.041, .087, .022), float3(.405, .298, .114), in.color.x) * in.color.y;
    c = mix(c, float3(.41, .47, .52), f.exposure.z * .85);
    bright = .38 + abs(dot(n, f.light.xyz)) * .46;
    trans = pow(saturate(dot(dir, f.light.xyz)), 3.) * .78;
  }
  float shade = visibility(p, n, f, sm);
  float3 light = f.sun.rgb * sun * shade * (bright + trans) + float3(.35, .44, .56) * f.exposure.x;
  float3 result = c * light * (.63 + .55 * aux.r);
  if (kind == 0 || kind == 4) {
    result *= mix(float3(.73, .72, .79), float3(.46, .51, .55), smoothstep(125., 1070., d));
    result *= .67 + .52 * in.color.w;
    if (d > 700.) {
      float3 background = ortho.sample(tex, p.xz / size).rgb;
      result = mix(result, background * float3(.46, .53, .55), smoothstep(700., 4050., d) * .92);
    }
  }
  return half4(half3(fogged(result, p, f, mix(1., .82, smoothstep(350., 1950., d)))), 1);
}
fragment half4 waterFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                             texture2d<float> rock [[texture(7)]], texture2d<float> sky [[texture(13)]],
                             texture2d<float> reflection [[texture(17)]], depth2d<float> sm [[texture(16)]]) {
  if (in.color.x < .32 || in.color.w < 0.)
    discard_fragment();
  float3 p = in.world;
  float t = f.eye.w;
  float2 uv = p.xz;
  float2 rip = rock.sample(tile, uv * float2(.14, .24) + float2(.019, -.016) * t).rg;
  rip += rock.sample(tile, uv * float2(.53, 1.1) + float2(-.042, .07) * t).gr;
  float wave = .55 * sin(3.41 * p.x + 4.3 * p.z + t * 2.) + .38 * cos(7. * p.x + 4.7 * p.z - t * 1.76);
  float2 g = (rip - .46) * .024 + float2(.003, .012) * wave;
  float3 v = p - f.eye.xyz;
  float d = length(v);
  v /= d;
  float3 r = reflect(v, normalize(float3(g.x, 1., g.y)));
  float3 env = environment(r, f, sky) * mix(.8, .36, float(f.exposure.y > .1));
  if (f.anchor.w > .5) {
    float3 mirror = float3(p.x - f.eye.x, 2. * f.params.y - p.y - f.eye.y, p.z - f.eye.z);
    float2 c = .5 + .5 * float2(dot(mirror, f.right.xyz) * f.right.w, -dot(mirror, f.up.xyz) * f.up.w) /
                        max(.001, dot(mirror, f.forward.xyz));
    c += g * float2(.45, .76);
    float2 edge = min(c, 1. - c);
    env = mix(env, reflection.sample(lin, c).rgb, smoothstep(0., .05, min(edge.x, edge.y)));
  }
  float3 n = normalize(cross(dfdx(p), dfdy(p)));
  float shallow = 1. - smoothstep(.4, .92, in.color.x);
  float sun = visibility(p, float3(0, 1, 0), f, sm);
  float3 bed =
      mix(float3(.007, .047, .046), rock.sample(tile, uv * .43 + g).rgb * .76, shallow) * (.57 + sun * .52);
  float fresnel = .085 + .86 * pow(1. - abs(v.y), 3.4);
  float3 c = mix(bed, env, fresnel) + sun * f.sun.rgb * pow(saturate(dot(f.light.xyz, r)), 720.);
  float rapid = smoothstep(.008, .43, 1. - abs(n.y));
  float torrent = 1. - smoothstep(61., 113., length(p.xz - float2(18163., 10632.)));
  c = mix(c, float3(.28, .335, .372) * (.33 + 1.61 * rip.r), rapid);
  if (torrent > .001) {
    // Downstream is west. Vary the flow around stationary patches of rough riverbed.
    float2 channel = p.xz - float2(18155., 10632.);
    float2 eddy = float2(noise2(channel * .55), noise2(channel * .39 + 54.)) - .5;
    float2 flow = channel + eddy * 1.73 + float2(2.8, -.21) * t;
    float streak = noise2(flow * float2(.68, 1.39));
    float curl = noise2(flow * float2(2.5, 4.3) - float2(1.59, .085) * t + streak);
    float fleck = noise2(flow * float2(7., 13.) + 2.5 * curl);
    float foam = smoothstep(.42, .75, .35 * streak + .35 * curl + .30 * fleck + .27 * eddy.x);
    float3 white = float3(.65, .756, .79) * (.28 + .86 * fleck + .25 * streak);
    float3 current = float3(.013, .072, .085) * (.5 + streak) + env * (.025 + .24 * curl * curl);
    float3 rush = mix(current, white, foam) * (.46 + .54 * sun) * mix(1., .49, f.exposure.y);
    c = mix(c, rush, torrent);
  }
  return half4(half3(fogged(c, p, f)), 1);
}
struct Stream {
  float4 pos, uv;
};
vertex Out streamVertex(uint id [[vertex_id]], constant Frame &f [[buffer(0)]],
                        device const Stream *vertices [[buffer(1)]]) {
  Stream b = vertices[id];
  float3 p = b.pos.xyz;
  return {project(p, f), p, float3(0, 1, 0), float4(b.uv.z), b.uv.xy, clipPlane(p, f)};
}
fragment half4 streamFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                              texture2d<float> s [[texture(4)]]) {
  float k = in.uv.y, layer = in.color.x;
  float2 flow = float2(in.uv.x, sqrt(k + .025) - f.eye.w * (.212 + layer * .017) + layer * .751);
  float a = s.sample(tile, flow * float2(.87, 1.3)).g;
  float b = s.sample(tile, flow * float2(.43, .82) + float2(0., f.eye.w * .026)).r;
  float breadth = 1. + k;
  float across = (flow.x - .5) * breadth;
  float fine = noise2(float2(210. * across, 51. * flow.y));
  float ropes = noise2(float2(60. * across + .54 * fine, 10. * flow.y));
  float veil = noise2(float2(18. * across, 18. * flow.y + .62 * ropes));
  float w = abs(flow.x - .5 + .028 * sin(k * 8. + f.eye.w * .72) * k + .054 * (ropes - veil));
  float mist = smoothstep(.29, .97, k) * (1. - smoothstep(.07, .51, w));
  float opacity = (1. - smoothstep(.105, .20 + .13 * k, w)) * (.43 + .67 * ropes + .31 * fine);
  opacity = (opacity + mist * (.26 + .66 * veil)) * (1. - smoothstep(.89, 1., k));
  float3 c = float3(.735, .842, .89) * (.21 + .27 * a + .35 * b + .54 * ropes + .27 * fine + .37 * veil);
  opacity *= layer < .5
                 ? 1.
                 : smoothstep(.014, .54, k) * (.08 + .43 * ropes) * smoothstep(.08, .82, veil + .32 * fine);
  c *= .81 + .35 * veil;
  c *= (.49 + .43 * f.exposure.x) * (1. - .38 * f.exposure.y);
  return half4(half3(fogged(c, in.world, f)), half(saturate(opacity)));
}
fragment half4 finish(Screen in [[stage_in]], constant Frame &f [[buffer(0)]],
                      texture2d<float> frame [[texture(18)]], depth2d<float> depth [[texture(19)]]) {
  float2 uv = in.uv;
  float2 px = 1. / float2(frame.get_width(), frame.get_height());
  float3 c = frame.sample(lin, uv).rgb;
  float z0 = .14 / max(.00001, depth.sample(lin, uv));
  float occlusion = 0.;
  if (z0 < 130.) {
    float radius = clamp(145. / z0, 2., 14.);
    float rot = hash2(floor(in.position.xy)) * 6.28;
    for (int i = 0; i < 8; ++i) {
      float a = rot + float(i) * 2.39996;
      float2 offset = float2(cos(a), sin(a)) * px * radius * (.3 + .1 * i);
      float z = .14 / max(.00001, depth.sample(lin, uv + offset));
      float delta = z0 - z;
      occlusion += smoothstep(.028, .23, delta) * (1. - smoothstep(.3, 1.4, delta));
    }
    c *= 1. - .041 * occlusion;
  }
  float3 local = frame.sample(lin, uv + float2(px.x, 0)).rgb + frame.sample(lin, uv - float2(px.x, 0)).rgb +
                 frame.sample(lin, uv + float2(0, px.y)).rgb + frame.sample(lin, uv - float2(0, px.y)).rgb;
  float edge = abs(luma(c) - luma(local) * .25);
  c = max(float3(0.), mix(c + (c - local * .25) * .138, (c * .60 + local * .10), smoothstep(.05, .16, edge)));
  c *= 1.05 - .36 * dot(uv - .5, uv - .5);
  float3 toned = c * (1.63 * c + .246) / (c * (1.52 * c + .89) + .228);
  toned = pow(max(float3(0.), toned), float3(1.04, 1.025, 1.012));
  toned = mix(float3(luma(toned)), toned, 1.035);
  if (f.exposure.z > .5) {
    for (int i = 0; i < 3; i++) {
      float2 v = uv * float2(41., 26.) * (1. + i * .72);
      v.x += sin(uv.y * 3.8 + f.eye.w * .5 + i) * 1.25 - f.eye.w * .86 + f.photo.w;
      v.y -= f.eye.w * (1.68 + i * .32);
      float2 q = floor(v);
      float2 r = fract(v) - .16 - .68 * float2(hash2(q), hash2(q + 6.31));
      toned += float3(.66, .71, .8) * (1. - smoothstep(.014, .075, length(r))) * step(.75, hash2(q + 81.));
    }
  }
  return half4(half3(saturate(toned)), 1);
}
struct Detail {
  float4 pos, normal, material;
};
vertex Out detailVertex(uint id [[vertex_id]], constant Frame &f [[buffer(0)]],
                        device const Detail *v [[buffer(1)]]) {
  Detail ob = v[id];
  float3 p = ob.pos.xyz, n = ob.normal.xyz;
  if (f.params.z < 0.) {
    float a = f.params.y * .21;
    float2x2 rot = float2x2(cos(a), -sin(a), sin(a), cos(a));
    p.xz = rot * (p.xz - float2(0, .74)) + float2(0, .74);
    n.xz = rot * n.xz;
    p.y += .004 * sin(f.params.w * 3.8);
    float3 dir = normalize(float3(f.forward.x, 0, f.forward.z));
    float3 side = normalize(cross(dir, float3(0, 1, 0)));
    float3 up = float3(0, 1, 0);
    float tilt = asin(f.forward.y) * .58;
    float3 front = dir * cos(tilt) + up * sin(tilt);
    up = normalize(cross(side, front));
    p = f.eye.xyz + side * p.x + up * p.y + front * p.z;
    n = side * n.x + up * n.y + front * n.z;
  }
  return {project(p, f), p, n, ob.material, ob.pos.xy, clipPlane(p, f)};
}
fragment void detailDepth() {}
fragment half4 detailFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                              texture2d<float> boards [[texture(29)]], texture2d<float> baked [[texture(3)]],
                              texture2d<float> rock [[texture(7)]], depth2d<float> sm [[texture(16)]]) {
  float3 p = in.world, view = normalize(f.eye.xyz - p), n = in.n;
  if (dot(n, view) < 0.)
    n = -n;
  float2 uv = abs(n.y) > .65 ? p.xz : float2(abs(n.x) > .68 ? p.z : p.x, -p.y);
  int material = int(in.color.w + .5);
  float3 col = in.color.xyz;
  float dusk = f.exposure.y;
  float sun = mix(baked.sample(tex, p.xz / size).g, baked.sample(tex, p.xz / size).b, dusk);
  float shade = visibility(p, n, f, sm) * sun;
  float ndl = saturate(dot(n, f.light.xyz));
  float sheen = pow(saturate(dot(n, normalize(view + f.light.xyz))), 25.);
  float3 emission = 0;
  if (material == 1) {
    col *= boards.sample(tile, uv * float2(.295, .55)).rgb * 1.25;
    if (abs(n.y) > .66)
      col *= .55;
  } else if (material == 2) {
    float fold = sin(uv.x * 31. + noise2(uv * float2(4., .7)) * 3.);
    col *= .84 + .06 * fold + .1 * noise2(uv * 6.);
  } else if (material == 3) {
    float bar = .64 + .28 * noise2(uv * float2(14., 1.2)) + .05 * cos(uv.x * 36.);
    emission = mix(float3(.031, .048, .063) * bar, float3(1., .39, .086) * bar * 1.84, dusk);
    col *= .28;
  } else if (material == 4)
    col *= rock.sample(tile, uv * .572).rgb;
  else if (material == 5)
    emission = float3(1., .46, .105) * dusk * 4.;
  else if (material == 0)
    emission = col * (.18 + .84 * pow(1. - abs(dot(n, view)), 2.)) + .15 * sheen;
  else
    col *= .79 + .3 * noise2(uv * 800.);
  if (f.params.z >= 0)
    col = mix(col, float3(.74, .8, .85), smoothstep(.53, .92, n.y) * f.exposure.z);
  float3 c = col * (f.sun.rgb * shade * ndl + float3(.344, .401, .472) * (.71 + .27 * n.y) * f.exposure.x) +
             emission;
  return half4(half3(fogged(c, p, f)), 1);
}

// Billowing spray rises from the foot of each fall and drifts downstream.
// Droplets use the same world-space clock regardless of camera motion.
vertex Out mistVertex(uint id [[vertex_id]], uint idx [[instance_id]], constant Frame &f [[buffer(0)]],
                      constant float4 &pool [[buffer(1)]]) {
  float2 uv = corners[id];
  float a = hash2(float2(idx, 13)), b = hash2(float2(idx, 42)), h = hash2(float2(idx, 94));
  bool fine = idx >= 104;
  float life = fract(h + f.eye.w * (fine ? .52 + b * .24 : .104 + a * .12));
  float radius = pool.w;
  float3 p = pool.xyz;
  p.x += radius * ((a - .74) * 1.3 - life * (.6 + b));
  p.y += radius * (fine ? 1.4 * life * (1. - life) : life * (.49 + a * .42));
  p.z += radius * (b - .5) * (1.28 + life * .87);
  float r = fine ? .008 + .034 * a : radius * (.242 + .43 * life) * (.64 + b * .63);
  float fade = smoothstep(.0, .19, life) * (1. - smoothstep(.42, 1., life));
  fade *=
      smoothstep(.5, 3.3, distance(p, f.eye.xyz)) * (1. - smoothstep(1040., 1690., distance(p, f.eye.xyz)));
  p += f.right.xyz * (uv.x - .5) * r * 2. + f.up.xyz * (uv.y - .5) * r * (fine ? 6. : 1.64);
  return {project(p, f), p, float3(0, 1, 0), float4(fade, a, b, float(fine)), uv, 1};
}
fragment half4 mistFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]]) {
  float2 q = in.uv - .5;
  float weight = saturate(1. - 4. * dot(q, q));
  if (weight < .003)
    discard_fragment();
  float3 c = mix(float3(.64, .78, .865), float3(.97, .73, .57), f.exposure.y);
  float alpha = weight * weight * in.color.x;
  if (in.color.w > .5)
    return half4(half3(c), half(alpha * .78));
  float2 drift = in.uv * 5. + in.color.yz * 33. + float2(.16, .43) * f.eye.w;
  float cloud = .17 + .57 * noise2(drift) + .31 * noise2(drift * 2.8);
  // Scattered sunlight resolves into a faint band against the mist.
  float3 d = normalize(in.world - f.eye.xyz);
  float cosine = dot(d, -f.light.xyz);
  float3 delta = (cosine - float3(.740, .754, .767)) * 88.;
  float3 rainbow = exp(-delta * delta) * (1. - f.exposure.z) * (1. - f.exposure.y);
  c += rainbow * .52;
  return half4(half3(fogged(c, in.world, f)), half(alpha * .174 * cloud));
}
