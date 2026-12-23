#pragma once

// Included after Renderer.hpp's resource aliases. Mesh data is indexed once
// and shared by every instance, including the shadow and reflection passes.
struct Scans {
  struct Model {
    Texture albedo, normalRough;
    Buffer mesh, indices;
    int count;
    Batch instances;
  } models[3] = {};
  Pipeline color, shadow;
  Texture grain;

  template <class Renderer> void load(Renderer &e) {
    color = e.pipeline(@"scanVertex", @"scanFragment");
    shadow = e.pipeline(@"scanVertex", @"detailDepth", MTLPixelFormatInvalid);
    grain = e.load("Land/scanGrain", true);
    const char *names[] = {"scanTalus", "scanLedge", "scanTimber"};
    for (int i = 0; i < 3; ++i) {
      auto &m = models[i];
      std::string path = std::string("Land/") + names[i];
      auto verts = loadData<V4>(e.dir + "/" + path + ".mesh");
      auto ids = loadData<uint16_t>(e.dir + "/" + path + ".idx");
      if (verts.size() % 3 || ids.empty() || ids.size() % 3 ||
          *std::max_element(ids.begin(), ids.end()) >= verts.size() / 3)
        throw std::runtime_error("Malformed scan " + path);
      m.albedo = e.load(path);
      m.normalRough = e.load(path + "NR", true);
      m.mesh = e.buffer(verts);
      m.indices = e.buffer(ids);
      m.count = int(ids.size());
    }
  }

  template <class Renderer, class Contact>
  void scatter(Renderer &e, int cx, int cz, vector<Instance> &rocks, Contact dab) {
    vector<Instance> found[3];
    // Reuse the original rock anchors, collision shapes and occlusion. Selection
    // depends on world coordinates, never on how far the camera is from a rock.
    std::erase_if(rocks, [&](const Instance &r) {
      float x = r.pos.x, z = r.pos.z, s = r.pos.w;
      bool ledge = x > 18153 && x < 18186 && z > 10610 && z < 10625;
      if (s < .74f || (!ledge && hash(int(x * 4), int(z * 4), 1286) > .21f))
        return false;
      int type = r.info.w > .53f ? 1 : 0;
      float a = r.info.x, u = s * cosf(a), v = s * sinf(a);
      float rise = (e.land.y(x + u, z + v) - e.land.y(x - u, z - v)) / (2.f * s);
      float seat = .098f - .29f * std::min(.94f, e.land.grade(x, z));
      found[type].push_back(
          {{x, r.pos.y + seat * s, z, s}, {a, clamp(.5f * rise, -.25f, .25f), .63f + .41f * r.info.y, 0}});
      return true;
    });

    auto &land = e.land;
    auto log = [&](float x, float z, float a, float scale) {
      if (sq(x - cx) + sq(z - cz) > sq(84))
        return;
      const float u = cosf(a) * scale, v = sinf(a) * scale;
      auto left = land.sample(x - 1.65f * u, z - 1.65f * v);
      auto right = land.sample(x + 1.65f * u, z + 1.65f * v);
      auto g = land.sample(x, z);
      if (std::max({left.path, right.path, g.path}) > .18f || std::max({left.wet, right.wet, g.wet}) > .16f ||
          fabsf(g.h - .5f * (left.h + right.h)) > .19f * scale || built(x, z))
        return;
      // The fork touches the earth at y=0 and the broken tip at y=.25 m
      // in scan space. Use both support points to fit a rigid trunk.
      float tilt = atanf((right.h - left.h - .25f * scale) / (3.3f * scale));
      if (fabsf(tilt) > .55f)
        return;
      float h = .5f * g.h + .25f * (left.h + right.h) - .136f * scale;
      found[2].push_back({{x, h, z, scale}, {a, tilt, 1, 1}});
      for (int j = -3; j <= 3; ++j) {
        float tx = x + .53f * j * u * cosf(tilt), tz = z + .53f * j * v * cosf(tilt);
        dab(tx, tz, scale * .97f, 138);
        land.solid.push_back({tx, tz, .41f * scale});
      }
    };

    // A deadfall near the forest viewpoint and another on the uphill bank.
    log(6627.2f, 11900.8f, .81f, 1.16f);
    log(18117.3f, 10626.6f, -.38f, .93f);
    for (auto &cell : e.visible) {
      if (sq(cell.x - cx) + sq(cell.z - cz) > sq(210))
        continue;
      for (int k = cell.first; k < cell.first + cell.n; ++k) {
        auto p = land.trees[k].pos;
        if (p.w < 12 || sq(p.x - cx) + sq(p.z - cz) > sq(88) || hash(k, 732) > .024f)
          continue;
        float a = hash(k, 733) * 6.283f;
        float x = p.x + 3.4f * cosf(a), z = p.z + 3.4f * sinf(a);
        if (land.grade(x, z) > .48f || land.opening(x, z) < .74f || sq(x - 6627) + sq(z - 11901) < sq(10))
          continue;
        bool nearStop = false;
        for (auto &s : spots)
          nearStop |= sq(x - s.x) + sq(z - s.z) < sq(8);
        if (!nearStop)
          log(x, z, a, .61f + .53f * hash(k, 734));
      }
    }
    for (int i = 0; i < 3; ++i)
      models[i].instances = {e.buffer(found[i]), int(found[i].size())};
  }

  void draw(Encoder enc, int pass) {
    [enc setRenderPipelineState:pass == 2 ? shadow : color];
    if (pass != 2)
      [enc setFragmentTexture:grain atIndex:23];
    for (auto &m : models) {
      if (!m.instances.count)
        continue;
      [enc setVertexBuffer:m.instances.buf offset:0 atIndex:1];
      [enc setVertexBuffer:m.mesh offset:0 atIndex:3];
      if (pass != 2) {
        [enc setFragmentTexture:m.albedo atIndex:21];
        [enc setFragmentTexture:m.normalRough atIndex:22];
      }
      [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                      indexCount:m.count
                       indexType:MTLIndexTypeUInt16
                     indexBuffer:m.indices
               indexBufferOffset:0
                   instanceCount:m.instances.count];
    }
  }
};
