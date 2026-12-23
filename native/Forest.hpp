#pragma once
#include "Valley.hpp"

// World-locked, instanced trees. One skeleton at all distances. Each tier
// adds to the silhouette of the last, retaining existing branches at the same
// locations as we get closer to a tree. Unit length is the individual height.
struct PineVertex {
  V4 position;         // xyz in object space, w is the height of insertion
  simd_half4 normal;   // w is the bending weight along the supporting limb
  simd_half4 material; // uv, reflected light, level of detail
  simd_half4 fork;     // secondary attachment point and signed parent azimuth
  simd_half4 bud;      // terminal attachment point and local phase
};
static_assert(sizeof(PineVertex) == 48);
struct PineMesh {
  static constexpr int variants = 14;
  static int variant(const Instance &tree) {
    // Preserve the eight original pine types and stable, sorted distance subsets.
    float w = tree.info.w;
    if (tree.info.y >= 2)
      return 12 + int(w * 2);
    if (tree.info.y >= 1)
      return 8 + int(w * 4);
    return int(w * 8);
  }
  vector<PineVertex> vertices;
  vector<uint32_t> indices;
  int ends[4]{};
  int prototype, layer = 0;
  int order = 0;
  float origin = 0;
  // Keep the actual joints of each branch, even in the coarsest tier. Children
  // inherit the parent's bending weight at the joint, never at their own tips.
  V4 fork{}, bud{};
  float support = 0;
  void limb(float angle) {
    support = 0;
    fork = {0, -1, 0, angle};
    bud = {0, -1, 0, 0};
  }
  void lateral(V3 p, float weight) {
    fork.xyz = p;
    support = weight;
    bud = {0, -1, 0, 0};
  }
  void shoot(V3 p) { bud = vec(p, 6.2831853f * hash(prototype, order, 311)); }
  float rnd() { return hash(prototype + 432, ++order, 825); }
  int add(V3 p, V3 n, float flexibility, float u, float v, float shade) {
    int k = int(vertices.size());
    auto pack = [](V4 v) { return __builtin_convertvector(v, simd_half4); };
    vertices.push_back({vec(p, origin), pack(vec(n, flexibility)), pack(V4{u, v, shade, float(layer)}),
                        pack(fork), pack(bud)});
    return k;
  }
  void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    indices.insert(indices.end(), {a, b, c, c, b, d});
  }
  // Capped by overlapping shoots. Taper can reach the sharp tip of a dead stem.
  void stem(V3 a, V3 b, float r, float taper, float shade, int sides = 4, float weightA = -1,
            float weightB = -1) {
    if (weightA < 0)
      weightA = weightB = support;
    V3 axis = simd_normalize(b - a);
    V3 right = simd_normalize(simd_cross(axis, V3{0, 1, 0})), up = simd_cross(right, axis);
    if (prototype >= 8) {
      a -= axis * (r * .51f);
      b += axis * (r * taper * .62f);
    }
    float length = simd_distance(a, b);
    int start = vertices.size();
    for (int i = 0; i <= sides; ++i) {
      float t = float(i) / sides;
      V3 n = right * cosf(6.2831853f * t) + up * sinf(6.2831853f * t);
      auto k = add(a + n * r, n, weightA, t - 2, .11f, shade);
      add(b + n * r * taper, n, weightB, t - 2, .11f + length * 5, shade);
      if (k > start)
        quad(k - 2, k - 1, k, k + 1);
    }
  }
  // Folded needle sprays follow the woody skeleton. Two spines at
  // different inclinations give each shoot depth even when viewed from below.
  void spray(V3 base, V3 tip, float span, float roll, float shade, int detail) {
    V3 delta = tip - base;
    V3 axis = simd_normalize(delta);
    V3 right = simd_normalize(simd_cross(axis, V3{0, 1, 0})), up = simd_cross(right, axis);
    float curve = .11f + .25f * rnd();
    float twist = (rnd() - .5f) * .76f;
    float tint = shade * (.75f + .48f * rnd());
    if (layer != detail)
      return;
    // Local rectangles in the twig atlas. A small inset keeps neighbouring
    // sprites out of the filtered silhouette at the branch tips.
    static constexpr V4 shoots[] = {{.472f, .154f, .405f, .774f},
                                    {.302f, .117f, .041f, .296f},
                                    {.818f, .120f, .041f, .364f},
                                    {.786f, .142f, .458f, .824f}};
    int variant = detail == 0 ? 0 : int(hash(prototype, order, 17) * 4);
    V4 atlas = shoots[variant];
    if (prototype >= 8) {
      float start = hash(prototype, order, 635) > .43f ? .5f : 0.f;
      atlas = {.25f, .245f, start + .004f, start + .496f};
    }
    // Intermediate rings let a frond bow under load instead of moving as
    // a single flat fan. Reserve the finest folds for close broadleaf sprays.
    int sections = prototype >= 8 ? detail + 1 : (fork.y < 0 || detail == 2 ? 2 : 1);
    sections = std::min(sections, 3);
    for (int i = 0; i <= sections; ++i) {
      float j = float(i) / sections;
      float s = j * (1.f - .36f * curve);
      float angle = roll + j * twist;
      V3 side = right * cosf(angle) + up * sinf(angle);
      V3 normal = simd_cross(side, axis);
      V3 center = base + delta * s;
      float u = .99f - .055f * j;
      center += normal * (j * (1.f - j) * curve * 1.22f * span);
      for (int v = -1; v <= 1; v++) {
        V3 p = center + side * (v * span * u) + normal * (curve * span * abs(v));
        V3 n =
            simd_normalize(normal * (.56f - .07f * abs(v)) + axis * .37f - side * (v * .46f) + V3{0, .52, 0});
        float weight = fork.y < 0 ? j : support;
        int k = add(p, n, weight, atlas.x + atlas.y * v, lerp(atlas.w, atlas.z, j), tint * (.7f + .4f * j));
        if (i && v > -1)
          quad(k - 4, k - 3, k - 1, k);
      }
    }
  }
  // Individual fascicles fill the last few metres. Needle triangles wrap
  // the shoot helix, so the underside reads as a branch, even edge-on.
  void needles(V3 base, V3 tip, float light) {
    if (layer != 3)
      return;
    V3 axis = simd_normalize(tip - base);
    V3 right = simd_normalize(simd_cross(axis, V3{0, 1, 0})), up = simd_cross(right, axis);
    float l = std::min(.0085f, simd_distance(base, tip) * .32f);
    for (int j = 0; j < 13; j++) {
      float phase = j * 2.4f + origin * 73.f;
      V3 side = right * cosf(phase) + up * sinf(phase);
      V3 width = simd_cross(axis, side) * (.047f * l);
      V3 p = base + (tip - base) * (j / 13.f);
      V3 q = p + l * (axis * .84f + side * (.43f + .32f * hash(j, 1701)));
      V3 n = simd_normalize(side + V3{0, .41, 0});
      uint32_t k = add(p - width, n, support, 2, 0, light);
      add(p + width, n, support, 2, 1, light);
      add(q, n, support, 3, 0, light * 1.3f);
      indices.insert(indices.end(), {k, k + 1, k + 2});
    }
  }
  // A continuous, tapered limb through all of the load-bearing sockets.
  // Reuse the same ring on both sides of each joint to keep the skin closed.
  void bough(const V3 (&path)[9], float radius, V3 side) {
    float length = 0;
    V3 last = path[0];
    for (int j = 0; j <= 16; ++j) {
      int i = std::min(j / 2, 7);
      float u = j * .5f - i, weight = j / 16.f;
      V3 a = path[i], b = path[i + 1];
      V3 m = i == 0 ? b - a : .5f * (b - path[i - 1]);
      V3 n = i == 7 ? b - a : .5f * (path[i + 2] - a);
      V3 c = 3.f * (b - a) - 2.f * m - n, d = 2.f * (a - b) + m + n;
      V3 center = a + u * (m + u * (c + u * d));
      V3 tangent = simd_normalize(m + u * (2.f * c + 3.f * u * d));
      V3 across = simd_normalize(simd_cross(tangent, side));
      side = simd_cross(across, tangent);
      length += simd_distance(center, last);
      last = center;
      float r = radius * powf(.74f, weight * 4.f) * (1 + .065f * cosf(weight * 25.13f));
      for (int k = 0; k <= 6; k++) {
        float angle = k * 1.047198f;
        V3 normal = side * cosf(angle) + across * sinf(angle);
        int q = add(center + normal * r, normal, weight, k / 6.f - 2.f, .11f + length * 5.f, 1.09f);
        if (k && j)
          quad(q - 8, q - 7, q - 1, q);
      }
    }
  }
  // A few folded, individual blades at the free ends of the finest twigs.
  // The UV at the petiole doubles as a fixed pivot in the wind shader.
  void blades(V3 twig, V3 forward, V3 side, float light) {
    if (layer != 3)
      return;
    for (int i = 0; i < 3; i++) {
      float a = i * 2.4f + bud.w;
      V3 dir = simd_normalize(forward * .62f + cosf(a) * side + V3{0, sinf(a), 0});
      V3 cross = simd_normalize(simd_cross(dir, V3{0, 1, 0}));
      V3 normal = simd_normalize(simd_cross(cross, dir) + side * (.45f * sinf(5 * a)));
      float l = .010f + .010f * hash(i, order, 415);
      int q = add(twig, normal, support, .875f, .995f, light);
      for (int k = -1; k <= 1; ++k) {
        V3 p = twig + l * (.56f * dir + k * .35f * cross + abs(k) * .084f * normal);
        add(p, simd_normalize(normal - k * .48f * cross), support, .875f + k * .12f, .86f, light);
      }
      add(twig + l * dir, normal, support, .875f, .755f, light * 1.13f);
      quad(q, q + 1, q + 2, q + 4);
      quad(q, q + 2, q + 3, q + 4);
    }
  }
  // California black oak habit. Permanent scaffolds fork close to the ground,
  // crook at each lateral and carry an irregular cloud of smaller leafy shoots.
  // All tiers consume the same random stream, including during winter.
  void oak() {
    V3 up = {0, 1, 0};
    int count = 6 + prototype % 3;
    for (int j = 0; j < count; j++) {
      float a = (j + .52f * rnd()) * 6.283185f / count;
      V3 axis = {cosf(a), 0, sinf(a)}, cross = {-sinf(a), 0, cosf(a)};
      float height = j == 0 ? .511f : .201f + .32f * rnd();
      float reach = j == 0 ? .095f : (.23f + .155f * rnd()) * (prototype % 2 ? .9f : 1.08f);
      float girth = .010f + .009f * rnd() + (j == 0 ? .005f : 0.f);
      // Offset the forks vertically instead of a single radial whorl.
      float borne = .26f - (j % 3) * .028f;
      origin = borne;
      V3 root = up * borne;
      V3 path[9] = {root};
      float radius = girth;
      for (int segment = 0; segment < 4; segment++) {
        float t = .25f * (segment + 1);
        V3 tip = up * (borne + height * t) + axis * reach * (t + .19f * (rnd() - .5f)) +
                 cross * (rnd() - .5f) * .098f;
        tip.y += .056f * (rnd() - .5f);
        if (layer == 0) {
          V3 kink = (root + tip) * .5f + cross * ((hash(segment, j, prototype) - .5f) * .042f) - up * .008f;
          path[2 * segment + 1] = kink;
          path[2 * segment + 2] = tip;
        }
        girth *= .74f;
        root = tip;
        if (segment == 0)
          continue;
        for (int k = 0; k < 2; k++) {
          // Opposite laterals share a socket but face different wind loads.
          limb(k ? a : -a);
          lateral(root, t);
          float flank = k ? 1.f : -1.f;
          V3 direction = axis * (.013f + .09f * rnd()) + up * (.04f + .109f * rnd()) +
                         cross * flank * (.036f + .11f * rnd());
          V3 bend = root + direction * .55f + axis * (rnd() - .5f) * .08f - up * .021f;
          V3 end = root + direction;
          if (layer == 0) {
            stem(root, bend, girth * .61f, .73f, 1.12f, 4);
            stem(bend, end, girth * .45f, .35f, 1.16f, 4);
          }
          if (rnd() < .105f)
            continue;
          float brightness = .65f + .43f * rnd() + .23f * t;
          for (int m = 0; m < 6; m++) {
            float theta = m * 2.4f + 1.67f * rnd();
            V3 dir = axis * cosf(theta) + cross * sinf(theta);
            V3 base = m % 2 ? bend : end;
            shoot(base);
            V3 twig =
                base + (dir * .084f + up * (.09f * rnd() - .012f) + direction * .33f) * (.72f + .57f * rnd());
            blades(twig, dir, simd_cross(up, dir), brightness * 1.29f);
            // Tips divide once more, visible as fine branch tracery in winter.
            if (layer == 1) {
              V3 elbow =
                  base + (twig - base) * .52f + up * ((hash(order, m, 31) - .5f) * .049f) + cross * .008f;
              stem(base, elbow, .00175f, .61f, .91f, 3);
              stem(elbow, twig, .0011f, .13f, 1.1f, 3);
              V3 spur = elbow + dir * .029f - cross * .021f + up * (hash(order, m, 77) * .051f);
              stem(elbow, spur, .0011f, .16f, 1.f, 3);
            }
            float spread = .059f + .038f * rnd();
            float roll = (rnd() - .5f) * 1.82f;
            spray(base, twig, spread, roll, brightness, m < 4 ? 0 : 1);
            spray(base, twig, spread * .76f, roll + 1.61f, brightness * .89f, m % 2 ? 1 : 0);
            for (int side : {-1, 1}) {
              V3 forkBase = base + (twig - base) * (.29f + .4f * rnd());
              V3 last = twig + dir * (.049f * rnd()) + up * (.095f * rnd() - .042f) + cross * (side * .037f);
              spray(forkBase, last, .034f, roll + side * .85f, brightness * 1.16f, 2);
              spray(twig, last, .024f, roll - side * .59f, brightness * 1.23f, 3);
            }
          }
        }
      }
      if (layer == 0) {
        limb(a);
        bough(path, radius, cross);
      }
    }
  }
  // Bleached dead conifers with broken tops and a few splintered side branches.
  void snag() {
    for (int j = 0; j < 29; j++) {
      origin = .19f + .73f * (j + rnd()) / 29.f;
      float a = j * 2.4f + .9f * rnd();
      V3 axis = {cosf(a), 0, sinf(a)}, up = {0, 1, 0}, cross = {-sinf(a), 0, cosf(a)};
      float l = .027f + .15f * rnd();
      limb(a);
      V3 root = up * origin, elbow = root + l * (axis * .57f + up * (rnd() - .73f) * .54f);
      V3 tip = elbow + l * (axis * .49f + cross * (rnd() - .5f) * .36f + up * (rnd() - .44f) * .68f);
      if (layer == 0) {
        stem(root, elbow, .0048f, .56f, 1.24f);
        stem(elbow, tip, .0027f, .11f, 1.39f);
        if (j % 3)
          stem(elbow, tip - cross * l * .21f + up * l * .32f, .0019f, .11f, 1.26f, 3);
      }
    }
  }

  void grow(int type) {
    prototype = type;
    for (layer = 0; layer < 4; layer++) {
      order = 0;
      if (type >= 8) {
        if (type < 12)
          oak();
        else
          snag();
        ends[layer] = indices.size();
        continue;
      }
      float skirt = .155f + .31f * rnd(), radius = .155f + .087f * rnd(), tilt = .07f + .33f * rnd();
      bool column = type % 3 == 0;
      if (column) {
        skirt *= .62f;
        radius *= .85f;
      }
      int rings = 14 + type % 4;
      float turn = rnd() * 6.28f;
      for (int ring = -3; ring < rings; ring++) {
        float t = ring / float(rings);
        int count = ring < 0 ? 4 : 5 + int(rnd() * 2);
        turn += .53f + .8f * rnd();
        float span = radius * (.84f + .28f * rnd()) * powf(1.02f - std::max(t, 0.f), column ? .78f : .57f);
        for (int i = 0; i < count; i++) {
          origin = skirt + (1.f - skirt) * (t + (.76f * rnd()) / rings);
          if (origin < .065f)
            continue;
          float a = turn + (i + .46f * rnd()) * 6.2831853f / count;
          V3 radial = {cosf(a), 0, sinf(a)}, cross = {-sinf(a), 0, cosf(a)}, up = {0, 1, 0};
          float length = span * (.61f + .47f * rnd());
          limb(a);
          V3 base = {0, origin, 0};
          if (ring < 0 || rnd() < .066f) {
            float l = length * (.08f + .29f * rnd());
            V3 end = base + l * (radial + up * (.51f * rnd() - .36f));
            if (layer == 1) {
              V3 elbow = (base + end) * .5f + up * l * .066f;
              stem(base, elbow, .0022f, .73f, .86f);
              stem(elbow, end, .00167f, .16f, 1.17f);
              if (i % 3 != 1 && l > .03f)
                stem(elbow, end - (end - elbow) * .43f + cross * l * .24f - up * l * .19f, .0012f, .16f,
                     1.32f, 3);
            }
            continue;
          }
          float slope = tilt + .52f * t - .61f * rnd();
          float r = (.0012f + .013f * length);
          V3 mid = base + length * (radial * .5f + up * (slope * .5f - .079f));
          V3 tip = base + length * (radial + up * slope + cross * (rnd() - .5f) * .18f);
          float light = .66f + t * .41f + (.28f * rnd());
          if (layer == 0) {
            stem(base, mid, r, .67f, .73f, 3, 0, .5f);
            stem(mid, tip, r * .67f, .19f, .83f, 3, .5f, 1);
          }
          float pitch = (rnd() - .5f) * .62f;
          spray(base, tip + radial * length * .22f, .415f * length, pitch, light, 0);
          spray(base, tip + up * .16f * length, .34f * length, pitch + 1.38f, light, 0);
          for (int b = 0; b < 7; b++) {
            float f = (b + .33f * rnd()) / 7.f;
            float side = b % 2 ? 1.f : -1.f;
            V3 start = f < .5f ? base + (mid - base) * (2.f * f) : mid + (tip - mid) * (2.f * f - 1.f);
            float l = (1.01f - .59f * f) * length * (.30f + .25f * rnd());
            V3 last = start + l * (radial * (.45f + .54f * rnd()) + cross * side * (.53f + .36f * rnd()) +
                                   up * (.04f + slope * .43f + .46f * rnd()));
            lateral(start, f);
            if (layer == 2)
              stem(start, last, r * .43f, .11f, .91f, 3);
            spray(start, last, .378f * l, side * (rnd() - .75f), light, b % 3 == 0 ? 0 : 1);
            spray((start + last) * .5f, last + (last - start) * .26f, .251f * l, side * (.71f + rnd()),
                  light * 1.13f, 2);
            for (int k = -1; k <= 1; k += 2) {
              V3 shootBase = start + (last - start) * (.37f + .19f * rnd());
              V3 out =
                  shootBase + (last - start) * .43f + l * (cross * (k * .24f) + up * (rnd() * .47f - .08f));
              shoot(shootBase);
              spray(shootBase, out, .166f * l, side * rnd(), light * 1.21f, 2);
              needles(shootBase, out, light);
            }
          }
        }
      }
      ends[layer] = indices.size();
    }
  }
};

// Two lobed leaf sprays and ten distance silhouettes in one mipmapped atlas.
// The latter are rendered from layer zero of the actual meshes at startup.
struct CrownAtlas {
  static constexpr int size = 1024;
  vector<uint32_t> pixels = vector<uint32_t>(size * size, 0x001e4e37);
  uint32_t color(V3 rgb) {
    auto c = [](float v) { return uint32_t(clamp(v, 0.f, 255.f)); };
    return 0xff000000u | c(rgb.x) | (c(rgb.y) << 8) | (c(rgb.z) << 16);
  }
  CrownAtlas() {
    for (int type = 0; type < 2; type++) {
      int y = type * 512;
      auto stroke = [&](V2 a, V2 b, float w) {
        for (float t = 0; t < 1; t += .001f) {
          V2 p = a + t * (b - a);
          for (int k = -w; k <= w; k++) {
            int x = int(p.x) + k;
            if (x > 0 && x < 511 && p.y >= 0 && p.y < 512)
              pixels[(y + int(p.y)) * size + x] = color({91, 68, 37});
          }
        }
      };
      V2 base = {251, 506}, tip = {257, 75};
      stroke(base, tip, 3);
      for (int j = 0; j < 13; j++) {
        float t = (.5f + j) / 13, side = (j % 2 ? 1.f : -1.f);
        V2 start = base + (tip - base) * t;
        V2 end = start + V2{side * (85 + 117 * sinf(t * 3.14f)), -38 - 65 * hash(j, 81)};
        stroke(start, end, 1);
        int count = type ? 18 : 12;
        for (int k = 0; k < count; k++) {
          int i = j * 48 + k + type * 1307;
          float a = hash(i, 24) * 5.4f - .53f;
          V2 p = start + (end - start) * ((k + .23f) / count) + V2{cosf(a), sinf(a)} * 17.f;
          V2 axis = {cosf(a), sinf(a)}, cross = {-axis.y, axis.x};
          float length = 14 + 16 * hash(i, 23), width = length * (.38f + .34f * hash(i, 77));
          V3 pigment = {86 + 50 * hash(i, 73), 107 + 41 * hash(i, 224), 41 + 28 * hash(i, 20)};
          pigment *= .53f + .67f * hash(i, 181);
          for (int dz = -37; dz <= 37; dz++)
            for (int dx = -37; dx <= 37; dx++) {
              V2 delta = {float(dx), float(dz)};
              float s = simd_dot(delta, axis) / length, z = simd_dot(delta, cross) / width;
              if (fabsf(s) >= 1 || z * z > (1 - s * s) * (.78f + .22f * sinf(19 * s + 2 * z)))
                continue;
              int X = p.x + dx, Y = p.y + dz;
              if (X < 8 || X >= 504 || Y < 8 || Y >= 504)
                continue;
              float vein = fabsf(z) < .05f ? .32f : .067f * cosf(24 * (s - .52f * fabsf(z)));
              pixels[(y + Y) * size + X] = color(pigment * (.88f + .16f * z + vein + .083f * hash(X, Y)));
            }
        }
      }
    }
    // The unused lower right corner holds one lobed leaf.
    for (int y = 0; y < 256; ++y)
      for (int x = 0; x < 256; ++x) {
        float u = (x - 128) / 124.f, t = (250.f - y) / 245.f;
        float lobe = .79f + .16f * sinf(31.f * t - fabsf(u) * 3.3f) + .032f * sinf(101.f * t);
        if (t < 0 || t > 1 || fabsf(u) > std::max(.016f, lobe * sinf(3.14159f * t)))
          continue;
        float veins = fabsf(u) < .023f ? .24f : .068f * cosf(31.f * t - fabsf(u) * 3.3f);
        pixels[(768 + y) * size + x + 768] =
            color(V3{104, 137, 52} * (.88f + .13f * u + veins + .083f * hash(x, y)));
      }
  }
  void project(const PineMesh &mesh, bool winter = false) {
    int kind = mesh.prototype - 8;
    bool oak = kind < 4;
    if (oak && !winter)
      project(mesh, true);
    int side = winter ? 128 : 256;
    int x = 512 + side * (kind % 2), y = (winter ? 768 : 0) + (kind / 2) * side;
    float width = oak ? 1.53f : .55f, height = oak ? 1.23f : 1.06f;
    for (int j = 0; j < side; j++) {
      float t = height * j / side;
      if (t > (oak ? .26f : 1.f))
        break;
      float radius = (oak ? .027f : .017f) * (1 - .81f * t) * side / width;
      for (int k = -radius; k <= radius; k++)
        pixels[(y + side - 1 - j) * size + x + side / 2 + k] = color({98, 78, 64});
    }
    for (int i = 0; i < mesh.ends[0]; i += 3) {
      if (winter && mesh.vertices[mesh.indices[i]].material.x >= 0)
        continue;
      PineVertex v[3];
      V2 p[3];
      for (int j = 0; j < 3; j++) {
        v[j] = mesh.vertices[mesh.indices[i + j]];
        p[j] = {side * .5f + v[j].position.x * side / width, side - 1 - v[j].position.y * side / height};
      }
      V2 a = p[1] - p[0], b = p[2] - p[0];
      float det = a.x * b.y - a.y * b.x;
      if (fabsf(det) < .001f)
        continue;
      V2 lo = simd_min(p[0], simd_min(p[1], p[2])), hi = simd_max(p[0], simd_max(p[1], p[2]));
      for (int v0 = std::max(0, int(lo.y)); v0 <= std::min(side - 1, int(hi.y)); v0++)
        for (int u = std::max(0, int(lo.x)); u <= std::min(side - 1, int(hi.x)); u++) {
          V2 r = V2{float(u), float(v0)} - p[0];
          float t = (r.x * b.y - r.y * b.x) / det, s = (r.y * a.x - r.x * a.y) / det;
          if (t < 0 || s < 0 || s + t > 1)
            continue;
          auto unpack = [](simd_half4 v) { return __builtin_convertvector(v, V4); };
          V4 uv = unpack(v[0].material) * (1 - s - t) + unpack(v[1].material) * t + unpack(v[2].material) * s;
          uint32_t pixel = color({95, 74, 55});
          if (uv.x >= 0) {
            pixel = pixels[int(uv.y * size) * size + int(uv.x * size)];
            if (!(pixel >> 24))
              continue;
          }
          pixels[(y + v0) * size + x + u] = pixel;
        }
    }
  }
};
