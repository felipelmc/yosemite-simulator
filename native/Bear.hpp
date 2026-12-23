#pragma once
#include "Wildlife.hpp"

// Two colour phases of the same species. Each individual keeps its own
// foraging range, reaction, foot cycle and tree index across fast travel.
struct Bear {
  using Skin = Wildlife::Skin;
  using Section = Wildlife::Section;
  static constexpr float tau = Wildlife::tau;
  bool cinnamon;
  int site;
  float scale;
  V2 home, pos, residue = {};
  float heading, course, speed = 0, desired = 0, phase = 0, pivot = 0;
  float alert = 0, flee = 0, turnHead = 0, decision = 0;
  int choice = 0;
  double clock = 0;
  vector<Stone> timber;
  bool indexed = false;

  explicit Bear(bool brown = false)
      : cinnamon(brown), site(brown ? 1 : 3), scale(brown ? .92f : 1.06f),
        home(brown ? V2{7909.05f, 11759.9f} : V2{13972.7f, 8869.8f}), pos(home),
        heading(brown ? 1.63f : .44f), course(heading) {}
  V3 focus(const Land &land) const { return {pos.x, land.y(pos.x, pos.y) + .562f * scale, pos.y}; }
  void cache(const Land &land) {
    if (indexed)
      return;
    indexed = true;
    for (auto &cell : land.cells) {
      if (sq(cell.x - home.x) + sq(cell.z - home.y) > sq(198))
        continue;
      for (int i = cell.first; i < cell.first + cell.n; ++i) {
        auto &tree = land.trees[i];
        if (sq(tree.pos.x - home.x) + sq(tree.pos.z - home.y) > sq(66))
          continue;
        float radius = tree.pos.w * (.012f + .008f * tree.info.z);
        if (tree.info.y >= 1 && tree.info.y < 2)
          radius *= 1.66f;
        timber.push_back({tree.pos.x, tree.pos.z, radius});
      }
    }
    // Engine::scatter retains only boulders within 38 m of the visitor.
    // Reproduce its world-aligned 2 m placement for the full home range so
    // a newly loaded collision cell cannot trap an animal inside a rock.
    for (int i = int(home.x / 2) * 2 - 64; i <= home.x + 64; i += 2)
      for (int j = int(home.y / 2) * 2 - 64; j <= home.y + 64; j += 2) {
        float x = i + hash(i, j) * 2, z = j + hash(i, j, 4) * 2;
        auto sample = land.sample(x, z);
        float roughness = noise(x * .074, z * .074);
        bool bank = sample.wet > .015f;
        if ((!bank && hash(i, j, 26) > .12 + .34 * roughness) || sample.path > .32f ||
            land.grade(x, z) > 1.4f)
          continue;
        float size =
            (.07 + powf(hash(i, j, 6), 4) * (bank ? 1.35 : .17 + 1.36 * smooth(.38, .88, roughness))) *
            (1 - .86f * sample.path);
        if (hypotf(x - spots[site].x, z - spots[site].z) < 2.6f)
          size *= .27f;
        if (size * (.44 + .58 * hash(i, j, 2)) > .53f)
          timber.push_back({x, z, .88f * size});
      }
  }
  bool clear(const Land &land, V2 p) const {
    if (simd_length_squared(p - home) > sq(59) || land.sample(p.x, p.y).wet > .045f ||
        land.grade(p.x, p.y) > .375f || built(p.x, p.y))
      return false;
    auto vacant = [&](const vector<Stone> &objects) {
      for (auto &o : objects)
        if (sq(o.x - p.x) + sq(o.z - p.y) < sq(o.r + 1.18f * scale))
          return false;
      return true;
    };
    return vacant(timber) && vacant(land.solid);
  }
  void plan(const Land &land, V2 away) {
    int k = choice++;
    float drift = simd_length(home - pos);
    V2 toward = Wildlife::unit(home - pos);
    V2 dir = Wildlife::direction(heading);
    bool startled = flee > 0;
    float random = hash(k, site, 137);
    decision = startled ? .29f : 3.7f + 2.83f * random;
    if (startled) {
      // Head away from the observer, but allow a bank-parallel escape
      // when the direct route leads into the creek.
      dir = away + dir * .23f + toward * smooth(41.f, 57.f, drift) * 1.57f;
      desired = lerp(1.15f, 4.36f, smooth(.06f, 2.f, flee));
    } else {
      dir = Wildlife::direction(heading + (hash(site, k, 70) - .5f) * 2.37f);
      dir += toward * (1.97f * smooth(3.f, 8.f, drift));
      desired = drift > 8 ? .79f : (k > 0 && k % 3 != 2 ? .31f + .24f * random : 0);
      if (drift > 6 && simd_dot(toward, away) < -.28f && alert > .16f)
        desired = 0;
    }
    if (desired <= 0)
      return;
    float goal = atan2f(dir.y, dir.x);
    for (int n = 0; n <= 22; ++n) {
      float a = goal + ((n + 1) / 2) * (n % 2 ? .286f : -.286f);
      V2 v = Wildlife::direction(a);
      if ((startled || alert > .1f) && simd_dot(v, away) < -.08f)
        continue;
      bool free = true;
      for (float r = .34f; r <= 1.44f + .53f * desired; r += .34f) {
        if (!clear(land, pos + v * r)) {
          free = false;
          break;
        }
      }
      if (free) {
        course = a;
        return;
      }
    }
    desired = 0;
    decision = .47f;
  }
  float strideLength() const {
    float walk = lerp(.72f, 1.17f, smooth(.32f, 1.24f, speed));
    return lerp(walk, 2.19f, smooth(1.1f, 4.2f, speed));
  }
  void step(const Land &land, const Walker &visitor, float dt) {
    V2 away = pos - V2{visitor.x, visitor.z};
    float distance = simd_length(away);
    away = Wildlife::unit(away);
    float closing = std::max(0.f, simd_dot(away, V2{visitor.vx, visitor.vz}));
    float trigger = (visitor.cycling ? 20.6f : 12.9f) + closing * .91f;
    if (distance < trigger) {
      if (flee <= 0)
        decision = 0;
      flee = 4.3f;
    } else
      flee = std::max(0.f, flee - dt);
    float attention = flee > 0 ? 1.f : 1.f - smooth(trigger + .42f, trigger + 9.4f, distance);
    alert = lerp(alert, attention, 1.f - expf(-dt * (attention > alert ? 5.7f : 1.08f)));
    decision -= dt;
    if (decision <= 0)
      plan(land, away);
    float yaw = Wildlife::turn(course - heading);
    float rate = flee > 0 ? 3.29f : .75f;
    float hold = flee > 0 ? 1.f : 1.f - smooth(.18f, .55f, alert);
    float rotation = clamp(yaw, -dt * rate, dt * rate) * hold;
    heading += rotation;
    float target = hold * desired * (1.f - smooth(.38f, 1.21f, fabsf(yaw)));
    if ((flee > 0 || distance < trigger + 3) && simd_dot(Wildlife::direction(heading), away) < -.09f)
      target = 0;
    speed += clamp(target - speed, -dt * 7.5f, dt * (flee > 0 ? 4.83f : .76f));
    float turning =
        smooth(.14f, .7f, fabsf(rotation) / std::max(.0001f, dt)) * (1.f - smooth(.16, .69, speed));
    pivot = lerp(pivot, turning, 1.f - expf(-dt * 9.f));
    float travel = speed * dt;
    float stride = strideLength();
    phase = fmodf(phase + fabsf(rotation) * turning * .64f, 1.f);
    if (travel > .000001f) {
      V2 delta = Wildlife::direction(heading) * travel + residue;
      V2 next = pos + delta;
      if (clear(land, next)) {
        // Accumulate the rounding residual: coordinates are large enough
        // that a slow sniffing shuffle can be below a float ULP per frame.
        residue = delta - (next - pos);
        pos = next;
        phase = fmodf(phase + travel / (stride * scale), 1.f);
      } else {
        speed = decision = 0;
        residue = {};
      }
    }
    float look = clamp(Wildlife::turn(atan2f(-away.y, -away.x) - heading), -.91f, .91f);
    turnHead = lerp(turnHead, flee > 0 ? 0 : look * alert, 1.f - expf(-dt * 3.78f));
  }
  void advance(const Land &land, const Walker &player, double dt) {
    if (dt <= 0 || player.range(site) > 490)
      return;
    cache(land);
    int steps = std::max(1, int(ceil(dt * 60)));
    for (int i = 0; i < steps; ++i) {
      step(land, player, dt / steps);
      clock += dt / steps;
    }
  }
  struct Model : Skin {
    V3 coat, under;
    enum Region { Ordinary, Thigh };
    static V3 localPoint(const Skin &frame, V3 p) {
      V3 v = (p - frame.origin) / frame.scale;
      return {simd_dot(v, frame.forward), simd_dot(v, frame.up), simd_dot(v, frame.right)};
    }
    // The texture coordinate runs along each component rather than across
    // the moving world. Add a second layer of real, tapered guard hairs,
    // combed tangentially and rooted at persistent points on the surface.
    void fur(std::initializer_list<Section> rings, int sides, float length, V3 comb, V3 lateral = {0, 0, 1},
             Region region = Ordinary) {
      size_t start = output.size();
      skin(rings, sides, Muzzle, lateral);
      size_t end = output.size();
      V3 lay = rotate(comb);
      for (size_t i = start; i < end; ++i) {
        auto &v = output[i];
        if (length > .015f)
          v.normal.w -= 2.f;
        V3 pt = localPoint(*this, v.pos.xyz);
        if (region == Thigh) {
          V3 center = {clamp(pt.x, -.397f, .333f), .619f, 0};
          V3 radial = norm((pt - center) * V3{.82f, .67f, 1.07f});
          float w = smooth(.364f, .647f, pt.y);
          v.normal.xyz = norm(Wildlife::blend(v.normal.xyz, rotate(radial), w * .84f));
          v.material.xyz *= lerp(.56f, .96f, smooth(.037f, .44f, pt.y));
        }
        float light = smooth(-.72f, .94f, v.normal.y);
        v.material.xyz *= .61f + .57f * light;
        if (length > .02f) {
          // Sun-bleached tips and darker undercoat; variation follows
          // local coordinates so it does not crawl during the stride.
          float mantle = noise(v.pos.w * 13.f, v.normal.w * 6.9f);
          v.material.xyz *= .79f + .43f * mantle;
        }
      }
      guards(start, end, lay, length, false);
    }
    void guards(size_t start, size_t end, V3 lay, float length, bool spine) {
      if (!close || detail <= 0)
        return;
      for (size_t i = start; i + 2 < end; i += 3) {
        auto a = output[i], b = output[i + 1], c = output[i + 2];
        int index = (i - start) / 3;
        if (spine)
          length = lerp(.044f, .006f, smooth(1.2f, 1.65f, a.pos.w));
        V3 n = norm(a.normal.xyz + b.normal.xyz + c.normal.xyz);
        V3 tangent = norm(lay - n * simd_dot(n, lay));
        V3 width = norm(simd_cross(n, tangent));
        float area = simd_length(simd_cross(b.pos.xyz - a.pos.xyz, c.pos.xyz - a.pos.xyz));
        int count = std::min(8, int(area * 1010.f + hash(index, 78)));
        for (int k = 0; k < count; k++) {
          float u = hash(index, k, 19), v = hash(k, index, 73);
          if (u + v > 1) {
            u = 1 - u;
            v = 1 - v;
          }
          DetailVertex root;
          root.pos = a.pos * (1 - u - v) + b.pos * u + c.pos * v;
          root.normal = a.normal * (1 - u - v) + b.normal * u + c.normal * v;
          root.normal.xyz = norm(root.normal.xyz);
          root.material = a.material * (1 - u - v) + b.material * u + c.material * v;
          root.material.xyz *= .67f + .86f * hash(index, k, 42);
          V3 dir = norm(tangent + n * (.32f + .46f * u) + width * (v - .5f) * .47f);
          V3 half = width * detail * (.00078f + .00143f * v);
          auto left = root, right = root, tip = root;
          left.pos.xyz -= half + n * .00046f;
          right.pos.xyz += half - n * .00046f;
          tip.pos.xyz += dir * length * detail * (.54f + .63f * hash(index, k, 104));
          tip.material.xyz *= 1.49f;
          triangle(left, right, tip);
        }
      }
    }
    // A bear supports the whole hind sole. Heel, pad and five toes roll
    // off the ground in sequence, with the feet tucked on recovery.
    void leg(const Land &land, const Bear &bear, float side, bool rear, float stride, float run, float body,
             float rock) {
      float timing = (side < 0 ? .5f : 0.f) + (rear ? .18f : 0.f);
      float gallop = (side < 0 ? .104f : 0.f) + (rear ? 0.f : .357f);
      float cycle = bear.phase + lerp(timing, gallop, run);
      cycle -= floorf(cycle);
      float stance = lerp(.642f, .346f, run);
      float flight = clamp((cycle - stance) / (1.f - stance), 0.f, 1.f);
      float swing = std::max(0.f, sinf(flight * tau * .5f));
      float progress = cycle < stance ? cycle / stance : 1.f - smooth(0, 1, flight);
      float swingStrength = std::max(stride, bear.pivot);
      float lift = lerp(.071f, .212f, run) * swingStrength * swing;
      // Raise the ball of the foot late in recovery, before setting the
      // heel down. During stance the toes remain level with the local slope.
      float reach = swingStrength * smooth(.43f, .87f, flight) * smooth(1.f, .81f, flight);
      float toeOff = (1.f - smooth(.05f, .53f, flight)) * smooth(.68f * stance, stance, cycle);
      float toeAngle = toeOff * (.44f + .34f * run) * swingStrength - .148f * reach;
      float offset = (.5f - progress) * stance * bear.strideLength() * stride;
      float footX = (rear ? -.385f : .386f) + offset + .034f * side;
      float footZ = side * ((rear ? .156f : .14f) + .033f * swing);
      float length = rear ? .193f : .148f;
      float height = ground(land, footX, footZ) + lift + .043f;
      float slope = ground(land, footX + .072f, footZ) - ground(land, footX - .072f, footZ);
      float angle = clamp(atan2f(slope, .144f), -.31f, .31f) - toeAngle;
      V3 forward = {cosf(angle), sinf(angle), 0};
      V3 toe = {footX + .069f, height, footZ};
      V3 heel = toe - forward * length;
      V3 wrist = heel + V3{.034f, .092f, 0};
      float sway = (rear ? -1.f : 1.f) * rock;
      V3 hip = {(rear ? -.403f : .349f) + offset * .123f, body + .692f + side * sway,
                .142f * side + sway * .76f};
      V3 joint = between(hip, wrist, rear ? .361f : .47f);
      float stretch = smooth(0, .49, fabsf(offset));
      joint.x += (rear ? .118f : -.079f) * (1.f - .61f * stretch) + lift * .31f;
      V3 hock = between(joint, wrist, .56f) + V3{rear ? -.067f : .012f, -.007f, 0};
      V3 shade = coat * .78f;
      fur({{hip + V3{0, .157f, -.046f * side}, .062f, .054f, coat * .9f},
           {hip + V3{0, .092f, -.032f * side}, rear ? .156f : .127f, .103f, coat},
           {hip, rear ? .192f : .156f, .118f, coat},
           {between(hip, joint, .54f), rear ? .201f : .138f, .12f, coat},
           {joint, rear ? .172f : .116f, .096f, shade},
           {between(joint, hock, .54f), rear ? .14f : .11f, .095f, shade},
           {hock, rear ? .111f : .095f, .085f, under},
           {between(hock, wrist, .59f), .079f, .072f, shade},
           {wrist, .078f, .075f, shade},
           {heel + V3{.043f, .041f, 0}, .082f, .074f, under},
           {heel + V3{.054f, .009f, 0}, .043f, .063f, under}},
          18, .033f, {-.154f, -1, 0}, {0, 0, 1}, Thigh);
      V3 sole = {.008, .006, .004};
      skin({{heel - forward * .034f, .023f, .024f, under},
            {heel, .046f, .057f, under},
            {between(heel, toe, .52f) + V3{0, .016f, 0}, .062f, .078f, under},
            {toe, .044f, .079f, under * .8f},
            {toe + forward * .037f, .033f, .061f, under},
            {toe + forward * .052f, .016f, .046f, sole}},
           14, Muzzle);
      if (close)
        for (int i = -2; i <= 2; i++) {
          float z = i * .032f;
          V3 base = toe + V3{0, 0, z} + forward * (.018f - i * i * .005f);
          V3 tip = base + forward * .046f;
          skin({{base, .025f, .019f, shade},
                {base + forward * .028f, .029f, .017f, under},
                {tip, .016f, .014f, under}},
               7);
          V3 horn = {.093, .067, .043};
          skin({{tip - forward * .009f, .009f, .008f, horn},
                {tip + forward * .012f, .007f, .005f, horn},
                {tip + forward * .028f - V3{0, .013f, 0}, .001f, .001f, sole}},
               6, Plain, {0, 0, 1}, 13);
        }
    }
    // One skin from the pelvis through the neck to the upper lip. The
    // shoulder girdle and pelvis roll in opposite directions. Carry the
    // skull's axes gradually into the neck instead of rotating a rigid cap.
    void spine(const Bear &bear, V3 skull, V3 front, V3 up, V3 side, V3 muzzle, float body, float rock,
               float effort, float feed, float t) {
      float stride = smooth(.008f, .31f, bear.speed);
      float breath = .006f * cosf(t * 2.33f);
      float weight = .021f * cosf(tau * bear.phase) * stride;
      float reach = .026f * sinf(tau * bear.phase + .35f) * effort;
      auto p = [&](float x, float y) { return V3{x, y + body + reach * x, rock * x * 2.06f}; };
      auto h = [&](float x, float y) { return skull + front * x + up * y; };
      V3 shoulder = p(.33f, .635f);
      V3 nape = h(-.115f, .003f);
      V3 crest = between(shoulder, nape, .58f) + V3{.009f, .004f + feed * .012f, 0};
      V3 gold = coat * V3{1.37f, 1.28f, 1.16f};
      V3 chin = muzzle * .77f;
      // Section radii are independent in the dorsal and transverse axes.
      // The lower contour tucks in behind the rib cage and under the jaw.
      Section guide[] = {{p(-.731f, .664f), .012f, .024f, under},
                         {p(-.703f, .65f), .142f, .121f, coat},
                         {p(-.639f, .648f), .241f, .205f, coat},
                         {p(-.556f, .66f), .318f, .266f, gold},
                         {p(-.415f, .673f), .339f, .29f, coat},
                         {p(-.292f, .659f), .339f, .284f, coat * .89f},
                         {p(-.178f, .629f), .326f, .276f, coat * .78f},
                         {p(-.035f, .613f), .337f, .298f + breath, coat},
                         {p(.102f, .612f), .346f, .304f + breath, gold},
                         {p(.218f, .617f), .347f, .299f, coat},
                         {shoulder, .333f, .285f, coat},
                         {between(shoulder, crest, .48f), .29f, .256f, gold},
                         {crest, .236f, .229f, gold},
                         {between(crest, nape, .5f), .204f, .207f, coat},
                         {nape, .186f, .182f, coat * .93f},
                         {h(-.052f, .006f), .171f, .17f, coat},
                         {h(.012f, .002f), .182f, .171f, coat},
                         {h(.068f, -.005f), .165f, .153f, coat},
                         {h(.101f, -.012f), .14f, .135f, coat * .94f},
                         {h(.134f, -.019f), .113f, .111f, under},
                         {h(.16f, -.024f), .097f, .097f, coat},
                         {h(.192f, -.03f), .085f, .084f, muzzle * .62f},
                         {h(.232f, -.034f), .077f, .074f, muzzle * .91f},
                         {h(.268f, -.039f), .068f, .073f, muzzle},
                         {h(.304f, -.046f), .06f, .074f, chin},
                         {h(.331f, -.051f), .042f, .065f, chin * .81f},
                         {h(.345f, -.058f), .028f, .044f, under},
                         {h(.35f, -.062f), .003f, .005f, under}};
      constexpr int controls = sizeof(guide) / sizeof(guide[0]);
      int sub = close ? 2 : 1, count = (controls - 1) * sub + 1, sides = close ? 30 : 18;
      V3 points[controls * 2][30], paint[controls * 2][30];
      float arc[controls * 2] = {};
      V2 circle[30];
      for (int j = 0; j < sides; j++)
        circle[j] = Wildlife::direction(j * tau / sides);
      V3 last = guide[0].p;
      for (int i = 0; i < count; i++) {
        int k = i / sub;
        float u = float(i) / sub;
        Section r = guide[k];
        if (i % sub) {
          auto &a = guide[std::max(0, k - 1)], &c = guide[k + 1], &d = guide[std::min(controls - 1, k + 2)];
          auto mid = [](auto a, auto b, auto c, auto d) { return .5625f * (b + c) - .0625f * (a + d); };
          r = {mid(a.p, r.p, c.p, d.p), mid(a.depth, r.depth, c.depth, d.depth),
               mid(a.width, r.width, c.width, d.width), .5f * (r.colour + c.colour)};
        }
        if (i)
          arc[i] = arc[i - 1] + simd_length(r.p - last);
        last = r.p;
        float w = smooth(10.f, 15.5f, u);
        V3 vertical = norm(between({0, 1, 0}, up, w));
        V3 across = norm(between({0, 0, 1}, side, w));
        float turn = rock * .29f * r.p.x;
        V3 tall = norm(vertical + across * turn), wide = norm(across - vertical * turn);
        for (int j = 0; j < sides; j++) {
          float y = circle[j].x, z = circle[j].y;
          float cheek = fabsf(z);
          float depth = r.depth * y, width = r.width * z;
          V3 c = r.colour;
          float torso = smooth(14.5f, 11.f, u);
          if (u < 15) {
            // Mobile scapular blade, lumbar hollow and compact hip. The
            // ridge and the darker fur in the crease move together.
            float swing = (z < 0 ? -1.f : 1.f) * weight;
            float rib = r.p.x - .302f + swing * 2.7f - y * .11f;
            float loin = r.p.x + .315f - swing * 1.4f + y * .146f;
            float scap = smooth(.176f, .019f, fabsf(rib)) * cheek;
            float fold = smooth(.089f, .005f, fabsf(rib + .155f));
            float flank = smooth(.134f, .014f, fabsf(loin - .096f));
            float hip = smooth(.194f, .018f, fabsf(loin + .103f));
            float underarm = smooth(-.12f, -.94f, y) * smooth(.18f, .0f, fabsf(r.p.x - .23f));
            float ridge = smooth(.48f, .91f, y);
            width *= 1.f + torso * (.102f * scap - .054f * fold + .043f * hip - .048f * flank);
            depth += torso * (swing * scap - .017f * ridge * fold + .028f * underarm);
            c *= 1.f + torso * (.18f * scap - .32f * fold - .21f * flank - .34f * ridge - .54f * underarm);
          }
          if (u >= 12 && u <= 17) {
            float mane = smooth(12.f, 14.7f, u) * smooth(17.f, 15.2f, u);
            width *= 1.f + .076f * mane * cheek;
            c *= 1.f - .31f * mane * smooth(-.03f, -.89f, y);
          }
          if (u >= 16) {
            float lower = smooth(.04f, -.56f, y);
            float mask = smooth(1.6f, .09f, sq((u - 19.f) * .63f) + sq((y - .415f) * 2.95f));
            float brow = smooth(1.2f, 0.f, sq((u - 18.7f) * .63f) + sq((y - .69f) * 4.13f));
            float jaw = smooth(16.2f, 17.4f, u) * smooth(20.55f, 18.3f, u);
            width *= 1.f - .094f * mask + .089f * brow + .073f * jaw * lower;
            depth += .009f * brow - .008f * jaw * lower;
            float saddle = smooth(16.f, 21.8f, u + .86f * y) * smooth(26.f, 23.f, u);
            float blaze = saddle * smooth(.31f, .96f, y);
            c = Wildlife::blend(c, muzzle * .91f, blaze * .79f);
            c = Wildlife::blend(c, coat * .47f, .63f * mask);
            c *= 1.f + .78f * brow - .28f * lower;
            float lips = smooth(21.f, 24.3f, u) * smooth(-.39f, -.92f, y);
            c = Wildlife::blend(c, V3{.021, .013, .009}, lips);
          }
          points[i][j] = r.p + tall * depth + wide * width;
          float mottle = noise(u * .65f, 5.2f * z + 4.5f * y);
          float bleach = smooth(-.88f, .35f, y);
          paint[i][j] = c * (.53f + .54f * bleach) * (.76f + .49f * mottle);
        }
      }
      size_t start = output.size();
      DetailVertex rows[2][31];
      for (int i = 0; i < count; i++) {
        auto *now = rows[i % 2], *prev = rows[1 - i % 2];
        float radius = lerp(.247f, .083f, smooth(11.f, 23.f, float(i) / sub));
        for (int j = 0; j < sides; j++) {
          V3 along = points[std::min(count - 1, i + 1)][j] - points[std::max(i - 1, 0)][j];
          V3 around = points[i][(j + 1) % sides] - points[i][(j + sides - 1) % sides];
          V3 n = norm(simd_cross(around, along));
          now[j] = at(points[i][j], n, paint[i][j], 12);
          now[j].pos.w = arc[i];
          now[j].normal.w = .02f + radius * tau * j / sides;
        }
        now[sides] = now[0];
        now[sides].normal.w += radius * tau;
        for (int j = 0; j < sides; ++j) {
          if (i) {
            auto a = prev[j], b = prev[j + 1], c = now[j], d = now[j + 1];
            if (float(i) / sub > 16.5f) {
              a.normal.w += 2.f;
              b.normal.w += 2.f;
              c.normal.w += 2.f;
              d.normal.w += 2.f;
            }
            triangle(a, b, c);
            triangle(c, b, d);
          }
          if (i == 0 || i + 1 == count) {
            auto center = now[j];
            center.pos.xyz = world(guide[i ? controls - 1 : 0].p);
            triangle(center, now[i ? j : j + 1], now[i ? j + 1 : j]);
          }
        }
      }
      guards(start, output.size(), rotate({-1, -.58f, 0}), .048f, true);
    }
    void head(const Land &land, const Bear &bear, float t, float locomotion, float run, float body,
              float rock) {
      float sniff = .012f * sinf(t * 7.1f) + .01f * cosf(t * 9.89f);
      float feed =
          smooth(.01f, .77f, sinf(t * .88f - .48f) + .25f) * (1.f - bear.alert) * (1.f - .76f * locomotion);
      float yaw = bear.turnHead + .127f * sinf(t * 1.47f) + feed * .217f * cosf(2.08f * t);
      V3 line = {cosf(yaw), 0, sinf(yaw)}, side = {-sinf(yaw), 0, cosf(yaw)}, vertical = {0, 1, 0};
      float angle = lerp(.076f, -.914f, feed) + .112f * bear.alert + .037f * sinf(t * 2.1f) - .29f * run;
      V3 base = {.346f, .694f + body, rock};
      V3 skull = base + .394f * (line * cosf(angle) + vertical * sinf(angle));
      float pitch = lerp(-.292f, -.93f, feed) + .176f * bear.alert + sniff + .025f * sinf(t * 1.16f);
      V3 front = line * cosf(pitch) + vertical * sinf(pitch);
      V3 up = vertical * cosf(pitch) - line * sinf(pitch);
      V3 nose = skull + front * .349f - up * .036f;
      skull.y += feed * (ground(land, nose.x, nose.z) + .084f + sniff - nose.y);
      auto pt = [&](float x, float y, float z) { return skull + front * x + up * y + side * z; };
      V3 muzzle = bear.cinnamon ? V3{.21, .103, .054} : V3{.104, .058, .034};
      V3 lips = {.008, .005, .004}, soot = {.016, .013, .012};
      V3 nape = coat * 1.11f;
      V3 bridge = Wildlife::blend(coat, muzzle, .27f);
      spine(bear, skull, front, up, side, muzzle, body, rock, run, feed, t);
      float jaw = feed * (.002f + .005f * sinf(t * 8.f));
      fur({{pt(.026f, -.093f, 0), .063f, .103f, under},
           {pt(.097f, -.105f, 0), .061f, .088f, under},
           {pt(.17f, -.107f, 0), .044f, .068f, bridge * .68f},
           {pt(.221f, -.108f - jaw, 0), .032f, .059f, muzzle * .62f},
           {pt(.286f, -.106f - jaw, 0), .026f, .057f, muzzle * .73f},
           {pt(.314f, -.101f - jaw, 0), .017f, .045f, bridge},
           {pt(.329f, -.09f - jaw, 0), .009f, .036f, lips}},
          16, .009f, -front, side);
      // A tapered, nearly level nasal pad with two depressed nares.
      // Shape both recesses in the pad; there are no separate round plugs.
      int slices = close ? 32 : 16;
      constexpr int rows = 11;
      constexpr float pad[rows][4] = {
          {.276f, -.006f, .018f, .038f}, {.299f, -.009f, .035f, .051f}, {.317f, -.013f, .039f, .059f},
          {.329f, -.016f, .041f, .062f}, {.341f, -.018f, .041f, .06f},  {.349f, -.019f, .039f, .058f},
          {.357f, -.02f, .036f, .053f},  {.364f, -.022f, .033f, .046f}, {.369f, -.024f, .026f, .036f},
          {.372f, -.027f, .015f, .022f}, {.373f, -.028f, .001f, .003f}};
      V3 padP[rows][32], padC[rows][32];
      for (int i = 0; i < rows; i++)
        for (int j = 0; j < slices; j++) {
          V2 q = Wildlife::direction(j * tau / slices);
          float x = pad[i][0], y = q.x, z = q.y;
          float r = sq((x - .352f) / .016f) + sq((y - .032f - (.351f - x) * 16.f) / .34f);
          float nostril = smooth(1.15f, .31f, r);
          float lip = smooth(.95f, .0f, fabsf(r - 1.3f));
          float groove = smooth(.25f, .0f, fabsf(z)) * smooth(.13f, -.72f, y);
          float width = pad[i][3] * (1.f + .18f * y - .26f * nostril + .054f * lip);
          padP[i][j] = pt(x - .008f * nostril - .005f * groove, pad[i][1] + pad[i][2] * y, width * z);
          padC[i][j] = soot * (1.04f + .39f * y - .93f * nostril + .48f * lip - .35f * groove);
        }
      DetailVertex padV[2][32];
      for (int i = 0; i < rows; i++) {
        auto *prev = padV[1 - i % 2], *now = padV[i % 2];
        for (int j = 0; j < slices; j++) {
          V3 along = padP[std::min(rows - 1, i + 1)][j] - padP[std::max(0, i - 1)][j];
          V3 around = padP[i][(j + 1) % slices] - padP[i][(j + slices - 1) % slices];
          now[j] = at(padP[i][j], norm(simd_cross(around, along)), padC[i][j], 13);
        }
        if (i)
          for (int j = 0; j < slices; j++) {
            int k = (j + 1) % slices;
            triangle(prev[j], prev[k], now[j]);
            triangle(now[j], prev[k], now[k]);
          }
      }
      for (float s : {-1.f, 1.f}) {
        V3 dark = {.0015, .001, .001};
        skin({{pt(.176f, -.095f, s * .061f), .001f, .001f, under},
              {pt(.215f, -.092f, s * .056f), .004f, .005f, lips},
              {pt(.27f, -.092f, s * .054f), .005f, .006f, lips},
              {pt(.304f, -.091f, s * .049f), .005f, .006f, lips},
              {pt(.329f, -.083f, s * .039f), .004f, .003f, lips},
              {pt(.343f, -.078f, s * .01f), .003f, .002f, lips}},
             9, Muzzle, up);
        float blink = 1.f - .948f * smooth(.993f, .9996f, cosf(t * 1.28f + .72f * cosf(t * .74f)));
        V3 outward = norm(front * .77f + side * s + up * .38f);
        V3 horizontal = norm(front - side * (s * .77f) + up * .11f);
        V3 axis = norm(simd_cross(outward, horizontal) * s);
        V3 center = pt(.136f, .026f, s * .091f);
        auto eye = [&](float x, float h, float inset) {
          return center + horizontal * x + axis * h + outward * inset;
        };
        int layer = 0, nseg = close ? 20 : 10;
        DetailVertex eyeV[2][20];
        auto lid = [&](float x, float height, float z, V3 tint, int mat) {
          auto *row = eyeV[layer % 2], *prev = eyeV[1 - layer % 2];
          for (int j = 0; j < nseg; j++) {
            V2 q = Wildlife::direction(j * tau / nseg);
            float u = q.x * x, v = q.y * height * (1.f - .39f * q.x * q.x);
            V3 normal = norm(outward + horizontal * (u * 36.f) + axis * (v * 46.f));
            V3 pigment = tint;
            if (layer >= 2 && layer <= 5)
              pigment *= 1.f - .61f * q.y;
            row[j] = at(eye(u, v, z), normal, pigment, mat);
            row[j].pos.w = u;
            row[j].normal.w = 2.06f + v;
          }
          if (layer)
            for (int j = 0; j < nseg; j++) {
              int k = (j + 1) % nseg;
              triangle(prev[j], row[j], prev[k]);
              triangle(row[j], row[k], prev[k]);
            }
          layer++;
        };
        lid(.0001f, .0001f, .012f, dark, 13);
        lid(.007f, .0069f * blink, .0113f, dark, 13);
        lid(.013f, .0112f * blink, .009f, V3{.018, .007, .003}, 13);
        lid(.017f, .0119f * blink, .0076f, V3{.032, .013, .004}, 13);
        lid(.02f, .0125f * blink, .006f, dark, 13);
        lid(.022f, .0138f * blink, .007f, lips, 12);
        lid(.025f, .015f * blink + .0018f, .0063f, under * .53f, 12);
        lid(.032f, .023f, .002f, coat * .81f, 12);
        lid(.042f, .034f, -.013f, coat, 12);
        // A rounded, open concha faces forward and slightly outward. Fold
        // the rim back over the inner surface instead of stacking capsules.
        float angle = .525f + .067f * sinf(t * 2.7f + s) + .18f * run;
        V3 earDir = norm(up * cosf(angle) + side * (s * sinf(angle)) - front * (.19f + .58f * run));
        float flick = powf(.5f + .5f * sinf(t * 1.46f + 1.3f * s), 12.f) * sinf(t * 13.f + s);
        float listen = 1.02f + .20f * bear.alert + .38f * flick;
        V3 lateral = norm(simd_cross(earDir, front + side * (s * listen)));
        V3 earFront = norm(simd_cross(lateral, earDir));
        V3 root = pt(.012f, .119f, s * .096f);
        constexpr float shape[][4] = {{.0f, .028f, .026f, .0f},      {.023f, .043f, .023f, -.004f},
                                      {.052f, .059f, .015f, -.006f}, {.081f, .063f, .011f, -.01f},
                                      {.102f, .057f, .008f, -.014f}, {.122f, .042f, .008f, -.017f},
                                      {.133f, .025f, .006f, -.019f}, {.14f, .002f, .001f, -.021f}};
        size_t start = output.size();
        V3 ep[8][24], ec[8][24];
        int cnt = close ? 24 : 12;
        for (int i = 0; i < 8; i++)
          for (int j = 0; j < cnt; j++) {
            V2 q = Wildlife::direction(j * tau / cnt);
            float depth = shape[i][3] + q.x * shape[i][2] * 1.49f;
            depth += smooth(0, 3, i) * (.022f * q.y * q.y + .012f * smooth(3, 7, i));
            ep[i][j] = root + earDir * shape[i][0] + lateral * (q.y * shape[i][1]) + earFront * depth;
            float inside = smooth(.29, .89, q.x) * smooth(7.f, 4.f, i);
            V3 c = Wildlife::blend(coat * .81f, muzzle * .53f, smooth(.16, .53, q.x));
            ec[i][j] = Wildlife::blend(c, under * .29f, inside) * lerp(1.f, .52f, smooth(4, 7, i));
          }
        DetailVertex earV[2][24];
        for (int i = 0; i < 8; i++) {
          auto *row = earV[i % 2], *prev = earV[1 - i % 2];
          for (int j = 0; j < cnt; j++) {
            V3 along = ep[std::min(7, i + 1)][j] - ep[std::max(i - 1, 0)][j];
            V3 around = ep[i][(j + 1) % cnt] - ep[i][(j + cnt - 1) % cnt];
            row[j] = at(ep[i][j], norm(simd_cross(around, along)), ec[i][j], 12);
            row[j].pos.w = .14f - shape[i][0];
            row[j].normal.w = 2.08f + .27f * j / cnt;
          }
          if (i)
            for (int j = 0; j < cnt; j++) {
              int k = (j + 1) % cnt;
              triangle(prev[j], prev[k], row[j]);
              triangle(row[j], prev[k], row[k]);
            }
        }
        guards(start, output.size(), rotate(earDir), .018f, false);
      }
    }
    void draw(const Land &land, const Bear &bear, float t) {
      float stride = smooth(.008f, .31f, bear.speed);
      float run = smooth(1.1f, 4.2f, bear.speed);
      float tPhase = tau * bear.phase;
      float rock = .036f * sinf(tPhase + .39f) * stride * (1.f - .77f * run);
      float body = lerp(.016f * sinf(tPhase * 2.f - .48f), .051f + .076f * cosf(tPhase + .47f), run) * stride;

      for (float s : {-1.f, 1.f})
        for (bool rear : {false, true})
          leg(land, bear, s, rear, stride, run, body, rock);
      head(land, bear, t, stride, run, body, rock);
    }
  };
  void append(const Land &land, const Walker &visitor, double, vector<DetailVertex> &destination) const {
    if (visitor.range(site) > 490)
      return;
    float distance = hypotf(visitor.x - pos.x, visitor.z - pos.y) / std::max(.1f, visitor.zoom);
    V2 f = Wildlife::direction(heading);
    float slope = land.y(pos.x + f.x * .5f, pos.y + f.y * .5f) - land.y(pos.x - f.x * .5f, pos.y - f.y * .5f);
    V3 forward = Skin::norm({f.x, clamp(slope, -.31f, .31f), f.y});
    V3 right = {-f.y, 0, f.x};
    V3 origin = {pos.x, land.y(pos.x, pos.y), pos.y};
    V3 coat = cinnamon ? V3{.078, .033, .016} : V3{.0165f, .0127f, .0109f};
    Skin skin = {destination, origin, forward,       simd_cross(right, forward),
                 right,       scale,  distance < 62, smooth(18, 4, distance)};
    Model model = {skin, coat, coat * .58f};
    model.draw(land, *this, float(clock) + (cinnamon ? .21f : 0.f));
  }
};
