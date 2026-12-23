// Inside detailFragment. These use the same light probe, atmospheric
// scattering and shadow-map samples as the rest of the meadow.
if (material >= 12 && material <= 14) {
  shade *= animalLight(p, n, f, hairShadow);
  float rim = pow(saturate(1. - dot(n, view)), 3.);
  float3 indirect =
      indirectAt(p, n, float3(.38, .435, .52) * (.78 + .35 * n.y) * f.exposure.x, f, upper, lower);
  indirect *= coatSky(p,n,f,skyDepth);
  float3 lit = f.sun.rgb * shade * (.11 + .89 * ndl) + indirect;
  // Coordinates in metres follow the length and circumference of each
  // body part. A separate 2 m band identifies its surface.
  float band = floor(in.uv.y * .5);
  float2 st = in.uv - float2(0., 2. * band);
  float footprint = length(fwidth(st));
  if (material == 12) {
    if (band == 2.) {
      // The outer surface of the beam is weathered near the coronet and
      // burnished toward the tips. Longitudinal grooves follow the forks.
      float line = noise2(st * float2(57., 810.) + 1.4 * noise2(st * 71.));
      float mottle = noise2(st * float2(26., 145.));
      float detail = 1. - smoothstep(.001, .007, footprint);
      col *= 1. + detail * (.56 * (line - .5) + .59 * (mottle - .5));
      lit += .22 * shade * sheen * f.sun.rgb;
    } else {
      // Coat grows out and back. A low-frequency comb direction breaks
      // the silhouette of the fibre clusters into irregular partings.
      float lengthScale = band == 1. ? 1.31 : band == 3. ? 1.48 : 1.;
      float2 hair = st * lengthScale;
      float undercoat = noise2(hair * 14.7);
      float grain = noise2(hair * float2(43., 71.));
      float2 comb = float2(hair.x, hair.y + .0047 * undercoat + .0018 * grain);
      float coarse = noise2(comb * float2(62., 312.));
      float fiber = noise2(comb * float2(143., 1192.) + 1.2 * coarse);
      float flyaway = noise2(comb * float2(224., 2460.) + 3.7 * grain);
      float macro = 1. - smoothstep(.013, .051, footprint);
      float tufts = 1. - smoothstep(.002, .012, footprint * lengthScale);
      float hairs = 1. - smoothstep(.00052, .0028, footprint * lengthScale);
      float flecks = 1. - smoothstep(.00021, .0013, footprint * lengthScale);
      float variation = macro * (.21 * (undercoat - .5) + .17 * (grain - .5)) + tufts * .39 * (coarse - .5) +
                        hairs * .67 * (fiber - .5) + flecks * .54 * (flyaway - .5);
      col *= max(.18, 1. + variation);
      float silver = smoothstep(.65, .96, fiber) * hairs;
      col += float3(.043, .037, .031) * silver * saturate(8. * col.r);
      emission += coatReflection(view,n,indirect)*(.54+.38*undercoat);
      float transmission = pow(saturate(dot(f.light.xyz, -view)), 3.);
      if (band == 3.)
        emission += float3(.137, .032, .014) * f.sun.rgb * transmission * sun;
      lit += rim * (.13 + .73 * shade * transmission) * f.sun.rgb;
    }
  } else if (material == 13) {
    // Cornea, muzzle and hoof have different roughness. Keep only a small
    // catchlight in the dark iris and break the nose reflection into pores.
    float pupil = 1. - smoothstep(.011, .015, col.r);
    float cell = noise2(st * 351.);
    float pore = .38 + .76 * noise2(st * 597.);
    float bumps = 1. - smoothstep(.00045, .003, footprint);
    col *= 1. + bumps * (1. - pupil) * (.61 * (cell - .5) + .48 * (pore - .76));
    float glint = pow(saturate(dot(n, normalize(view + float3(.32, .84, .25)))), 196.);
    float3 world = environment(reflect(-view, n), f, sky);
    float moist = pow(saturate(dot(n, normalize(view + float3(-.31, .92, .15)))), 19.);
    float lid = smoothstep(.02, .22, reflect(-view, n).y);
    float3 reflected = (.006 + .048 * rim + .051 * lid) * world;
    emission = mix(pore * .21, .84, pupil) *
               (reflected + (1.25 * glint + .032 * moist + .057 * shade * sheen) * f.exposure.x);
  } else {
    float barbs = noise2(st * float2(72., 460.));
    float veins = noise2(st * float2(31., 114.));
    col *= 1. + (1. - smoothstep(.004, .013, footprint)) * (.45 * (barbs - .5) + .24 * (veins - .5));
    emission = float3(.006, .011, .018) * (rim + .42 * sheen) * f.exposure.x;
  }
  return half4(half3(fogged(col * lit + emission, p, f)), 1);
}
