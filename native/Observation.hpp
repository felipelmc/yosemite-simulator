#pragma once
#include "Renderer.hpp"

// Optional binocular assistance. Orbit only the visitor's gaze. The animal,
// simulation, and camera origin stay exactly where they are.
struct Observation {
  int target = -1;
  float lost = 0, magnification = 1;
  static constexpr float maxZoom = 16.f;
  struct Subject {
    V3 point;
    float span;
    NSString *name;
  };
  Subject get(const Engine &e, int id) const {
    if (id < 3) {
      auto &deer = e.fauna.herd[id];
      V2 head = deer.pos + Wildlife::direction(deer.heading) * .12f;
      return {
          {head.x, e.land.y(head.x, head.y) + .92f * deer.size, head.y}, 1.99f * deer.size, @"Veado-mula"};
    }
    if (id < 5)
      return {Wildlife::flight(e.land, id - 3, e.time, e.fauna.climb), 1.28f, @"Corvo"};
    if (id == 5 || id == 6) {
      auto &bear = id == 5 ? e.bear : e.cinnamon;
      return {bear.focus(e.land), 1.66f, @"Urso-negro"};
    }
    return {e.squirrels.focus(e.land, e.player), .39f, @"Esquilo-cinzento"};
  }
  bool clear(const Engine &e, V3 v) const {
    auto eye = e.player.eye();
    int steps = int(simd_length(v) * .75f);
    for (int i = 1; i < steps; ++i) {
      auto p = eye + v * (i / float(steps));
      if (e.land.y(p.x, p.z) > p.y)
        return false;
    }
    return true;
  }
  bool active() const { return target >= 0; }
  void stop() {
    target = -1;
    lost = 0;
  }
  NSString *toggle(Engine &e, float &lens) {
    if (active()) {
      stop();
      lens = 1;
      return @"Observação encerrada";
    }
    auto &p = e.player;
    if (p.cycling)
      return @"Desça da bicicleta para observar a fauna";
    V3 view = {sinf(p.yaw) * cosf(p.pitch), sinf(p.pitch), -cosf(p.yaw) * cosf(p.pitch)};
    float best = -2.f;
    for (int i = 0; i < 8; ++i) {
      auto s = get(e, i);
      V3 v = s.point - p.eye();
      float distance = simd_length(v);
      if (distance < .55f || distance > 128.f || distance > s.span * 82.f)
        continue;
      float aim = simd_dot(v, view) / distance;
      float score = aim - .001f * distance;
      if (aim > .28f && score > best && clear(e, v)) {
        best = score;
        target = i;
      }
    }
    if (!active())
      return @"Nenhum animal à vista nesta direção";
    magnification = 1;
    auto s = get(e, target);
    float distance = simd_distance(p.eye(), s.point);
    return [NSString stringWithFormat:@"%@    ·    %.0f m    ·    O para sair", s.name, distance];
  }
  void follow(Engine &e, float &lens, float dt) {
    auto &p = e.player;
    if (!active()) {
      p.aperture = std::max(0.f, p.aperture - dt * 4.5f);
      return;
    }
    auto subject = get(e, target);
    V3 v = subject.point - p.eye();
    float distance = simd_length(v);
    if (distance < .5f || distance > 145.f || !clear(e, v)) {
      lost += dt;
      if (lost > .34f) {
        stop();
        lens = 1;
      }
      return;
    }
    lost = 0;
    p.focusAt(distance, std::min(1.f, p.aperture + dt * 2.7f));
    float yaw = remainderf(atan2f(v.x, -v.z) - p.yaw, 2.f * float(M_PI));
    float pitch = clamp(atan2f(v.y, hypotf(v.x, v.z)), -1.48f, 1.48f) - p.pitch;
    // Pan before magnifying so the subject never rushes across the image.
    float blend = 1.f - expf(-dt * lerp(18.f, 6.f, smooth(.016, .38, hypotf(yaw, pitch))));
    p.yaw += yaw * blend;
    p.pitch += pitch * blend;
    float desired = clamp(distance * .62f / subject.span, 1.f, 10.f + 4.f * smooth(26, 60, distance));
    lens = lerp(clamp(desired * magnification, 1.f, maxZoom), 1.f, smooth(.035f, .32f, hypotf(yaw, pitch)));
  }
};
