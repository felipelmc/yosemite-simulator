#pragma once
#include "Valley.hpp"

// World-locked, instanced conifers. One skeleton at all distances. Each tier
// adds to the silhouette of the last, retaining existing branches at the same
// locations as we get closer to a tree. Unit length is the individual height.
struct PineVertex {
  V4 position; // xyz in object space, w is the height of insertion
  V4 normal;   // w is flexibility
  V4 material; // uv, reflected light, level of detail
};
struct PineMesh {
  static constexpr int variants = 8;
  vector<PineVertex> vertices;
  vector<uint32_t> indices;
  int ends[4]{};
  int prototype, layer = 0;
  int order = 0;
  float origin = 0;
  float rnd() { return hash(prototype + 432, ++order, 825); }
  int add(V3 p, V3 n, float flexibility, float u, float v, float shade) {
    int k = int(vertices.size());
    vertices.push_back({vec(p, origin), vec(n, flexibility), {u, v, shade, float(layer)}});
    return k;
  }
  void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    indices.insert(indices.end(), {a, b, c, c, b, d});
  }
  // Capped by overlapping shoots. Taper can reach the sharp tip of a dead stem.
  void stem(V3 a, V3 b, float r, float taper, float shade, int sides = 4) {
    V3 axis = simd_normalize(b - a);
    V3 right = simd_normalize(simd_cross(axis, V3{0, 1, 0})), up = simd_cross(right, axis);
    float length = simd_distance(a, b);
    int start = vertices.size();
    for (int i = 0; i <= sides; ++i) {
      float t = float(i) / sides;
      V3 n = right * cosf(6.2831853f * t) + up * sinf(6.2831853f * t);
      auto k = add(a + n * r, n, simd_length(a.xz), t - 2, .11f, shade);
      add(b + n * r * taper, n, simd_length(b.xz), t - 2, .11f + length * 5, shade);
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
    for (int j = 0; j < 2; ++j) {
      float s = j * (1.f - .36f * curve);
      float angle = roll + j * twist;
      V3 side = right * cosf(angle) + up * sinf(angle);
      V3 normal = simd_cross(side, axis);
      V3 center = base + delta * s;
      float u = j ? .935f : .99f;
      for (int v = -1; v <= 1; v++) {
        V3 p = center + side * (v * span * u) + normal * (curve * span * abs(v));
        V3 n =
            simd_normalize(normal * (.56f - .07f * abs(v)) + axis * .37f - side * (v * .46f) + V3{0, .52, 0});
        int k = add(p, n, simd_length(p.xz), atlas.x + atlas.y * v, j ? atlas.z : atlas.w,
                    tint * (.7f + .4f * j));
        if (j && v > -1)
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
      uint32_t k = add(p - width, n, simd_length(p.xz), 2, 0, light);
      add(p + width, n, simd_length(p.xz), 2, 1, light);
      add(q, n, simd_length(q.xz), 3, 0, light * 1.3f);
      indices.insert(indices.end(), {k, k + 1, k + 2});
    }
  }
  void grow(int type) {
    prototype = type;
    for (layer = 0; layer < 4; layer++) {
      order = 0;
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
            stem(base, mid, r, .67f, .73f, 3);
            stem(mid, tip, r * .67f, .19f, .83f, 3);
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
            if (layer == 2)
              stem(start, last, r * .43f, .11f, .91f, 3);
            spray(start, last, .378f * l, side * (rnd() - .75f), light, b % 3 == 0 ? 0 : 1);
            spray((start + last) * .5f, last + (last - start) * .26f, .251f * l, side * (.71f + rnd()),
                  light * 1.13f, 2);
            for (int k = -1; k <= 1; k += 2) {
              V3 fork = start + (last - start) * (.37f + .19f * rnd());
              V3 out = fork + (last - start) * .43f + l * (cross * (k * .24f) + up * (rnd() * .47f - .08f));
              spray(fork, out, .166f * l, side * rnd(), light * 1.21f, 2);
              needles(fork, out, light);
            }
          }
        }
      }
      ends[layer] = indices.size();
    }
  }
};
