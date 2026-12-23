#pragma once
#include "Motion.hpp"

// The topology is invariant, so face i in two consecutive animation frames
// is the same patch of skin. Detect sudden reversals directly in geometry,
// before normal smoothing, lighting, or the fur pass can conceal them.
struct PoseCheck {
  vector<V3> previous;
  vector<float> area;
  float minimumArea = 1;
  long pinched = 0, measured = 0;
  long faces = 0, reversals = 0;
  int poses = 0;
  float speed = 0, drift = 0;
  bool sample(const vector<DetailVertex> &mesh) {
    if (mesh.empty() || (!previous.empty() && previous.size() != mesh.size() / 3))
      return false;
    previous.resize(mesh.size() / 3);
    area.resize(previous.size());
    for (size_t i = 0; i + 2 < mesh.size(); i += 3) {
      if (mesh[i].material.w != 12)
        continue;
      V3 p = mesh[i].pos.xyz;
      V3 n = simd_cross(mesh[i + 1].pos.xyz - p, mesh[i + 2].pos.xyz - p);
      float size = simd_length(n);
      if (!std::isfinite(size))
        return false;
      // Use the first pose as a per-triangle reference, not an absolute
      // size cutoff for a mixture of coarse and finely modelled regions.
      auto &reference = area[i / 3];
      if (!poses)
        reference = size;
      else if (reference > 1.e-7f) {
        float ratio = size / reference;
        minimumArea = std::min(minimumArea, ratio);
        pinched += ratio < .10f;
        measured++;
      }
      if (poses && simd_dot(n, previous[i / 3]) < 0)
        reversals++;
      previous[i / 3] = n;
      if (poses)
        ++faces;
    }
    ++poses;
    return true;
  }
  bool report(const char *name) const {
    printf("%s: %d poses, %.2f m/s peak, %.4f mm stance drift, %ld face reversals in %ld consecutive face "
           "pairs\n",
           name, poses, speed, 1000 * drift, reversals, faces);
    printf("  %.2f%% minimum retained area, %ld / %ld under 10%% of initial area\n", 100.f * minimumArea,
           pinched, measured);
    return faces > 0 && measured > 0 && minimumArea >= .20f && speed > 3.f && drift < .0001f &&
           reversals == 0;
  }
};

inline int checkExtremes(const std::string &dir) {
  int needles = 0, leaves = 0;
  for (int i = 0; i < PineMesh::variants; i++) {
    PineMesh m;
    m.grow(i);
    int tips = 0;
    for (auto &v : m.vertices) {
      if (v.material.x <= 1)
        continue;
      if (v.material.w != 3 || v.material.z <= 0 || !std::isfinite(simd_length_squared(v.position)))
        return 96;
      if (v.material.y == 1)
        ++tips;
    }
    if ((i < 12) != (tips > 0))
      return 96;
    (i < 8 ? needles : leaves) += tips;
  }
  printf("Close crowns: %d oak leaves and %d needles across 12 live prototypes\n", leaves, needles);
  Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
  auto &p = e.player;
  auto shot = [&](V3 point, float zoom, const char *name) {
    V3 m = point - p.eye();
    p.yaw = atan2f(m.x, -m.z);
    p.pitch = atan2f(m.y, hypotf(m.x, m.z));
    p.zoom = zoom;
    p.focusAt(simd_length(m));
    e.scatter();
    e.refresh = true;
    e.capture(ns(dir + "/" + name + ".jpg"), 1600, 900);
  };
  PoseCheck herd, ursine;
  p.spawn(e.land, 2);
  e.scatter();
  p.zoom = 7;
  auto &buck = e.fauna.herd[0];
  for (int i = 0; i < 1080; i++) {
    if (i == 120)
      p.mount();
    if (i == 250) {
      p.mount();
      p.warp(e.land, 10556, 10969, 344, 3);
      p.zoom = 7;
      e.scatter();
    }
    // Alternate the approach side during flight to exercise tight
    // direction changes on the actual meadow terrain.
    if (i >= 410 && i < 1050 && i % 34 == 0) {
      V2 r = buck.pos + Wildlife::direction(buck.heading + (i % 68 == 0 ? .64f : -.82f)) * 4.6f;
      p.warp(e.land, r.x, r.y, 0, 0);
    }
    auto feet = buck.feet;
    e.advance(1. / 60);
    herd.speed = std::max(herd.speed, buck.speed);
    for (int j = 0; j < 4; j++)
      if (i && !feet[j].raised && !buck.feet[j].raised)
        herd.drift = std::max(herd.drift, simd_distance(feet[j].point, buck.feet[j].point));
    if (!herd.sample(e.fauna.mesh(e.land, p, e.time)) || (i % 30 == 0 && !joinedSkin(e, nullptr)))
      return 97;
    if (i == 391 || i == 286) {
      auto old = p;
      V2 c = buck.pos;
      float y = e.land.y(c.x, c.y), a = buck.heading;
      if (i == 391) {
        V2 r = c + Wildlife::direction(a + .63f) * 4.6f;
        p.warp(e.land, r.x, r.y, 0, 0);
        shot(V3{c.x + .4f * cosf(a), y + .21f, c.y + .4f * sinf(a)}, 7.f, "hooves");
      } else {
        V2 r = c + Wildlife::direction(a + 1.54f) * 6.f;
        p.warp(e.land, r.x, r.y, 0, 0);
        shot(V3{c.x + .16f * cosf(a), y + .94f, c.y + .16f * sinf(a)}, 3.04f, "deer-run");
      }
      p = old;
      e.scatter();
    }
  }
  bool ok = herd.report("Herd");
  auto &b = e.cinnamon;
  b = Bear(true);
  p.spawn(e.land, b.site);
  e.scatter();
  auto checkBear = [&](PoseCheck &check, const auto &paws) {
    check.speed = std::max(check.speed, b.speed);
    for (int j = 0; j < 4; j++)
      if (check.poses && !paws[j].swinging() && !b.paws[j].swinging())
        check.drift = std::max(check.drift, simd_distance(paws[j].place, b.paws[j].place));
    auto &v = e.fauna.vertices;
    v.clear();
    b.append(e.land, p, e.time, v);
    return check.sample(v) && ((check.poses - 1) % 30 != 0 || joinedSkin(e, &b));
  };
  for (int i = 0; i < 630; i++) {
    if (i == 278)
      p.warp(e.land, b.pos.x - 4, b.pos.y - 3, 0, 0);
    auto paws = b.paws;
    e.advance(1. / 60);
    if (!checkBear(ursine, paws))
      return 98;
    if (i == 420 || i == 396) {
      auto old = p;
      V2 c = b.pos;
      float a = b.heading;
      V2 r = c + Wildlife::direction(a - (i == 420 ? 1.42f : .87f)) * (i == 420 ? 5.95f : 3.75f);
      p.warp(e.land, r.x, r.y, 0, 0);
      if (i == 420)
        shot(b.focus(e.land), 3.1f, "bear-run");
      else {
        p.y += .17f;
        shot(V3{c.x + cosf(a) * .38f, e.land.y(c.x, c.y) + .18f, c.y + sinf(a) * .38f}, 6.6f, "paw");
      }
      p = old;
      e.scatter();
    }
  }
  ok = ursine.report("Cinnamon") && ok;

  // A second approach from alternating sides catches rapid compression
  // at the axilla when the rendering cadence drops during a turn.
  PoseCheck pivot;
  b = Bear(true);
  for (int i = 0; i < 18 * 24; ++i) {
    float t = i / 24.f;
    p.x = b.home.x + 20.f * sinf(t * .54f);
    p.z = b.home.y + 12.f * cosf(t * .77f);
    p.y = e.land.y(p.x, p.z);
    p.cycling = t > 6.9;
    auto paws = b.paws;
    e.advance(1. / 24);
    if (!checkBear(pivot, paws))
      return 98;
  }
  return pivot.report("Cinnamon at 24 Hz") && ok ? 0 : 99;
}
