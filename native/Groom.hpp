#pragma once
// Each strand is represented on the CPU by its parent triangle and a sample
// number. Metal evaluates the root, direction, pigment and silhouette against
// the animated surface, once per frame. Hair on the far side can be culled
// except near the contour, where it still contributes to the silhouette.
struct Groom {
  enum Species : unsigned { Deer, BearCoat, Squirrel };
  Texture sunDepth;
  Pipeline fibers;
  Batch hair;
  vector<uint32_t> roots;
  template <class Renderer> void load(Renderer &e) {
    sunDepth = e.target(1024, 1024, zformat);
    fibers = e.pipeline(@"strandVertex", @"strandFragment");
  }
  void scatter(const vector<DetailVertex> &v, size_t start, size_t end, Species species, const Frame &f,
               float zoom) {
    const float far = species == BearCoat ? 14.f : species == Deer ? 9.5f : 3.4f;
    const float density = species == BearCoat ? 42000 : species == Deer ? 49500 : 460000;
    for (size_t i = start; i + 2 < end; i += 3) {
      const auto &a = v[i], &b = v[i + 1], &c = v[i + 2];
      if (a.material.w != 12.f || (a.normal.w >= 4 && a.normal.w < 6))
        continue;
      V3 toEye = f.eye.xyz - a.pos.xyz;
      float d2 = simd_length_squared(toEye);
      float z = -simd_dot(toEye, f.forward.xyz);
      if (d2 > sq(zoom * far) || z < -.19f)
        continue;
      if (fabsf(simd_dot(toEye, f.right.xyz)) > z / f.right.w + .29f ||
          fabsf(simd_dot(toEye, f.up.xyz)) > z / f.up.w + .29f)
        continue;
      float d = sqrtf(d2);
      if (simd_dot(toEye, a.normal.xyz + b.normal.xyz + c.normal.xyz) < -.81f * d)
        continue;
      // Existing flyaways have zero UV area. Don't grow hair on hair.
      float u = b.pos.w - a.pos.w, w = c.pos.w - a.pos.w;
      float t = b.normal.w - a.normal.w, s = c.normal.w - a.normal.w;
      if (fabsf(u * s - w * t) < 1.e-8f || fabsf(s) > 1 || fabsf(t) > 1)
        continue;
      float area = .5f * simd_length(simd_cross(b.pos.xyz - a.pos.xyz, c.pos.xyz - a.pos.xyz));
      if (area < (species == Squirrel ? 1.e-6f : 4.e-6f))
        continue;
      float lod = smooth(far, far * .19f, d / zoom);
      int n = std::min(1023, int(area * density * lod + hash(i / 3, 49)));
      if (i / 3 > 0xfffff)
        break;
      // The high two bits select the groom, followed by the triangle index.
      uint32_t key = (unsigned(species) << 30) | (uint32_t(i / 3) << 10);
      for (int k = 0; k < n; ++k)
        roots.push_back(key + k);
    }
  }
  template <class Renderer> void prepare(Renderer &e, Frame &f, Command cmd, size_t deerEnd, size_t bearEnd) {
    roots.clear();
    hair = {};
    if (!e.animals.count)
      return;
    V3 center = {};
    float radius = 0, best = 0;
    auto consider = [&](V3 point, float extent) {
      V3 v = point - f.eye.xyz;
      float d = simd_length(v);
      if (d < .01f || d > 130)
        return;
      float aim = simd_dot(v, f.forward.xyz) / d;
      float score = (aim - .35f) / (1 + .007f * d);
      if (score > best) {
        best = score;
        center = point;
        radius = extent;
      }
    };
    if (deerEnd) {
      for (const auto &deer : e.fauna.herd)
        consider(V3{deer.pos.x, e.land.y(deer.pos.x, deer.pos.y) + .94f * deer.size, deer.pos.y},
                 1.52f * deer.size);
      for (int i = 0; i < 2; ++i)
        consider(Wildlife::flight(e.land, i, e.time, e.fauna.climb), .96f);
    }
    if (bearEnd > deerEnd) {
      consider(e.bear.focus(e.land), 1.65f);
      consider(e.cinnamon.focus(e.land), 1.65f);
    }
    auto &mesh = e.fauna.vertices;
    if (mesh.size() > bearEnd)
      consider(e.squirrels.focus(e.land, e.player), .46f);
    if (!radius)
      return;
    // A light-space depth map anchored on the animal, independent of the
    // coarse valley shadow grid. Millimetre detail on ears, paws and muzzle.
    f.subject = vec(center, 1.f / radius);
    Frame close = f;
    close.params.x = 2;
    close.anchor.xyz = center;
    close.shadowX = vec(f.shadowX.xyz * (84.f / radius));
    close.shadowY = vec(f.shadowY.xyz * (84.f / radius));
    close.shadowZ = vec(-f.light.xyz * (.25f / radius));
    auto enc = e.begin(cmd, nil, sunDepth, true);
    e.constants(enc, close);
    [enc setDepthStencilState:e.less];
    [enc setRenderPipelineState:e.detailShadow];
    [enc setVertexBuffer:e.animals.buf offset:0 atIndex:1];
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:e.animals.count];
    [enc endEncoding];
    float zoom = e.player.zoom;
    if (e.player.range(2) < zoom * 10 + 65)
      scatter(mesh, 0, deerEnd, Deer, f, zoom);
    if (bearEnd > deerEnd && simd_distance(center, f.eye.xyz) < zoom * 14 + 3)
      scatter(mesh, deerEnd, bearEnd, BearCoat, f, zoom);
    if (mesh.size() > bearEnd)
      scatter(mesh, bearEnd, mesh.size(), Squirrel, f, zoom);
    if (!roots.empty())
      hair = {e.buffer(roots), int(roots.size())};
  }
  void draw(Encoder enc) {
    if (!hair.count)
      return;
    [enc setRenderPipelineState:fibers];
    [enc setVertexBuffer:hair.buf offset:0 atIndex:2];
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:hair.count * 3];
  }
};
