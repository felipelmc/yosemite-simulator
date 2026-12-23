#pragma once
#include "Valley.hpp"

// The phase fronts travel west along the valley. The smaller crosswind changes
// their direction gently. The vertex shader samples the same field at each root.
struct Air {
  V4 phase{}, flow{}, pool{};
  float gust = 0, spray = 0, facing = 0, distance = 1e6f;
  float strengthAt(float x, float z) const {
    float v = .54f + .32f * sinf(x * .115f + z * .050f + phase.x) +
              .19f * sinf(x * .231f + z * .038f + phase.y) + .095f * sinf(x * .334f + z * .239f + phase.z);
    return smooth(.07f, 1.04f, v);
  }
  Air(const Land &land, const Walker &p, float time, int season) {
    phase = {.88f * time, 1.68f * time + 1.8f, 3.17f * time + .33f, 0};
    float direction = .39f + .29f * sinf(time * .267f) + .14f * sinf(time * .65f);
    flow = {-cosf(direction), -sinf(direction), season == 2 ? 1.26f : season == 1 ? .86f : 1.f, 0};
    gust = strengthAt(p.x, p.z);
    phase.w = gust;
    for (auto &fall : falls) {
      float d = hypotf(fall[2] - p.x, fall[3] - p.z);
      if (d < distance) {
        pool = {fall[2], land.y(fall[2], fall[3]), fall[3], fall[4]};
        distance = d;
      }
    }
    float x = p.x - pool.x, z = p.z - pool.z;
    float range = clamp(pool.w / 20.f, .6f, 1.1f);
    float carry = clamp((flow.x * x + flow.y * z) / std::max(distance, 1.f), 0.f, 1.f);
    float vertical = 1 - smooth(9, 35, fabsf(p.eye().y - pool.y));
    float reach = range * (49 + carry * (18 + 13 * gust));
    float pulse = .49f + .51f * gust;
    spray = (1 - smooth(17 * range, reach, distance)) * vertical * pulse * (season == 2 ? .36f : 1.f);
    facing =
        clamp(.40f + .60f * cosf(p.pitch) * (z * cosf(p.yaw) - x * sinf(p.yaw)) / std::max(1.f, distance),
              .055f, 1.f);
    flow.w = spray;
  }
};

// Each bead has its own lifetime. Turning away stops most new impacts;
// existing water keeps sliding and evaporating. Loss of focus freezes time.
struct LensWater {
  struct Bead {
    V4 shape, life;
  };
  std::array<Bead, 40> beads{};
  unsigned int next = 0, sequence = 0;
  float budget = .75f, grace = 0;
  bool enabled = true;
  V2 last = {-100, -100};
  void clear() {
    beads = {};
    budget = 0;
    next = 0;
    grace = 0;
  }
  void step(float dt, const Air &air, const Walker &p) {
    V2 position = {p.x, p.z};
    if (simd_distance(last, position) > 12) {
      clear();
      budget = .82f;
    }
    last = position;
    if (!enabled)
      return;
    if (grace > 0) {
      grace -= dt;
      return;
    }
    for (auto &b : beads)
      if (b.shape.z > 0) {
        b.life.x += dt;
        float age = b.life.x;
        b.shape.w = smooth(0, .055f, age) * (1 - smooth(.40f * b.life.y, b.life.y, age));
        float slide = smooth(.009f, .022f, b.shape.z) * smooth(.13f, 1.f, age);
        float slip = .6f + .4f * sinf(3.31f * age + b.life.z);
        b.shape.y += dt * slide * slip * .095f;
        b.shape.x += dt * slide * (.005f * sinf(b.life.z + age * 6.f) + .011f * p.roll);
        if (age >= b.life.y || b.shape.y > 1.05f)
          b.shape.z = 0;
      }
    budget += dt * air.spray * air.facing * (12 + 6 * air.gust);
    while (budget >= 1) {
      budget -= 1;
      int id = ++sequence;
      float x = .025f + .95f * hash(id, 127), y = .03f + .89f * hash(id, 34);
      if (sq(x - .5f) + sq(.75f * (y - .5f)) < .043f)
        x = x < .5f ? x * .5f : .5f + x * .5f;
      float r = .0032f + .018f * sq(hash(id, 21));
      auto add = [&](float u, float v, float radius, int seed) {
        beads[next++ % beads.size()] = {
            {u, v, radius, 0}, {0, 1.1f + 2.25f * hash(seed, 78), 6.28f * hash(seed, 122), hash(seed, 3)}};
      };
      add(x, y, r, id);
      if (r > .011f)
        add(x + .91f * r, y - 1.64f * r, r * .32f, id + 255);
    }
  }
};
