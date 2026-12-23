#pragma once
// Each strand is represented on the CPU by its parent triangle and a sample
// number. Metal evaluates the root, direction, pigment and silhouette against
// the animated surface, once per frame. Hair on the far side can be culled
// except near the contour, where it still contributes to the silhouette.
struct Groom {
  enum Species : unsigned { Deer, BearCoat, Squirrel };
  Texture sunDepth, underside, skylight;
  Pipeline fibers;
  Batch hair;
  vector<uint32_t> roots;
  // Damped offsets live on skin triangles. Only the guide moves. Roots
  // always stay in barycentric coordinates on their parent surface.
  struct Guide {
    V3 center{}, lag{}, velocity{};
    uint32_t generation = 0;
  };
  vector<Guide> guides;
  vector<V4> field;
  Buffer guideBuffer = nil;
  V3 previousEye{}, eyeStep{};
  double lastTime = -1;
  uint32_t generation = 0;
  float dt = 0;
  V3 flex(size_t patch, V3 center, float omega) {
    auto &g = guides[patch];
    V3 move = g.center - center - eyeStep;
    if (g.generation + 1 != generation || dt < 0 || dt > .125f || simd_length_squared(move) > .18f) {
      g.lag = g.velocity = V3{};
    } else if (dt > 0) {
      // Exact solution for a critically damped spring. Velocity and
      // direction are in world space, invariant under a camera pan.
      float decay = expf(-omega * dt);
      V3 x = g.lag + move;
      V3 momentum = g.velocity + omega * x;
      g.lag = (x + momentum * dt) * decay;
      g.velocity = (g.velocity - omega * momentum * dt) * decay;
    }
    g.generation = generation;
    g.center = center;
    return g.lag / sqrtf(.00064f + simd_length_squared(g.lag));
  }
  template <class Renderer> void load(Renderer &e) {
    sunDepth = e.target(1024, 1024, zformat);
    underside = e.target(512, 512, zformat);
    skylight = e.target(384, 384, zformat);
    fibers = e.pipeline(@"strandVertex", @"strandFragment", hdr, true);
  }
  void scatter(const vector<DetailVertex> &v, size_t start, size_t end, Species species, const Frame &f,
               float zoom) {
    const float far = species == BearCoat ? 14.f : species == Deer ? 9.5f : 3.4f;
    const float density = species == BearCoat ? 42000 : species == Deer ? 49500 : 460000;
    for (size_t i = start; i + 2 < end; i += 3) {
      const auto &a = v[i], &b = v[i + 1], &c = v[i + 2];
      if (a.material.w != 12.f || (a.normal.w >= 4 && a.normal.w < 6))
        continue;
      V3 center = (a.pos.xyz + b.pos.xyz + c.pos.xyz) / 3.f;
      V3 toEye = -center;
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
      // Use rest-space patch area. Foreshortening or a flexing shoulder
      // must not reseed the coat. Thin out by optical distance only.
      float area = .5f * fabsf(u * s - w * t);
      if (i / 3 > 0xfffff)
        break;
      float lod = smooth(far, far * .19f, d / zoom);
      float hairs = std::min(1023.f, area * density);
      if (hairs < .13f)
        continue;
      float quota = hairs * lod;
      // Fade the fractional strand too, including tiny patches at the far limit.
      float phase = .5f + (hash(i / 3, 49) - .5f) * smooth(0.f, 1.f, quota);
      int n = std::min(1023, int(ceilf(quota + phase - .5f)));
      if (n <= 0)
        continue;
      V3 bend = flex(i / 3, center, species == BearCoat ? 31.f : species == Deer ? 42.f : 52.f);
      field[i / 3] = vec(bend, quota + phase - .5f);
      // The high two bits select the groom, followed by the triangle index.
      uint32_t key = (unsigned(species) << 30) | (uint32_t(i / 3) << 10);
      for (int k = 0; k < n; ++k)
        roots.push_back(key + k);
    }
  }
  template <class Renderer> void prepare(Renderer &e, Frame &f, Command cmd, size_t deerEnd, size_t bearEnd) {
    roots.clear();
    hair = {};
    dt = float(e.time - lastTime);
    eyeStep = f.eye.xyz - previousEye;
    previousEye = f.eye.xyz;
    lastTime = e.time;
    generation++;
    guideBuffer = nil;
    if (!e.animals.count)
      return;
    auto n = e.animals.count / 3;
    guides.resize(n);
    field.resize(n);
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
    auto project = [&](Texture target) {
      auto enc = e.begin(cmd, nil, target, true);
      e.constants(enc, close);
      [enc setDepthStencilState:e.less];
      [enc setRenderPipelineState:e.animalShadow];
      [enc setVertexBuffer:e.animals.buf offset:0 atIndex:1];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:e.animals.count];
      [enc endEncoding];
    };
    project(sunDepth);
    // The upper and lower envelopes are measured from the animated skin,
    // independent of which paws the camera can see. XZ maps to texture UV.
    close.shadowX = {1.f / radius, 0, 0, 0};
    close.shadowY = {0, 0, -1.f / radius, 0};
    close.shadowZ = {0, .25f / radius, 0, 0};
    project(underside);
    close.shadowZ.y = -close.shadowZ.y;
    project(skylight);
    float zoom = e.player.zoom;
    if (e.player.range(2) < zoom * 10 + 65)
      scatter(mesh, 0, deerEnd, Deer, f, zoom);
    if (bearEnd > deerEnd && simd_distance(center, f.eye.xyz) < zoom * 14 + 3)
      scatter(mesh, deerEnd, bearEnd, BearCoat, f, zoom);
    if (mesh.size() > bearEnd)
      scatter(mesh, bearEnd, mesh.size(), Squirrel, f, zoom);
    if (!roots.empty()) {
      hair = {e.buffer(roots), int(roots.size())};
      guideBuffer = e.buffer(field);
    }
  }
  void draw(Encoder enc) {
    if (!hair.count)
      return;
    [enc setRenderPipelineState:fibers];
    [enc setVertexBuffer:hair.buf offset:0 atIndex:2];
    [enc setVertexBuffer:guideBuffer offset:0 atIndex:3];
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:hair.count * 3];
  }
};
