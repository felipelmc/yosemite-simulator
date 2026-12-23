#pragma once
#include "Valley.hpp"

// Metric meshes used by the village and the rider's first-person view.
struct DetailVertex {
  V4 pos, normal, material;
};
struct Details {
  vector<DetailVertex> vertices;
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
    for (int i = 0; i < 66; ++i) {
      if ((i > 11 && i < 17) || (i > 40 && i < 47))
        continue;
      float x = 18120.f + i * .59f;
      float middle = x + .295f;
      float z = center(middle);
      float h = land.y(x + .46f, center(x + .46f)) + .07f;
      float half = .78f + .32f * hash(i, 79);
      float shade = .85f + .35f * hash(i, 293);
      V4 color = {shade, shade * .95f, shade * .87f, 7};
      V3 rim[8];
      float notch = hash(i, 389) * .09f;
      for (int j = 0; j < 8; j++) {
        float a = j == 0 || j == 7 ? -.34f : j == 1 || j == 6 ? -.22f : j == 2 || j == 5 ? .22f : .33f;
        float b = (j < 4 ? -1.f : 1.f) * half * ((j == 0 || j == 3 || j == 4 || j == 7) ? .82f : 1);
        rim[j] = {middle + a + hash(i, j) * .028f, h + .026f * hash(i, j, 11) - notch * b * b,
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
  void village(const Land &land) {
    V4 cedar = {.58, .48, .34, 1}, trim = {.22, .235, .18, 1}, panes = {.036, .062, .077, 3},
       stone = {.74, .78, .79, 4};
    for (auto h : cabins) {
      float x = h.x, z = h.z, w = h.half, depth = h.canvas ? 2.76f : 3.3f, wall = h.canvas ? 2.02f : 2.83f;
      side = h.side;
      origin = {x, land.y(x, z) + .46f, z};
      float ridge = wall + (h.canvas ? 1.28f : 1.97f);
      float tint = hash(int(x), int(z)) * .48 + .74;
      V4 wood = {.61f * tint, .45f * tint, .31f * tint, 1}, canvas = {.76, .68, .51, 2};
      V4 facade = h.canvas ? canvas : wood;
      if (h.canvas) {
        // Rolled canvas fly, lashings and raised deck on timber piers.
        rod({-.67f, 2.105f, -depth - .16f}, {.67f, 2.105f, -depth - .16f}, .103f, canvas, 14);
        for (float j : {-1.f, 1.f}) {
          rod({j * .49f, 2.105f, -depth - .16f}, {j * .53f, 2.105f, -depth - .16f}, .111f, trim, 10);
          for (float k : {-1.f, 1.f}) {
            box({j * (w - .23f), -.55f, k * (depth - .24f)}, {.21, 1.1, .21}, cedar);
            rod({j * (w + .4f), wall - .17f, k * (depth + .34f)},
                {j * (w + 1.21f), -.56f, k * (depth + .67f)}, .011f, trim, 4);
          }
        }
      } else {
        // Recessed horizontal courses on the wood siding and a gable vent.
        for (int i = 0; i < 15; i++) {
          float k = .17f + i * .19f;
          if (k > .68f && k < 2.31f)
            continue;
          box({0, k, -depth - .018f}, {2 * w, .032f, .054f}, trim);
        }
        for (int i = 0; i < 6; i++)
          box({0, wall + .48f + i * .089f, -depth - .03f}, {1.13f, .064f, .078f}, trim);
      }
      if (!h.canvas)
        box({0, -.98f, 0}, {2 * w - .06f, 1.8f, depth * 2 - .03f}, stone);
      box({0, -.13f, -.69f}, {2 * w + .3f, .29f, depth * 2 + 1.63f}, trim);
      box({0, wall / 2, 0}, {2 * w, wall, depth * 2}, facade);
      for (float s : {-1.f, 1.f}) {
        float f = s * depth;
        tri({-w, wall, f}, {w, wall, f}, {0, ridge, f}, facade);
        box({s * (w - .06f), wall / 2, -depth}, {.18f, wall + .08f, .19f}, trim);
        V4 roof = h.canvas ? V4{.88, .77, .58, 2} : V4{.14, .155, .128, 1};
        float over = w + .47f, eave = wall - .47f * (ridge - wall) / w;
        panel({0, ridge, -depth - .62f}, {0, ridge, depth + .55f}, {s * over, eave, depth + .55f},
              {s * over, eave, -depth - .62f}, roof);
        for (auto at : {-depth - .62f, depth + .55f})
          rod({0, ridge, at}, {s * over, eave, at}, .087, trim, 6);
        rod({s * over, eave, depth + .55f}, {s * over, eave, -depth - .62f}, .073, trim, 6);
        float off = s * w * .604f;
        if (!h.canvas) {
          // Deep window recess, sill and four panes. The lanterns come on at dusk.
          box({off, 1.52f, -depth - .056f}, {1.55f, 1.47f, .158f}, trim);
          for (float u : {-1.f, 1.f})
            for (float v : {-1.f, 1.f}) {
              box({off + .335f * u, 1.52f + .31f * v, -depth - .142f}, {.62f, .567f, .034f}, panes);
              box({s * (w + .023f), 1.57f + .34f * u, .38f * v}, {.085f, .62f, .68f}, panes);
            }
          box({off, .77f, -depth - .156f}, {1.69f, .092f, .39f}, cedar);
          box({s * (w - .4f), 1.23f, -depth - 1.26f}, {.16f, 2.46f, .16f}, trim);
          box({s * 2.43f, .81f, -depth - 1.26f}, {2.95f, .1f, .14f}, cedar);
          for (int j = 0; j < 11; j++)
            box({s * (.99f + j * .275f), .408f, -depth - 1.26f}, {.049f, .83f, .057f}, trim);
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
        box({0, 2.63f, -depth - .86f}, {w * 2 + .68f, .19f, 1.88f}, trim);
        box({w * .55f, 3.16f, 1.5f}, {.84f, 4.14f, .95f}, stone);
        box({w * .55f, 5.27f, 1.5f}, {1, .155f, 1.05f}, trim);
      }
      for (int j = 0; j < 4; j++)
        box({0, -.14f - .15f * j, -depth - 1.62f - .29f * j}, {2, .19f, .32f}, cedar);
      box({0, 1.04f, -depth - .014f}, {1.27f, 2.14f, .134f}, cedar);
      box({0, 1, -depth - .086f}, {1.07f, 2, .065f}, trim);
      box({0, 1.47f, -depth - .133f}, {.82f, .8f, .038f}, panes);
      box({.38f, .88f, -depth - .17f}, {.06f, .11f, .09f}, {.46, .31, .07, 0});
      box({.91f, 1.82f, -depth - .14f}, {.15f, .24f, .21f}, {1, .83, .59, 5});
      box({.91f, 1.975f, -depth - .14f}, {.22f, .064f, .27f}, trim);
      // A picnic table facing the lane.
      origin = {x + w + 2.8f, land.y(x + w + 2.8f, z - side * 4), z - side * 4};
      box({0, .77, 0}, {1.86, .082, .85}, cedar);
      for (float s : {-1.f, 1.f}) {
        box({0, .468f, .7f * s}, {1.93, .08, .26}, cedar);
        for (float j : {-.67f, .67f})
          rod({j, .74f, .25f * s}, {j, -.16f, s * .659f}, .068, trim, 5);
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
    V3 center = {0, -1.155, .947};
    for (int i = 0; i < 64; i++) {
      auto rim = [&](int j, float r) {
        float a = j * M_PI / 32;
        return center + V3{0, r * cosf(a), r * sinf(a)};
      };
      rod(rim(i, .326), rim(i + 1, .326), .029, rubber);
      rod(rim(i, .302), rim(i + 1, .302), .013, silver);
      if (i % 2 == 0)
        rod(center, rim(i, .3), .0013, silver, 4);
    }
  }
};
