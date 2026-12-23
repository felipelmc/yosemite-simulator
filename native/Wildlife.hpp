#pragma once
#include "Details.hpp"

// El Capitan Meadow. Positions and lengths in metres, angles in radians.
// Simulation and geometry are separate so shadows, reflections, stills and
// binoculars all use precisely the same animal and the same instant.
struct Wildlife {
  struct Deer {
    V2 home;
    float heading, size;
    V2 pos = home, residue = {};
    float speed = 0, phase = 0, alert = 0, flee = 0, look = 0;
    float facing = heading, decision = 0, desiredSpeed = 0, pivot = 0;
    int sequence = 0;
  };
  std::array<Deer, 3> herd{{{{10552.1f, 10925.5f}, .09f, 1.085f},
                            {{10557.3f, 10923.1f}, 2.85f, .97f},
                            {{10546.9f, 10924.0f}, -.44f, .84f}}};
  vector<DetailVertex> vertices;
  double clock = 0;
  float alarm = 0, climb = 0;
  static constexpr float tau = 6.283185307f;
  static V2 direction(float a) { return {cosf(a), sinf(a)}; }
  static float turn(float angle) { return remainderf(angle, tau); }
  static V2 unit(V2 p) { return p / std::max(.001f, simd_length(p)); }
  static V3 blend(V3 a, V3 b, float t) { return a + (b - a) * t; }

  // A static cache of the trees surrounding the meadow, independent of which
  // player's collision cell happens to be loaded as an animal runs away.
  vector<Stone> timber;
  void index(const Land &land) {
    if (!timber.empty())
      return;
    for (auto cell : land.cells) {
      if (sq(cell.x - spots[2].x) + sq(cell.z - spots[2].z) > sq(224))
        continue;
      for (int i = cell.first; i < cell.first + cell.n; ++i) {
        auto &tree = land.trees[i];
        if (sq(tree.pos.x - spots[2].x) + sq(tree.pos.z - spots[2].z) < sq(102))
          timber.push_back({tree.pos.x, tree.pos.z, tree.pos.w * (.012f + .008f * tree.info.z)});
      }
    }
  }
  bool clear(const Land &land, V2 p) const {
    if (sq(p.x - spots[2].x) + sq(p.y - spots[2].z) > sq(85) || built(p.x, p.y) ||
        land.sample(p.x, p.y).wet > .05f || land.grade(p.x, p.y) > .37f)
      return false;
    auto freeOf = [&](const vector<Stone> &objects) {
      for (auto &o : objects)
        if (sq(o.x - p.x) + sq(o.z - p.y) < sq(o.r + 1.07f))
          return false;
      return true;
    };
    return freeOf(timber) && freeOf(land.solid);
  }
  void step(const Land &land, const Walker &visitor, int id, float dt) {
    auto &d = herd[id];
    V2 away = d.pos - V2{visitor.x, visitor.z};
    float distance = simd_length(away);
    float approach = simd_dot(unit(away), V2{visitor.vx, visitor.vz});
    float danger = (visitor.cycling ? 13.5f : 7.1f) + std::max(0.f, approach) * .89f;
    bool startle = distance < danger;
    if (startle) {
      if (d.flee <= 0)
        d.decision = 0;
      d.flee = 2.9f + id * .52f;
    } else
      d.flee = std::max(0.f, d.flee - dt);
    float vigilance =
        d.flee > 0 ? 1.f : 1.f - smooth(danger + 3.f, danger + (id == 0 ? 11.f : 6.f), distance);
    // A fleeing neighbour makes the rest of the herd look up, even before
    // they have their own reason to bolt.
    for (auto &other : herd)
      if (&d != &other && other.flee > 0)
        vigilance = std::max(vigilance, smooth(23.f, 8.f, simd_length(d.pos - other.pos)));
    d.alert = lerp(d.alert, vigilance, 1 - expf(-dt * (vigilance > d.alert ? 6.7f : 1.2f)));
    d.decision -= dt;
    if (d.decision <= 0) {
      int n = d.sequence++;
      d.decision = d.flee > 0 ? .23f : 1.9f + 3.7f * hash(id, n, 47);
      V2 target = d.home - d.pos;
      float drift = simd_length(target);
      V2 goal;
      if (d.flee > 0) {
        goal = unit(away) + .19f * direction(d.heading) + unit(target) * smooth(60, 82, drift) * 1.8f;
        d.desiredSpeed = lerp(.98f, 5.7f, smooth(.0f, 1.87f, d.flee));
      } else {
        goal = direction(d.heading + (hash(id, n, 13) - .5f) * 1.81f);
        if (drift > 8)
          goal += unit(target) * 1.75f;
        d.desiredSpeed = drift > 8                        ? .91f
                         : n > 0 && hash(n, id, 8) < .37f ? .39f + .41f * hash(id, n, 12)
                                                          : 0;
      }
      for (auto &other : herd)
        if (&d != &other) {
          V2 dif = d.pos - other.pos;
          goal += unit(dif) * (1 - smooth(1, 4, simd_length(dif))) * 1.9f;
        }
      // Look ahead along a fan of candidate tracks, preferring the smallest detour.
      if (d.desiredSpeed > 0) {
        float yaw = atan2f(goal.y, goal.x);
        bool found = false;
        for (int k = 0; k < 19 && !found; k++) {
          float a = yaw + ((k + 1) / 2) * (k % 2 ? .34f : -.34f);
          V2 v = direction(a);
          found = true;
          for (float r = .4f; r <= 1.4f + d.desiredSpeed * .46f; r += .43f)
            if (!clear(land, d.pos + v * r)) {
              found = false;
              break;
            }
          if (found)
            d.facing = a;
        }
        if (!found)
          d.desiredSpeed = 0;
      }
    }
    float yaw = turn(d.facing - d.heading);
    float maxTurn = dt * (d.flee > 0 ? 5.5f : 1.34f);
    float steering = d.flee > 0 ? 1.f : 1.f - smooth(.17, .55, d.alert);
    float rotation = clamp(yaw, -maxTurn, maxTurn) * steering;
    d.heading += rotation;
    float target = d.desiredSpeed * (1.f - smooth(.7, 1.67, fabsf(yaw)));
    target *= steering;
    d.speed += clamp(target - d.speed, -dt * 9.f, dt * (d.flee > 0 ? 7.2f : 1.24f));
    // Pick up alternate hooves rather than sliding while turning in place.
    float turning =
        smooth(.11f, .95f, fabsf(rotation) / std::max(dt, .001f)) * (1.f - smooth(.08, .61, d.speed));
    d.pivot = lerp(d.pivot, turning, 1 - expf(-dt * 12.f));
    d.phase = fmodf(d.phase + fabsf(rotation) * turning * .69f, 1.f);
    float travel = d.speed * dt;
    if (travel > .000001f) {
      V2 delta = direction(d.heading) * travel + d.residue;
      V2 next = d.pos + delta;
      bool free = clear(land, next);
      for (auto &other : herd)
        if (&d != &other && simd_length_squared(other.pos - next) < 2.25f)
          free = false;
      if (free) {
        d.residue = delta - (next - d.pos);
        d.pos = next;
        d.phase = fmodf(d.phase + travel / (d.size * lerp(1.02f, 2.28f, smooth(.92, 5.2, d.speed))), 1.f);
      } else {
        d.speed = 0;
        d.decision = 0;
        d.residue = V2{};
      }
    }
    float look = clamp(turn(atan2f(-away.y, -away.x) - d.heading), -1.04f, 1.04f);
    d.look = lerp(d.look, (d.flee > 0 ? 0 : look * d.alert), 1 - expf(-dt * 3.9f));
  }
  void advance(const Land &land, const Walker &visitor, double dt) {
    if (visitor.range(2) > 550)
      return;
    index(land);
    // Substeps avoid tunnelling and keep gait stable even during slow frames.
    int steps = std::max(1, (int)ceil(dt * 60));
    for (int n = 0; n < steps; n++) {
      float delta = dt / steps;
      clock += delta;
      bool startled = false;
      for (int i = 0; i < 3; i++) {
        step(land, visitor, i, delta);
        startled |= herd[i].flee > 0;
      }
      // Two successive filters ramp the birds' vertical speed up and down.
      // A short burst of powered flight, then a much slower gliding descent.
      alarm = lerp(alarm, startled ? 1.f : 0.f, 1 - expf(-delta * (startled ? 2.7f : .29f)));
      climb = lerp(climb, alarm, 1 - expf(-delta * .84f));
    }
  }
  // A skin is lofted through asymmetric cross sections. Body-space X runs
  // from the rump to the muzzle, Y is up, Z crosses the animal's back.
  struct Section {
    V3 p;
    float depth, width;
    V3 colour;
  };
  struct Skin {
    vector<DetailVertex> &output;
    V3 origin, forward, up, right;
    float scale;
    bool close;
    V3 rotate(V3 v) const { return forward * v.x + up * v.y + right * v.z; }
    V3 world(V3 v) const { return origin + rotate(v) * scale; }
    static V3 norm(V3 v) { return v / sqrtf(std::max(1e-14f, simd_length_squared(v))); }
    DetailVertex at(V3 p, V3 n, V3 c, int material) const {
      return {vec(world(p), p.x + .23f * p.z), vec(rotate(n), p.y - .21f * p.x + .48f * p.z),
              vec(c, float(material))};
    }
    void triangle(const DetailVertex &a, const DetailVertex &b, const DetailVertex &c) {
      output.push_back(a);
      output.push_back(b);
      output.push_back(c);
    }
    enum Marking { Plain, Pelt, Bib, Face, Ear, Haunch, Shoulder };
    static V3 marked(Marking style, V3 c, float vertical, float u) {
      V3 ivory = {.595, .526, .432};
      switch (style) {
      case Pelt:
        c *= 1.f - .39f * smooth(.31, .99, vertical);
        c = blend(c, ivory, .69f * smooth(-.62, -.96, vertical));
        return blend(c, ivory, smooth(.19, .035, u) * smooth(.57, .15, vertical));
      case Haunch:
        return blend(c, ivory,
                     .68f * smooth(-.66, -.98, vertical) * smooth(.44, .07, u) * smooth(.06, .19, u));
      case Bib:
        return blend(c, ivory, smooth(-.55, -.96, vertical) * smooth(.29, .83, u));
      case Face:
        return c * (1.f - .26f * smooth(.31f, .99f, vertical) * smooth(.28f, .73f, u));
      case Ear:
        return blend(c, {.58, .38, .27}, smooth(.09, .83, vertical) * smooth(.99, .67, u));
      default:
        return c;
      }
    }
    void skin(std::initializer_list<Section> shape, int sides = 10, Marking style = Plain,
              V3 lateral = {0, 0, 1}, int material = 12) {
      auto rings = shape.begin();
      int count = int(shape.size());
      if (count < 2 || count > 18 || sides < 3 || sides > 20)
        return;
      // Interpolate a smooth silhouette between the anatomical landmarks
      // without changing the actual locations of joints or the hoof soles.
      Section smoothed[35];
      if (close && (style != Plain || (material == 14 && sides >= 8))) {
        for (int i = 0; i < count; i++) {
          smoothed[i * 2] = rings[i];
          if (i == 0)
            continue;
          const auto &a = rings[std::max(i - 2, 0)], &b = rings[i - 1], &c = rings[i],
                     &d = rings[std::min(count - 1, i + 1)];
          auto cubic = [](auto a, auto b, auto c, auto d) { return .5625f * (b + c) - .0625f * (a + d); };
          smoothed[i * 2 - 1] = {
              cubic(a.p, b.p, c.p, d.p), std::max(.001f, cubic(a.depth, b.depth, c.depth, d.depth)),
              std::max(.001f, cubic(a.width, b.width, c.width, d.width)), .5f * (b.colour + c.colour)};
        }
        rings = smoothed;
        count = 2 * count - 1;
      }
      if (!close)
        sides = std::max(5, sides * 2 / 3);
      V2 angles[20];
      for (int j = 0; j < sides; j++)
        angles[j] = direction(j * tau / sides);
      V3 pts[35][20];
      for (int i = 0; i < count; ++i) {
        V3 axis = norm(rings[std::min(count - 1, i + 1)].p - rings[std::max(0, i - 1)].p);
        V3 vertical = norm(simd_cross(lateral, axis));
        V3 wide = simd_cross(axis, vertical);
        for (int j = 0; j < sides; ++j)
          pts[i][j] =
              rings[i].p + vertical * (angles[j].x * rings[i].depth) + wide * (angles[j].y * rings[i].width);
      }
      DetailVertex rows[2][20];
      for (int i = 0; i < count; i++) {
        auto *now = rows[i % 2], *prev = rows[1 - i % 2];
        for (int j = 0; j < sides; ++j) {
          V3 along = pts[std::min(count - 1, i + 1)][j] - pts[std::max(0, i - 1)][j];
          V3 around = pts[i][(j + 1) % sides] - pts[i][(j + sides - 1) % sides];
          V3 normal = norm(simd_cross(around, along));
          float u = float(i) / (count - 1);
          if (style == Shoulder || style == Haunch) {
            // The contour flows from flank to scapula / rump without a hard
            // lighting seam, even as the joint moves under the skin.
            V3 flow = norm(V3{normal.x * .52f, normal.y * .68f, rings[i].p.z * 8.f});
            normal = norm(blend(normal, flow, .93f * smooth(.33f, .08f, u)));
          }
          V3 color = marked(style, rings[i].colour, angles[j].x, u);
          now[j] = at(pts[i][j], normal, color, material);
        }
        if (i == 0 || i == count - 1) {
          V3 n = norm(rings[i].p - rings[i ? i - 1 : 1].p);
          auto center = at(rings[i].p, n, rings[i].colour, material);
          for (int j = 0; j < sides; ++j) {
            int next = (j + 1) % sides;
            triangle(center, now[i ? j : next], now[i ? next : j]);
          }
        }
        if (i)
          for (int j = 0; j < sides; ++j) {
            int next = (j + 1) % sides;
            triangle(prev[j], prev[next], now[j]);
            triangle(now[j], prev[next], now[next]);
          }
      }
    }
    void bead(V3 p, V3 r, V3 tint, int material = 12) {
      skin({{p - V3{r.x, 0, 0}, r.y * .04f, r.z * .04f, tint},
            {p - V3{r.x * .74f, 0, 0}, r.y * .68f, r.z * .68f, tint},
            {p, r.y, r.z, tint},
            {p + V3{r.x * .74f, 0, 0}, r.y * .68f, r.z * .68f, tint},
            {p + V3{r.x, 0, 0}, r.y * .04f, r.z * .04f, tint}},
           8, Plain, {0, 0, 1}, material);
    }
    static V3 between(V3 a, V3 b, float t) { return a + (b - a) * t; }
    float ground(const Land &land, float x, float z) const {
      V3 w = world({x, 0, z});
      return (land.y(w.x, w.z) - w.y) / (scale * up.y);
    }
    // The offset between shoulder, elbow and carpus differs from the
    // offset between hip, stifle and hock. The hoof stays put during stance.
    void limb(const Land &land, const Deer &d, V3 coat, float s, bool rear, float stride, float run,
              float body) {
      float timing = (s < 0 ? .5f : 0) + (rear ? .25f : 0);
      float cycle = d.phase + lerp(timing, rear ? .04f : .135f, run);
      cycle -= floorf(cycle);
      float stance = lerp(.63f, .29f, run);
      float flight = saturate01((cycle - stance) / (1 - stance));
      float progression = cycle < stance ? cycle / stance : 1.f - smooth(0, 1, flight);
      float offset = stride * (.5f - progression) * stance * lerp(1.02f, 2.28f, run);
      float lift = sinf(flight * tau * .5f) * std::max(stride, d.pivot) * lerp(.093f, .39f, run);
      float x = (rear ? -.419f : .399f) + offset + (s < 0 ? .028f : -.028f), z = s * .121f;
      float foot = ground(land, x, z) + lift;
      V3 toe = {x, foot + .033f, z};
      V3 ankle = toe + V3{-.058f - lift * .13f, .078f, 0};
      V3 joint = {rear ? -.397f : .361f, body + (rear ? .878f : .835f), s * .101f};
      V3 elbow = joint + V3{(rear ? .128f : -.055f) + offset * .34f + lift * .25f, -.258f, s * .018f};
      // Two-link inverse kinematics in the sagittal plane.
      V3 axis = ankle - elbow;
      float len = std::max(.01f, simd_length(axis));
      float height = sqrtf(std::max(.001f, sq(rear ? .294f : .243f) - sq(.5f * len)));
      V3 mid = between(elbow, ankle, rear ? .54f : .51f) +
               V3{-axis.y, axis.x, 0} * ((rear ? -1.f : 1.f) * height / len);
      mid.x += rear ? -.009f : -.018f;
      V3 pale = blend(coat, {.61, .48, .325}, .32f);
      V3 dark = coat * .58f;
      skin({{joint + V3{.01f, .12f, 0}, .04f, .038f, coat * .76f},
            {joint, rear ? .153f : .117f, .087f, coat},
            {between(joint, elbow, .5f), rear ? .132f : .084f, .082f, coat},
            {elbow, .071f, .053f, coat},
            {between(elbow, mid, .51f), rear ? .049f : .038f, .03f, pale},
            {mid, .037f, .028f, dark},
            {between(mid, ankle, .25f), .024f, .018f, pale},
            {between(mid, ankle, .8f), .018f, .016f, pale},
            {ankle, .025f, .022f, dark},
            {toe, .022f, .023f, dark}},
           12, rear ? Haunch : Shoulder);
      V3 horn = {.035, .023, .014};
      for (float split : {-.013f, .013f}) {
        V3 hoof = toe + V3{.003f, -.008f, split};
        skin({{hoof - V3{.033f, 0, 0}, .011f, .006f, horn},
              {hoof, .031f, .015f, horn},
              {hoof + V3{.036f, -.006f, 0}, .022f, .012f, horn},
              {hoof + V3{.059f, -.013f, 0}, .008f, .004f, horn}},
             7, Plain, {0, 0, 1}, 13);
      }
    }
    // A mule deer's beam forks into paired Y-shaped tines.
    void rack(V3 skull, V3 front, V3 vertical, V3 side, float s) {
      auto point = [&](float a, float b, float c) {
        return skull + front * a + vertical * b + side * (c * s);
      };
      V3 base = {.125, .072, .039}, ivory = {.536, .404, .25};
      V3 burr = point(.034f, .065f, .058f);
      V3 fork = point(.014f, .244f, .232f);
      V3 branch = point(.108f, .327f, .27f);
      V3 rear = point(-.094f, .347f, .236f);
      skin({{burr, .029f, .026f, base},
            {point(.017f, .102f, .067f), .023f, .021f, base},
            {point(-.016f, .176f, .137f), .017f, .017f, base * 1.31f},
            {fork, .016f, .018f, base * 1.46f},
            {branch, .013f, .012f, base * 1.69f},
            {point(.216f, .379f, .246f), .009f, .008f, base * 2.2f},
            {point(.284f, .454f, .201f), .001f, .001f, ivory}},
           10, Plain, front);
      auto tine = [&](V3 a, V3 b, V3 c, float radius) {
        skin({{a, radius, radius, base * 1.37f},
              {b, radius * .65f, radius * .69f, base * 1.98f},
              {c, .001f, .001f, ivory}},
             8, Plain, side);
      };
      tine(fork, rear, point(-.137f, .491f, .223f), .014f);
      tine(rear, point(-.048f, .404f, .239f), point(-.033f, .532f, .196f), .011f);
      tine(branch, point(.141f, .422f, .261f), point(.173f, .523f, .238f), .012f);
      tine(point(.012f, .144f, .104f), point(.055f, .185f, .073f), point(.083f, .242f, .065f), .009f);
    }
    void head(const Land &land, const Deer &d, V3 coat, int id, float time, float run, float body,
              float gait) {
      float feed = smooth(.0f, 1.f, .47f + .75f * sinf(time * .734f + id * 1.54f - 1.66f));
      feed *= 1.f - d.alert;
      feed *= 1.f - smooth(.3f, 1.47f, d.speed);
      float angle = lerp(.96f, -.86f, feed) - run * .66f + .035f * sinf(time * 2.17f) + gait * .065f;
      float yaw = d.look + .14f * sinf(time * .99f);
      V3 side = {-sinf(yaw), 0, cosf(yaw)}, forward = {cosf(yaw), 0, sinf(yaw)};
      V3 vertical = {0, 1, 0};
      V3 base = {.358f, .847f + body, 0};
      V3 top = base + forward * (.568f * cosf(angle)) + vertical * (.568f * sinf(angle));
      float pitch = lerp(-.47f, -1.196f, feed) + .043f * cosf(2.93f * time) + .13f * d.alert;
      V3 front = forward * cosf(pitch) + vertical * sinf(pitch);
      V3 up = vertical * cosf(pitch) - forward * sinf(pitch);
      // Ground the muzzle on uneven patches without folding the neck.
      V3 nose = top + front * .345f;
      float target = ground(land, nose.x, nose.z) + .097f + .021f * cosf(4.7f * time);
      top.y += feed * (target - nose.y);
      V3 cream = {.527, .457, .389}, soot = {.014, .011, .009};
      V3 jaw = blend(cream, coat, .43f), deep = coat * .64f;
      V3 neck = between(base, top, .54f) + V3{-.032f, .053f, 0};
      skin({{base - V3{.123f, 0, 0}, .132f, .114f, coat * .8f},
            {base, .175f, .147f, coat},
            {between(base, neck, .58f), .156f, .118f, coat},
            {neck, .118f, .091f, coat * .95f},
            {between(neck, top, .582f), .097f, .075f, coat},
            {top, .087f, .067f, coat},
            {top + front * .039f, .05f, .046f, deep}},
           16, Bib, side);
      auto pt = [&](float x, float y, float z) { return top + front * x + up * y + side * z; };
      skin({{pt(-.074f, 0, 0), .023f, .025f, deep},
            {pt(-.043f, .002f, 0), .086f, .069f, coat},
            {pt(.012f, 0, 0), .117f, .094f, coat},
            {pt(.078f, -.002f, 0), .128f, .1f, coat},
            {pt(.125f, -.008f, 0), .111f, .084f, coat},
            {pt(.19f, -.022f, 0), .083f, .063f, coat},
            {pt(.257f, -.03f, 0), .062f, .051f, coat * .91f},
            {pt(.319f, -.035f, 0), .044f, .057f, deep},
            {pt(.346f, -.039f, 0), .023f, .042f, cream}},
           16, Face, side);
      float chew = feed * (.003f + .006f * sinf(time * 12.f));
      skin({{pt(.039f, -.086f, 0), .047f, .063f, jaw},
            {pt(.144f, -.109f, 0), .031f, .052f, jaw},
            {pt(.251f, -.092f - chew, 0), .022f, .039f, cream},
            {pt(.331f, -.088f - chew, 0), .015f, .041f, jaw},
            {pt(.347f, -.089f - chew, 0), .004f, .038f, soot}},
           10, Plain, side);
      skin({{pt(.302f, -.019f, 0), .023f, .047f, soot},
            {pt(.321f, -.025f, 0), .028f, .057f, soot},
            {pt(.339f, -.031f, 0), .028f, .057f, soot},
            {pt(.353f, -.033f, 0), .024f, .048f, soot},
            {pt(.361f, -.032f, 0), .014f, .037f, soot},
            {pt(.364f, -.031f, 0), .002f, .019f, soot}},
           14, Plain, side, 13);
      for (float s : {-1.f, 1.f}) {
        // Light orbital patch, dark eyelid, lacrimal stripe and inset eye.
        skin({{pt(.055f, .042f, s * .082f), .008f, .009f, jaw},
              {pt(.104f, .037f, s * .090f), .031f, .013f, jaw},
              {pt(.15f, .026f, s * .072f), .022f, .011f, jaw},
              {pt(.196f, .011f, s * .053f), .003f, .005f, jaw}},
             10, Plain, side);
        float blink = 1.f - .87f * smooth(.997f, .9997f, cosf(time * 1.029f));
        skin({{pt(.075f, .028f, s * .091f), .008f, .007f, soot},
              {pt(.11f, .028f, s * .098f), .022f * blink, .012f, soot},
              {pt(.138f, .025f, s * .085f), .009f * blink, .01f, soot},
              {pt(.179f, .009f, s * .063f), .002f, .004f, deep}},
             10, Plain, side, 13);
        if (close) {
          bead(pt(.113f, .028f, s * .105f), {.014f, .013f * blink, .01f}, {.008, .004, .002}, 13);
          bead(pt(.355f, -.028f, s * .042f), {.009, .006, .008}, {.001, .001, .001});
          skin({{pt(.234f, -.074f, s * .027f), .009f, .019f, cream},
                {pt(.299f, -.064f, s * .047f), .012f, .012f, cream},
                {pt(.349f, -.063f, s * .046f), .007f, .008f, cream}},
               8, Plain, side);
        }
        // Broad cupped ears rotate independently toward a disturbance.
        float flick = .33f * sinf(time * 15 + s) * powf(.5f + .5f * sinf(2.43f * time + s), 8.f);
        float spread = .83f - .45f * d.alert + flick + .12f * sinf(time * 1.43f + s);
        V3 root = pt(-.013f, .047f, s * .068f);
        V3 earDirection = norm(up * cosf(spread) + side * (s * sinf(spread)) - front * (.17f + .48f * run));
        V3 rim = norm(simd_cross(earDirection, front));
        auto ear = [&](float t) { return root + earDirection * (t * .234f) - front * (t * t * .024f); };
        skin({{root, .023f, .016f, deep},
              {ear(.24f), .029f, .045f, coat},
              {ear(.56f), .023f, .056f, deep},
              {ear(.8f), .014f, .043f, deep},
              {ear(1), .003f, .003f, soot}},
             12, Ear, rim);
        if (id == 0)
          rack(top, front, up, side, s);
      }
    }
    void deer(const Land &land, const Deer &d, int id, float t) {
      V3 coat = id == 0 ? V3{.181, .108, .066} : id == 1 ? V3{.237, .146, .082} : V3{.266, .128, .053};
      float stride = smooth(.01f, .37f, d.speed);
      float run = smooth(.92f, 5.2f, d.speed);
      float gait = sinf((d.phase - .17f) * tau) * stride;
      float body = .014f * stride * sinf(d.phase * tau * 2) + run * (.069f + .115f * gait);
      float breath = .006f * cosf(t * 2.84f);
      for (float s : {-1.f, 1.f})
        for (bool rear : {false, true})
          limb(land, d, coat, s, rear, stride, run, body);
      auto pt = [&](float x, float y) { return V3{x, y + body, 0}; };
      V3 deep = coat * .75f, rump = {.61, .496, .342};
      skin({{pt(-.587f, .849f), .026f, .038f, rump},
            {pt(-.54f, .827f), .159f, .121f, deep},
            {pt(-.456f, .831f), .202f, .17f, coat},
            {pt(-.356f, .828f), .217f, .186f, coat},
            {pt(-.231f, .819f), .198f, .16f, coat},
            {pt(-.13f, .803f), .195f, .179f, coat},
            {pt(.008f, .782f), .219f, .196f + breath, coat},
            {pt(.131f, .773f), .238f, .194f + breath, coat},
            {pt(.232f, .783f), .244f, .181f, coat},
            {pt(.343f, .784f), .246f, .181f, coat},
            {pt(.439f, .782f), .209f, .144f, coat},
            {pt(.49f, .782f), .138f, .096f, coat},
            {pt(.511f, .785f), .02f, .027f, deep}},
           18, Pelt);
      float tail = .063f * sinf(t * 9.2f) * powf(.5f + .5f * cosf(t * 1.77f), 6);
      skin({{pt(-.48f, .967f), .044f, .051f, deep},
            {pt(-.567f, .918f), .042f, .043f, rump},
            {pt(-.606f, .843f + .063f * run) + V3{0, 0, tail}, .028f, .031f, rump},
            {pt(-.611f, .794f + .087f * run) + V3{0, 0, tail}, .021f, .023f, {.026, .014, .009}},
            {pt(-.615f, .743f + .133f * run) + V3{0, 0, tail}, .002f, .003f, {.014, .009, .003}}},
           10);
      head(land, d, coat, id, t, run, body, gait);
    }
    // Original common raven: a wedge-shaped tail, a heavy arched bill and
    // separated outer primaries. The wrist lags the shoulder during recovery.
    void raven(float t, float exertion) {
      V3 black = {.009, .011, .014}, blue = {.019, .023, .033}, bill = {.006, .005, .006};
      skin({{{-.36f, .011f, 0}, .005f, .016f, black},
            {{-.312f, .009f, 0}, .011f, .073f, blue},
            {{-.22f, .012f, 0}, .017f, .091f, black},
            {{-.135f, .003f, 0}, .035f, .055f, blue},
            {{-.065f, -.009f, 0}, .073f, .071f, black},
            {{.035f, -.015f, 0}, .088f, .076f, black},
            {{.109f, 0, 0}, .075f, .067f, blue},
            {{.155f, .013f, 0}, .052f, .046f, black},
            {{.198f, .031f, 0}, .059f, .048f, blue},
            {{.239f, .036f, 0}, .044f, .035f, black},
            {{.26f, .03f, 0}, .029f, .025f, bill},
            {{.305f, .028f, 0}, .019f, .011f, bill},
            {{.329f, .017f, 0}, .003f, .004f, bill}},
           10, Plain, {0, 0, 1}, 14);
      float pulse = lerp(smooth(.07f, .76f, sinf(t * .86f - .97f)), 1.f, exertion);
      float beat = t * 19.7f + .49f * sinf(t * 2.17f);
      float arm = .073f + .77f * pulse * sinf(beat);
      float hand = arm + .337f * pulse * sinf(beat - 1.81f) - .066f;
      for (float side : {-1.f, 1.f}) {
        auto span = [&](float a) { return V3{0, sinf(a), side * cosf(a)}; };
        V3 shoulder = {.054f, .024f, side * .036f};
        V3 elbow = shoulder + .136f * span(arm) - V3{.048f, .008f, 0};
        V3 wrist = elbow + .19f * span(arm) + V3{.072f, .021f, 0};
        V3 knuckle = wrist + .115f * span(hand) - V3{.039f, .008f, 0};
        V3 back = {-1, 0, 0};
        skin({{shoulder, .045f, .119f, black},
              {elbow, .038f, .135f, blue},
              {wrist, .026f, .132f, black},
              {knuckle, .013f, .115f, blue},
              {knuckle + span(hand) * .121f + back * .052f, .007f, .091f, black},
              {knuckle + span(hand) * .167f + back * .067f, .002f, .042f, black}},
             8, Plain, back, 14);
        for (int j = 0; j < 7; j++) {
          float f = j / 6.f;
          V3 base = knuckle + back * (f * .19f - .096f);
          float reach = .189f + .052f * sinf(f * 4.55f + .11f);
          V3 tip = base + span(hand - .07f * f) * reach + back * (.032f + .084f * f);
          tip.y -= .053f * pulse * cosf(beat - 1.2f);
          V3 mid = between(base, tip, .64f);
          mid.y += .007f;
          skin({{base, .008f, .027f, black}, {mid, .004f, .017f, blue}, {tip, .001f, .005f, black}}, 5, Plain,
               back, 14);
        }
      }
    }
    static float saturate01(float a) { return clamp(a, 0.f, 1.f); }
  };
  // A pair riding the same updraft in offset arcs fixed to the meadow.
  // Keep the entire orbit over open ground, clear of the surrounding pines.
  static V3 flight(const Land &land, int bird, float time, float rise = 0) {
    auto &valley = spots[2];
    // Use one carrier phase with bounded separation: no overtaking, even
    // after hours in the meadow. Slow drifting thermals distort each lap.
    float thermal = sinf(time * .139f - .92f);
    float phase = time * .451f - .21f - bird * (.69f + .14f * sinf(time * .158f));
    phase += thermal * .131f + .37f * rise;
    V2 ahead = {sinf(valley.angle * rad), -cosf(valley.angle * rad)};
    V2 across = {-ahead.y, ahead.x};
    float depth = 34.f + thermal * 1.4f + rise * 3.54f + (16.f - 1.5f * rise) * cosf(phase);
    float width =
        (16.f - 2.f * bird + thermal * .72f - 2.3f * rise - 1.4f * smooth(20, 25, depth)) * sinf(phase);
    V2 p = V2{valley.x, valley.z} + ahead * depth + across * width;
    float h = land.y(valley.x, valley.z) + 13.f + 3.5f * bird + 1.9f * sinf(1.61f * phase) + 1.24f * thermal +
              7.8f * rise;
    return {p.x, h, p.y};
  }
  const vector<DetailVertex> &mesh(const Land &land, const Walker &player, double time) {
    vertices.clear();
    if (player.range(2) > 560)
      return vertices;
    for (int bird = 0; bird < 2; bird++) {
      V3 p = flight(land, bird, time, climb);
      float change = .09f * .84f * (alarm - climb);
      V3 tangent = Skin::norm(flight(land, bird, time + .09, climb + change) -
                              flight(land, bird, time - .09, climb - change));
      float bank = .31f + .071f * cosf(time * .91f + bird) + change * 2.7f;
      V3 right = Skin::norm(simd_cross(tangent, V3{0, 1, 0}));
      V3 up = simd_cross(right, tangent);
      Skin birdSkin = {vertices,
                       p,
                       tangent,
                       up * cosf(bank) + right * sinf(bank),
                       right * cosf(bank) - up * sinf(bank),
                       bird ? .93f : 1.f,
                       true};
      birdSkin.raven(float(time) + bird * 3.13f, smooth(.03, .51, alarm - climb));
    }
    for (int i = 0; i < 3; i++) {
      auto &d = herd[i];
      V2 f = direction(d.heading), p = d.pos;
      float h = land.y(p.x, p.y);
      float slope =
          (land.y(p.x + .47f * f.x, p.y + .47f * f.y) - land.y(p.x - .47f * f.x, p.y - .47f * f.y)) / .94f;
      V3 forward = Skin::norm({f.x, clamp(slope, -.29f, .29f), f.y});
      V3 right = {-f.y, 0, f.x};
      float distance = hypotf(player.x - p.x, player.z - p.y);
      Skin skin = {vertices,
                   {p.x, h, p.y},
                   forward,
                   simd_cross(right, forward),
                   right,
                   d.size,
                   distance < 76 * player.zoom};
      skin.deer(land, d, i, float(clock) + 8.91f * i);
    }
    return vertices;
  }
};
