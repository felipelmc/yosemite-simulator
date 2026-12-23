
// Tangents originate in the unsimplified glTF mesh. Material textures are
// bound only after the last foliage draw, reusing the same three slots.
struct ScanVertex {
  float4 position, normal, tangent;
};
vertex Out scanVertex(uint id [[vertex_id]], uint idx [[instance_id]], constant Frame &f [[buffer(0)]],
                      device const Instance *instances [[buffer(1)]],
                      device const ScanVertex *mesh [[buffer(3)]]) {
  Instance ob = instances[idx];
  ScanVertex v = mesh[id];
  float ax = ob.info.x, rise = ob.info.y, h = ob.info.z;
  float3 axis = float3(cos(ax), 0, sin(ax));
  float3x3 rotation = float3x3(axis * cos(rise) + float3(0, sin(rise), 0),
                               float3(0, cos(rise), 0) - axis * sin(rise), float3(-axis.z, 0, axis.x));
  float3 scale = float3(1., h, 1.);
  float3 offset = rotation * (v.position.xyz * scale) * ob.pos.w;
  // Let the outer population settle into the terrain before a cell expires.
  float d = distance(ob.pos.xz, f.visitor.xy);
  float3 p = ob.pos.xyz + offset;
  p.y -= smoothstep(55., 75., d) * 2.25 * ob.pos.w;
  float3 n = rotation * (v.normal.xyz / scale);
  float3 t = rotation * (v.tangent.xyz * scale);
  return {project(p, f),  p, n, float4(t, v.tangent.w * (1. + ob.info.w)), float2(v.position.w, v.normal.w),
          clipPlane(p, f)};
}

fragment half4 scanFragment(Out in [[stage_in]], constant Frame &f [[buffer(0)]],
                            texture3d<float> upper [[texture(32)]], texture3d<float> lower [[texture(33)]],
                            texture2d<float> reliefGI [[texture(34)]],
                            texture2d<float> ridges [[texture(36)]], texture2d<float> albedo [[texture(21)]],
                            texture2d<float> nr [[texture(22)]], texture2d<float> grain [[texture(23)]],
                            texture2d<float> dem [[texture(0)]], texture2d<float> route [[texture(1)]],
                            texture2d<float> baked [[texture(3)]], depth2d<float> sm [[texture(16)]],
                            texture2d<float> sky [[texture(13)]]) {
  float3 p = in.world, view = normalize(f.eye.xyz - p);
  bool wood = abs(in.color.w) > 1.5;
  float3 surface = normalize(in.n);
  float3 tangent = normalize(in.color.xyz - surface * dot(surface, in.color.xyz));
  float3 bitangent = cross(surface, tangent) * sign(in.color.w);
  float3 prop = nr.sample(tex, in.uv).rgb;
  float2 bump = 2. * prop.xy - 1.;
  float3 n =
      normalize(surface * sqrt(max(.035, 1. - dot(bump, bump))) + tangent * bump.x + bitangent * bump.y);
  float3 col = albedo.sample(tex, in.uv).rgb;
  // Retain the scanned lichen and stains. Add the fine granite structure
  // at physical scale, independent of the scale of each boulder.
  if (!wood) {
    col = mix(col, float3(luma(col)), .81) * float3(1.32, 1.36, 1.42);
    float3 w = pow(abs(surface), float3(4.));
    w /= max(.001, w.x + w.y + w.z);
    float3 q = p * 2.22;
    float mineral =
        dot(w, float3(grain.sample(tile, q.zy).r, grain.sample(tile, q.xz).r, grain.sample(tile, q.xy).r));
    col *= .56 + .88 * mineral;
  }
  float2 uv = p.xz / size;
  float3 aux = baked.sample(tex, uv).rgb;
  float river = route.sample(lin, uv).r;
  float terrain = dem.sample(lin, uv).r * 4095.9375;
  float contact = smoothstep(.0, wood ? .19 : .38, p.y - terrain + river * 1.26);
  float wet =
      max(moisture(p, n, f), smoothstep(.025, .28, river) * (1. - smoothstep(.08, .73, p.y - terrain + .49)));
  float snow = f.exposure.z * smoothstep(.36, .87, mix(surface.y, n.y, .38));
  col = mix(col, float3(.74, .8, .85), snow);
  float sun = sunlightAt(p, f, reliefGI, ridges);
  float shade = sun * visibility(p, surface, f, sm);
  float3 ambient =
      mix(float3(.156, .132, .089), float3(.35, .444, .575), saturate(.54 + .46 * n.y)) * f.exposure.x;
  float diffuse = saturate(dot(n, f.light.xyz));
  float roughness = clamp(prop.z - wet * .18, .28, .98);
  float power = 2. / pow(roughness, 4.) - 2.;
  float spec = .004 * (power + 2.) * pow(saturate(dot(n, normalize(f.light.xyz + view))), power);
  float3 c = indirectAt(p, n, ambient, f, upper, lower) * col + f.sun.rgb * shade * diffuse * (col + spec);
  c *= (.63 + .55 * aux.r) * mix(.47, 1., contact);
  c = wetRock(c, p, n, wet, shade, wood ? .24 : 1., f, sky);
  return half4(half3(fogged(c, p, f)), 1);
}
