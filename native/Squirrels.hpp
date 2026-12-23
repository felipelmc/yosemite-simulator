#pragma once
#include "Wildlife.hpp"

// Western grey squirrels in the Tunnel View pines and along the Mist Trail.
// Positions use the same real-world metre scale as the walker and the deer.
struct Squirrels {
  using Skin = Wildlife::Skin;
  static constexpr float tau = Wildlife::tau;
  static V3 mix(V3 a, V3 b, float t) { return a + (b - a) * t; }
  static V3 along(float a) { return {cosf(a), 0, sinf(a)}; }
  enum Action { Feeding, Startled, Escape, Watching, Turning, Returning, Settling };
  struct Animal {
    int stop;
    Action action = Feeding;
    float phase = 0, elapsed = 0, calm = 0, attention = 0, wary = 0;
    bool forest() const { return stop == forestStop; }
  };
  Animal animals[2] = {{forestStop}, {5}};
  struct Pose {
    V3 p, forward, up;
    float sit, run, cycle, alarm, step, watch, stride, wary;
  };
  static V3 ground(const Land &land, float x, float z) { return {x, land.y(x, z), z}; }
  // Match Scans::scatter's tilt and seating. The perch is a sampled point on
  // the mossy spine of scanTimber.mesh, in the original mesh coordinates.
  static V3 perch(const Land &land) {
    constexpr float x = 6627.2f, z = 11900.8f, scale = 1.16f;
    V3 axis = along(.81f), side = {-axis.z, 0, axis.x};
    V3 tip = axis * (scale * 1.65f);
    float a = land.y(x - tip.x, z - tip.z), b = land.y(x + tip.x, z + tip.z);
    float tilt = atanf((b - a - .25f * scale) / (3.3f * scale));
    V3 center = {x, land.y(x, z) * .5f + (a + b) * .25f - .136f * scale, z};
    float u = .879f, v = .636f;
    return center + scale * (axis * (u * cosf(tilt) - v * sinf(tilt)) +
                             V3{0, u * sinf(tilt) + v * cosf(tilt), 0} - .192f * side);
  }
  static V3 home(const Land &land, const Animal &animal) {
    return animal.forest() ? perch(land) : ground(land, 18114.24f, 10629.28f);
  }
  // Resolve the standing pine against the planted population, not the
  // walker's current collision cell. Also works immediately after a warp.
  static const Instance *pine(const Land &land) {
    for (auto &c : land.cells) {
      if (fabsf(c.x - 6624.814f) > 85 || fabsf(c.z - 11906.841f) > 85)
        continue;
      for (int i = c.first; i < c.first + c.n; i++) {
        const auto &tree = land.trees[i];
        if (fabsf(tree.pos.x - 6624.814f) < .03f && fabsf(tree.pos.z - 11906.841f) < .03f)
          return &tree;
      }
    }
    return nullptr;
  }
  // The radius, flare and lean follow foliageVertex(kind=1), including
  // the ridged buttress at ground level.
  static V3 bark(const Instance &tree, float h, V3 normal) {
    auto seed = tree.info;
    float angle = atan2f(normal.z, normal.x);
    float flare = 1 - smooth(-.15f, 1.25f, h);
    float ridges = .5f + .5f * cosf(angle * 6 + seed.y * 24);
    float r = tree.pos.w * (.0116f + .008f * seed.z) * (1 - h / tree.pos.w * .83f) *
              (1 + flare * (.32f + .87f * ridges) + .06f * sinf(3 * angle));
    float lean = (seed.z - .44f) * (.047f + .097f * seed.w * seed.w);
    return tree.pos.xyz + V3{0, h, 0} + normal * (r * .99f) + along(seed.x) * (h * lean);
  }
  // Recover the same footfalls in either direction. First accelerate on the
  // perch, then brake on the bark. The return includes a short listening stop.
  static float route(float elapsed, bool tree, bool returning) {
    float ascent = tree ? .6f : 0.f;
    float vertical = tree ? (returning ? 1.10f : .88f) : 0.f;
    float flat = returning ? 2.22f : 1.59f;
    float time = elapsed;
    if (returning) {
      // At the third landing on the ground the body weight shifts back.
      // Match position and derivative on both sides of the dwell.
      float contact = vertical + .7841f;
      float d = time - contact;
      float coast = std::max(0.f, std::max(-d, d - .29f));
      if (coast < .06f)
        coast *= smooth(0, .06f, coast);
      time = contact + (d < 0 ? -coast : coast);
    }
    float t = returning ? flat + vertical - time : time;
    if (t <= 0)
      return 0;
    if (t >= flat + vertical)
      return 1 + ascent;
    bool climbing = t > flat;
    float u = climbing ? (t - flat) / vertical : t / flat;
    // Smoothly join the faster middle strides to the two end contacts.
    u = u - .24f * sinf(tau * u) / tau - (climbing ? .019f : .011f) * sinf(2 * tau * u);
    return climbing ? 1 + ascent * u : u;
  }
  static Pose pose(const Land &land, const Animal &s) {
    V3 a = home(land, s), vertical = {0, 1, 0};
    auto tree = s.forest() ? pine(land) : nullptr;
    V3 target = tree         ? tree->pos.xyz
                : s.forest() ? ground(land, 6624.814f, 11906.841f)
                             : ground(land, 18118.82f, 10625.64f);
    V3 normal = Skin::norm((a - target) * V3{1, 0, 1});
    V3 landing = tree ? bark(*tree, .65f, normal) : target;
    float q = std::min(s.phase, 1.f), climb = std::max(0.f, s.phase - 1);
    bool back = s.action == Returning || s.action == Settling;
    float turn = s.action == Turning
                     ? .55f * smooth(.02f, .24f, s.elapsed) + .45f * smooth(.21f, .49f, s.elapsed)
                     : (back ? 1 : 0);
    float startled =
        s.action == Startled ? smooth(0, .11f, s.elapsed) * (1 - smooth(.20f, .38f, s.elapsed)) : 0.f;
    float rest = s.action == Feeding    ? 1
                 : s.action == Startled ? 1 - smooth(.16f, .40f, s.elapsed)
                 : s.action == Settling ? smooth(.16f, .56f, s.elapsed)
                                        : 0;
    float moving = s.action == Escape || s.action == Returning ? 1.f : 0.f;
    float stride = q * 9 + 10 * climb, strides = tree ? 15.f : 9.f;
    float cycle = back ? strides - stride : stride;
    float running = moving * smooth(0, .32f, cycle) * smooth(strides, strides - .39f, cycle);
    float pause = back ? smooth(.35f, .034f, fabsf(q - 2.f / 3) * 9) : 0;
    running *= 1 - pause;
    // The hind paws leave together, then the forepaws catch the landing
    // before the rear feet swing through. Keep a compression interval.
    float u = cycle - floorf(cycle);
    float flight = clamp((u - .108f) / .734f, 0.f, 1.f);
    float jump = 4 * flight * (1 - flight);
    int number = int(floorf(cycle));
    float height = (.069f + .038f * hash(number, s.stop)) * (back ? .79f : 1.f);
    if (tree && stride < 1)
      height = .262f;
    if (tree && stride > 8 && stride <= 9)
      height = .215f;
    if (!tree && stride > 6 && stride < 7)
      height = .193f;
    V3 p = mix(a, landing, q);
    // A shallow S bends around the ferns and straightens before the tree.
    V3 lateral = simd_cross(-normal, vertical);
    float bend = tree ? -.24f : .12f;
    float arc = bend * sq(sinf(q * tau * .5f));
    p += lateral * arc;
    auto surface = [&](float x, float z, float t) {
      float h = land.y(x, z);
      if (tree) {
        h = lerp(h, a.y, smooth(.108f, .001f, t));
        h = lerp(h, landing.y, smooth(.884f, 1, t));
      } else {
        // Top of the deadfall at Vernal Fall sampled on the line of
        // travel. The seventh and eighth footfalls are on its bark.
        h += .425f * smooth(.665f, .769f, t) - .118f * smooth(.783f, .897f, t) -
             .307f * smooth(.897f, .999f, t);
      }
      return h;
    };
    p.y = surface(p.x, p.z, q) + jump * height;
    float distance = simd_distance(a.xz, landing.xz);
    float angle = atan2f(-normal.z, -normal.x) + bend * tau * .5f * sinf(q * tau) / distance;
    float heading = s.forest() ? .60f : 2.10f;
    float facing = angle;
    float pivot = 0;
    if (s.action == Feeding || s.action == Startled) {
      facing = heading + Wildlife::turn(angle - heading) * (1 - rest);
      pivot = 1 - rest;
    }
    if (s.action == Settling) {
      pivot = smooth(.04f, .36f, s.elapsed);
      facing = angle + tau * .5f + Wildlife::turn(heading - angle - tau * .5f) * pivot;
    }
    if (s.action == Turning)
      pivot = turn;
    V3 forward = along(facing), up = vertical;
    float rise = 0;
    if (tree && q >= .884f) {
      rise = smooth(.884f, 1, q) * tau * .25f;
      if (s.phase > 1) {
        float wrap = .93f * smooth(.02f, .58f, climb);
        normal = along(atan2f(normal.z, normal.x) + wrap);
        forward = -normal;
        p = bark(*tree, .65f + climb * 3.62f, normal) + normal * jump * .025f;
      }
    } else {
      float dx = .08f / distance;
      V3 b = p + forward * .08f, c = p - forward * .08f;
      rise = atanf((surface(b.x, b.z, q + dx) - surface(c.x, c.z, q - dx)) / .16f);
      rise = clamp(rise, -.39f, .45f) * smooth(0, .033f, q) * (tree ? smooth(.884f, .848f, q) : 1.f);
    }
    up = vertical * cosf(rise) - forward * sinf(rise);
    forward = forward * cosf(rise) + vertical * sinf(rise);
    V3 side = simd_cross(forward, up);
    if (s.action != Settling)
      forward = forward * cosf(turn * tau * .5f) + side * sinf(turn * tau * .5f);
    float step = sinf(tau * pivot);
    p += up * (.018f * fabsf(step));
    float watching = s.action == Watching  ? smooth(0, .23f, s.elapsed)
                     : s.action == Turning ? smooth(.21f, 0, s.elapsed)
                                           : pause;
    float reach = lerp(distance / 9, .362f, smooth(.951f, 1.034f, s.phase)) / 1.07f;
    return {p, forward, up, rest, running, cycle * tau, startled, step, watching, reach, s.wary};
  }
  void advance(const Land &land, const Walker &player, double dt) {
    for (auto &s : animals) {
      if (player.range(s.stop) > 65) {
        s = Animal{s.stop};
        continue;
      }
      V3 a = home(land, s);
      float d = hypotf(a.x - player.x, a.z - player.z);
      float threshold = player.cycling ? 3.65f : 2.58f;
      bool near = d < threshold;
      // Before the flight threshold, stop handling the nut and watch the
      // approach. The ears and head settle more slowly once the visitor leaves.
      float concern = smooth(threshold + 1.63f, threshold + .28f, d);
      s.wary = lerp(s.wary, concern, 1 - expf(-float(dt) * (concern > s.wary ? 16.f : 3.f)));
      auto change = [&](Action action) {
        s.action = action;
        s.elapsed = 0;
      };
      float end = s.forest() ? 1.60f : 1.f;
      int steps = std::max(1, int(ceil(dt * 60)));
      float delta = dt / steps;
      for (int i = 0; i < steps; i++) {
        s.elapsed += delta;
        switch (s.action) {
        case Feeding:
          if (near)
            change(Startled);
          break;
        case Startled:
          if (s.elapsed > .40f)
            change(Escape);
          break;
        case Escape:
          s.phase = route(s.elapsed, s.forest(), false);
          if (s.phase >= end) {
            s.calm = 0;
            change(Watching);
          }
          break;
        case Watching:
          if (d < 3.25f || simd_distance(pose(land, s).p.xz, V2{player.x, player.z}) < 1.9f)
            s.calm = 0;
          else
            s.calm += delta;
          if (s.calm > 3.51f)
            change(Turning);
          break;
        case Turning:
          if (s.elapsed > .49f)
            change(Returning);
          break;
        case Returning:
          // Wait on the landing if someone has stepped onto the perch.
          if (d < threshold + .37f && fabsf(s.phase - 2.f / 3) < .0002f)
            s.elapsed -= delta;
          s.phase = route(s.elapsed, s.forest(), true);
          if (s.phase <= 0)
            change(Settling);
          break;
        case Settling:
          if (s.elapsed > .56f)
            change(Feeding);
          break;
        }
      }
      // Head tracking has its own time constant. Never flip the gaze
      // instantaneously if the observer crosses the rear blind spot.
      auto body = pose(land, s);
      V3 to = player.eye() - body.p;
      float yaw = atan2f(simd_dot(to, simd_cross(body.forward, body.up)), simd_dot(to, body.forward));
      float aim = clamp(yaw, -.91f, .91f) * smooth(3.14f, 2.31f, fabsf(yaw));
      s.attention = lerp(s.attention, aim, 1.f - expf(-float(dt) * (near ? 21.f : 10.f)));
    }
  }
  V3 focus(const Land &land, const Walker &player) const {
    for (auto &s : animals)
      if (player.range(s.stop) < 49) {
        auto body = pose(land, s);
        return body.p + body.up * (.09f + body.sit * .052f);
      }
    return {};
  }

  // A single skin from rump to throat. The pale underside belongs to the
  // coat, keeping its edges soft as the spine flexes through a bound.
  static void trunk(Skin &skin, V3 hip, V3 skull, V3 coat, V3 cream, float sit, float flex) {
    constexpr int sides = 22;
    struct Ring {
      float t, radius, width, arch;
    };
    constexpr Ring rings[] = {
        {-.365f, .005f, .009f, 0},    {-.34f, .018f, .023f, 0},     {-.28f, .032f, .038f, 0},
        {-.17f, .047f, .047f, .001f}, {-.03f, .056f, .051f, .003f}, {.10f, .058f, .052f, .006f},
        {.24f, .058f, .051f, .009f},  {.39f, .055f, .049f, .010f},  {.54f, .052f, .047f, .011f},
        {.66f, .048f, .043f, .010f},  {.77f, .042f, .039f, .007f},  {.87f, .038f, .033f, .004f},
        {.96f, .029f, .029f, .001f},  {1.08f, .009f, .009f, 0}};
    constexpr int n = sizeof(rings) / sizeof(Ring);
    V3 axis = Skin::norm(skull - hip), dorsal = {-axis.y, axis.x, 0}, side = {0, 0, 1};
    V3 points[n][sides];
    for (int i = 0; i < n; i++) {
      auto r = rings[i];
      V3 center = mix(hip, skull, r.t) + dorsal * (r.arch * (.77f + sit * .62f + 1.23f * flex));
      for (int j = 0; j < sides; j++) {
        float angle = j * tau / sides;
        points[i][j] = center + dorsal * (r.radius * cosf(angle)) + side * (r.width * sinf(angle));
      }
    }
    DetailVertex strip[2][sides];
    for (int i = 0; i < n; i++) {
      auto &now = strip[i % 2], &prev = strip[1 - i % 2];
      for (int j = 0; j < sides; j++) {
        float a = j * tau / sides;
        V3 along = points[std::min(n - 1, i + 1)][j] - points[std::max(0, i - 1)][j];
        V3 across = points[i][(j + 1) % sides] - points[i][(j + sides - 1) % sides];
        V3 normal = Skin::norm(simd_cross(across, along));
        float mask =
            smooth(.24f, .79f, -cosf(a) - .07f * sinf(i * 1.8f + j)) * smooth(-.32f, .12f, rings[i].t);
        V3 top = coat * mix(V3{1.18, 1.05, .86}, V3{.64, .66, .69}, smooth(-.34f, .94f, cosf(a)));
        V3 col = mix(top, cream * (.74f + .26f * smooth(.24f, .9f, rings[i].t)), mask);
        now[j] = skin.at(points[i][j], normal, col, 12);
        now[j].pos.w = .23f * rings[i].t;
        now[j].normal.w = .053f * a + .02f;
      }
      if (!i)
        continue;
      for (int j = 0; j < sides; j++) {
        int k = (j + 1) % sides;
        auto b = prev[k], d = now[k];
        if (!k) {
          b.normal.w += .053f * tau;
          d.normal.w += .053f * tau;
        }
        skin.triangle(prev[j], b, now[j]);
        skin.triangle(now[j], b, d);
        if (skin.detail < .02f)
          continue;
        V3 span = Skin::norm(points[i][k] - points[i][j]);
        V3 slope = Skin::norm(points[i - 1][j] - points[i][j]);
        V3 normal = Skin::norm(simd_cross(slope, span));
        for (int q = 0; q < 2; q++) {
          float u = hash(i, j, 3 * q), v = hash(i, j, 3 * q + 1), w = hash(i, j, 3 * q + 2);
          V3 root = mix(mix(points[i - 1][j], points[i - 1][k], u), mix(points[i][j], points[i][k], u), v);
          V3 tip = root + skin.detail * ((.009f + .012f * u) * slope + (.005f + .008f * w) * normal +
                                         span * (v - .5f) * .006f);
          V3 width = span * (skin.detail * .0015f);
          V3 colour = mix(prev[j].material.xyz, b.material.xyz, u) * (.52f + .72f * v);
          auto a = skin.at(root - width, normal, colour * .79f, 12),
               b = skin.at(root + width, normal, colour, 12);
          // Zero UV area prevents the GPU groom from seeding secondary strands.
          b.pos.w = a.pos.w;
          b.normal.w = a.normal.w;
          skin.triangle(a, b, skin.at(tip, normal, colour * (1.2f + .95f * w), 12));
        }
      }
    }
  }

  // Integrate the tangent from the base. A twitch starts at the rump and
  // travels to the tip, preserving the length even when the curl opens.
  static void plume(Skin &skin, V3 joint, float time, const Pose &pose, float listen) {
    constexpr int rings = 24, count = 14;
    V3 points[2][count], centers[2];
    V3 fur = {.082f, .074f, .063f}, silver = {.55f, .535f, .49f};
    V3 p = joint;
    for (int i = 0; i <= rings; i++) {
      float t = float(i) / rings;
      float delayed = time - .205f * t;
      float still = 1 - pose.run;
      float flick = sq(smooth(.69f, .98f, sinf(delayed * 2.42f + .86f * sinf(delayed * 1.71f))));
      float pulse = .072f * sinf(delayed * 1.74f) + .34f * flick * sinf(12 * delayed);
      // The tail curls toward the shoulder when still, streams behind
      // in flight and helps counter a turn before the haunches follow.
      float arc = .19f + 2.29f * smooth(.00f, .855f, t) + .79f * smooth(.68f, 1.f, t);
      arc += .83f * pulse - .095f * listen - .31f * pose.alarm;
      float stream = .27f + .28f * cosf(4.5f * t) + .25f * pose.watch;
      stream += pose.run * (.36f * sinf(pose.cycle - t * 4.3f) - .125f);
      stream += still * (.24f * sinf(delayed * 2.51f - 3.6f * t) + .77f * pulse);
      float pitch = lerp(stream, arc, pose.sit);
      float yaw = .11f * sinf(delayed * 2.6f - 4 * t) + still * (.37f * flick - .38f * pose.step) +
                  .15f * pose.run * sinf(pose.cycle * .5f - t * 4.2f);
      V3 dir = {-cosf(pitch) * cosf(yaw), sinf(pitch) * cosf(yaw), sinf(yaw)};
      if (i)
        p += dir * (.347f / rings);
      centers[i % 2] = p;
      V3 b = Skin::norm(simd_cross(dir, V3{0, 0, 1})), c = simd_cross(dir, b);
      float r = (.011f + .025f * smooth(.02f, .53f, t)) * (1 - .88f * smooth(.61f, 1.f, t));
      for (int j = 0; j < count; j++) {
        float theta = j * tau / count;
        points[i % 2][j] = p + r * (b * cosf(theta) * 1.11f + c * sinf(theta) * .79f);
      }
      if (!i)
        continue;
      auto &prev = points[1 - i % 2], &next = points[i % 2];
      for (int j = 0; j < count; j++) {
        int k = (j + 1) % count;
        auto vert = [&](int ring, int side) {
          V3 q = points[ring % 2][side % count];
          V3 n = Skin::norm(q - centers[ring % 2]);
          auto v = skin.at(q, n, mix(fur, silver, .31f * sq(simd_dot(n, b)) + .17f * t), 12);
          v.pos.w = .36f * ring / rings;
          v.normal.w = .237f * side / count + .05f;
          return v;
        };
        auto f = vert(i - 1, j), g = vert(i - 1, j + 1), h = vert(i, j), l = vert(i, j + 1);
        skin.triangle(f, g, h);
        skin.triangle(g, h, l);
        for (int q = 0; q < (skin.close ? 9 : 3); q++) {
          float u = hash(i, j, q * 4), v = hash(i, j, q * 4 + 1), w = hash(i, j, q * 4 + 2);
          V3 root = mix(mix(prev[j], prev[k], u), mix(next[j], next[k], u), v);
          V3 n = Skin::norm(root - mix(centers[1 - i % 2], p, v)), side = simd_cross(n, dir);
          float reach = (.015f + .029f * w) * (.42f + .58f * sinf(3.14159265f * t));
          V3 tip = root + reach * (dir * .76f + n * (.37f + .50f * u) + side * (v - .5f) * .55f);
          V3 width = side * (.00052f + .00094f * v);
          V3 tone = mix(fur, silver, .37f * sq(simd_dot(n, b)));
          tone *= .33f + 1.11f * hash(q, i, j);
          auto a = skin.at(root - width, n, tone * .66f, 12), d = skin.at(root + width, n, tone * .84f, 12);
          auto e = skin.at(tip, n, mix(tone, silver, .12f + .86f * w), 12);
          a.pos.w = d.pos.w = .35f * t;
          e.pos.w = a.pos.w + reach;
          a.normal.w = e.normal.w = .24f * (j + u) / count + .05f;
          d.normal.w = a.normal.w;
          skin.triangle(a, d, e);
        }
      }
    }
  }

  static void model(Skin &skin, const Pose &a, float time, float glance, bool silver) {
    float sit = a.sit, run = a.run, gait = a.cycle;
    V3 coat = {.161f, .146f, .126f}, gray = {.119f, .111f, .104f}, cream = {.509f, .475f, .418f};
    V3 cheek = {.195, .149, .111}, dark = {.041, .027, .022}, paw = {.151, .108, .076};
    // Cooler silver flanks in the pine grove, warmer guard hairs on the trail.
    if (silver) {
      coat *= V3{1.52f, 1.54f, 1.59f};
      gray *= 1.37f;
      cheek *= 1.45f;
      paw *= 1.43f;
      cream *= 1.16f;
    }
    // Short bouts of chewing separated by still, raised-head listening
    // poses. Let the eyes lead the shoulder shift, and the paws lag the jaw.
    auto pause = [](float t) {
      float p = t * 2.25f + .54f * sinf(t * 1.42f + .8f) + .17f * sinf(t * 2.15f);
      return smooth(.32f, .69f, -sinf(p));
    };
    float listen = sit * lerp(pause(time), 1.f, a.wary);
    float lift = sit * lerp(pause(time - .048f), 1.f, a.wary);
    float nibble = sit * (1 - a.alarm) * (1 - listen);
    float bitePhase = time * 29.2f + .83f * sinf(4.38f * time);
    float chew = nibble * sinf(bitePhase) * (.67f + .33f * sinf(time * 8.34f));
    float roll = sinf(3.5f * time + .46f * sinf(3 * time));
    float breath = .0022f * sinf(time * 6.48f + .51f * sinf(time * 1.84f));
    float glanceSide = smooth(-.25f, .28f, sinf(1.12f * time));
    float yaw = glance * (sit * .26f + .56f * listen + .71f * a.alarm + .85f * a.watch);
    yaw += .108f * roll * nibble + listen * (.21f - .44f * glanceSide);
    yaw += a.watch * (.27f * sinf(time * 2.12f) - .11f) + .39f * a.step;
    yaw = clamp(yaw, -.96f, .96f);
    float dip = -.10f - .34f * nibble + .16f * a.alarm + .19f * listen + .18f * a.watch;
    dip += .045f * chew + .054f * sinf(3.73f * time) + .081f * run * sinf(gait + 2.12f);
    float extend = .5f - .5f * cosf(gait);
    float flex = run * (1 - extend);
    float pitch = run * sinf(gait - .19f);
    float brace = .006f * fabsf(a.step);
    V3 hip = {-.067f + .038f * sit + .022f * flex - .008f * run * extend,
              .066f + .002f * sit + .004f * lift - .011f * pitch - brace, 0};
    V3 chest = {
        .052f - .033f * sit - .014f * lift + .004f * nibble * roll - .016f * flex + .008f * run * extend,
        .079f + .057f * sit + .022f * lift + .017f * pitch - .015f * flex + .012f * a.watch + breath - brace,
        0};
    V3 skull =
        chest + V3{.045f - .021f * sit,
                   .018f + .023f * sit + .017f * a.alarm - .0034f * chew + .015f * a.watch + .004f * listen,
                   .011f * yaw};
    V3 back = hip + V3{-.042f, .015f, 0};
    trunk(skin, hip, skull, coat, cream, sit, flex);
    plume(skin, back, time, a, listen);
    V3 f = along(yaw) * cosf(dip) + V3{0, sinf(dip), 0};
    V3 side = along(yaw + tau * .25f), up = simd_cross(side, f);
    auto head = [&](float x, float y, float z) { return skull + x * f + y * up + z * side; };
    // Convex crown, short nasal bridge and softly flared cheek pads.
    skin.skin({{head(-.042f, -.009f, 0), .015, .016, gray},
               {head(-.033f, -.003f, 0), .031, .028, gray},
               {head(-.020f, .000f, 0), .039, .035, coat},
               {head(-.002f, .002f, 0), .041, .037, coat},
               {head(.016f, .001f, 0), .036, .037, coat},
               {head(.030f, -.003f, 0), .028, .032, cheek},
               {head(.043f, -.007f, 0), .020, .024, cheek},
               {head(.053f, -.007f, 0), .012, .014, cheek * .93f},
               {head(.057f, -.006f, 0), .006, .008, gray}},
              17, Skin::Jaw, side);
    V3 nose = head(.057f, -.006f, 0) + up * (.0014f * sinf(time * 24) * (1 - nibble));
    skin.skin({{nose - f * .005f, .006, .008, gray * .5f},
               {nose, .0057, .008, dark},
               {nose + f * .004f, .003, .005, dark * .59f}},
              10, Skin::Plain, side, 13);
    V3 chin = head(.043f, -.024f + .0023f * chew, 0);
    skin.skin({{head(.011f, -.021f, 0), .016, .022, cream * .76f},
               {chin, .009, .016, cream},
               {chin + f * .010f, .003, .008, cream}},
              11, Skin::Jaw, side);
    // The nut is rolled by the forepaws between bites, then briefly lowered.
    V3 nutAxis = Skin::norm(up + side * (.45f * sit * roll) + f * (.14f + .21f * nibble));
    V3 bite = head(.051f, -.035f + .0019f * chew, .002f * roll);
    V3 lowered = chest + V3{.066f + .003f * roll, -.016f + .006f * roll, .009f * yaw};
    // Close the incisors around the acorn before releasing the paws.
    // Its scale and topology remain constant through flight and recovery.
    float carry = std::min(1.f, smooth(.96f, .67f, sit) + a.alarm);
    V3 acorn = mix(bite, lowered, listen * (1 - carry));
    acorn = mix(acorn, head(.058f, -.025f, 0), carry);
    size_t nutStart = skin.output.size();
    skin.skin({{acorn - nutAxis * .014f, .006f, .006f, {.103, .039, .007}},
               {acorn - nutAxis * .004f, .0135f, .0135f, {.26, .094, .022}},
               {acorn + nutAxis * .009f, .010f, .010f, {.352, .15, .05}},
               {acorn + nutAxis * .014f, .003f, .003f, {.215, .068, .021}}},
              12, Skin::Plain, side);
    skin.bead(acorn - nutAxis * .008f, V3{.013, .007, .013}, {.077, .032, .013});
    // Ear rims, the orbital halo, acorn and digits need a much shorter coat.
    auto shortCoat = [&](size_t start) {
      for (size_t i = start; i < skin.output.size(); ++i) {
        auto &v = skin.output[i];
        if (v.material.w == 12.f && v.normal.w < 1.f)
          v.normal.w += 2.3f;
      }
    };
    for (size_t i = nutStart; i < skin.output.size(); ++i)
      skin.output[i].normal.w += 4.f;
    for (float s : {-1.f, 1.f}) {
      size_t earStart = skin.output.size();
      V3 ear = head(-.021f, .024f, s * .023f);
      float twitch = powf(std::max(0.f, sinf(time * (3.31f + s * .52f) + s * 1.62f)), 21) +
                     listen * (.48f + .34f * s) + .66f * a.alarm;
      V3 tip =
          ear + up * (.045f - .021f * run) - f * (.013f + .026f * run - .013f * twitch) + side * (s * .011f);
      V3 inside = Skin::norm(f * .87f + side * s * (.56f - .23f * twitch));
      V3 lateral = Skin::norm(simd_cross(tip - ear, inside));
      skin.skin({{ear, .009, .011, gray},
                 {mix(ear, tip, .34f), .006, .0155, coat},
                 {mix(ear, tip, .68f), .004, .0135, gray},
                 {mix(ear, tip, .91f), .003, .009, gray * .8f},
                 {tip, .001, .004, gray * .59f}},
                10, Skin::Plain, lateral);
      skin.skin({{ear + inside * .008f, .001, .005, dark},
                 {mix(ear, tip, .39f) + inside * .0068f, .001, .011, {.178, .083, .044}},
                 {mix(ear, tip, .72f) + inside * .0043f, .001, .009, {.241, .154, .099}},
                 {tip + inside * .003f - up * .004f, .001, .004, cheek}},
                8, Skin::Plain, lateral);
      // Eyelids wrap the exposed cornea. Keep the pale orbital ring in
      // the surrounding fur instead of stacking a white sphere underneath.
      V3 normal = Skin::norm(side * s + f * .37f + up * .12f), tangent = Skin::norm(f - side * s * .37f);
      V3 socket = head(.0185f, .0085f, s * .033f);
      float blink =
          1 - .91f * powf(std::max(0.f, cosf(time * 1.684f + 1.77f + .68f * sinf(time * 1.28f))), 560);
      constexpr int steps = 18;
      DetailVertex rows[2][steps];
      for (int ring = 0; ring < 7; ring++) {
        constexpr float radii[] = {0, .52f, .85f, 1, 1.11f, 1.33f, 1.68f};
        constexpr float bulge[] = {.008f, .007f, .0053f, .0035f, .0038f, .0024f, -.002f};
        float r = radii[ring];
        auto &row = rows[ring % 2], &prev = rows[1 - ring % 2];
        for (int k = 0; k < steps; k++) {
          float a = tau * k / steps;
          float x = cosf(a), y = sinf(a) * (.84f + .11f * cosf(2 * a));
          float aperture = lerp(blink, 1.f, smooth(1.f, 1.65f, r));
          V3 offset = tangent * x + up * (y * aperture - .078f * x);
          V3 p = socket + offset * r * .0086f + normal * bulge[ring] * .81f;
          V3 n = Skin::norm(normal + offset * (ring < 4 ? .98f : .4f) * r);
          V3 col = ring < 2    ? V3{.003, .002, .002}
                   : ring < 4  ? V3{.012, .007, .003}
                   : ring == 4 ? dark * .54f
                   : ring == 5 ? cream * (.75f - .09f * x)
                               : cheek;
          row[k] = skin.at(p, n, col, ring < 4 ? 13 : 12);
        }
        if (ring)
          for (int k = 0; k < steps; k++) {
            int j = (k + 1) % steps;
            auto u = prev[k], v = prev[j];
            u.material.w = v.material.w = row[k].material.w;
            if (ring > 1)
              skin.triangle(u, v, row[k]);
            skin.triangle(row[k], v, row[j]);
          }
      }
      skin.bead(head(.037f, -.011f, s * .016f), {.015, .013, .011}, cheek);
      if (skin.close) {
        skin.bead(nose + side * s * .005f + f * .0025f, {.0018, .0013, .0017}, dark * .13f, 13);
        for (int k = 0; k < 10; k++) {
          V3 root = head(.044f, -.007f - .00125f * k, s * .018f);
          V3 end = root + side * (s * (.044f + .022f * hash(k, 7))) + up * ((k - 4) * .0057f) +
                   f * (.037f - .008f * k + .004f * sinf(9 * time + k));
          V3 mid = mix(root, end, .48f) + up * .005f;
          auto point = [&](V3 p) { return skin.at(p, up, k % 3 ? cream * .76f : dark, 12); };
          V3 w = up * .00032f + side * (s * .00013f);
          skin.triangle(point(root - w), point(root + w), point(mid + w * .69f));
          skin.triangle(point(root - w), point(mid + w * .69f), point(mid - w * .69f));
          skin.triangle(point(mid - w * .69f), point(mid + w * .69f), point(end));
        }
      }

      shortCoat(earStart);
      float grip = 1 - fabsf(a.up.y);
      // Phase measured from each paw's middle of stance. During contact
      // subtract the actual forward travel. In recovery sweep under the
      // shoulder and reach ahead of the next landing. The slight stagger
      // lets each pair catch the animal separately, as in a bound.
      auto contact = [&](float center) {
        float t = gait / tau - center - s * .014f;
        return t - floorf(t);
      };
      auto anchor = [&](float t) {
        // Unity slope near contact, capped extension through recovery.
        float phase = std::min(t, 1 - t);
        float across = std::min(phase, .073f) + .027f * smooth(.073f, .18f, phase);
        return (t < .5f ? -1.f : 1.f) * across * smooth(.5f, .235f, phase) * a.stride;
      };
      float rear = contact(.037f), front = contact(-.088f);
      float heelLift = run * smooth(.068f, .28f, rear) * smooth(.79f, .44f, rear);
      float recover = run * smooth(.082f, .45f, rear) * smooth(.92f, .64f, rear);
      float replant = std::max(0.f, s * a.step);
      V3 thigh = hip + V3{.008, -.009, s * .033f};
      V3 heel = {hip.x - .025f + run * (.015f + anchor(rear) - (hip.x + .067f)),
                 .015f + .018f * recover + .023f * heelLift + .016f * replant,
                 s * (.035f + .022f * grip + .009f * recover)};
      V3 ball = heel + V3{.049f - .009f * heelLift, -.008f - .024f * heelLift, s * .005f};
      // Push the knee forward as the rear foot comes past the haunch.
      // A folded ankle straightens through toe-off, then folds on recovery.
      V3 leg = heel - thigh;
      float reach = simd_length(leg.xy);
      V3 knee = mix(thigh, heel, .46f);
      V3 flexion = Skin::norm(V3{std::max(.033f, -leg.y), leg.x * .61f, 0});
      knee += flexion * sqrtf(std::max(.00003f, .00242f - sq(.47f * reach)));
      knee.z += s * (.005f + .004f * recover);
      skin.skin({{thigh + V3{-.036, .008, 0}, .010, .008, gray},
                 {thigh + V3{-.026, .008, 0}, .031, .019, gray},
                 {thigh, .043, .025, coat},
                 {mix(thigh, knee, .7f), .035, .023, coat},
                 {knee, .027, .017, cheek},
                 {knee + V3{.010, -.006, 0}, .013, .011, coat},
                 {knee + V3{.013, -.007, 0}, .004, .005, coat}},
                12, Skin::Haunch);
      skin.skin(
          {{knee, .018, .016, coat}, {mix(knee, heel, .35f), .018, .014, coat}, {heel, .008, .009, gray}}, 9);
      skin.skin({{heel, .009, .009, gray},
                 {mix(heel, ball, .56f), .007, .011, cheek},
                 {ball, .006, .013, paw},
                 {ball + V3{.009, 0, 0}, .003, .008, paw}},
                8);
      V3 arm = chest + V3{-.012, .003, s * .03f};
      float draw = run * smooth(.083f, .36f, front) * smooth(.89f, .54f, front);
      float shift = .0023f * s * roll;
      V3 grasp = acorn + side * (.0125f * s) - up * (.005f + .0015f * s + shift + .001f * chew);
      float padX = .096f + run * (anchor(front) - .026f);
      V3 hand = mix(V3{padX, .009f + .043f * draw + .016f * std::max(0.f, -s * a.step),
                       s * (.033f + .022f * grip + .004f * draw)},
                    grasp, sit);
      V3 bones = hand - arm;
      V3 elbow = mix(arm, hand, .46f);
      float reachArm = simd_length(bones.xy);
      elbow += Skin::norm(V3{std::min(-.016f, bones.y), -bones.x, 0}) *
               sqrtf(std::max(.000033f, .00192f - sq(.43f * reachArm)));
      elbow.z += s * (.012f + .011f * sit);
      V3 wrist = mix(elbow, hand, .71f) + V3{-.004f, -.005f + .009f * draw, 0};
      skin.skin({{arm + V3{0, .018, 0}, .014, .010, gray},
                 {arm, .023, .016, coat},
                 {mix(arm, elbow, .65f), .021, .016, coat},
                 {mix(elbow, wrist, .21f), .016, .013, coat},
                 {wrist, .008, .007, cheek},
                 {hand, .007, .009, paw}},
                10, Skin::Shoulder);
      size_t toesStart = skin.output.size();
      for (int j = -2; j <= 2; j++) {
        V3 toe = ball + V3{.003, 0, j * .0049f};
        V3 nail = toe + V3{.018f - .002f * abs(j), -.003f - .006f * heelLift, j * .002f};
        skin.skin({{toe, .0036, .0025, paw},
                   {nail, .002, .0018, cheek},
                   {nail + V3{.005, -.003, 0}, .0004, .0004, dark}},
                  5);
        if (j == -2)
          continue;
        float offset = (j - .5f) * .0048f;
        V3 finger = hand + mix(V3{0, 0, offset}, up * offset, sit);
        V3 curl = finger + mix(V3{.012, -.003, 0}, f * (.010f - .0015f * abs(j)) + up * .002f, sit);
        V3 nailTip = curl + mix(V3{.003, -.003, 0}, f * .002f - side * (s * .008f) - up * .002f, sit);
        skin.skin({{finger, .003, .0027, paw},
                   {curl, .0026, .0022, cheek},
                   {nailTip, .0018, .0017, paw},
                   {nailTip - up * .003f, .00038, .00038, dark}},
                  5);
      }
      shortCoat(toesStart);
    }
  }
  void append(const Land &land, const Walker &player, double time, vector<DetailVertex> &output) const {
    for (auto &s : animals) {
      float range = player.range(s.stop);
      if (range > 50)
        continue;
      auto a = pose(land, s);
      V3 side = simd_cross(a.forward, a.up);
      float d = simd_length(player.eye() - a.p) / player.zoom;
      Skin skin = {output, a.p, a.forward, a.up, side, 1.07f, d < 12};
      skin.reference = player.eye();
      skin.detail = .59f * smooth(9, 2, d);
      model(skin, a, float(time) + (s.forest() ? 0 : 3.16f), s.attention, s.forest());
    }
  }
};
