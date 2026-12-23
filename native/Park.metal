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
      anchor, flow, phase, pool, visitor, field, solar, subject, optics, coat;
  float4 contacts[12], prints[12];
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
  float shelter;
};
struct Screen {
  float4 position [[position]];
  float2 uv;
};
float3 shadowCoord(float3 p, constant Frame &f) {
  float3 d = p - f.anchor.xyz;
  return float3(dot(f.shadowX.xyz, d) + f.shadowX.w, dot(f.shadowY.xyz, d) + f.shadowY.w,
                dot(f.shadowZ.xyz, d));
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
float clipPlane(float3 p, constant Frame &f) {
  return f.params.x == 1. ? p.y - f.params.y + .18 : 1.;
}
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
#include "Bounce.metal"
#include "Range.metal"
#include "AnimalLight.metal"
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
// Same travelling fronts as Air::strengthAt. Evaluate at the plant root, never
// at the camera. Long stems respond with a delay, new shoots move more freely.
float gustAt(float2 q, constant Frame &f, float lag = 0.) {
  float3 phase = f.phase.xyz - lag * float3(.88, 1.68, 3.17);
  float v = .54 + .32 * sin(dot(q, float2(.115, .05)) + phase.x) +
            .19 * sin(dot(q, float2(.231, .038)) + phase.y) +
            .095 * sin(dot(q, float2(.334, .239)) + phase.z);
  return smoothstep(.07, 1.04, v);
}
// The persistent lean belongs to the tree, including its crown and every branch.
float2 trunkLean(float4 seed, float height) {
  float tilt = (seed.z - .44) * (.047 + .097 * seed.w * seed.w);
  return float2(cos(seed.x), sin(seed.x)) * tilt * height;
}
float2 crownLean(float2 root, float height, float seed, constant Frame &f) {
  float gust = gustAt(root, f, .43 + seed * .25);
  float t = f.eye.w * (1.28 + .38 * seed) + dot(root, float2(.26, .14));
  float2 crosswind = float2(-f.flow.y, f.flow.x);
  float bend = .003 + .023 * gust + .006 * sin(t - .76) + .002 * sin(t * 2.32);
  return height * f.flow.z * (f.flow.xy * bend + crosswind * (.003 + .003 * gust) * sin(t + 1.96));
}
float2 partGrass(float2 q, constant Frame &f) {
  float2 delta = q - f.visitor.xy;
  if (dot(delta, delta) > 49.)
    return float2(0);
  float force = (1. - smoothstep(.08, .73, length(delta))) * f.visitor.z * f.visitor.w;
  float2 axis = delta;
  for (uint i = 0; i < 12; i++) {
    float4 c = f.contacts[i];
    if (c.z > 1.55 || c.w == 0.)
      continue;
    float2 r = q - c.xy;
    float impulse = abs(c.w) * (1. - smoothstep(.02, .58, length(r))) * (1. - smoothstep(.05, 1.55, c.z));
    if (impulse > force) {
      axis = r;
      force = impulse;
    }
  }
  return axis * (force / max(.12, length(axis)));
}
float luma(float3 c) {
  return dot(c, float3(.258, .651, .091));
}
float3 fogged(float3 rgb, float3 p, constant Frame &f, float atten = 1.) {
  float3 v = p - f.eye.xyz;
  float dist = length(v);
  float3 dir = v / max(1., dist);
  float mu = clamp(dot(dir, f.light.xyz), 0., 1.);
  float thick = clamp(exp2((1450. - .5 * (f.eye.y + p.y)) * .00082), .4, 1.35);
  float3 haze =
      f.haze.rgb * mix(float3(.68, .77, .89), float3(1), f.exposure.z) + f.sun.rgb * pow(mu, 9.) * .077;
  float3 farColor = mix(rgb, haze, 1. - exp(-dist * thick * f.haze.w * atten * float3(.82, .99, 1.23)));
  // Sunlit valley air separates successive layers of trees in the middle distance.
  float band = exp(-max(0., p.y - 1380.) * .0033);
  float optical = (1. - exp(-dist * .005)) * band * (1. - .66 * f.exposure.z);
  float3 veil = mix(f.haze.rgb * .67, f.sun.rgb * .64, pow(mu, 5.));
  return mix(farColor, veil, optical * (.048 + .058 * pow(mu, 4.)));
}
float3 environment(float3 d, constant Frame &f, texture2d<float> sky) {
  float2 uv = float2(.6 + (atan2(d.x, -d.z) - 4.049164) / (2 * PI), .5 - asin(clamp(d.y, 0., 1.)) / PI);
  uv.x += f.eye.w * .00019;
  float3 cloud = sky.sample(tile, uv).rgb;
  cloud = mix(cloud, cloud * float3(.89, .49, .27), f.exposure.y);
  float a = clamp(dot(d, f.light.xyz), 0., 1.);
  float3 glow = (pow(a, 100.) * .13 + pow(a, 800.) * .38 + smoothstep(.999935, .999989, a) * 3.2) * f.sun.rgb;
  return mix(f.haze.rgb, cloud * 1.22 * mix(float3(1.), float3(.125, .21, .39), f.sun.w),
             smoothstep(-.065, .154, d.y)) +
         glow;
}
// Approximate lingering water with a delayed wind sample. It depends on the
// surface orientation and the impact point, independently of the visitor.
float moisture(float3 p, float3 n, constant Frame &f) {
  float3 r = p - f.pool.xyz;
  float range = clamp(f.pool.w * .05, .60, 1.1);
  float dist = length(r.xz);
  if (dist > 96. || abs(r.y) > 55.)
    return 0.;
  float2 radial = r.xz / max(.5, dist);
  float carry = saturate(dot(f.flow.xy, radial));
  float slope = saturate(dot(n, normalize(float3(-radial.x, .45, -radial.y))));
  float sweep = gustAt(p.xz, f, 1.54) * .11 + .89;
  float veil = (1. - smoothstep(18. * range, (62. + 18. * carry) * range, dist)) *
               (1. - smoothstep(13., 47., abs(r.y)));
  float patch = noise2(p.xz * .58 + p.y * float2(.23, .35));
  return saturate(veil * (.56 + .41 * slope + .33 * saturate(n.y) + patch * .33) * sweep);
}
float3 wetRock(float3 base, float3 p, float3 n, float wet, float sun, float stone, constant Frame &f,
               texture2d<float> sky) {
  if (wet < .002)
    return base;
  float3 view = normalize(f.eye.xyz - p);
  float2 q = float2(p.x * .69 - p.z * .8, p.x * .31 + p.z * .71 + p.y);
  float grains = noise2(q * 6.6);
  float lines = noise2(q * float2(8., 1.9) + float2(grains * .32, f.eye.w * .31));
  float coverage = saturate(wet * (.89 + .22 * grains + .15 * lines)) * (1. - .65 * f.exposure.z);
  // Sky reflection at grazing angles, interrupted by the grain of the granite.
  float polish = stone * smoothstep(.21, .74, coverage) * (.59 + .49 * lines);
  float grit = hash2(floor(q * 226.));
  float3 micro = normalize(n + float3(grains - .5, grit - .5, lines - .5) * .124);
  float3 reflection = reflect(-view, micro);
  float exposure = smoothstep(-.18, .46, reflection.y);
  float fresnel = .028 + .46 * pow(1. - saturate(dot(view, micro)), 4.);
  float3 reflected = environment(reflection, f, sky);
  float3 skyshine = mix(f.haze.rgb * .18, min(reflected, float3(1.15)), exposure * .74);
  float sunspot = pow(saturate(dot(f.light.xyz, reflection)), 164.) * sun * (.35 + .52 * grit);
  float3 film = skyshine * (fresnel + .045) + sunspot * f.sun.rgb * .49;
  float rain = pow(saturate(lines * .82 + grains * .44), 11.) * saturate(n.y) * .087;
  return base * (1. - coverage * float3(.56, .515, .465)) + polish * (film + rain);
}
vertex Screen fullscreen(uint id [[vertex_id]]) {
  float2 uv = float2((id << 1) & 2, id & 2);
  return {float4(uv * float2(2, -2) + float2(-1, 1), 0, 1), uv};
}
fragment half4 skyFragment(Screen in [[stage_in]], constant Frame &f [[buffer(0)]],
                           texture2d<float> sunset [[texture(35)]], texture2d<float> sky [[texture(13)]]) {
  float2 ndc = (in.uv - .5) * float2(2, -2);
  float3 d = normalize(f.forward.xyz + f.right.xyz * (ndc.x / f.right.w) + f.up.xyz * (ndc.y / f.up.w));
  float3 color = environment(d, f, sky);
  if (f.exposure.y > 0.) {
    // Keep both panoramas stationary as the sun crosses the valley.
    float2 uv = float2(.6 + (atan2(d.x, -d.z) - 4.8171087) / (2 * PI), .5 - asin(clamp(d.y, -1., 1.)) / PI);
    float3 cloud = sunset.sample(tile, uv + float2(f.eye.w * .00019, 0)).rgb;
    float a = saturate(dot(d, f.light.xyz));
    float3 sunsetSky =
        mix(f.haze.rgb, cloud * 1.22, smoothstep(-.065, .154, d.y)) +
        (pow(a, 100.) * .13 + pow(a, 800.) * .38 + smoothstep(.999935, .999989, a) * 3.2) * f.sun.rgb;
    // The horizon keeps warm light after direct illumination leaves the
    // valley floor. The opposite horizon falls into the Earth's shadow.
    float low = smoothstep(.01, .36, d.y);
    float sunward = pow(saturate(.5 + .5 * dot(d, f.light.xyz)), 4.);
    float3 twilight = mix(float3(.154, .164, .293), float3(.011, .029, .083), sqrt(low));
    float belt = exp(-pow(abs(d.y - .093) * 9., 2.));
    twilight += belt * mix(float3(.163, .051, .035), float3(.961, .245, .066), sunward);
    twilight *= .83 + .46 * cloud;
    float blush = smoothstep(.1, .7, f.sun.w) * (1. - smoothstep(.65, 1., f.sun.w));
    sunsetSky = mix(sunsetSky, twilight, f.sun.w) + float3(.22, .056, .012) * blush * belt;
    color = mix(color, sunsetSky, f.exposure.y);
  }
  return half4(half3(color), 1);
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
// The large dark fissures follow two intersecting families of joints.
// Mineral staining runs downhill across them. All coordinates are metric.
float3 graniteFace(float3 p, float3 n, texture2d<float> rock, texture2d<float> cliff) {
  float3 weights = pow(abs(n), float3(4.));
  weights /= max(.001, weights.x + weights.y + weights.z);
  float2 st = float2(.82 * p.x - .71 * p.z, -p.y + .13 * p.z);
  float3 grain = rock.sample(tile, float2(p.z, -p.y) * .23).rgb * weights.x +
                 rock.sample(tile, p.xz * .23).rgb * weights.y +
                 rock.sample(tile, float2(p.x, -p.y) * .23).rgb * weights.z;
  float2 warp = float2(noise2(st * .61), noise2(st * .17 + 19.));
  float2 co = st + .57 * warp + .115 * noise2(st * 3.87);
  float2 band = float2(co.x + .12 * co.y, co.y - .29 * co.x);
  float panel = noise2(band * float2(.345, .085));
  float run = noise2(band * float2(1.52, .21) + .65 * warp);
  float seam = noise2(band * float2(.085, .30) + 94.);
  float line = min(abs(panel - .51), abs(seam - .45));
  float split = 1. - smoothstep(.0007, .012 + min(.042, fwidth(line)), line);
  float slab = smoothstep(.474, .53, panel) * .11 + .053 * smoothstep(.432, .467, seam);
  float patch = cliff.sample(tile, co * .045).r;
  float value = clamp(.17 + .19 * panel + .24 * run + .37 * luma(grain) + .66 * patch + slab, .13, .84);
  float3 mineral =
      mix(float3(.64, .69, .758), float3(.97, .87, .731), smoothstep(.14, .77, warp.y + .23 * run));
  float quartz = cliff.sample(tile, p.zy * float2(.11, .081)).r * weights.x +
                 cliff.sample(tile, p.xz * .21).r * weights.y +
                 cliff.sample(tile, p.xy * float2(.127, .076)).r * weights.z;
  float3 albedo = mineral * value * (.32 + 2.15 * luma(grain));
  float plate = .45 + .96 * smoothstep(.04, .33, quartz);
  return albedo * (1. - split * (.50 - .31 * warp.x)) * (.84 + .29 * run) * plate;
}
fragment half4 landFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                            depth2d<float> pawDepth [[texture(40)]],
                            depth2d<float> hairShadow [[texture(39)]], texture3d<float> upper [[texture(32)]],
                            texture3d<float> lower [[texture(33)]], texture2d<float> reliefGI [[texture(34)]],
                            texture2d<float> ridges [[texture(36)]], texture2d<float> ortho [[texture(2)]],
                            texture2d<float> baked [[texture(3)]], texture2d<float> meadow [[texture(4)]],
                            texture2d<float> path [[texture(5)]], texture2d<float> cliff [[texture(6)]],
                            texture2d<float> rock [[texture(7)]], texture2d<float> photo [[texture(14)]],
                            texture2d<float> guide [[texture(15)]], depth2d<float> shadow [[texture(16)]],
                            texture2d<float> straw [[texture(20)]], texture2d<float> roots [[texture(31)]],
                            texture2d<float> canopy [[texture(24)]], texture2d<float> earth [[texture(25)]],
                            texture2d<float> earthN [[texture(26)]], texture2d<float> litter [[texture(27)]],
                            texture2d<float> sky [[texture(13)]]) {
  float3 p = in.world, n = normalize(in.n);
  float2 q = p.xz;
  float d = distance(p, f.eye.xyz);
  float3 aux = baked.sample(tex, in.uv).rgb;
  float sun = sunlightAt(p, f, reliefGI, ridges);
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
      if (d < 15.) {
        float2 at = .5 + ((p.xz - f.anchor.xz) * 24. + .5) / 1024.;
        float m = roots.sample(lin, at).r;
        float2 shift = .086 * f.flow.xy * gustAt(p.xz, f);
        float cast = roots.sample(lin, at + (f.light.xz * .17 - shift) * 24. / 1024.).r;
        soil *= 1. - (.50 * m + .21 * cast * sun) * (1. - smoothstep(8., 15., d));
      }
    }
    float bank = smoothstep(.005, .51, in.color.x);
    float shelf = smoothstep(1700., 2350., p.y);
    float3 granite = rock.sample(tile, q * .165).rgb * float3(.83, .91, 1.05);
    soil = mix(soil, granite * (.48 + .34 * shelf), max(bank, shelf));
    if (d < 94. && abs(p.z - 9473.) < 6. && abs(p.x - 15730.) < 125.) {
      // Compressed grit and scattered needles survive the passage of traffic.
      float2 lane = float2(p.x - 15700., p.z - 9473.);
      float drift = sin(lane.x * .097) * .22 + .13 * cos(.282 * lane.x);
      float crumbs = noise2(q * 4.67) + .36 * noise2(q * 16.5);
      float weave = noise2(q * float2(.43, 1.74));
      float width = abs(lane.y + drift + .092 * weave);
      float ruts = 1. - smoothstep(.095, .41, abs(width - .85) + .054 * crumbs);
      float centre = (1. - smoothstep(.19, .72, width)) * (.8 * weave + .32 * crumbs);
      float used = smoothstep(.09, .61, in.color.y) * (1. - smoothstep(3., 4.62, width));
      float3 shoulder = litter.sample(tile, q * .485).rgb * float3(.44, .35, .27);
      float3 dust = path.sample(tile, q * float2(.22, .38) + .08 * weave).rgb;
      float3 track = mix(dust * float3(.81, .67, .50), soil, .31 + .54 * weave);
      track *= .74 + .36 * crumbs + .28 * ruts - .37 * centre;
      track = mix(track, shoulder, .62 * smoothstep(1., 2.35, width + .5 * weave));
      float footprint =
          used * (1. - smoothstep(69., 94., d)) * (1. - smoothstep(103., 125., abs(lane.x - 30.)));
      soil = mix(soil, track, footprint);
    }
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
  if (d < 570. && wall > .01) {
    float zone = wall * (1. - smoothstep(215., 570., d));
    float3 face = graniteFace(p, n, rock, cliff);
    land = mix(land, face, zone * .84);
    float3 plane = normalize(cross(dfdx(p), dfdy(p)));
    if (dot(plane, n) < 0.)
      plane = -plane;
    n = normalize(mix(n, plane, .39 * zone));
  }
  float snow = f.exposure.z * smoothstep(.36, .91, n.y + .18 * crag + .13 * grain);
  land = mix(land, float3(.68, .745, .799) * (.83 + .26 * macro), snow * (1. - .31 * in.color.y));
  // Shallow compacted snow. Tread orientation is frozen when contact occurs.
  if (snow > .05 && d < 15.) {
    float impression = 0.;
    for (uint i = 0; i < 12; i++) {
      float4 foot = f.contacts[i], mark = f.prints[i];
      float2 off = p.xz - foot.xy;
      if (mark.w == 0. || foot.w >= 0. || dot(off, off) > .11)
        continue;
      float2 footUV = float2(dot(off, mark.xy), dot(off, float2(mark.y, -mark.x)));
      float tread = .83 + .17 * cos(footUV.y * 173. + abs(footUV.x) * 88.);
      float shape;
      if (mark.z > .5) {
        shape = (1. - smoothstep(.021, .048, abs(footUV.x))) * (1. - smoothstep(.19, .29, abs(footUV.y)));
      } else {
        float toe = length((footUV - float2(0., .05)) / float2(.074, .128));
        float heel = length((footUV + float2(0., .098)) / float2(.064, .065));
        shape = 1. - smoothstep(.71, 1.12, min(heel, toe));
      }
      impression = max(impression, shape * tread * mark.w * (1. - smoothstep(12., 34., foot.z)));
    }
    land *= 1. - impression * float3(.55, .48, .417) * snow;
  }
  float ndl = saturate(dot(n, f.light.xyz));
  float shade = visibility(p, n, f, shadow);

  if (f.subject.w > 0. && distance(p, f.subject.xyz) * f.subject.w < 2.5) {
    shade = min(shade, animalLight(p, n, f, hairShadow));
    ao *= pawContact(p, f, pawDepth);
    float3 body = (p - f.subject.xyz) * f.subject.w;
    ao *= 1. - .42 * exp(-10. * dot(body.xz, body.xz) - 3.9 * body.y * body.y);
  }
  ao *= 1. - aoTree * .55;
  shade *= 1. - aoTree * .70 * smoothstep(48., 83., d);
  float3 direct = f.sun.rgb * (sun * ndl * shade);
  float3 hemi = float3(.35, .45, .59) * (.55 + .45 * n.y) * f.exposure.x;
  hemi *= mix(float3(1.), float3(.62, .78, 1.08), f.sun.w);
  hemi = indirectAt(p, n, hemi, f, upper, lower);
  float3 rgb = land * (direct + hemi) * ao;
  if (f.exposure.y > .01 && abs(p.x - 15740) < 110. && abs(p.z - 9473.) < 32.) {
    // Pools of light cast by the front porches.
    float a = floor((p.x - 15668. + 6.) / 15.);
    float side = sign(p.z - 9473.);
    float x = 15669.5 + 15. * a;
    float2 delta = p.xz - float2(x, 9473. + side * 10.);
    if (a >= 0. && a < 10. && a != 6.)
      rgb += land * float3(1., .439, .11) * exp(-dot(delta, delta) * .082) * 1.12 * f.exposure.y;
  }
  if (d < 155.) {
    float spray = moisture(p, n, f);
    float shore = smoothstep(.05, .38, in.color.x) * .9;
    float wet = max(shore, spray);
    if (wet > .001) {
      wet *= 1. - smoothstep(110., 155., d);
      float bedrock = max(wall, smoothstep(.14, .55, in.color.x));
      float grit = smoothstep(.16, .76, noise2(q * .65) + .31 * grain);
      float polish = mix(.17 + .35 * grit, 1., bedrock);
      rgb = wetRock(rgb, p, n, wet, sun * shade, polish, f, sky);
    }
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
    // Re-light the rock inside the registered photographs. A mix of
    // large-scale surface orientation and photographed contrast retains
    // the small fissures while the actual ridge shadow moves up the wall.
    float3 fill = mix(float3(.282, .373, .515), float3(.109, .142, .229), f.exposure.y) *
                  mix(float3(1), float3(.188, .291, .52), f.sun.w);
    float face = .31 + .69 * smoothstep(-.18, .86, dot(normalize(in.n), f.light.xyz));
    float3 lit = detail * (fill + sun * face * f.sun.rgb * mix(.65, .97, f.exposure.y));
    float opacity = weight * rim * neutral * (1. - f.exposure.z * .81) * .94;
    opacity *= mix(.62, 1., smoothstep(.01, .09, luma(albedo)));
    rgb = mix(rgb, lit, opacity);
    return half4(half3(fogged(rgb, p, f, 1. - opacity * .53)), 1);
  }
  return half4(half3(fogged(rgb, p, f)), 1);
}

#include "TreeWind.metal"
constant float2 corners[6] = {{0, 0}, {0, 1}, {1, 0}, {1, 0}, {0, 1}, {1, 1}};
vertex Out foliageVertex(uint id [[vertex_id]], uint idx [[instance_id]], constant Frame &f [[buffer(0)]],
                         device const Instance *objects [[buffer(1)]],
                         device const Instance *vertices [[buffer(3)]], constant uint &kind [[buffer(2)]],
                         device const PineVertex *pine [[buffer(4)]], device const uint *fold [[buffer(5)]]) {
  Instance ob = objects[idx];
  float3 base = ob.pos.xyz, p = base;
  float4 seed = ob.info;
  float h = ob.pos.w, t = f.eye.w;
  float2 uv = corners[id % 6];
  float a = seed.x;
  float d = length(f.eye.xz - base.xz);
  float3 n = float3(0, 1, 0);
  float4 tint = float4(1);
  float shelter = 0;
  float species = floor(seed.y);
  if (kind == 0 || kind == 1 || kind == 4)
    seed.y = fract(seed.y);
  bool oak = species == 1.;
  bool snag = species == 2.;
  if (kind == 0) {
    if (d < 88.)
      return {float4(-3., -3., 1., 1.), base, float3(0, 1, 0), float4(0), uv, 1};
    // Three world-locked planes. Only the distant crown follows the view.
    float angle = a + float(id / 6) * 1.0472;
    if (id < 6) {
      float relative = atan2(f.eye.x - base.x, f.eye.z - base.z) - a;
      angle += atan2(sin(relative), cos(relative)) * smoothstep(120., 182., d);
    }
    float width = h * (.365 + seed.y * .291);
    if (species > 0.)
      width = h * (oak ? 1.53 : .55) * (.79 + .46 * seed.y);
    float growth = smoothstep(260., 490., d);
    p.xz += trunkLean(seed, h) * uv.y * (1. - growth);
    float2 wind = 0;
    if (d < 380. && uv.y > 0.)
      wind = treeLean(base.xz, h, seed.y, oak, snag, f) * (1. - smoothstep(215., 380., d));
    p.xz += float2(cos(angle), -sin(angle)) * (uv.x - .5) * width + wind;
    p.y += h * (oak ? uv.y * 1.23 : snag ? uv.y * 1.06 : uv.y * 1.062 - .066) - min(17., d * .0027);
    float cut = 1. - smoothstep(5100., 7500., d);
    if (seed.w > .52)
      cut *= 1. - smoothstep(660., 1360., d);
    else if (seed.w > .225)
      cut *= 1. - smoothstep(1570., 2790., d);
    cut *= smoothstep(88., 139., d);
    if (id >= 6)
      cut *= 1. - smoothstep(88., 180., d);
    if (d > 300. && cut < .002)
      p = base;
    n = normalize(float3((uv.x - .5) * cos(angle), .56 + .27 * uv.y, -(uv.x - .5) * sin(angle)));
    // Pack the local 3D trunk coverage alongside the species.
    float solid = 1. - smoothstep(85., 135., d);
    tint = float4((seed.z > .56 ? 2. : 0.) + solid, .72 + seed.y * .69, cut, uv.y);
    if (species > 0.) {
      float variant = oak ? floor(seed.w * 4.) : 4. + floor(seed.w * 2.);
      if (oak && f.exposure.z > .5)
        variant += 6.;
      tint.x = 4.125 + variant + solid * .5;
    }
  } else if (kind == 1) {
    float theta = (float(id / 6 % 16) + uv.x) * PI * .125 + a;
    float ring = float(id / 96) + uv.y;
    float level = ring < .5    ? -.93
                  : ring < 1.5 ? .08
                  : ring < 2.5 ? .59
                  : ring < 3.5 ? 1.48
                  : ring < 4.5 ? h * .48
                               : h * .997;
    // Finish the oak bole exactly at the first branching junction.
    if (oak && ring > 2.5)
      level = h * (ring < 3.5 ? .13 : ring < 4.5 ? .204 : .26);
    if (snag && ring > 4.5)
      level = h * (.94 + .058 * hash2(float2(round(cos(theta) * 13.), seed.z)));
    float flare = 1. - smoothstep(-.15, 1.25, level);
    float ridges = .5 + .5 * cos(theta * 6. + seed.y * 24.);
    float w = h * (.0116 + .008 * seed.z) * (1. - level / h * .83) *
              (1. + flare * (.32 + .87 * ridges) + .06 * sin(3. * theta));
    if (oak) {
      w *= 1.66;
      float bend = sin(saturate(level / (h * .26)) * PI);
      p.xz += float2(cos(a), sin(a)) * h * bend * .027;
    }
    w *= 1. - smoothstep(90., 139., d);
    n = normalize(float3(cos(theta), flare * .33, sin(theta)));
    p += float3(w * n.x, level, w * n.z);
    p.xz += trunkLean(seed, max(level, 0.)) +
            treeLean(base.xz, h, seed.y, oak, snag, f) * cantilever(saturate(level / h));
    uv = float2(theta / PI, level * .53);
    tint = float4(species + .125, .67 + seed.y * .48, 1., 1.);
  } else if (kind == 2) {
    float u = ((id / 6) % 9 + uv.x) / 9.;
    float v = ((id / 54) + uv.y) / 6.;
    float theta = u * 6.283;
    n = float3(sin(PI * v) * cos(theta), -cos(PI * v), sin(PI * v) * sin(theta));
    float r =
        h * (.93 + .086 * sin(n.x * 6. + n.y * 7.4 + n.z * 5. + a) + .09 * sin(n.z * 4. - n.y * 6. + a));
    float fade = seed.y < .65 && h < .14 ? 1. - smoothstep(13., 21., d) : 1. - smoothstep(46., 80., d);
    p += r * n * float3(1., seed.y, seed.z) * fade;
    tint = float4(.8 + seed.w * .52, 1, 1, seed.y < .43 ? 1. : 0.);
  } else if (kind == 11) {
    // Radial fans of sprays, using the needle clusters from the tree atlas.
    float i = float(id / 6);
    float az = a + 2.39996 * i;
    float2 axis = float2(cos(az), sin(az));
    float scale = 1. - smoothstep(87., 133., d);
    float rank = (i + .5) / 12.;
    float reach = sqrt(1. - rank) * (.73 + .45 * seed.z);
    float tip = .37 + .72 * rank + .08 * sin(a + i * 3.65);
    float gust = gustAt(base.xz, f, .08);
    float shake = .024 * sin(t * 3.8 + base.x * .26 + az);
    float2 push = (.024 + .22 * gust + shake) * f.flow.xy + .57 * partGrass(base.xz, f);
    // A branch can brush the visitor even when its root is a metre away.
    // Deflect the exposed tips, with an elastic return along the recent track.
    if (d < 4.) {
      float2 tipAtRest = base.xz + h * axis * reach;
      float2 brush = partGrass(tipAtRest, f) * (1. - smoothstep(2.75, 4., d));
      push += .43 * brush;
      tip *= 1. - .25 * length(brush);
    }
    h *= scale;
    p.xz += h * (axis * uv.y * reach + float2(-axis.y, axis.x) * (uv.x - .5) * (.75 + .46 * seed.w) +
                 push * uv.y * uv.y);
    p.y += h * (uv.y * tip * (1. - .25 * dot(push, push)) + .085 * abs(uv.x - .5));
    n = normalize(float3(axis.x, .46 + .72 * rank, axis.y));
    tint = float4(seed.y, .67 + .66 * seed.z, scale, uv.y * (.74 + .26 * rank));
  } else if (kind == 10) {
    // Three stem sections and twelve individual florets along the same bent stem.
    // Petals keep their own surface normals when viewed from the side.
    h *= 1. - smoothstep(13., 23., d);
    if (h < .001)
      return {project(p, f), p, n, tint, uv, clipPlane(p, f)};
    float2 axis = float2(cos(a), sin(a));
    float2 press = partGrass(base.xz, f);
    float sway = gustAt(base.xz, f, .095);
    float flutter = sin(t * (3.83 + seed.y) + dot(base.xz, float2(2.7, .61)));
    float2 flex =
        axis * (.045 + .24 * seed.y) + f.flow.xy * (.045 + .49 * sway + .12 * flutter * sway) + press * .83;
    float bow = min(.64, .25 * dot(flex, flex) + .21 * length(press));
    bool daisy = seed.w == 1., spike = seed.w == 2.;
    uint panel = id / 6;
    float item = float(panel) - 3.;
    float along = panel < 3 ? (float(panel) + uv.y) / 3. : (daisy ? 1. : .745 + item * .023);
    p.y += h * along * (1. - bow * along);
    p.xz += flex * h * along * along;
    float3 pigment = mix(float3(.069, .128, .018), float3(.25, .215, .078), seed.z);
    if (panel < 3) {
      float2 tangent = normalize(float2(f.eye.z - p.z, p.x - f.eye.x) + .001);
      p.xz += tangent * (uv.x - .5) * h * (.016 - .007 * along);
      n = normalize(float3(axis.x, .66, axis.y));
      pigment *= .21 + .84 * along;
    } else {
      float angle = a + item * (daisy ? .523599 : 2.39996);
      float2 radial = float2(cos(angle), sin(angle));
      float s = uv.y, w = (uv.x - .5);
      float reach = daisy ? .074 : spike ? .052 : .023;
      float rise = daisy ? .019 : spike ? .04 : .076;
      float width = daisy ? .036 : spike ? .039 : .017;
      p.xz += h * (radial * (s * reach) +
                   float2(-radial.y, radial.x) * w * width * (daisy ? .51 + .49 * s : 1. - .78 * s));
      p.y += h * s * (rise - dot(flex, radial) * reach * .71);
      n = normalize(float3(radial.x * rise, reach, radial.y * rise));
      pigment = daisy   ? mix(float3(.71, .342, .022), float3(.92, .818, .554), smoothstep(.18, .46, s))
                : spike ? mix(float3(.098, .057, .174), float3(.444, .317, .638), s)
                        : mix(float3(.31, .196, .066), float3(.666, .52, .224), s);
      pigment *= .68 + .45 * seed.y;
    }
    tint = float4(pigment, 1.);
  } else if (kind == 3) {
    uv.y = (float(id / 6) + uv.y) * .5;
    h *= 1. - (seed.w >= 2.   ? smoothstep(8., 14., d)
               : seed.w >= 1. ? smoothstep(12., 21., d)
                              : smoothstep(24., 41., d));
    seed.w = fract(seed.w);
    if (h < .001)
      return {project(p, f), p, n, tint, uv, clipPlane(p, f)};
    float gust = gustAt(base.xz, f);
    float flutter = sin(t * 5.2 + dot(base.xz, float2(1.43, .81)) + seed.w * .78);
    float2 press = partGrass(base.xz, f);
    float2 push = f.flow.xy * ((.08 + .53 * gust + flutter * (.042 + .092 * gust)) * f.flow.z) + .85 * press;
    float bend = seed.y * .79 * uv.y * uv.y;
    p.xz += float2(cos(a), sin(a)) * (uv.x - .5) * (.009 + seed.w * .017) * (1. - uv.y * uv.y * .95) +
            float2(-sin(a), cos(a)) * bend * h;
    float blade = h * (1. - f.exposure.z * .76);
    p.xz += push * uv.y * uv.y * blade;
    p.y += uv.y * blade * (1. - min(.76, .28 * dot(push, push) + .27 * length(press)) * uv.y);
    n = normalize(float3(-sin(a) - push.x * uv.y, .76, cos(a) - push.y * uv.y));
    tint = float4(seed.z, .21 + uv.y * .96, 1., uv.y);
  } else if (kind == 4) {
    PineVertex branch = pine[id];
    float rise = branch.position.w;
    float4 material = float4(branch.material);
    // Deciduous crowns shed their leaves in the snow scene.
    if (oak && f.exposure.z > .5 && material.x >= 0.)
      return {float4(-3., -3., 1., 1.), base, float3(0, 1, 0), float4(0), uv, 1};
    float fade = 1. - (material.w > 1.5  ? smoothstep(51., 63.95, d)
                       : material.w > .5 ? smoothstep(55., 71., d)
                                         : smoothstep(91., 141., d));
    if (material.x > 1.) {
      // Combine each fascicle in rest space and close the fine notches
      // in oak leaves before changing the index buffer. Wind still
      // sees the original pivots, with no camera-facing rotation.
      if (d > 19. && d < 32. && f.params.x != 2. && material.w < 3.5) {
        PineVertex far = pine[fold[id]];
        float u = smoothstep(19., 31.9, d);
        branch.position = mix(branch.position, far.position, u);
        branch.normal = half4(mix(float4(branch.normal), float4(far.normal), u));
        float4 pigment = float4(far.material);
        pigment.w = 3. + fract(pigment.w);
        material = mix(material, pigment, u);
        branch.material = half4(material);
      }
      float phase = fract(material.z * 33.81 + float(branch.bud.w) * 5.19);
      fade = f.params.x == 2. ? 1. - smoothstep(16. + 5. * phase, 26.9 + 5. * phase, d)
                              : 1. - smoothstep(41. + 8. * phase, 55.8 + 8. * phase, d);
    } else if (material.x >= 0.) {
      // At the shadow map's 5.5 cm texel size, integrate small needles
      // into the matching sprays sooner than in the colour pass.
      if (f.params.x == 2.)
        fade *= material.z < 0. ? smoothstep(22., 39., d) : smoothstep(15., 29., d);
      else
        fade *= material.z < 0. ? smoothstep(50., 67., d) : smoothstep(40., 61., d);
      material.z = abs(material.z);
    }
    if (fade < .001)
      return {float4(-3., -3., 1., 1.), base, float3(0, 1, 0), float4(0), uv, 1};
    p += h * windBranch(branch, base.xz, h, seed, oak, snag, d, f, n);
    shelter = fract(material.w) * (8. / 3.);
    uv = material.xy;
    tint = float4(species + seed.z * .99, material.z * (.74 + .51 * seed.y), fade,
                  oak ? branch.position.y : rise);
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
    if (kind == 5)
      n = normalize(n / float3(1.27, seed.y * 1.27, seed.z * 1.11));
    n.xz = rot * n.xz;
    if (kind == 5) {
      local *= 1. - smoothstep(56., 80., d);
      local.x += .1;
      local *= float3(1.27, seed.y * 1.27, seed.z * 1.11);
      tint = float4(.88 + .48 * seed.w, 1, 1, 1);
    } else if (kind == 9) {

      local *= 1. - smoothstep(26., 39., d);
      tint = float4(seed.w, .76 + .6 * seed.z, 1., local.y);
    } else {

      local *= 1. - smoothstep(23., 38., d);
      local.y *= 1. - .5 * f.exposure.z;
      tint = float4(seed.w, seed.z, 1., local.y);
    }
    local.xz = rot * local.xz;
    if (kind >= 6 && local.y > .001) {
      float gust = gustAt(base.xz, f, kind == 9 ? .25 : .08);
      float shake = sin(dot(base.xz, float2(.94, .70)) + t * 4.18 + a * .5 + local.y);
      float flex = kind == 9 ? .125 : kind == 6 ? .41 : .74;
      float2 lean = flex * f.flow.z * f.flow.xy * (.13 + gust + .16 * shake);
      if (kind != 9)
        lean += partGrass(base.xz, f) * .96;
      local.xz += lean * local.y * min(1., local.y * 1.9);
      n = normalize(n + float3(lean.x, 0, lean.y) * local.y * .56);
      local.y *= 1. - min(.61, .26 * dot(lean, lean));
      if (kind == 9 && dot(seed.yw, seed.yw) > 0.) {
        // Bend the lower stem and carry all the shoots above it together.
        // Axis and angle come from the same contact in all three passes.
        float3 rotation = float3(seed.w, 0, -seed.y) * smoothstep(0., .28, local.y);
        float3 pivot = float3(0, min(.14, .5 * local.y), 0);
        local = pivot + swing(local - pivot, rotation);
        n = swing(n, rotation);
      }
    }
    p += h * local;
  }
  return {project(p, f), p, n, tint, uv, clipPlane(p, f), shelter};
}
float4 leaves(Out in, uint kind, texture2d<float> pineA, texture2d<float> pineB, texture2d<float> sprig,
              texture2d<float> oakAtlas) {
  float2 uv = float2(in.uv.x, 1. - in.uv.y);
  float4 raw;
  if (kind == 4) {
    if (in.color.z < .001 || (in.color.z < .999 && hash2(floor(in.uv * float2(101., 227.))) > in.color.z))
      discard_fragment();
    if (in.uv.x < 0. || in.uv.x > 1.)
      return float4(1.);
    if (in.color.x >= 1.) {
      raw = oakAtlas.sample(tex, in.uv);
      if (raw.a < .30)
        discard_fragment();
      return raw;
    }
    raw = sprig.sample(tex, in.uv);
    if (raw.a < .19)
      discard_fragment();
    return raw;
  } else if (kind == 0 && in.color.x >= 4.) {
    float variant = floor(in.color.x) - 4.;
    float2 tile = float2(2. + fmod(variant, 2.), floor(variant * .5));
    float2 coord = (tile + .004 + .992 * uv) * .25;
    if (variant >= 6.) {
      tile = float2(4. + fmod(variant - 6., 2.), 6. + floor((variant - 6.) * .5));
      coord = (tile + .008 + .984 * uv) * .125;
    }
    raw = oakAtlas.sample(tex, coord);
    if (raw.a < .21 || in.color.z < .01 || hash2(floor(in.uv * float2(173., 213.))) > in.color.z)
      discard_fragment();
    float overlap = smoothstep(.125, .625, fract(in.color.x)) * (1. - smoothstep(.19, .26, in.uv.y));
    if (overlap > hash2(floor(in.uv * float2(51, 91))))
      discard_fragment();
    return raw;
  } else if (kind == 11)
    raw = sprig.sample(tex, float2(.309 + .312 * uv.x, .405 + .367 * uv.y));
  else if (in.color.x > 1.5)
    raw = pineA.sample(tex, uv);
  else
    raw = pineB.sample(tex, uv);
  if (kind == 0) {
    float gate = smoothstep(.0, .98, in.color.z);
    if (in.color.z < .99 && gate < hash2(floor(in.uv * float2(144, 310))))
      discard_fragment();
    float solid = in.color.x - (in.color.x > 1.5 ? 2. : 0.);
    // Never draw the black photographed trunk over the bark mesh.
    float stripe = 1. - smoothstep(.028, .057, abs(in.uv.x - .5));
    float erase = max(1. - smoothstep(.234, .34, in.uv.y), stripe * (1. - smoothstep(.58, .85, in.uv.y)));
    raw.a *= 1. - solid * erase;
  }
  float noise = hash2(floor(in.uv * float2(48, 150)));
  if (raw.a < .23 + .14 * noise + .58 * (1. - in.color.z) || in.color.z < .02)
    discard_fragment();
  return raw;
}
fragment void shadowFragment(Out in [[stage_in]], constant uint &kind [[buffer(2)]],
                             texture2d<float> oakAtlas [[texture(38)]],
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
  if (kind == 0 || kind == 4 || kind == 11)
    leaves(in, kind, pineA, pineB, sprig, oakAtlas);
}
fragment half4 foliageFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                               texture3d<float> upper [[texture(32)]], texture3d<float> lower [[texture(33)]],
                               texture2d<float> reliefGI [[texture(34)]],
                               texture2d<float> ridges [[texture(36)]], constant uint &kind [[buffer(2)]],
                               texture2d<float> ortho [[texture(2)]], texture2d<float> baked [[texture(3)]],
                               texture2d<float> rock [[texture(7)]], texture2d<float> bark [[texture(8)]],
                               texture2d<float> moss [[texture(9)]],
                               texture2d<float> oakAtlas [[texture(38)]],
                               texture2d<float> pineA [[texture(10)]], texture2d<float> pineB [[texture(11)]],
                               texture2d<float> sprig [[texture(12)]],
                               texture2d<float> boulder [[texture(21)]],
                               texture2d<float> fern [[texture(22)]], texture2d<float> grass [[texture(23)]],
                               depth2d<float> sm [[texture(16)]], texture2d<float> barkN [[texture(28)]],
                               texture2d<float> sapling [[texture(30)]], texture2d<float> sky [[texture(13)]],
                               texture2d<float> dem [[texture(0)]], texture2d<float> route [[texture(1)]]) {
  float3 p = in.world, n = normalize(in.n), c;
  float3 aux = baked.sample(tex, p.xz / size).rgb;
  float sun = sunlightAt(p, f, reliefGI, ridges);
  float3 dir = normalize(p - f.eye.xyz);
  float d = length(p - f.eye.xyz);
  float bright = saturate(dot(n, f.light.xyz));
  float trans = 0;
  if (kind == 4) {
    float4 shoot = leaves(in, kind, pineA, pineB, sprig, oakAtlas);
    if (in.uv.x < 0.) {
      c = bark.sample(tile, in.uv).rgb * float3(1.22, 1.17, 1.04) * in.color.y;
      // Fine creases follow the growth direction of the curved branch.
      if (d < 32.) {
        float2 g = barkN.sample(tile, in.uv).rg * 2. - 1.;
        float3 tangent = cross(n, float3(0., 1., 0.));
        float3 grain = tangent * g.x + cross(tangent, n) * g.y;
        n = normalize(n + .54 * (1. - smoothstep(14., 32., d)) * grain);
        bright = saturate(dot(n, f.light.xyz));
      }
      c *= .83 + .28 * in.color.w;
      if (in.color.x >= 1.)
        c = mix(c, float3(luma(c)), .54) * (in.color.x >= 2. ? 2.31 : 1.17);
      c = mix(c, float3(.48, .54, .59), f.exposure.z * smoothstep(.36, .94, n.y));
    } else {
      if (in.uv.x > 1.) {
        // Blade coordinates survive branch motion and distinguish the
        // petiole, central rib, branching veins and translucent margins.
        float u = (in.uv.x - 2.5) * 2., v = in.uv.y;
        float width = abs(u);
        float young = smoothstep(.68, 1.48, in.color.y);
        if (in.color.x >= 1.) {
          float lateral = v * 4.03 - .55 * width - .073 * u;
          float footprint = fwidth(u) + fwidth(lateral);
          float rib = 1. - smoothstep(.012, .067, width + .02 * v);
          float vein = 1. - smoothstep(.01, .061, abs(fract(lateral + .5) - .5));
          float detail = (1. - smoothstep(.09, .72, footprint)) * (1. - smoothstep(.52, .98, v));
          float3 blade = mix(float3(.046, .089, .015), float3(.118, .176, .027), young);
          // Keep colour mottling in leaf space and band-limit it under
          // minification. Neither the silhouette nor shading uses a cutout.
          float mottling = noise2(float2(u * 3., v * 8.) + float2(5., 12.) * in.color.y);
          blade *= .78 + .2 * v + .12 * width + .30 * (mottling - .5) * detail;
          blade += detail * (.64 * rib + .24 * vein) * float3(.093, .081, .014);
          shoot.rgb = v < 0. ? float3(.184, .119, .035) : blade;
        } else {
          shoot.rgb = mix(float3(.055, .115, .042), float3(.118, .202, .059), young);
          shoot.rgb *= .64 + .64 * v + .085 * width;
        }
      }
      c = shoot.rgb * float3(.89, 1.12, .83) * in.color.y;
      if (in.color.x >= 1.)
        c *= mix(float3(.74, .97, 1.16), float3(1.27, .94, .79), fract(in.color.x));
      c *= mix(float3(.43, .59, .72), float3(1.24, 1.24, .89), smoothstep(.18, 1., in.color.w));
      c = mix(c, float3(.60, .66, .731), f.exposure.z * smoothstep(.11, 1.23, n.y));
      bright = .17 + .74 * abs(dot(n, f.light.xyz));
      trans = pow(saturate(dot(dir, f.light.xyz)), 4.) * .89;
    }
  } else if (kind == 0) {
    float4 albedo = leaves(in, kind, pineA, pineB, sprig, oakAtlas);
    c = albedo.rgb * float3(.83, .94, .80) * in.color.y;
    c *= .54 + .71 * in.color.w;
    float frost = smoothstep(.02, .135, c.g) * f.exposure.z;
    c = mix(c, float3(.46, .52, .60), frost * .79);
    float exposure = smoothstep(.29, .94, in.uv.y);
    c *= mix(float3(.65, .77, .87), float3(1.18, 1.10, .83), exposure);
    bright = .17 + .67 * bright;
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
  } else if (kind == 11) {
    float4 leaf = leaves(in, kind, pineA, pineB, sprig, oakAtlas);
    float hue = smoothstep(.24, .91, in.color.x);
    c = leaf.rgb * mix(float3(.73, .9, .69), float3(1.68, 1.055, .48), hue) * in.color.y * (.21 + in.color.w);
    c = mix(c, float3(.48, .54, .62), f.exposure.z * smoothstep(.18, .74, in.color.w));
    bright = .18 + .78 * abs(dot(n, f.light.xyz));
    trans = pow(saturate(dot(dir, f.light.xyz)), 3.) * .89;
  } else if (kind == 10) {
    c = in.color.rgb;
    bright = .34 + .63 * abs(dot(n, f.light.xyz));
    trans = pow(saturate(dot(dir, f.light.xyz)), 3.) * .94;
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
    float mossy = noise2(p.xz * 1.4 + p.y * .54) * .72 + noise2(p.xz * 6.2 + p.y * 1.75) * .28;
    c *= mix(float3(1.15, .98, .84), float3(.52, .64, .59), smoothstep(.25, .75, mossy));
    // Lichen creeps up the sheltered side of the bark.
    float cover =
        smoothstep(.51, .79, mossy - .19 * dot(n.xz, f.light.xz)) * (1. - smoothstep(.25, 1.45, in.uv.y));
    c = mix(c, moss.sample(tile, in.uv * .75).rgb * float3(.44, .66, .22), cover * .63);
    if (kind == 1 && in.color.x >= 1.)
      c = mix(c, float3(luma(c)), .58) * (in.color.x >= 2. ? 1.93 : .94);
  } else if (kind == 2) {
    n = normalize(cross(dfdx(p), dfdy(p)));
    if (dot(n, dir) > 0)
      n = -n;
    bright = saturate(dot(n, f.light.xyz));
    float2 a = float2(p.x + p.z * .31, -p.y + p.z * .85);
    c = mix(moss.sample(tile, a * .43).rgb, rock.sample(tile, a * .22).rgb, .47) * in.color.x;
    if (in.color.w > .5)
      c = mix(c * 2.4, float3(.33, .308, .255), .54);
    c = mix(c, float3(.62, .71, .81), smoothstep(.51, .92, n.y) * f.exposure.z);
  } else {
    if (in.color.z < hash2(floor(in.position.xy)))
      discard_fragment();
    c = mix(float3(.024, .074, .009), float3(.441, .338, .117), in.color.x) * in.color.y;
    c = mix(c, float3(.41, .47, .52), f.exposure.z * .85);
    c *= .86 + .19 * sin(in.uv.x * 3.14159) + .095 * in.uv.y;
    bright = .38 + abs(dot(n, f.light.xyz)) * .46;
    trans = pow(saturate(dot(dir, f.light.xyz)), 3.) * .78;
  }
  float shade = visibility(p, n, f, sm);
  float up = saturate(.54 + .46 * n.y);
  float3 indirect = mix(float3(.156, .132, .089), float3(.35, .444, .575), up);
  if (kind == 0 || kind == 4 || kind == 6 || kind == 7 || kind == 9)
    indirect = mix(indirect, float3(.30, .397, .486), .67);
  float3 ambient = indirectAt(p, n, indirect * f.exposure.x, f, upper, lower);
  float3 direct = f.sun.rgb * sun * shade;
  float3 light = direct * (bright + trans) + ambient;
  if (kind == 4 && d < 88.) {
    float local = 1. - smoothstep(45., 88., d);
    bool leaf = in.uv.x >= 0.;
    bool oak = in.color.x >= 1.;
    float sheltered = in.shelter * (oak ? (1. - f.exposure.z) : 1.);
    // A thin leaf transmits more yellow-green light from behind. Separate
    // sky occlusion from direct sun so a shaft can still pick out a twig.
    float3 skylight = mix(float3(1.65, 1.61, 1.38), float3(.68, .77, .79), sheltered);
    if (!leaf)
      skylight = mix(float3(1.54), float3(.84, .87, .91), sheltered);
    float3 scatter = ambient * skylight;
    if (leaf) {
      float facing = dot(n, dir) > 0. ? -1. : 1.;
      float incidence = dot(n, f.light.xyz) * facing;
      float thin = (1. - f.exposure.z) * (oak ? .86 : .63);
      float back = saturate(-incidence);
      float radiance = pow(saturate(dot(dir, f.light.xyz)), 5.);
      float3 transmitted = thin * (.63 * back + radiance * (.39 + .65 * back)) * float3(1.57, 1.26, .54);
      float3 bounce = (ambient + .21 * f.exposure.x) * (1. - sheltered) * thin * float3(.79, .63, .16);
      scatter += direct * (.17 + .79 * saturate(incidence) + transmitted) + bounce;
    } else
      scatter += direct * bright;
    light = mix(light, scatter, local);
  }
  float3 result = c * light * (.63 + .55 * aux.r);
  if (kind == 2 || kind == 5) {
    float wet = moisture(p, n, f);
    float river = route.sample(lin, p.xz / size).r;
    float elevation = dem.sample(lin, p.xz / size).r * 4095.9375;
    float above = p.y - elevation + river * 1.26;
    float contact = smoothstep(.0, kind == 2 ? .104 : .39, above);
    float patch = noise2(p.xz * 1.74 + p.y * float2(1., -.34));
    float green = smoothstep(.56, .87, patch + .15 * max(0., n.y) - .25 * contact) * (1. - f.exposure.z);
    float relief = noise2(p.xz * 4.87 + p.y * float2(.6, 1.3));
    result *= mix(float3(.47, .44, .39), float3(1.), contact) * (.76 + .49 * relief);
    result = mix(result, result * float3(.48, .74, .23), green * .84);
    if (river > .025) {
      float surface = elevation - .49;
      float salt = p.y - surface + noise2(p.xz * 3.6) * .073;
      float damp = 1. - smoothstep(.11, .59 + wet * .65, salt);
      wet = max(wet, damp * smoothstep(.025, .28, river));
    }
    result = wetRock(result, p, n, wet, sun * shade, 1., f, sky);
  }
  if (kind == 0 || kind == 4) {
    result *= mix(float3(.73, .72, .79), float3(.46, .51, .55), smoothstep(125., 1070., d));
    result *= .67 + .52 * in.color.w;
    if (d > 700.) {
      float3 background = ortho.sample(tex, p.xz / size).rgb;
      float3 canopyLight = float3(.255, .339, .41) * f.exposure.x + .46 * f.sun.rgb * sun;
      result =
          mix(result, background * canopyLight * float3(.56, .63, .64), smoothstep(700., 4050., d) * .85);
    }
  }
  return half4(half3(fogged(result, p, f, mix(1., .82, smoothstep(350., 1950., d)))), 1);
}
fragment half4 waterFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                             texture2d<float> rock [[texture(7)]], texture2d<float> sky [[texture(13)]],
                             texture2d<float> reflection [[texture(17)]],
                             texture2d<float> reliefGI [[texture(34)]],
                             texture2d<float> ridges [[texture(36)]], depth2d<float> sm [[texture(16)]]) {
  if (in.color.x < .32 || in.color.w < 0.)
    discard_fragment();
  float3 p = in.world;
  float t = f.eye.w;
  float2 uv = p.xz;
  float2 rip = rock.sample(tile, uv * float2(.14, .24) + float2(.019, -.016) * t).rg;
  rip += rock.sample(tile, uv * float2(.53, 1.1) + float2(-.042, .07) * t).gr;
  float wave = .55 * sin(3.41 * p.x + 4.3 * p.z + t * 2.) + .38 * cos(7. * p.x + 4.7 * p.z - t * 1.76);
  float2 g = (rip - .46) * .024 + float2(.003, .012) * wave;
  float contact = 0;
  float gust = gustAt(uv, f, .32);
  g *= .64 + .81 * gust;
  g += .009 * f.flow.xy * sin(dot(uv, float2(4.8, 1.3)) + t * 3.5) * gust;
  // Contact rings are physical, so they also appear with the sound muted.
  float bubbles = 0.;
  if (distance(uv, f.visitor.xy) < 25.) {
    for (uint j = 0; j < 12; j++) {
      float4 c = f.contacts[j];
      if (c.w <= 0. || c.z > 1.74)
        continue;
      float2 radial = uv - c.xy;
      float reach = length(radial);
      float s = reach - (.06 + c.z * (1.57 - .28 * c.z));
      float amp = c.w * (1. - smoothstep(.03, 1.73, c.z)) * exp(-23. * s * s);
      g += radial / max(reach, .02) * amp * .094 * sin(s * 33.);
      contact += amp * (.42 + .52 * sin(s * 33.));
      bubbles += amp * .32 * (1. - smoothstep(.12, .61, c.z));
    }
  }
  float3 v = p - f.eye.xyz;
  float d = length(v);
  v /= d;
  float3 r = reflect(v, normalize(float3(g.x, 1., g.y)));
  float3 env = environment(r, f, sky) * mix(.8, .36, f.exposure.y);
  if (f.anchor.w > .5) {
    float3 mirror = float3(p.x - f.eye.x, 2. * f.params.y - p.y - f.eye.y, p.z - f.eye.z);
    float2 c = .5 + .5 * float2(dot(mirror, f.right.xyz) * f.right.w, -dot(mirror, f.up.xyz) * f.up.w) /
                        max(.001, dot(mirror, f.forward.xyz));
    c = .5 + (c - .5) * .86;
    c += g * float2(.26, .48);
    float2 edge = min(c, 1. - c);
    env = mix(env, reflection.sample(lin, c).rgb, smoothstep(0., .05, min(edge.x, edge.y)));
  }
  float3 n = normalize(cross(dfdx(p), dfdy(p)));
  float shallow = 1. - smoothstep(.4, .92, in.color.x);
  float sun = visibility(p, float3(0, 1, 0), f, sm) * sunlightAt(p, f, reliefGI, ridges);
  float3 bed = mix(float3(.012, .038, .032), rock.sample(tile, uv * .43 + g * .34).rgb * .76, shallow) *
               (.57 + sun * .52);
  float fresnel = .044 + .91 * pow(1. - abs(v.y), 4.15);
  float3 c = mix(bed, env, saturate(fresnel + contact * .19)) +
             sun * f.sun.rgb * pow(saturate(dot(f.light.xyz, r)), 720.);
  float rapid = smoothstep(.008, .43, 1. - abs(n.y)) * smoothstep(.61, .87, in.color.x);
  float torrent = 1. - smoothstep(61., 113., length(p.xz - float2(18163., 10632.)));
  c = mix(c, float3(.28, .335, .372) * (.33 + 1.61 * rip.r), rapid);
  if (torrent > .001) {
    // Advect foam along the westward current. Standing waves stay anchored
    // in the riverbed while bubbles travel over their crests.
    float2 q = p.xz - float2(18155., 10632.);
    float2 channel = float2(.975 * q.x - .222 * q.y, .222 * q.x + .975 * q.y);
    float2 eddy = float2(noise2(channel * .41), noise2(channel * .63 + 54.)) - .5;
    float2 flow = channel + float2(2.88 * t, 0.) + eddy * float2(.95, 1.33);
    float swell = noise2(flow * float2(.45, .83));
    float crest = noise2(flow * float2(1.53, 2.17) - float2(t * .65, 0.) + swell);
    float curl = noise2(flow * float2(4., 7.) + float2(crest, swell) * 1.43);
    float fleck = noise2(flow * float2(13., 17.) + 1.9 * curl);
    float bank = 1. - smoothstep(.53, .98, in.color.x);
    float surface = .36 * swell + .29 * crest + .22 * curl + .13 * fleck;
    float foam = smoothstep(.415, .735, surface + .24 * eddy.x + .11 * rapid);
    float3 white = float3(.72, .761, .775) * (.27 + .60 * fleck + .31 * crest);
    float3 depth = mix(float3(.026, .05, .045), bed, .16 + bank * .65);
    float3 current = depth * (.48 + .87 * swell) +
                     mix(env, float3(luma(env)), .67) * (.032 + .23 * curl * curl + .14 * crest);
    float3 rush = mix(current, white, foam) * (.54 + .46 * sun) * mix(1., .56, f.exposure.y);
    c = mix(c, rush, torrent);
  }
  float2 impact = p.xz - f.pool.xz;
  float reach = length(impact);
  if (reach < f.pool.w * 1.56) {
    float splash =
        (1. - smoothstep(.15, 1.54, reach / f.pool.w)) * (1. - smoothstep(4., 11., abs(p.y - f.pool.y)));
    float eddy = noise2(impact * 2.1 + sin(impact.yx * 2. + t * 2.) * .38 - t * .93);
    float ring = .5 + .5 * sin(reach * 4.8 - t * 5.3 + 2.44 * eddy);
    bubbles += splash * (.35 + .62 * eddy + .21 * ring);
  }
  c = mix(c, float3(.68, .815, .842) * (.84 + .53 * rip.r), saturate(bubbles));
  return half4(half3(fogged(c, p, f)), half(smoothstep(.415, .575, in.color.x)));
}
struct Stream {
  float4 pos, uv;
};
vertex Out streamVertex(uint id [[vertex_id]], constant Frame &f [[buffer(0)]],
                        device const Stream *vertices [[buffer(1)]]) {
  Stream b = vertices[id];
  float3 p = b.pos.xyz;
  float gust = gustAt(p.xz, f, b.uv.y * .72);
  float k = b.uv.y, layer = b.uv.z;
  float flight = sqrt(k) * b.uv.w - f.eye.w;
  float curl = noise2(float2(b.uv.x * 13. + layer, flight * 1.58)) - .5;
  p.xz += f.flow.xy * k * gust * (1.16 + .75 * layer);
  p.xz += float2(curl, -curl) * k * (.42 + .29 * layer);
  return {project(p, f), p, float3(0, 1, 0), float4(layer, b.uv.w, 0, 1), b.uv.xy, clipPlane(p, f)};
}
fragment half4 streamFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                              texture2d<float> s [[texture(4)]]) {
  float k = in.uv.y, layer = in.color.x;
  float fall = sqrt(k + .0001);
  float phase = fall * in.color.y - f.eye.w + layer * .712;
  // Fixed grooves at the lip feed faster moving ropes and detached tufts.
  float across = in.uv.x - .5;
  float boil = noise2(float2(across * 15. + layer, phase * 3.75));
  float turbulence = noise2(float2(across * 64., phase * 10.4 + 1.9 * boil));
  float eddy = noise2(float2(across * 41. + 1.71 * boil, phase * 22. + turbulence));
  float x =
      across + (.008 + .059 * k) * (boil - .5) + .021 * fall * (turbulence - .5) + .007 * k * (eddy - .5);
  float grooves = noise2(float2(x * 19. + .2, 7.18 + .23 * layer));
  float sheet = noise2(float2(x * 36. + .84 * boil, phase * 4.65));
  float ropes = noise2(float2(x * 127. + .59 * sheet, phase * 11.8));
  float fibers = noise2(float2(x * 415. + .91 * ropes, phase * 38.));
  float flakes = s.sample(tile, float2(x * 2.1, phase * .45 + sheet * .015)).g;
  float billow = noise2(float2(15. * across + 1.18 * sheet, phase * 7.7 + .86 * boil));
  float density = .38 * grooves + .22 * sheet + .17 * ropes + .12 * eddy + .11 * billow;
  float span = abs(x - .042 * (grooves - .5) + .025 * billow);
  float edge = 1. - smoothstep(.205, .335 + .069 * k, span + (.5 - density) * .144);
  float air = smoothstep(.013, .42, k);
  float broken = smoothstep(.23 + .081 * air, .615, density + .145 * (fibers - .5));
  float opacity = edge * mix(.18, .975, broken);
  float plume = smoothstep(.21, .74, k) * (1. - smoothstep(.18, .49, span));
  float froth = smoothstep(.32, .69, .32 * sheet + .33 * eddy + .35 * billow);
  if (layer > .5)
    opacity *= (.16 + .73 * air) * smoothstep(.34, .72, .53 * sheet + .47 * turbulence);
  opacity = saturate(opacity + plume * .236 * froth) * (1. - smoothstep(.91, 1., k));
  float shade = .11 + .26 * sheet + .34 * ropes + .26 * fibers + .23 * flakes + .5 * billow + .16 * eddy;
  float3 c = mix(float3(.143, .205, .224), float3(.86, .9, .92), .17 + .71 * broken) * shade;
  c *= (.635 + .215 * air) * (.49 + .43 * f.exposure.x) * (1. - .38 * f.exposure.y);
  c *= mix(float3(1.), float3(.24, .34, .54), f.sun.w);
  return half4(half3(fogged(c, in.world, f)), half(saturate(opacity)));
}
constexpr sampler nearPixel(coord::normalized, address::clamp_to_edge, filter::nearest);
float3 reconstruct(float2 uv, float2 focus, depth2d<float> depth) {
  float raw = depth.sample(nearPixel, uv);
  float z = .14 / max(.00001, raw);
  return float3((uv - .5) * focus, 1.) * z;
}
// Reconstruct the local surface in view space. Take the depth derivative on
// the continuous side of each edge, so open sky cannot shadow a foreground rim.
fragment half2 horizonFragment(Screen in [[stage_in]], constant Frame &f [[buffer(0)]],
                               depth2d<float> depth [[texture(19)]]) {
  float2 px = 1. / float2(depth.get_width(), depth.get_height());
  float2 uv = (floor(in.uv / px) + .5) * px;
  float2 focus = 2. / float2(f.right.w, f.up.w);
  float3 p = reconstruct(uv, focus, depth);
  if (p.z > 110.)
    return half2(0., half(p.z));
  float2 u = float2(px.x, 0.), v = float2(0., px.y);
  float3 dx = reconstruct(uv + u, focus, depth) - p, nx = p - reconstruct(uv - u, focus, depth);
  float3 dy = reconstruct(uv + v, focus, depth) - p, ny = p - reconstruct(uv - v, focus, depth);
  float3 normal = cross(abs(dy.z) < abs(ny.z) ? dy : ny, abs(dx.z) < abs(nx.z) ? dx : nx);
  normal *= rsqrt(max(1.e-20, dot(normal, normal)));
  float radius = clamp(.49 + .034 * p.z, .49, 1.72);
  float screenR = clamp(radius / (px.y * focus.y * p.z), 6., 76.);
  float spin = 6.283 * fract(52.982 * fract(dot(in.position.xy, float2(.06711056, .00583715))));
  float2 axis = float2(cos(spin), sin(spin));
  float total = 0.;
  for (int i = 0; i < 16; i++) {
    float r = (float(i) + .75) / 16.;
    float2 q = uv + round(axis * (2.2 + r * r * screenR)) * px;
    float3 delta = reconstruct(q, focus, depth) - p;
    float d2 = max(.000001, dot(delta, delta));
    float weight = saturate(1. - d2 / (radius * radius));
    total += max(0., dot(delta, normal) * rsqrt(d2) - .088) * weight;
    axis = float2(-.737369 * axis.x - .67549 * axis.y, .67549 * axis.x - .737369 * axis.y);
  }
  float occ = min(.69, total * .126) * (1. - smoothstep(58., 110., p.z));
  return half2(half(occ), half(p.z));
}
// Integrate only light passing between the crowns, clipped at the first
// visible surface. A quarter-resolution pass keeps the forest affordable.
fragment half4 shaftFragment(Screen in [[stage_in]], constant Frame &f [[buffer(0)]],
                             texture2d<float> ridges [[texture(36)]],
                             texture2d<float> reliefGI [[texture(34)]], depth2d<float> sm [[texture(16)]],
                             texture2d<float> frame [[texture(18)]], depth2d<float> depth [[texture(19)]],
                             texture2d<float> canopy [[texture(24)]]) {
  float2 h = 1. / float2(frame.get_width(), frame.get_height());
  float2 g = float2(h.x, -h.y);
  float3 bright = .25 * (frame.sample(lin, in.uv + h).rgb + frame.sample(lin, in.uv - h).rgb +
                         frame.sample(lin, in.uv + g).rgb + frame.sample(lin, in.uv - g).rgb);
  bright *= smoothstep(.48, 1.72, luma(bright));
  float2 clip = (in.uv - .5) * float2(2., -2.);
  float3 ray = f.forward.xyz + f.right.xyz * clip.x / f.right.w + f.up.xyz * clip.y / f.up.w;
  float total = length(ray) * .14 / max(.00001, depth.sample(lin, in.uv));
  float range = min(66., total);
  ray = normalize(ray);
  float distant = valleyAir(ray, total, f, ridges);
  float m = saturate(dot(ray, f.light.xyz));
  if (range < 1. || m < .12 || f.exposure.z > .5)
    return half4(distant, half3(bright));
  float3 start = shadowCoord(f.eye.xyz, f);
  float3 extent = shadowCoord(f.eye.xyz + ray * range, f) - start;
  constexpr sampler pc(coord::normalized, address::clamp_to_edge, filter::linear, compare_func::less_equal);
  float flux = 0.;
  float jitter = fract(52.982 * fract(dot(in.position.xy, float2(.06711056, .00583715))));
  for (int i = 0; i < 18; i++) {
    float t = (float(i) + jitter) / 18.;
    float3 tc = start + extent * t;
    float2 p = f.eye.xz + ray.xz * (range * t);
    float crown = canopy.sample(lin, .5 + (p - f.anchor.xz) / 512.).r;
    float energy =
        sunlightAt(f.eye.xyz + ray * (range * t), f, reliefGI, ridges) * smoothstep(.007, .21, crown);
    float light = sm.sample_compare(pc, tc.xy * float2(.5, -.5) + .5, tc.z + .4998);
    flux += light * energy * (1. - .58 * t);
  }
  return half4(half(distant + flux * (range / 18.) * .0065 * (.15 + .85 * m * m) * smoothstep(.12, .68, m)),
               half3(bright));
}
#include "Optics.metal"
fragment half4 finish(Screen in [[stage_in]], constant Frame &f [[buffer(0)]],
                      texture2d<float> frame [[texture(18)]], depth2d<float> depth [[texture(19)]],
                      texture2d<float> rays [[texture(20)]], texture2d<float> contact [[texture(21)]]) {
  float2 uv = in.uv;
  float2 px = 1. / float2(frame.get_width(), frame.get_height());
  float3 c = frame.sample(lin, uv).rgb;
  float z0 = .14 / max(.00001, depth.sample(lin, uv));
  float occlusion = 0.;
  if (z0 < 110.) {
    float weight = .12;
    float2 unit = 1. / float2(contact.get_width(), contact.get_height());
    float2 center = floor(uv / unit) + .5;
    for (int y = -1; y <= 1; ++y)
      for (int x = -1; x <= 1; ++x) {
        float2 tap = center + float2(x, y);
        float2 ao = contact.sample(nearPixel, tap * unit).rg;
        float2 offset = tap - uv / unit;
        float w = max(0., 1. - .32 * dot(offset, offset)) / (1. + abs(ao.y - z0) * 22. / (1. + z0 * .12));
        occlusion += w * ao.x;
        weight += w;
      }
    occlusion /= weight;
  }
  float3 local = frame.sample(lin, uv + float2(px.x, 0)).rgb + frame.sample(lin, uv - float2(px.x, 0)).rgb +
                 frame.sample(lin, uv + float2(0, px.y)).rgb + frame.sample(lin, uv - float2(0, px.y)).rgb;
  // Relative contrast catches thin moving needles in shade as well as in
  // sunlight. Keep sharpening on low-contrast surfaces such as bark.
  float3 mean = .25 * local;
  float edge = abs(luma(c) - luma(mean)) / (.037 + luma(c) + luma(mean));
  float blend = smoothstep(.082, .395, edge);
  c = max(float3(0.), mix(c + (c - mean) * .105, mix(c, mean, .52), blend));
  float defocus = 0.;
  c = refocus(c, uv, px, z0, f, frame, depth, defocus);
  c *= 1. - occlusion * (1. - .92 * defocus) * float3(.98, .954, .927);
  float shaft = rays.sample(lin, uv).r;
  if (shaft > .00001) {
    float2 blur = px * 3.5;
    shaft = .32 * shaft + .17 * (rays.sample(lin, uv + blur).r + rays.sample(lin, uv - blur).r +
                                 rays.sample(lin, uv + float2(blur.x, -blur.y)).r +
                                 rays.sample(lin, uv + float2(-blur.x, blur.y)).r);
    c += f.sun.rgb * shaft * smoothstep(.62, 3., z0);
  }
  // A small amount of HDR spill around sunlit openings, before the film curve.
  float3 spill = 0.;
  float2 axis = float2(.92, .39);
  for (int j = 0; j < 12; j++) {
    float2 delta = axis * (.0023 + .00121 * j) * float2(px.x / px.y, 1.);
    spill += rays.sample(lin, uv + delta).gba;
    axis = float2(-.737369 * axis.x - .67549 * axis.y, .67549 * axis.x - .737369 * axis.y);
  }
  c += min(spill / 12., float3(1.35)) * float3(.069, .064, .057);
  c *= 1.089 - .44 * dot(uv - .5, uv - .5);
  float3 toned = c * (1.63 * c + .246) / (c * (1.52 * c + .89) + .228);
  toned = pow(max(float3(0.), toned), float3(1.04, 1.025, 1.012));
  toned = mix(float3(luma(toned)), toned, .976);
  return half4(half3(saturate(toned)), 1);
}
struct Detail {
  float4 pos, normal, material;
};
#include "Groom.metal"
vertex Out detailVertex(uint id [[vertex_id]], constant Frame &f [[buffer(0)]],
                        device const Detail *v [[buffer(1)]]) {
  Detail ob = v[id];
  float3 p = ob.pos.xyz, n = ob.normal.xyz;
  if (f.params.z < 0.) {
    float a = f.params.y * .21;
    float2x2 rot = float2x2(cos(a), -sin(a), sin(a), cos(a));
    p.xz = rot * (p.xz - float2(0, .74)) + float2(0, .74);
    n.xz = rot * n.xz;
    if (ob.material.w >= 20.) {
      float a = f.params.w / .355;
      float2x2 turn = float2x2(cos(a), sin(a), -sin(a), cos(a));
      float2 hub = float2(-1.155, .947);
      p.x = ob.pos.x;
      p.yz = hub + turn * (ob.pos.yz - hub);
      p.xz = rot * (p.xz - float2(0, .74)) + float2(0, .74);
      n.yz = turn * ob.normal.yz;
      n.x = ob.normal.x;
      n.xz = rot * n.xz;
    }
    p.y += .004 * sin(f.params.w * 3.8);
    float3 dir = normalize(float3(f.forward.x, 0, f.forward.z));
    float3 side = normalize(cross(dir, float3(0, 1, 0)));
    float3 up = float3(0, 1, 0);
    float tilt = asin(f.forward.y) * .58;
    float3 front = dir * cos(tilt) + up * sin(tilt);
    up = normalize(cross(side, front));
    p = f.eye.xyz + side * p.x + up * p.y + front * p.z;
    n = side * n.x + up * n.y + front * n.z;
    if (ob.material.w == 0. && ob.material.r > .5 && ob.pos.y > -.224 && ob.pos.x < -.124 && ob.pos.x > -.2) {
      float3 bell = normalize(ob.pos.xyz - float3(-.161, -.224, .758));
      bell.xz = rot * bell.xz;
      n = side * bell.x + up * bell.y + front * bell.z;
    }
  }
  float2 uv = ob.material.w >= 12. && ob.material.w < 15. ? float2(ob.pos.w, ob.normal.w) : ob.pos.xy;
  return {project(p, f), p, n, ob.material, uv, clipPlane(p, f)};
}
fragment void detailDepth() {
}
fragment half4 detailFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                              depth2d<float> hairShadow [[texture(39)]],
                              depth2d<float> skyDepth [[texture(41)]], texture3d<float> upper [[texture(32)]],
                              texture3d<float> lower [[texture(33)]],
                              texture2d<float> reliefGI [[texture(34)]],
                              texture2d<float> ridges [[texture(36)]], texture2d<float> cliff [[texture(6)]],
                              texture2d<float> boards [[texture(29)]], texture2d<float> baked [[texture(3)]],
                              texture2d<float> rock [[texture(7)]], depth2d<float> sm [[texture(16)]],
                              texture2d<float> sky [[texture(13)]], texture2d<float> fir [[texture(10)]]) {
  float3 p = in.world, view = normalize(f.eye.xyz - p), n = normalize(in.n);
  if (dot(n, view) < 0.)
    n = -n;
  float2 uv = abs(n.y) > .65 ? p.xz : float2(abs(n.x) > .68 ? p.z : p.x, -p.y);
  int material = int(in.color.w + .5);
  if (material >= 20)
    material -= 20;
  float3 col = in.color.xyz;
  float dusk = f.exposure.y;
  float sun = sunlightAt(p, f, reliefGI, ridges);
  float shade = visibility(p, n, f, sm) * sun;
  float ndl = saturate(dot(n, f.light.xyz));
  float sheen = pow(saturate(dot(n, normalize(view + f.light.xyz))), 25.);
  float3 emission = 0;
#include "Coat.metal"
  if (material == 1 || material == 8) {
    // Irregular boards with a bevel on the lower edge and a dark lap seam.
    float course = uv.y * 5.6;
    float variation = hash2(float2(floor(course), floor((p.z + p.x) * .022)));
    float band = fract(course);
    float3 grain = boards.sample(tile, uv * float2(.29, .54) + float2(variation, .0)).rgb;
    float dry = noise2(uv * float2(.53, 2.6));
    col *= mix(grain, float3(luma(grain)), dry * .49) * (1.06 + .61 * variation);
    if (material == 8) {
      float seam = smoothstep(.018, .081, band) * (1. - smoothstep(.95, 1., band));
      float edge = smoothstep(.79, .92, band) * (1. - smoothstep(.92, 1., band));
      col *= mix(1., .36 + .64 * seam + .27 * edge, 1. - smoothstep(.22, .87, fwidth(course)));
      col *= .83 + .4 * dry;
    }
  } else if (material == 9) {
    float2 unit = p.zx * float2(5., 4.5);
    unit.x += hash2(float2(floor(unit.y), 0.)) * 3.3;
    float2 tileId = floor(unit), st = fract(unit);
    float3 board = boards.sample(tile, p.xz * .61).rgb;
    float seam = smoothstep(.015, .076, st.x) * smoothstep(.02, .105, st.y);
    col *= (.71 + .58 * hash2(tileId)) * (.43 + .57 * seam) * (.62 + 2.45 * luma(board));
  } else if (material == 2) {
    float ripple = gustAt(p.xz, f) * sin(f.eye.w * 2.7 + uv.x * 6. + p.y * 2.9);
    float2 cloth = abs(n.y) > .66 ? p.zx : uv;
    float fold = noise2(cloth * float2(11., 1.12) + ripple * .39 + noise2(cloth * 2.7) * .57);
    float tension = sin(cloth.x * 23. + cloth.y * 1.8 + fold * 5. + ripple * .49);
    float seam = 1. - smoothstep(.007, .032, abs(fract(cloth.x * 1.37) - .5));
    float wear = noise2(cloth * float2(2.8, .84));
    col *= .41 + .34 * fold + .24 * wear + .1 * tension - .16 * seam;
    col *= .92 + .15 * noise2(cloth * 42.);
    emission += dusk * col * float3(.187, .065, .014);
  } else if (material == 3) {
    float room = in.color.z;
    float2 local = float2(uv.x, -uv.y) - in.color.xy;
    float2 glance = float2(abs(n.x) > .68 ? view.z : view.x, view.y) / max(.24, dot(n, view));
    float2 linen = local - glance * .083;
    float crease = .67 + .27 * sin(linen.x * 52. + linen.y * .82) + .06 * cos(linen.x * 94.);
    float gap = .09 + .38 * room + .05 * sin(linen.y * 3.5);
    float closed = smoothstep(gap - .01, gap + .02, abs(linen.x + .084));
    float2 space = local - glance * .52;
    float lamp = exp(-dot(space - float2(.33, -.145), space - float2(.33, -.145)) * 3.);
    float blind = smoothstep(.31, .335, linen.y + room * .154);
    float warmth = mix(.042 + .68 * lamp, crease * (.42 + .48 * lamp), closed) * (1. - .73 * blind);
    float3 glow = mix(float3(1., .328, .074), float3(1., .592, .213), room);
    float3 inside = glow * warmth * (.036 + dusk * (.29 + .95 * room));
    inside += (1. - dusk) * closed * crease * float3(.072, .062, .053);
    // Reflect layers of the surrounding forest through the glazing.
    float3 r = reflect(-view, n);
    float3 glass = environment(r, f, sky);
    float az = atan2(r.x, -r.z);
    float2 trees = float2(fract(az * 2.86479), clamp(.48 - r.y * 1.22, 0., 1.));
    float4 pine = fir.sample(tex, trees);
    float4 grove = fir.sample(tex, float2(fract(az * 4.77465 + .29), clamp(.59 - r.y * 1.9, 0., 1.)));
    float mask = saturate(pine.a * 1.35 + grove.a * .71 + smoothstep(.04, .28, -r.y));
    glass = mix(glass, pine.rgb * .47 + float3(.028, .043, .034), mask);
    glass *= .42 + .58 * smoothstep(-.6, .085, local.y);
    float fresnel = .083 + .48 * pow(saturate(1. - dot(view, n)), 4.);
    emission = mix(inside, glass * (1. - .57 * dusk), fresnel);
    col = float3(.006, .01, .01);
  } else if (material == 11 || material == 7) {
    float3 granite = graniteFace(p, n, rock, cliff);
    float3 flakes = cliff.sample(tile, uv * .735).rgb;
    float3 gravel = rock.sample(tile, uv * 1.348).rgb;
    float grit = luma(flakes) * 1.45 + luma(gravel);
    float strata = noise2(uv * float2(1.42, 3.51) + noise2(uv * 12.));
    col *= granite * (material == 7 ? .89 : .84);
    col *= .46 + 1.47 * grit + .28 * strata;
    if (material == 7) {
      float worn = smoothstep(.05, .95, strata);
      col = mix(col, gravel * .86, .16 + .29 * worn);
      col *= mix(float3(.94, 1., 1.06), float3(.76, .66, .57), smoothstep(.67, .93, noise2(uv * 4.72)));
    }
    float2 chisel = cliff.sample(tile, uv * .372).rg - cliff.sample(tile, uv * .372 + float2(.002, .003)).rg;
    float3 chipped = normalize(n + float3(chisel.x, chisel.y, -chisel.x) * 1.28);
    ndl = saturate(dot(chipped, f.light.xyz));
  } else if (material == 4)
    col *= rock.sample(tile, uv * .572).rgb;
  else if (material == 5)
    emission = float3(1., .46, .105) * dusk * 4.;
  else if (material == 0) {
    // Curved polished metal catches bright sky above and dark trail below.
    float3 r = reflect(-view, n);
    float edge = pow(1. - saturate(dot(n, view)), 5.);
    float3 reflected = environment(r, f, sky);
    float h = dot(r, f.light.xyz);
    float grazing = pow(saturate(h), 151.);
    float3 floorColor = float3(.088, .057, .029);
    float3 env = mix(floorColor, reflected, smoothstep(.04, .68, r.y));
    float mask = smoothstep(-.17, .15, r.y) * (1. - smoothstep(.26, .78, r.y));
    float4 tree = fir.sample(tex, float2(fract(atan2(r.x, r.z) * 3.8), saturate(.87 - r.y * 1.66)));
    env = mix(env, tree.rgb * .53, mask * tree.a * .82);
    float3 base = mix(col, float3(1.), edge * .58);
    emission =
        base * (env * (.37 + .82 * saturate(r.y)) + .043 + f.sun.rgb * (.21 * sheen + grazing * 4.6) * shade);
    col *= .29;
  } else
    col *= .79 + .3 * noise2(uv * 800.);
  if (f.params.z >= 0)
    col = mix(col, float3(.74, .8, .85), smoothstep(.53, .92, n.y) * f.exposure.z);
  float3 ambient = float3(.344, .401, .472) * (.71 + .27 * n.y) * f.exposure.x;
  float3 c = col * (f.sun.rgb * shade * ndl + indirectAt(p, n, ambient, f, upper, lower)) + emission;
  if (material == 7 || material == 11)
    c = wetRock(c, p, n, moisture(p, n, f), shade, .81, f, sky);
  return half4(half3(fogged(c, p, f)), 1);
}

// Billowing spray rises from the foot of each fall and drifts downstream.
// Droplets use the same world-space clock regardless of camera motion.
vertex Out mistVertex(uint id [[vertex_id]], uint idx [[instance_id]], constant Frame &f [[buffer(0)]],
                      constant float4 &pool [[buffer(1)]]) {
  float2 uv = corners[id];
  float a = hash2(float2(idx, 13)), b = hash2(float2(idx, 42)), h = hash2(float2(idx, 94));
  bool fine = idx >= 104;
  // Keep the dense plume close to the impact. Only the finer, thinner
  // clouds are carried downstream far enough to drift across the trail.
  bool burst = idx < 66;
  float life = fract(h + f.eye.w * (fine ? .52 + b * .24 : burst ? .32 + a * .18 : .104 + a * .12));
  float radius = pool.w;
  float3 p = pool.xyz;
  if (burst) {
    p.x += radius * ((a - .54) * .53 - life * .47);
    p.y += radius * life * (1. - .61 * life) * (.68 + a * .80);
    p.z += radius * (b - .5) * (1.48 + life * .56);
  } else {
    p.x += radius * ((a - .74) * 1.3 - life * (.6 + b));
    p.y += radius * (fine ? 1.4 * life * (1. - life) : life * (.49 + a * .42));
    p.z += radius * (b - .5) * (1.28 + life * .87);
  }
  float gust = gustAt(pool.xz, f, life * .86);
  p.xz += f.flow.xy * life * radius * (.15 + gust * .54) * f.flow.z * (burst ? .35 : 1.);
  float r = fine ? .008 + .034 * a : radius * (.242 + .43 * life) * (.64 + b * .63);
  if (burst)
    r *= .64;
  float fade = smoothstep(.0, .19, life) * (1. - smoothstep(.42, 1., life));
  fade *= burst ? 1.95 : 1.;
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
  float3 c = mix(float3(.66, .744, .768), float3(.97, .73, .57), f.exposure.y);
  c *= mix(float3(1.), float3(.13, .24, .49), f.sun.w);
  float alpha = weight * weight * in.color.x;
  if (in.color.w > .5)
    return half4(half3(c), half(alpha * .78));
  float2 drift = in.uv * 5. + in.color.yz * 33. + float2(.16, .43) * f.eye.w;
  float curl = noise2(drift * 1.45 + .27 * f.eye.w);
  float cloud = .045 + .58 * noise2(drift + curl) + .39 * noise2(drift * 3.04 + 1.41 * curl);
  c *= .75 + .48 * cloud;
  // Scattered sunlight resolves into a faint band against the mist.
  float3 d = normalize(in.world - f.eye.xyz);
  float cosine = dot(d, -f.light.xyz);
  float3 delta = (cosine - float3(.740, .754, .767)) * 88.;
  float3 rainbow = exp(-delta * delta) * (1. - f.exposure.z) * (1. - f.exposure.y);
  c += rainbow * .52;
  return half4(half3(fogged(c, in.world, f)),
               half(alpha * cloud * mix(.084, .158, smoothstep(16., 80., distance(in.world, f.eye.xyz)))));
}

// Sparse, airborne spray near the visitor. Wrap a world-space volume at its
// invisible far edges so walking and turning give droplets natural parallax.
vertex Out sprayVertex(uint id [[vertex_id]], uint idx [[instance_id]], constant Frame &f [[buffer(0)]]) {
  float a = hash2(float2(idx, 103)), b = hash2(float2(idx, 33)), c = hash2(float2(idx, 81));
  float2 uv = corners[id];
  float3 vel = float3(-3.6 - a * 2.9, -.63 - b * 2.75, -1.26 - a * .71);
  float3 span = float3(15., 11., 15.);
  float3 center = f.eye.xyz - f.pool.xyz;
  float3 drift =
      vel * f.eye.w + float3(sin(f.eye.w * 1.81 + b * 28.), 0., cos(f.eye.w * 1.29 + c * 35.)) * .42;
  float3 delta = (fract(float3(a, b, c) + (drift - center) / span) - .5) * span;
  float3 p = f.eye.xyz + delta;
  float d = length(delta);
  float fade =
      smoothstep(.30, .85, d) * (1. - smoothstep(4.4, 7.24, d)) * (1. - smoothstep(4., 5.46, abs(delta.y)));
  float r = (.0017 + .0042 * a * a) * (1. + .046 * d);
  float2 streak = float2(dot(vel, f.right.xyz), dot(vel, f.up.xyz));
  float2 normal = normalize(float2(-streak.y, streak.x) + .0001);
  float2 q = normal * (uv.x - .5) * r * 2. + streak * (uv.y - .5) * (.003 + .007 * b);
  p += q.x * f.right.xyz + q.y * f.up.xyz;
  return {project(p, f), p, float3(0, 1, 0), float4(fade * f.flow.w, a, b, c), uv, 1};
}
fragment half4 sprayFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]]) {
  float2 d = in.uv * 2. - 1.;
  float lobe = saturate(1. - dot(d, d));
  float shine = .55 + .45 * sin(in.color.z * 52. + f.eye.w * 7.3);
  float3 c = mix(float3(.81, .91, 1.), float3(1., .74, .43), f.exposure.y);
  return half4(half3(c * (.91 + .69 * shine)), half(lobe * in.color.x * (.26 + .49 * shine)));
}

struct Bead {
  float4 shape, life;
};
struct Optics {
  float4 position [[position]];
  float2 q, uv;
  float4 bead;
};
vertex Optics beadVertex(uint id [[vertex_id]], uint idx [[instance_id]],
                         device const Bead *drops [[buffer(1)]], constant float &aspect [[buffer(2)]]) {
  Bead b = drops[idx];
  float2 q = 2. * corners[id] - 1.;
  float2 uv = b.shape.xy + q * b.shape.z * float2(1. / aspect, 1.12 + .31 * b.life.w);
  return {float4(uv * float2(2., -2.) + float2(-1., 1.), 0., 1.), q, uv,
          float4(b.shape.z, b.shape.w, b.life.z, aspect)};
}
// Refract only the footprint of a bead. It samples the HDR image directly,
// so defocusing the edges leaves the surrounding landscape sharp.
fragment half4 beadFragment(Optics in [[stage_in]], texture2d<float> frame [[texture(18)]]) {
  float2 q = in.q;
  q.x *= 1. - q.y * .165;
  q += .047 * sin(q.yx * 5. + in.bead.z) + .015 * sin(q * 11. + in.bead.z);
  float r = length(q);
  if (r > .945)
    discard_fragment();
  float edge = smoothstep(.63, .875, r);
  float2 scale = float2(1. / in.bead.w, 1.) * in.bead.x;
  float2 u = in.uv - q * scale * (.46 + 1.37 * edge) + float2(0., .19 * in.bead.x);
  float2 blur = scale * (.082 + .19 * edge);
  float3 c = frame.sample(lin, u).rgb * .3;
  c += .175 * (frame.sample(lin, u + blur).rgb + frame.sample(lin, u - blur).rgb +
               frame.sample(lin, u + float2(-blur.x, blur.y)).rgb +
               frame.sample(lin, u + float2(blur.x, -blur.y)).rgb);
  float hi = exp(-48. * dot(q + float2(.27, .54), q + float2(.27, .54)));
  float glint = exp(-134. * (r - .73) * (r - .73)) * saturate(.44 + q.y);
  c *= 1. - .57 * edge;
  c += float3(.72, .85, .94) * (.06 * glint + .46 * hi);
  c = c * (1.63 * c + .246) / (c * (1.52 * c + .89) + .228);
  return half4(half3(c), half(in.bead.y * (1. - smoothstep(.74, .945, r)) * (.62 + .29 * edge)));
}

// Flakes move in world space and are occluded by trees, roofs and terrain.
vertex Out snowVertex(uint id [[vertex_id]], uint idx [[instance_id]], constant Frame &f [[buffer(0)]]) {
  float a = hash2(float2(idx, 32)), b = hash2(float2(idx, 633)), c = hash2(float2(idx, 522));
  float2 uv = corners[id];
  float3 span = idx < 11000 ? float3(19., 17., 19.) : float3(51., 41., 51.);
  float t = f.eye.w;
  float3 drift = float3(-1.41 - .8 * b, -.77 - 1.22 * c, -.62 - .48 * a) * t;
  drift += float3(sin(a * 31. + t * 1.54), .18 * cos(t * .84 + b * 32.), sin(c * 87. + t * 1.2)) * .37;
  float3 delta = (fract(float3(a, b, c) + (drift - f.eye.xyz) / span) - .5) * span;
  float3 p = f.eye.xyz + delta;
  float gust = gustAt(p.xz, f);
  p.xz += f.flow.xy * (.92 * gust);
  float d = length(p - f.eye.xyz);
  float fade = smoothstep(.36, 1.81, d) * (1. - smoothstep(.33, .49, length(delta / span)));
  float radius = .004 + .009 * a * a + d * .00075;
  p += (f.right.xyz * (uv.x - .5) + f.up.xyz * (uv.y - .5) * 1.31) * radius * 2.;
  return {project(p, f), p, float3(0, 1, 0), float4(fade, a, b, c), uv, 1};
}
fragment half4 snowFragment(Out in [[stage_in]]) {
  float opacity = in.color.x * (1. - smoothstep(.08, .49, length(in.uv - .5)));
  return half4(.88h, .94h, .99h, half(opacity * .87));
}

#include "Scans.metal"
#include "Flora.metal"
