#pragma once

// Indexed, opaque geometry. The folded leaves, stems and florets share a
// root-relative wind field so petioles stay attached during a gust.
struct Flora {
  enum Species { Lupine, MulesEars, Paintbrush, Sedge, CornLily, Manzanita, Fern, Starflower, SpeciesCount };
  struct Model {
    Buffer mesh, indices;
    int count;
    Batch instances;
  } models[SpeciesCount] = {};
  Pipeline color, shadow;

  struct Form {
    struct Vertex {
      V4 point, normal, pigment;
    };
    vector<Vertex> vertices;
    vector<uint16_t> ids;
    const V3 up = {0, 1, 0}, green = {.082f, .155f, .033f};
    static V3 radial(float a) { return {cosf(a), 0, sinf(a)}; }
    void point(V3 p, V3 n, V3 color, float u = 0, float v = -1, float petal = 0) {
      vertices.push_back({vec(p, u), vec(n, v), vec(color, petal)});
    }
    void tri(int a, int b, int c) { ids.insert(ids.end(), {uint16_t(a), uint16_t(b), uint16_t(c)}); }
    void strip(int a, int b) {
      tri(a, b, a + 1);
      tri(b, b + 1, a + 1);
    }
    void stem(V3 root, V3 end, float r, V3 color) {
      V3 axis = simd_normalize(end - root);
      V3 u = simd_normalize(simd_cross(axis, V3{0, 0, 1}));
      V3 v = simd_cross(axis, u);
      int first = int(vertices.size());
      for (int i = 0; i < 3; ++i) {
        float a = i * 2.094395f;
        V3 n = u * cosf(a) + v * sinf(a);
        point(root + n * r, n, color * .63f);
        point(end + n * r * .68f, n, color);
        strip(first + i * 2, first + ((i + 1) % 3) * 2);
      }
    }
    // A raised central rib separates the two halves of a folded leaflet.
    void leaf(V3 base, float a, float reach, float rise, float width, V3 color, float bloom = 0) {
      V3 d = radial(a), t = radial(a + 1.570796f), axis = reach * d + rise * up;
      V3 n = simd_normalize(up * reach - d * rise);
      V3 mid = base + axis * .55f + n * width * .38f;
      int first = int(vertices.size());
      point(base, n, color * .50f, 0, 0, bloom);
      point(mid - t * width, n - t * .34f, color * .91f, -1, .55f, bloom);
      point(mid + n * width * .3f, n, color * 1.21f, 0, .55f, bloom);
      point(mid + t * width, n + t * .34f, color, 1, .55f, bloom);
      point(base + axis, n, color * 1.08f, 0, 1, bloom);
      for (int i = 1; i <= 2; ++i) {
        tri(first, first + i, first + i + 1);
        tri(first + i, first + 4, first + i + 1);
      }
    }
    // Arching leaves use several cross sections so the silhouette curls
    // over in profile. The end of each blade converges to a narrow tip.
    void arch(V3 base, float a, float reach, float rise, float curve, float width, V3 color) {
      V3 axis = radial(a), side = radial(a + 1.570796f);
      for (int k = 0; k <= 4; ++k) {
        float t = k * .25f;
        V3 center = base + axis * reach * (.28f * t + .72f * t * t) + up * (rise * t + curve * t * (1 - t));
        V3 n = simd_normalize(up * (reach * (.28f + 1.44f * t)) - axis * (rise + curve * (1 - 2 * t)));
        float w = width * (.05f + powf(std::max(0.f, sinf(t * 3.141592f)), .64f));
        int b = int(vertices.size());
        for (int j = -1; j <= 1; ++j) {
          V3 p = center + float(j) * side * w + up * (w * (j == 0 ? .26f : .0f));
          point(p, n + float(j) * side * .37f, color * ((j == 0 ? 1.13f : .85f) * (.53f + .57f * t)), j, t);
        }
        if (k) {
          strip(b - 3, b);
          strip(b - 2, b + 1);
        }
      }
    }
    void petal(V3 base, float a, float reach, float rise, float width, V3 color) {
      V3 d = radial(a), side = radial(a + 1.570796f), end = base + d * reach + up * rise;
      V3 n = simd_normalize(up * reach - d * rise);
      int first = int(vertices.size());
      point(base, n, color * .48f, 0, 0, 1);
      for (int i = 0; i < 2; ++i) {
        float t = i ? .84f : .53f;
        V3 center = base + (end - base) * t + n * width * (i ? .09f : .20f);
        for (int j = -1; j <= 1; ++j) {
          V3 p = center + side * width * float(j) * (i ? .76f : 1.f) + n * (j == 0 ? 0.f : .37f * width);
          point(p, n - side * float(j) * .41f, color * (.92f + .14f * i), j, t, 1);
        }
      }
      point(end, n, color * 1.07f, 0, 1, 1);
      for (int i = 1; i < 3; ++i) {
        tri(first, first + i, first + i + 1);
        strip(first + i, first + i + 3);
        tri(first + i + 3, first + 7, first + i + 4);
      }
    }
    void flower(int kind) {
      V3 tip = {.068f, .93f, .021f};
      stem({}, tip, .007f, green);
      if (kind == Lupine) {
        for (int j = 0; j < 4; j++) {
          float a = j * 2.4f;
          V3 b = tip * (.11f + j * .11f), joint = b + radial(a) * .13f + up * .067f;
          stem(b, joint, .004f, green);
          for (int i = 0; i < 7; ++i)
            leaf(joint, a + i * .898f, .104f, .032f + .015f * cosf(i), .017f, V3{.078f, .126f, .052f});
        }
        // Each whorl opens from violet keels into smaller pale upper buds.
        for (int j = 0; j < 9; ++j) {
          float t = j / 8.f, s = 1.f - .58f * t * t;
          V3 base = tip * (.61f + .37f * t);
          for (int i = 0; i < 5; i++) {
            float a = i * 1.25664f + j * 1.57f + .23f * hash(i, j, 305);
            V3 iris = V3{.113f, .062f, .343f} + V3{.231f, .18f, .196f} * t;
            float bend = .73f + .46f * hash(i, j, 306);
            petal(base, a, .056f * s, .015f * s * bend, .023f * s, iris);
            petal(base + radial(a) * .014f * s, a, .022f * s, .043f * s * bend, .016f * s,
                  iris + V3{.197f, .183f, .123f});
          }
        }
      } else if (kind == MulesEars) {
        for (int i = 0; i < 6; i++)
          arch(tip * (i * .052f), i * 2.4f, .32f - i * .026f, .23f + i * .026f, .44f, .069f, green);
        V3 gold = {.96f, .50f, .022f};
        for (int j = 0; j < 15; ++j) {
          float a = j * .418879f;
          petal(tip + radial(a) * .021f, a, .078f + .013f * cosf(j * 4),
                .008f + .032f * cosf(a) + .013f * sinf(j * 5), .017f, gold * (.90f + .12f * sinf(j * 3)));
        }
        int b = int(vertices.size());
        point(tip + up * .036f, up, V3{.31f, .103f, .007f}, 0, -1, 1);
        for (int j = 0; j < 12; ++j) {
          V3 d = radial(j * .523599f);
          point(tip + d * .039f, up + d * .55f, V3{.72f, .265f, .008f}, 0, -1, 1);
          tri(b, b + 1 + j, b + 1 + (j + 1) % 12);
        }
      } else {
        for (int j = 0; j < 18; ++j) {
          float t = j / 18.f;
          leaf(tip * (.09f + .62f * t), j * 2.4f, .175f - .12f * t, .121f, .024f, green);
        }
        for (int i = 0; i < 24; ++i) {
          float t = i / 24.f;
          V3 bract = {.66f + .18f * t, .051f + .069f * t, .022f};
          leaf(tip * (.64f + .34f * t), i * 2.4f, .078f - .061f * t, .089f, .021f, bract, 1);
        }
      }
    }
    void rushes() {
      for (int i = 0; i < 17; ++i) {
        float s = hash(i, 101);
        arch({}, i * 2.4f, .13f + .34f * s, .73f - .54f * s, .24f + 1.08f * s, .014f,
             V3{.068f, .155f, .025f} + V3{.099f, .061f, .015f} * hash(i, 102));
      }
      for (int i = 0; i < 4; ++i) {
        V3 d = radial(i * 2.4f) * .15f + up * (.69f + .33f * hash(i, 103));
        stem({}, d, .006f, green);
        for (int j = 0; j < 8; ++j)
          leaf(d * (.89f + .014f * j), j * 2.4f, .016f, .037f, .009f, V3{.35f, .192f, .061f});
      }
    }
    void shrub() {
      V3 bark = {.149f, .048f, .019f};
      for (int j = 0; j < 5; ++j) {
        float a = j * 2.4f;
        V3 elbow = radial(a) * (.14f + .10f * hash(j, 133)) + up * .32f;
        stem({}, elbow, .018f, bark);
        for (int k = -1; k <= 1; ++k) {
          float b = a + k * 1.19f;
          V3 branch = radial(b) * .19f + up * (.23f + .34f * hash(j, k, 144));
          stem(elbow, elbow + branch, .009f, bark);
          for (int i = 0; i < 10; ++i) {
            float t = .18f + .08f * i;
            V3 color = V3{.057f, .121f, .043f} + V3{.099f, .07f, .025f} * t * t;
            leaf(elbow + branch * t, b + i * 2.4f, .094f, .057f, .045f,
                 color * (.79f + .36f * hash(j, i, 153)));
          }
        }
      }
    }
    void fern() {
      for (int i = 0; i < 6; ++i) {
        float a = i * 2.4f;
        V3 d = radial(a), last = {};
        float h = .17f + .39f * hash(i, 66);
        for (int j = 1; j <= 10; ++j) {
          float t = j * .1f;
          V3 p = d * (.65f * t) + up * (h * t + 1.15f * t * (1 - t));
          stem(last, p, .007f, green);
          last = p;
          float len = .155f * sqrtf(1.03f - t);
          for (int k : {-1, 1})
            leaf(p, a + k * 1.06f, len, len * (.54f - .72f * t), .025f - .016f * t,
                 V3{.047f, .148f, .026f} * (.84f + .41f * t));
        }
      }
    }
    void starflower() {
      V3 node = {.034f, .49f, -.07f};
      stem({}, node, .018f, green);
      for (int j = 0; j < 6; ++j) {
        float t = hash(j, 672);
        leaf(node, j * 1.0472f, .22f + .13f * t, .12f - .17f * t, .084f, V3{.081f, .141f, .028f});
      }
      for (int k = 0; k < 2; ++k) {
        V3 tip = node + radial(2.81f * k) * .16f + up * (.42f - .08f * k);
        stem(node, tip, .009f, green);
        for (int j = 0; j < 7; ++j)
          leaf(tip, j * .8976f, .063f, .019f + .019f * cosf(j), .022f, V3{.74f, .677f, .59f}, 1);
        stem(tip, tip + up * .022f, .021f, V3{.67f, .32f, .01f});
      }
    }
    void grow(int species) {
      if (species <= Paintbrush)
        flower(species);
      if (species == Sedge)
        rushes();
      if (species == CornLily) {
        stem({}, up * .73f, .025f, green);
        for (int i = 0; i < 10; ++i) {
          float t = i * .1f;
          arch(up * (.07f + .58f * t), i * 2.4f, .48f - .31f * t, .06f + .29f * t, .93f - .55f * t,
               .091f - .044f * t, V3{.092f, .165f, .031f});
        }
      }
      if (species == Manzanita)
        shrub();
      if (species == Fern)
        fern();
      if (species == Starflower)
        starflower();
    }
  };

  template <class Renderer> void load(Renderer &e) {
    color = e.pipeline(@"floraVertex", @"floraFragment");
    shadow = e.pipeline(@"floraVertex", @"detailDepth", MTLPixelFormatInvalid);
    for (int k = 0; k < SpeciesCount; ++k) {
      Form f;
      f.grow(k);
      auto &m = models[k];
      m.mesh = e.buffer(f.vertices);
      m.indices = e.buffer(f.ids);
      m.count = int(f.ids.size());
    }
  }

  template <class Renderer, class Contact>
  void scatter(Renderer &e, int cx, int cz, const vector<uint8_t> &shade, Contact dab) {
    vector<Instance> patches[SpeciesCount];
    auto &land = e.land;
    // Keep every seed in world space, including the ellipse's aspect and
    // bearing. A moving scatter window only changes the outer fringe.
    auto colony = [&](int species, float x, float z, float radius, int count, int seed) {
      if (sq(x - cx) + sq(z - cz) > sq(45))
        return;
      float theta = hash(seed, 901) * 6.283f;
      float u = cosf(theta), v = sinf(theta);
      float vigor = .81f + .38f * hash(seed, 902);
      constexpr float heights[] = {.78f, .55f, .54f, .88f, .70f, .83f, .81f, .324f};
      for (int n = 0; n < count; ++n) {
        float a = n * 2.4f + hash(seed, n, 503) * 1.04f;
        float r = radius * sqrtf((n + .23f) / count) * (.76f + .39f * hash(seed, n, 504));
        float px = x + r * (u * cosf(a) - .63f * v * sinf(a));
        float pz = z + r * (v * cosf(a) + .63f * u * sinf(a));
        auto g = land.sample(px, pz);
        if (g.path > .14f || built(px, pz) || g.h > 2290 || land.grade(px, pz) > .83f)
          continue;
        if (species == Sedge ? (g.wet > .64f || g.wet < .025f) : g.wet > (species == CornLily ? .22f : .12f))
          continue;
        bool large = species >= CornLily && species <= Fern;
        float h = heights[species] * vigor * (.71f + .55f * hash(seed, n, 505));
        float tint = hash(seed, n, 506), angle = hash(seed, n, 507) * 6.283f;
        float spread = .74f + .52f * hash(seed, n, 508);
        float y = g.h - (large ? .037f : .02f);
        patches[species].push_back({{px, y, pz, h}, {angle, spread, tint, float(species)}});
      }
    };
    for (int i = (cx - 46) / 3; i <= (cx + 46) / 3; ++i)
      for (int j = (cz - 46) / 3; j <= (cz + 46) / 3; ++j) {
        float x = 3 * i + 3 * hash(i, j, 1057), z = 3 * j + 3 * hash(i, j, 1058);
        if (sq(x - cx) + sq(z - cz) > sq(45))
          continue;
        auto g = land.sample(x, z);
        if (g.h > 2290 || g.path > .36f || g.wet > .63f || land.grade(x, z) > .86f || built(x, z))
          continue;
        float moisture = std::max({g.wet, land.sample(x + 2, z).wet, land.sample(x - 2, z).wet,
                                   land.sample(x, z + 2).wet, land.sample(x, z - 2).wet});
        int ix = 512 + int(roundf((x - cx) * 2)), iz = 512 + int(roundf((z - cz) * 2));
        float cover = shade[iz * 1024 + ix] / 255.f;
        float patch = noise(x * .094f + 7.81f, z * .094f + 3.14f);
        float choice = hash(i, j, 1059);
        int seed = i * 12007 + j;
        if (moisture > .14f) {
          if (choice < .61f)
            colony(g.wet > .07f ? Sedge : CornLily, x, z, 1.75f, g.wet > .07f ? 7 : 3, seed);
        } else if (cover > .28f) {
          if (choice < .13f + .15f * patch)
            colony(cover > .52f ? Fern : Manzanita, x, z, 1.35f, 2 + int(2 * hash(seed, 710)), seed);
          else if (choice > .84f && cover < .89f)
            colony(Starflower, x, z, 1.57f, 8 + int(6 * hash(seed, 715)), seed);
        } else if (choice < .064f + .33f * smooth(.42f, .81f, patch)) {
          float soil = noise(x * .061f - 11.4f, z * .061f + 1.3f) + .24f * (hash(seed, 711) - .5f);
          int kind = soil < .29f ? Paintbrush : soil < .56f ? MulesEars : Lupine;
          colony(kind, x, z, 1.12f + 1.26f * hash(seed, 712), 4 + int(7 * hash(seed, 713)), seed);
        }
      }
    // Persistent colonies along the damp meadow edge, the Merced banks and
    // a pocket of broken shade around the fallen trunk in the pine grove.
    colony(Lupine, 10554.1f, 10933.7f, 1.34f, 13, 110);
    colony(MulesEars, 10556.7f, 10934.6f, 1.09f, 8, 120);
    colony(Paintbrush, 10557.7f, 10931.3f, 1.55f, 12, 130);
    colony(MulesEars, 10550.8f, 10931.6f, 2.11f, 16, 140);
    colony(Lupine, 10555.4f, 10927.5f, 2.34f, 17, 150);
    colony(Sedge, 17720.9f, 8365.1f, 1.62f, 10, 160);
    colony(CornLily, 17719.1f, 8364.2f, .94f, 4, 170);
    colony(CornLily, 7851.5f, 11781.3f, 1.14f, 5, 180);
    colony(Sedge, 7853.8f, 11781.7f, 1.68f, 11, 190);
    colony(Fern, 6628.5f, 11901.2f, 1.03f, 4, 200);
    colony(Manzanita, 6626.1f, 11899.1f, .82f, 3, 210);
    colony(Fern, 6628.3f, 11898.1f, .82f, 3, 220);
    colony(Starflower, 6628.8f, 11899.8f, .91f, 11, 230);
    // Apply soil shading after selection so plants cannot bias their
    // neighbours in different directions when crossing a cell boundary.
    for (int k = 0; k < SpeciesCount; ++k) {
      auto &v = patches[k];
      for (auto &plant : v)
        dab(plant.pos.x, plant.pos.z, plant.pos.w * (k >= CornLily ? .91f : .53f), k >= CornLily ? 89 : 39);
      models[k].instances = {e.buffer(v), int(v.size())};
    }
  }

  void draw(Encoder enc, int pass, int weather) {
    [enc setRenderPipelineState:pass == 2 ? shadow : color];
    for (int k = 0; k < SpeciesCount; ++k) {
      if ((weather == 2 || pass == 1) && (k <= Paintbrush || k == Starflower))
        continue;
      auto &m = models[k];
      if (!m.instances.count)
        continue;
      [enc setVertexBuffer:m.instances.buf offset:0 atIndex:1];
      [enc setVertexBuffer:m.mesh offset:0 atIndex:3];
      [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                      indexCount:m.count
                       indexType:MTLIndexTypeUInt16
                     indexBuffer:m.indices
               indexBufferOffset:0
                   instanceCount:m.instances.count];
    }
  }
};
