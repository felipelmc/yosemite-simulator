#pragma once
#include "Valley.hpp"

// World-locked, instanced trees. One skeleton at all distances. Each tier
// adds to the silhouette of the last, retaining existing branches at the same
// locations as we get closer to a tree. Unit length is the individual height.
struct PineVertex {
  V4 position;         // xyz in object space, w is the height of insertion
  simd_half4 normal;   // w is the bending weight along the supporting limb
  simd_half4 material; // uv (u >= 2 for opaque blades), reflected light, tier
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
  // Start of each three-needle fascicle or lobed blade in the close mesh.
  vector<uint32_t> bladeStarts;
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
    float curve = .14f + .21f * rnd();
    float twist = (rnd() - .5f) * 1.16f;
    float tint = shade * (.75f + .48f * rnd());
    if (layer != detail)
      return;
    // Local rectangles in the twig atlas. A small inset keeps neighbouring
    // sprites out of the filtered silhouette at the branch tips.
    static constexpr V4 shoots[] = {{.472f, .172f, .397f, .779f},
                                    {.302f, .124f, .036f, .301f},
                                    {.811f, .138f, .035f, .369f},
                                    {.789f, .160f, .439f, .832f}};
    int variant = detail == 0 ? 0 : int(hash(prototype, order, 17) * 4);
    V4 atlas = shoots[variant];
    if (prototype >= 8) {
      float start = hash(prototype, order, 635) > .43f ? .5f : 0.f;
      atlas = {.25f, .245f, start + .004f, start + .496f};
    }
    // Intermediate rings let a frond bow under load instead of moving as
    // a single flat fan. Reserve the finest folds for close broadleaf sprays.
    int sections = (detail == 2 && (prototype >= 8 || bud.y < 0)) ? 2 : 1;
    for (int i = 0; i <= sections; ++i) {
      float j = float(i) / sections;
      float s = j * (1.f - .19f * curve);
      float angle = roll + j * twist;
      V3 side = right * cosf(angle) + up * sinf(angle);
      V3 normal = simd_cross(side, axis);
      V3 center = base + delta * s;
      float u = .91f + .11f * sinf(j * 4.3f);
      center += normal * (j * (1.f - j) * curve * 1.22f * span);
      for (int v = -1; v <= 1; v++) {
        V3 p = center + side * (v * span * u) + normal * (curve * span * abs(v));
        V3 n =
            simd_normalize(normal * (.56f - .07f * abs(v)) + axis * .37f - side * (v * .46f) + V3{0, .52, 0});
        float weight = fork.y < 0 ? j : support;
        // The lower right of the last cell contains a separate bark sample.
        // Taper the UV footprint at the petiole to stay inside this shoot.
        float crop = prototype < 8 && variant == 3 && v > 0 ? lerp(.34f, 1.f, j) : 1.f;
        int k = add(p, n, weight, atlas.x + atlas.y * v * crop, lerp(atlas.w, atlas.z, j),
                    tint * (.7f + .4f * j));
        if (i && v > -1)
          quad(k - 4, k - 3, k - 1, k);
      }
    }
  }
  // A tapered, three-sided terminal stem. All three sides meet at the
  // same point so fine branchlets can replace the large close-up fans.
  void spur(V3 base, V3 tip, float r, float light) {
    V3 axis = simd_normalize(tip - base);
    V3 side = simd_normalize(simd_cross(axis, V3{0, 1, 0})), up = simd_cross(side, axis);
    int q = add(tip, up, support, -1.5f, .11f + simd_distance(tip, base) * 5, light);
    for (int i = 0; i < 3; ++i) {
      float a = i * 2.0943951f;
      V3 n = side * cosf(a) + up * sinf(a);
      auto k = add(base + n * r, n, support, -2.f + i * .333f, .11f, light * .81f);
      indices.insert(indices.end(), {uint32_t(q), uint32_t(k), uint32_t(i == 2 ? q + 1 : k + 1)});
    }
  }
  // The near crown uses opaque surfaces throughout. Across a blade,
  // U runs from 2 to 3, with the midrib at 2.5. V measures distance
  // from the leaf base to the tip. Negative V is the oak petiole.
  void triangle(uint32_t a, uint32_t b, uint32_t c) { indices.insert(indices.end(), {a, b, c}); }
  // Fascicles sit around the whole shoot. Each needle grows out from a
  // shared socket, through a triangular section, then tapers to a point.
  void needles(V3 base, V3 tip, float light, bool inner = false) {
    if (layer != 3)
      return;
    V3 axis = simd_normalize(tip - base);
    V3 right = simd_normalize(simd_cross(axis, V3{0, 1, 0})), up = simd_cross(right, axis);
    float length = simd_distance(base, tip);
    int clusters = clamp(int(8.f + 276.f * length), 9, inner ? 14 : 21);
    float phase = bud.w + origin * 73.f + 6.28f * hash(order, prototype, 65);
    float scale = std::min(.0126f, length * .38f + .0066f);
    for (int j = 0; j < clusters; ++j) {
      float t = (j + hash(order, j, 11) * .67f) / clusters;
      float angle = phase + 2.39996f * j + .74f * hash(order, j, 67);
      V3 side = right * cosf(angle) + up * sinf(angle);
      V3 around = simd_cross(axis, side);
      float along = inner ? .22f + .77f * t : .04f + .95f * t;
      V3 socket = base + (tip - base) * along;
      float axial = .28f + .91f * t + .51f * hash(order, j, 63);
      bladeStarts.push_back(vertices.size());
      for (int k = -1; k <= 1; ++k) {
        int key = 3 * j + k + 1;
        float seed = hash(order, key, 62);
        float l = scale * (.74f + .64f * seed);
        V3 dir = simd_normalize(side * (1.f - .48f * t) + axis * (axial + .39f * (seed - .5f)) +
                                around * (k * (.16f + .39f * hash(order, key, 75))));
        V3 wing = simd_normalize(simd_cross(axis, dir));
        V3 ridge = simd_cross(dir, wing);
        V3 end = socket + l * dir;
        float bend = .21f + .21f * hash(order, key, 18);
        V3 joint = socket + l * (dir * bend - ridge * (.011f + .037f * seed));
        float width = (.036f + .026f * hash(order, key, 129)) * l;
        float shade = light * (.78f + .36f * hash(order, key, 79));
        V3 n = simd_normalize(side + V3{0, .38, 0});
        int q = add(socket, n, support, 2.5f, 0.f, shade);
        add(joint - wing * width, simd_normalize(n - wing * .68f), support, 2.f, bend, shade);
        add(joint + wing * width, simd_normalize(n + wing * .68f), support, 3.f, bend, shade);
        add(joint + ridge * (width * .87f), n, support, 2.5f, bend, shade);
        add(end, simd_normalize(n + dir * .53f), support, 2.5f, 1.f, shade);
        triangle(q, q + 2, q + 1);
        triangle(q, q + 1, q + 3);
        triangle(q, q + 3, q + 2);
        triangle(q + 4, q + 1, q + 2);
        triangle(q + 4, q + 3, q + 1);
        triangle(q + 4, q + 2, q + 3);
      }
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
  // Alternate oak leaves. A tapered stalk joins the woody axis to a
  // bowed midrib. Lobes and sinuses are vertices on each side, with a
  // little asymmetry in their pitch and outline. No alpha cutouts.
  void blades(V3 base, V3 tip, int key, float light) {
    if (layer != 3)
      return;
    V3 axis = simd_normalize(tip - base);
    V3 right = simd_normalize(simd_cross(axis, V3{0, 1, 0})), up = simd_cross(right, axis);
    int count = clamp(int(5.f + simd_distance(base, tip) * 158.f), 9, key == 2 ? 9 : 18);
    float phase = bud.w + key * 1.41f + hash(order, key, 882) * 6.28f;
    for (int i = 0; i < count; ++i) {
      auto variation = [&](int salt) { return hash(key * 31 + i, order, salt); };
      float a = phase + i * 2.39996f + .94f * variation(87);
      float t = key == 2 ? .19f : .03f;
      t += (1.f - t) * (i + .84f * variation(41)) / count;
      V3 socket = base + (tip - base) * t;
      V3 lateral = right * cosf(a) + up * sinf(a);
      V3 dir = simd_normalize(axis * (.13f + .79f * variation(42) + .24f * t) + lateral +
                              V3{0, .39f * variation(89) - .18f, 0});
      V3 wing = simd_normalize(simd_cross(dir, V3{0, 1, 0}));
      V3 normal = simd_normalize(simd_cross(wing, dir) + wing * (2.43f * variation(62) - 1.215f));
      wing = simd_cross(dir, normal);
      float l = (.011f + .0095f * variation(415)) * (.88f + .23f * t);
      float width = l * (.255f + .123f * variation(711));
      float shade = light * (.60f + .34f * variation(32) + .08f * t);
      float arch = .08f + .25f * variation(61);
      float curl = .02f + .23f * variation(73);
      float twist = 1.17f * (variation(81) - .5f);
      V3 root = socket + l * (dir * .16f + normal * .034f);
      float r = l * .023f;
      bladeStarts.push_back(vertices.size());
      int petiole = add(socket - wing * r, normal, support, 2.45f, -.16f, shade);
      add(socket + wing * r, normal, support, 2.55f, -.16f, shade);
      add(socket - normal * r, -normal, support, 2.5f, -.16f, shade);
      int first = add(root, normal, support, 2.5f, 0, shade);
      triangle(petiole, petiole + 1, first);
      triangle(petiole + 1, petiole + 2, first);
      triangle(petiole + 2, petiole, first);
      auto rib = [&](float s) {
        return root +
               l * (dir * s + normal * (s * (arch - s * (arch + curl))) + wing * (.16f * s * s * twist));
      };
      auto tangentNormal = [&](float s) {
        return normal + dir * (2.f * s * (arch + curl) - arch) - wing * (twist * s);
      };
      // Each side has its own lobe depths and skew. The midrib supports
      // the lobes at the notches so their margins do not fold over.
      static constexpr float spine[] = {0.f, .26f, .475f, .69f, 1.f};
      for (int j = 1; j <= 4; ++j) {
        float s = spine[j];
        add(rib(s), simd_normalize(tangentNormal(s)), support, 2.5f, s, shade);
      }
      for (int side : {-1, 1}) {
        static constexpr float along[] = {.103f, .18f,  .239f, .27f,  .312f, .398f, .461f,
                                          .482f, .546f, .615f, .694f, .713f, .807f, .895f};
        static constexpr float profile[] = {.38f,  .67f,  .72f,  .549f, .633f, .91f,  .958f,
                                            .662f, .848f, .998f, .916f, .65f,  .684f, .422f};
        float roll = .051f + .36f * variation(83 + side);
        float skew = .060f * (variation(382 + side) - .5f);
        float depth = .12f * variation(386 + side);
        int edge = vertices.size();
        float prevS = 0, prevW = 0;
        for (int j = 0; j < 14; ++j) {
          float s = along[j] + skew + .021f * (variation(93 + side * 15 + j) - .5f);
          float w = profile[j] * (.87f + .13f * variation(132 + side * 15 + j));
          if (j == 3 || j == 7 || j == 11)
            w -= depth;
          // Preserve winding through the notches, even on highly skewed
          // leaves. Each fan progresses in angle around its own rib point.
          if (j) {
            float pivot = spine[j <= 5 ? 1 : j <= 9 ? 2 : 3];
            s = std::max(s, pivot + w * (prevS - pivot) / prevW + .018f);
          }
          prevS = s;
          prevW = w;
          float fold = roll + side * s * twist + .046f * (variation(691 + j) - .5f);
          V3 p = rib(s) + width * w * (wing * side + normal * fold);
          V3 n = simd_normalize(tangentNormal(s) - wing * (side * roll * 1.45f));
          add(p, n, support, 2.5f + side * .5f * w, s, shade);
        }
        auto face = [&](int a, int b, int c) {
          if (side > 0)
            triangle(a, b, c);
          else
            triangle(a, c, b);
        };
        face(first, edge, first + 1);
        for (int j = 0; j < 13; j++) {
          int center = first + (j < 5 ? 1 : j < 9 ? 2 : 3);
          if (j == 5 || j == 9)
            face(center - 1, edge + j, center);
          face(center, edge + j, edge + j + 1);
        }
        face(first + 3, edge + 13, first + 4);
      }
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
            float seat = .54f + .46f * hash(order, m, 664);
            V3 base = m % 2 ? root + (bend - root) * seat : bend + (end - bend) * seat;
            shoot(base);
            V3 twig =
                base + (dir * .084f + up * (.09f * rnd() - .012f) + direction * .33f) * (.72f + .57f * rnd());
            V3 elbow =
                base + (twig - base) * .52f + up * ((hash(order, m, 31) - .5f) * .049f) + cross * .008f;
            V3 spurTip = elbow + dir * .034f - cross * (flank * .033f) + up * (hash(order, m, 77) * .058f);
            if (layer == 1) {
              stem(base, elbow, .00175f, .61f, .91f, 3);
              stem(elbow, twig, .0011f, .22f, 1.1f, 3);
              spur(elbow, spurTip, .00105f, 1.f);
            }
            blades(base, elbow, 2, brightness * 1.06f);
            blades(elbow, twig, 0, brightness * 1.31f);
            blades(elbow, spurTip, 1, brightness * 1.16f);
            float spread = .058f + .034f * rnd();
            float roll = (rnd() - .5f) * 1.82f;
            // Broad silhouette fill is retired gradually as the fine wood
            // and its separate leaves take over. Keep the same random stream.
            spray(base, twig, spread, roll, -brightness, m < 4 ? 0 : 1);
            spray(elbow, spurTip, spread * .58f, roll + 1.61f, brightness * .95f, m % 2 ? 1 : 0);
            for (int side : {-1, 1}) {
              V3 junction = elbow + (twig - elbow) * (.12f + .58f * rnd());
              V3 last = twig + dir * (.047f * rnd()) + up * (.088f * rnd() - .041f) + cross * (side * .043f);
              if (layer == 2)
                spur(junction, last, .00086f, 1.08f);
              blades(junction, last, side + 4, brightness * 1.29f);
              spray(junction, last, .044f, roll + side * .85f, brightness * 1.09f, 2);
              spray(side > 0 ? elbow : base, side > 0 ? twig : elbow, .035f, roll - side * .69f,
                    brightness * .96f, 2);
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
  // The leading bud carries a small whorl of new growth. Its random
  // stream is independent of the old wood so the trunk and lower limbs
  // remain identical across all distance tiers.
  void leader(V3 tip, V3 direction, V3 cross, float length, float r, float light) {
    if (layer < 2)
      return;
    int saved = order;
    order += 900001;
    lateral(tip, 1.f);
    for (int j = -1; j <= 1; ++j) {
      shoot(tip);
      float reach = length * (.16f + .11f * rnd()) * (j ? .81f : 1.04f);
      V3 end = tip + reach * (direction + cross * (j * .69f) + V3{0, .63f * rnd() - .28f, 0});
      if (layer == 2)
        spur(tip, end, r * .24f, .98f);
      spray(tip, end, reach * .45f, j * 1.22f + .54f * rnd(), light * 1.12f, 2);
      needles(tip, end, light);
    }
    order = saved;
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
      if (layer == 3 && type < 12) {
        // The close mesh dominates allocation. Size from the number of
        // supporting twigs to avoid repeatedly copying a multi-MB buffer.
        size_t estimate = size_t(ends[2]) * (type < 8 ? 7 : 12);
        vertices.reserve(estimate);
        indices.reserve(estimate * 4);
      }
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
          spray(base, tip + radial * length * .22f, .415f * length, pitch, -light, 0);
          spray(base, tip + up * .16f * length, .34f * length, pitch + 1.38f, -light, 0);
          for (int b = 0; b < 7; b++) {
            float f = (b + .24f + .67f * rnd()) / 7.f;
            float side = b % 2 ? 1.f : -1.f;
            V3 start = f < .5f ? base + (mid - base) * (2.f * f) : mid + (tip - mid) * (2.f * f - 1.f);
            float l = (1.03f - .55f * f) * length * (.34f + .27f * rnd());
            V3 last = start + l * (radial * (.45f + .54f * rnd()) + cross * side * (.53f + .36f * rnd()) +
                                   up * (.04f + slope * .43f + .46f * rnd()));
            lateral(start, f);
            if (layer == 2)
              stem(start, last, r * .39f, .17f, .91f, 3);
            needles(start, last, light, true);
            spray(start, last, .36f * l, side * (rnd() - .75f), light, b % 3 == 0 ? 0 : 1);
            spray((start + last) * .5f, last + (last - start) * .26f, .287f * l, side * (.71f + rnd()),
                  light * 1.13f, 2);
            for (int k = -1; k <= 1; k += 2) {
              V3 shootBase = start + (last - start) * (.39f + k * .12f + .23f * rnd());
              V3 out =
                  shootBase + (last - start) * .49f + l * (cross * (k * .32f) + up * (rnd() * .62f - .21f));
              shoot(shootBase);
              if (layer == 2)
                spur(shootBase, out, r * .21f, .98f);
              spray(shootBase, out, .188f * l, side * rnd() + k * .86f, light * 1.21f, 2);
              needles(shootBase, out, light);
            }
          }
          leader(tip, simd_normalize(tip - mid), cross, length, r, light);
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
        float t = (.33f + j + .38f * hash(j, type, 16)) / 13, side = (j % 2 ? 1.f : -1.f);
        V2 start = base + (tip - base) * t;
        V2 end = start + V2{side * (70 + 135 * sinf(t * 3.14f)) * (.77f + .37f * hash(j, type, 92)),
                            -35 - 69 * hash(j, type, 81)};
        stroke(start, end, 1);
        int count = type ? 18 : 12;
        for (int k = 0; k < count; k++) {
          int i = j * 48 + k + type * 1307;
          float a = hash(i, 24) * 5.4f - .53f;
          V2 p = start + (end - start) * ((k + .23f) / count) + V2{cosf(a), sinf(a)} * 17.f;
          V2 axis = {cosf(a), sinf(a)}, cross = {-axis.y, axis.x};
          float length = 15 + 16 * hash(i, 23), width = length * (.35f + .31f * hash(i, 77));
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
