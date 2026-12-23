#pragma once
#include "Valley.hpp"

// Metric meshes used by the village and the rider's first-person view.
struct DetailVertex {
  V4 pos, normal, material;
};
struct Details {
  vector<DetailVertex> vertices;
  vector<Stone> obstructions;
  V3 origin{0, 0, 0};
  float side = 1;
  void tri(V3 a, V3 b, V3 c, V4 tint) {
    auto n = simd_normalize(simd_cross(b - a, c - a));
    n.z *= side;
    for (auto q : {a, b, c}) {
      q.z *= side;
      vertices.push_back({vec(origin + q, 1), vec(n), tint});
    }
  }
  void panel(V3 a, V3 b, V3 c, V3 d, V4 color) {
    tri(a, b, c, color);
    tri(a, c, d, color);
  }
  void box(V3 p, V3 dims, V4 color) {
    V3 a = {dims.x * .5f, 0, 0}, b = {0, dims.y * .5f, 0}, c = {0, 0, dims.z * .5f};
    for (int k = 0; k < 3; k++) {
      panel(p - a - b + c, p + a - b + c, p + a + b + c, p - a + b + c, color);
      panel(p - a - b - c, p - a + b - c, p + a + b - c, p + a - b - c, color);
      auto t = a;
      a = b;
      b = c;
      c = t;
    }
  }
  void rod(V3 a, V3 b, float r, V4 tint, int count = 10, float tip = 1) {
    auto axis = simd_normalize(b - a);
    auto x = simd_normalize(simd_cross(axis, fabsf(axis.y) > .97f ? V3{1, 0, 0} : V3{0, 1, 0})) * r;
    auto y = simd_cross(axis, x);
    for (int j = 0; j < count; j++) {
      float l = j * (2 * M_PI / count), h = (j + 1) * (2 * M_PI / count);
      auto u = x * cosf(l) + y * sinf(l), v = x * cosf(h) + y * sinf(h);
      panel(a + u, a + v, b + v * tip, b + u * tip, tint);
      tri(a, a + v, a + u, tint);
      tri(b, b + u * tip, b + v * tip, tint);
    }
  }
  // Short, uneven runs of granite on the steep part of the Mist Trail.
  void steps(const Land &land) {
    auto center = [](float x) { return 10632.f - 17.f * smooth(18107, 18155, x); };
    // Jointed granite outcrops on the uphill side. Their bases extend into
    // the bank. Leave the entire walking corridor and the river unobstructed.
    for (int i = 0; i < 215; ++i) {
      float x = 18101 + hash(i, 56) * 104;
      float upper = hash(i, 92);
      float z = center(x) - 5.9f - upper * upper * 32.f;
      float y = land.y(x, z);
      float group = noise(x * .073f, z * .11f);
      if (group < .26f || land.grade(x, z) < .42f)
        continue;
      float scale = (.68f + group) * (.33f + hash(i, 90) * 1.44f) * (1 + upper * upper * 1.86f);
      float angle = -.33f + .23f * hash(i, 49);
      float height = scale * (.68f + 1.3f * hash(i, 88));
      float w = scale * (.69f + hash(i, 47) * .78f), depth = scale * .67f;
      // Several overlapping discs approximate the elongated blocks for walking.
      for (float side : {-.59f, 0.f, .59f})
        obstructions.push_back(
            {x + side * w * cosf(angle), z + side * w * sinf(angle), std::min(w * .86f, depth)});
      float grey = .62f + .52f * hash(i, 75);
      V4 shade = {grey, grey * .99f, grey * .98f, 11};
      V3 ring[4][8];
      for (int k = 0; k < 4; k++)
        for (int j = 0; j < 8; j++) {
          float a = (j + .5f) * .785398f;
          float b = 1.f - .18f * (k == 0) - .28f * (k == 3) + hash(i, j, k + 301) * .12f;
          float dx = w * b * clamp(cosf(a) * 1.72f, -1.f, 1.f);
          float dz = depth * b * clamp(sinf(a) * 1.68f, -1.f, 1.f);
          float rise = k == 0 ? -1.8f : k == 1 ? -.11f : k == 2 ? .59f : 1.f;
          ring[k][j] = {x + dx * cosf(angle) - dz * sinf(angle) + rise * scale * .17f,
                        y + height * (rise + .26f * hash(j, i, k)) - .41f * dz,
                        z + dx * sinf(angle) + dz * cosf(angle) - .17f * rise * scale};
        }
      for (int j = 0; j < 8; j++) {
        int b = (j + 1) % 8;
        tri({x + .17f * scale, y + height * 1.17f, z - .17f * scale}, ring[3][j], ring[3][b], shade);
        for (int k = 0; k < 3; k++)
          panel(ring[k][j], ring[k][b], ring[k + 1][b], ring[k + 1][j], shade);
      }
    }
    for (int i = 0; i < 66; ++i) {
      if ((i > 11 && i < 17) || (i > 40 && i < 47))
        continue;
      float x = 18120.f + i * .59f;
      float middle = x + .295f;
      float z = center(middle);
      float h = land.y(x + .46f, center(x + .46f)) + .07f;
      float half = .67f + .47f * hash(i, 79);
      float shade = .85f + .35f * hash(i, 293);
      V4 color = {shade, shade * .95f, shade * .87f, 7};
      V3 rim[8];
      float notch = hash(i, 389) * .135f;
      for (int j = 0; j < 8; j++) {
        float a = j == 0 || j == 7 ? -.34f : j == 1 || j == 6 ? -.22f : j == 2 || j == 5 ? .22f : .33f;
        float b = (j < 4 ? -1.f : 1.f) * half * ((j == 0 || j == 3 || j == 4 || j == 7) ? .82f : 1);
        rim[j] = {middle + a + hash(i, j) * .076f, h + .051f * hash(i, j, 11) - notch * b * b,
                  center(middle + a) + b};
      }
      for (int j = 0; j < 8; j++) {
        auto a = rim[j], b = rim[(j + 1) % 8];
        V3 fall = {0, .56, 0};
        tri({middle, h + .026f, z}, a, b, color);
        panel(a, b, b - fall, a - fall, color);
      }
    }
  }
  // Glazing recessed behind a timber casing. The glass carries its centre and a
  // stable room seed so the shader can place the curtains behind the mullions.
  void sash(V3 centre, float facing, float room, V4 timber) {
    auto point = [&](float u, float v, float d) {
      return centre + (facing ? V3{d * facing, v, u} : V3{u, v, -d});
    };
    auto piece = [&](float u, float v, float d, float w, float h, float thickness, V4 paint) {
      box(point(u, v, d), facing ? V3{thickness, h, w} : V3{w, h, thickness}, paint);
    };
    V4 glass = {facing ? origin.z + centre.z * side : origin.x + centre.x, origin.y + centre.y, room, 3};
    panel(point(-.68, -.61, .04), point(.68, -.61, .04), point(.68, .61, .04), point(-.68, .61, .04), glass);
    for (float s : {-1.f, 1.f}) {
      piece(s * .713f, 0, .072f, .097f, 1.37f, .17f, timber);
      piece(0, s * .655f, .079f, 1.56f, .107f, .19f, timber);
      piece(s * .22f, 0, .076f, .034f, 1.22f, .048f, timber);
    }
    piece(0, .104f, .09f, 1.36f, .043f, .09f, timber);
    piece(0, -.71f, .10f, 1.64f, .071f, .38f, V4{.8, .77, .61, 1});
    piece(0, .725f, .10f, 1.65f, .056f, .29f, V4{.23, .26, .26, 1});
  }
  void village(const Land &land) {
    V4 cedar = {.81, .74, .61, 1}, trim = {.28, .32, .24, 1}, stone = {.74, .78, .79, 4};
    V4 iron = {.023, .026, .024, 6}, pine = {.18, .41, .32, 1};
    for (auto h : cabins) {
      float x = h.x, z = h.z, w = h.half, depth = h.canvas ? 2.76f : 3.3f, wall = h.canvas ? 2.02f : 2.83f;
      side = h.side;
      origin = {x, land.y(x, z) + .46f, z};
      float seed = hash(int(x), int(z)), room = hash(int(x), int(z), 52);
      float ridge = wall + (h.canvas ? 1.14f + .42f * seed : 1.62f + .79f * room);
      float tint = .73f + .64f * seed;
      V4 wood = seed > .69f ? V4{.46, .60, .54, 8} : V4{.77f * tint, .63f * tint, .51f * tint, 8};
      float fade = .77f + .21f * room;
      V4 canvas = {.76f * fade, .655f * fade, .49f * fade, 2};
      V4 jamb = seed > .69f ? cedar : room < .5f ? pine : trim;
      V4 facade = h.canvas ? canvas : wood;
      if (h.canvas) {
        // Rolled canvas fly, lashings and raised deck on timber piers.
        box({0, .206f, 0}, {2 * w + .042f, .41f, 2 * depth + .04f}, wood);
        box({0, .44f, 0}, {2 * w + .084f, .082f, 2 * depth + .084f}, cedar);
        for (float sign : {-1.f, 1.f}) {
          for (int k = 1; k < 4; k++) {
            float a = sign * (k * .57f + .17f);
            box({a, 1.26f, -depth - .012f}, {.025f, 1.58f, .049f}, {.36, .31, .21, 2});
          }
          rod({sign * .63f, wall - .04f, -depth - .06f}, {sign * 1.08f, .47f, -depth - .09f}, .056f, canvas,
              8, .76);
          box({sign * (w - .22f), -.54f, -depth - 1.26f}, {.17f, 1.07f, .17f}, trim);
        }
        rod({-.67f, 2.105f, -depth - .16f}, {.67f, 2.105f, -depth - .16f}, .103f, canvas, 14);
        for (float j : {-1.f, 1.f}) {
          rod({j * .49f, 2.105f, -depth - .16f}, {j * .53f, 2.105f, -depth - .16f}, .111f, trim, 10);
          for (float k : {-1.f, 1.f}) {
            box({j * (w - .23f), -.55f, k * (depth - .24f)}, {.21, 1.1, .21}, cedar);
          }
        }
      } else {
        box({0, wall + .71f, -depth - .025f}, {1.18f, .64f, .071f}, iron);
        for (int i = 0; i < 6; i++)
          box({0, wall + .48f + i * .089f, -depth - .075f}, {1.13f, .052f, .105f}, cedar);
        box({0, wall + .008f, -depth - .05f}, {2 * w, .13f, .13f}, jamb);
        for (int j = -6; j <= 6; j++) {
          float u = j * .615f, height = (ridge - wall) * (1.f - fabsf(u) / w);
          box({u, wall + height * .5f, -depth - .027f}, {.058f, height, .053f}, trim);
        }
      }
      if (!h.canvas)
        box({0, -.98f, 0}, {2 * w - .06f, 1.8f, depth * 2 - .03f}, stone);
      box({0, -.13f, -.69f}, {2 * w + .3f, .29f, depth * 2 + 1.63f}, trim);
      box({0, wall / 2, 0}, {2 * w, wall, depth * 2}, facade);
      for (float s : {-1.f, 1.f}) {
        float f = s * depth;
        tri({-w, wall, f}, {w, wall, f}, {0, ridge, f}, facade);
        box({s * (w - .06f), wall / 2, -depth}, {.18f, wall + .08f, .19f}, trim);
        V4 roof = h.canvas ? V4{.86f * fade, .774f * fade, .609f * fade, 2}
                           : (seed < .46f ? V4{.088, .089, .076, 9} : V4{.107, .085, .063, 9});
        float over = w + .47f, eave = wall - .47f * (ridge - wall) / w;
        // Bow canvas gently between the ridge pole and the eaves.
        auto fly = [&](float t, float d) {
          return V3{s * over * t, lerp(ridge, eave, t) + (h.canvas ? .084f - .43f * t * (1.f - t) : 0), d};
        };
        int spans = h.canvas ? 6 : 1;
        for (int j = 0; j < spans; j++) {
          float u = float(j) / spans, v = float(j + 1) / spans;
          panel(fly(u, -depth - .62f), fly(u, depth + .55f), fly(v, depth + .55f), fly(v, -depth - .62f),
                roof);
          for (float d : {-depth - .62f, depth + .55f})
            rod(fly(u, d), fly(v, d), h.canvas ? .028f : .084f, h.canvas ? canvas : trim, 6);
        }
        rod({s * over, eave, depth + .55f}, {s * over, eave, -depth - .62f}, h.canvas ? .038f : .084f, trim,
            6);
        if (h.canvas) {
          for (int k = 0; k <= 9; k++) {
            float d = lerp(-depth - .62f, depth + .55f, k / 9.f);
            float d2 = lerp(-depth - .62f, depth + .55f, (k + 1) / 9.f);
            if (k < 9)
              panel(fly(1, d), fly(1, d2), fly(1, d2) - V3{0, .119f, 0}, fly(1, d) - V3{0, .119f, 0}, canvas);
            if (k % 3 == 0) {
              float peg = s * (over + .86f);
              float base = land.y(x + peg, z + side * d) - origin.y;
              rod(fly(1, d), {peg, base + .054f, d}, .009f, trim, 4);
              rod({peg + s * .04f, base - .12f, d}, {peg - s * .01f, base + .126f, d}, .024f, iron, 6);
            }
          }
        } else {
          for (int j = 0; j < 10; j++) {
            float d = -depth - .2f + j * .78f;
            rod({s * (w - .037f), wall - .12f, d}, {s * over, eave - .071f, d}, .079f, trim, 5);
          }
        }
        float off = s * w * .604f;
        if (!h.canvas) {
          sash({off, 1.52f, -depth}, 0, room, jamb);
          sash({s * w, 1.51f, -.89f}, s, room, jamb);
          if (seed > .34f)
            sash({s * w, 1.51f, 1.59f}, s, seed, jamb);
          for (float t : {-1.f, 1.f}) {
            box({s * (w - .045f), wall / 2, t * depth}, {.22f, wall, .18f}, trim);
            if (seed < .72f) {
              box({s * (w + .049f), 1.51f, -.89f + t * .99f}, {.084f, 1.37f, .41f}, pine);
              for (float a : {-.45f, .45f})
                box({s * (w + .11f), 1.51f + a, -.89f + t * .99f}, {.041f, .08f, .419f}, trim);
            }
          }
          box({s * (w - .4f), 1.23f, -depth - 1.26f}, {.16f, 2.46f, .16f}, trim);
          rod({s * (w - .4f), 1.77f, -depth - 1.26f}, {s * (w - 1.12f), 2.44f, -depth - 1.26f}, .084f, cedar,
              5);
          for (float at : {.98f, 2.41f})
            box({s * at, 1.22f, -depth - 1.26f}, {.137f, 2.44f, .137f}, jamb);
          box({s * 2.43f, .81f, -depth - 1.26f}, {2.95f, .1f, .14f}, cedar);
          if (room > .6f) {
            for (int i = 0; i < 2; i++)
              for (float a : {.095f, .73f}) {
                float u = .99f + i * 1.46f;
                rod({s * u, a, -depth - 1.26f}, {s * (u + 1.46f), .825f - a, -depth - 1.26f}, .052f, trim, 4);
              }
          } else
            for (int j = 0; j < 14; j++)
              box({s * (.99f + j * .22f), .408f, -depth - 1.26f}, {.055f, .83f, .057f}, trim);
        } else {
          box({s * (w + .012f), 1.3f, 0}, {.09f, .72f, 1.3f}, trim);
          rod({s * (w + .067f), 1.69f, -.75f}, {s * (w + .067f), 1.69f, .75f}, .089f, canvas, 12);
          for (float k : {-1.f, 1.f})
            box({s * (w + .07f), 1.33f, .57f * k}, {.04f, .63f, .04f}, cedar);
          for (int j = 0; j < 4; j++)
            box({s * w, 1.02f, 1.74f - j * 1.25f}, {.065f, 2.04f, .065f}, cedar);
        }
      }
      if (!h.canvas) {
        float e = w + .33f;
        panel({-e, 2.91f, -depth + .01f}, {e, 2.91f, -depth + .01f}, {e, 2.48f, -depth - 1.84f},
              {-e, 2.48f, -depth - 1.84f}, {.077, .082, .065, 9});
        box({0, 2.43f, -depth - 1.83f}, {2 * e, .156f, .102f}, jamb);
        box({0, 2.42f, -depth - 1.26f}, {2 * e, .181f, .156f}, cedar);
        for (int i = -5; i <= 5; i++)
          rod({i * .88f, 2.83f, -depth}, {i * .88f, 2.402f, -depth - 1.84f}, .067f, trim, 4);
        float cx = w * (room > .43f ? -.57f : .57f);
        box({cx, 3.16f, 1.5f}, {.84f, 4.14f, .95f}, stone);
        box({cx, 5.27f, 1.5f}, {1, .155f, 1.05f}, trim);
        rod({cx, 5.32f, 1.5f}, {cx, 5.59f, 1.5f}, .198f, iron);
        rod({cx, 5.59f, 1.5f}, {cx, 5.64f, 1.5f}, .24f, iron);
      }
      for (int j = 0; j < 4; j++) {
        box({0, -.162f - .15f * j, -depth - 1.62f - .29f * j}, {1.95f, .16f, .295f}, trim);
        box({0, -.113f - .15f * j, -depth - 1.64f - .29f * j}, {2.f, .054f, .305f}, cedar);
      }
      for (float s : {-1.f, 1.f}) {
        box({s * .981f, .054f, -depth - 2.42f}, {.107f, 1.07f, .107f}, jamb);
        if (h.canvas)
          box({s * .981f, .414f, -depth - 1.345f}, {.11f, .828f, .11f}, jamb);
        rod({s * .981f, .827f, -depth - 1.34f}, {s * .981f, .574f, -depth - 2.56f}, .047f, cedar, 7);
      }
      box({0, 1.04f, -depth - .014f}, {1.27f, 2.14f, .134f}, cedar);
      box({0, 1, -depth - .086f}, {1.07f, 2, .065f}, jamb);
      box({0, 1.47f, -depth - .133f}, {.82f, .8f, .038f}, {x, origin.y + 1.47f, room, 3});
      box({0, 1.47f, -depth - .16f}, {.035f, .80f, .04f}, trim);
      box({0, 1.47f, -depth - .16f}, {.83f, .035f, .04f}, trim);
      box({0, .48f, -depth - .15f}, {.85f, .76f, .045f}, wood);
      box({.42f, .91f, -depth - .153f}, {.074f, .231f, .04f}, iron);
      rod({.42f, .92f, -depth - .17f}, {.42f, .92f, -depth - .261f}, .037f, {.43, .24, .085, 0});
      box({.95f, 1.815f, -depth - .138f}, {.17f, .254f, .16f}, {.53, .39, .21, 5});
      box({.95f, 1.95f, -depth - .138f}, {.26f, .054f, .27f}, iron);
      box({.95f, 1.687f, -depth - .138f}, {.196f, .038f, .195f}, iron);
      for (float s : {-1.f, 1.f})
        box({.95f + s * .081f, 1.815f, -depth - .224f}, {.014f, .256f, .014f}, iron);
      // A few occupied porches, with canvas camp chairs and firewood.
      if (room > .23f) {
        float a = seed > .52f ? -1.57f : 1.57f;
        V4 cloth = seed > .39f ? V4{.047, .156, .129, 2} : V4{.35, .124, .071, 2};
        for (float s : {-.277f, .277f}) {
          rod({a + s, .019f, -depth - .96f}, {a + s, .948f, -depth - .27f}, .021f, iron, 7);
          rod({a + s, .019f, -depth - .34f}, {a + s, .49f, -depth - .89f}, .021f, iron, 7);
        }
        box({a, .46f, -depth - .661f}, {.576f, .042f, .51f}, cloth);
        panel({a - .282f, .444f, -depth - .62f}, {a + .282f, .444f, -depth - .62f},
              {a + .282f, .906f, -depth - .302f}, {a - .282f, .906f, -depth - .302f}, cloth);
      }
      if (!h.canvas && seed > .21f)
        for (int j = 0; j < 3; j++)
          for (int k = 0; k < 5 - j; k++) {
            float u = 2.39f + j * .084f + .17f * k, v = .11f + j * .141f;
            rod({u, v, -depth - .12f}, {u, v, -depth - .69f - .09f * hash(k, j)}, .087f, cedar, 7);
          }
      // Alternate food lockers and picnic tables along the path.
      origin = {x + w + 2.8f, land.y(x + w + 2.8f, z - side * 4), z - side * 4};
      if (seed < .35f) {
        V4 enamel = {.087, .066, .049, 6};
        box({0, .397f, 0}, {1.14f, .9f, .77f}, enamel);
        box({0, .849f, 0}, {1.19f, .049f, .82f}, iron);
        box({0, .459f, -.396f}, {1.04f, .651f, .044f}, iron);
        box({0, .462f, -.424f}, {.986f, .61f, .029f}, enamel);
        box({.396f, .46f, -.448f}, {.087f, .22f, .038f}, iron);
        box({-.289f, .58f, -.449f}, {.18f, .128f, .026f}, {.45, .38, .21, 6});
        continue;
      }
      for (int b = -2; b <= 2; b++)
        box({0, .77f, b * .171f}, {1.86f, .082f, .162f}, cedar);
      for (float s : {-1.f, 1.f}) {
        box({0, .468f, .7f * s}, {1.93, .08, .26}, cedar);
        box({s * .67f, .404f, 0}, {.101f, .086f, 1.61f}, trim);
        for (float j : {-.67f, .67f})
          rod({j, .74f, .25f * s}, {j, -.16f, s * .659f}, .068, trim, 5);
      }
      if (room > .45f) {
        box({.47f, 1.018f, 0}, {.58f, .41f, .42f}, {.26, .047, .022, 6});
        box({.47f, 1.227f, 0}, {.609f, .07f, .457f}, {.68, .644, .57, 6});
        rod({-.28f, .812f, 0}, {-.28f, 1.099f, 0}, .054f, {.028, .108, .086, 6});
        rod({-.28f, 1.099f, 0}, {-.28f, 1.16f, 0}, .047f, iron);
      }
    }
  }
  void bike() {
    // Rider coordinates are right, up, forward. Control cables are quadratic curves.
    V4 black = {.016, .02, .021, 0}, rubber = {.029, .032, .028, 6}, frame = {.012, .176, .163, 0},
       silver = {.32, .372, .39, 0}, brass = {.64, .326, .076, 0}, saddle = {.214, .076, .028, 6};
    rod({0, -.415, .71}, {0, -.29, .772}, .023, black, 20);
    rod({0, -.736, .805}, {0, -.388, .712}, .041, frame, 20);
    rod({0, -.838, .173}, {0, -.524, .75}, .035, frame, 16);
    rod({-.124, -.29, .772}, {.124, -.29, .772}, .0165, black, 20);
    for (float s : {-1.f, 1.f}) {
      rod({s * .036f, -.29f, .772f}, {s * .036f, -.352f, .737f}, .023, black, 16);
      rod({s * .112f, -.29f, .772f}, {s * .196f, -.252f, .749f}, .016, black, 16);
      rod({s * .194f, -.252f, .749f}, {s * .36f, -.251f, .704f}, .021, saddle, 20);
      for (int j = 0; j < 26; j++) {
        float t = j * .00552f;
        rod({s * (.209f + t), -.251f, .744f - .27f * t}, {s * (.211f + t), -.251f, .7434f - .27f * t}, .0214,
            black, 16);
      }
      for (float j : {.204f, .35f})
        rod({j * s, -.251f, .80f - .27f * j}, {(j + .008f) * s, -.251f, .798f - .27f * j}, .023, brass, 20);
      rod({s * .184f, -.252f, .752f}, {s * .19f, -.258f, .812f}, .013, black);
      rod({s * .19f, -.258f, .812f}, {s * .30f, -.281f, .79f}, .007, silver, 10, .62);
      rod({s * .044f, -.698f, .805f}, {s * .066f, -1.155f, .947f}, .023, black);
      V3 a = {s * .19f, -.25f, .808f}, m = {-s * .076f, -.21f, 1.23f}, b = {s * .028f, -.74f, .802f};
      auto curve = [&](float t) { return a * sq(1 - t) + m * (2 * t * (1 - t)) + b * sq(t); };
      for (int j = 0; j < 22; j++)
        rod(curve(j / 22.f), curve((j + 1) / 22.f), .003, black, 6);
    }
    // Brass bell and thumb lever.
    rod({-.161, -.266, .758}, {-.161, -.223, .758}, .022, black, 18);
    for (int i = 0; i < 7; i++) {
      float a = i * .209f, b = a + .209f;
      rod({-.161f, -.224f + .035f * sinf(a), .758f}, {-.161f, -.224f + .035f * sinf(b), .758f},
          .034 * cosf(a), brass, 24, cosf(b) / cosf(a));
    }
    rod({-.161, -.198, .758}, {-.161, -.185, .758}, .005, black);
    rod({-.15, -.236, .738}, {-.127, -.236, .69}, .005, silver);
    // Raised stem cap, clamping plate and four recessed bolt heads.
    box({0, -.288, .764}, {.071, .041, .043}, black);
    for (float x : {-.025f, .025f})
      for (float t : {-.011f, .011f}) {
        rod({x, -.288f + t, .74f}, {x, -.288f + t, .736f}, .0046, silver, 12);
        rod({x, -.288f + t, .735f}, {x, -.288f + t, .734f}, .0027, black, 6);
      }
    rod({0, -.271, .767}, {0, -.26, .764}, .019, black, 24);
    rod({0, -.26, .764}, {0, -.258, .764}, .007, silver, 6);
    V3 center = {0, -1.155, .947};
    silver.w += 20;
    rubber.w += 20;
    for (int i = 0; i < 64; i++) {
      auto rim = [&](int j, float r) {
        float a = j * M_PI / 32;
        return center + V3{0, r * cosf(a), r * sinf(a)};
      };
      rod(rim(i, .326), rim(i + 1, .326), .029, rubber);
      for (float x : {-.012f, .012f}) {
        auto a = rim(i, .351) + V3{x, 0, 0};
        auto b = rim(i + 1, .351) + V3{.35f * x, 0, 0};
        rod(a, a + (b - a) * .72f, .005, rubber, 5);
      }
      rod(rim(i, .302), rim(i + 1, .302), .013, silver);
      if (i % 2 == 0)
        rod(center, rim(i, .3), .0013, silver, 4);
    }
  }
};
