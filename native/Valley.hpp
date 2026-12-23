#pragma once
#include <simd/simd.h>
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <array>
#include <fstream>
#include <string>
#include <stdexcept>

using V2 = simd_float2;
using V3 = simd_float3;
using V4 = simd_float4;
using std::clamp;
using std::vector;
constexpr float W = 27080, D = W * 5 / 7, rad = M_PI / 180;
constexpr int NX = 13540, NZ = 9672;
constexpr float dz = D / NZ;
inline float sq(float a) {
  return a * a;
}
inline float lerp(float a, float b, float t) {
  return a + (b - a) * t;
}
inline float smooth(float a, float b, float t) {
  float f = clamp((t - a) / (b - a), 0.f, 1.f);
  return f * f * (3 - 2 * f);
}
inline V4 vec(V3 a, float w = 0) {
  return {a.x, a.y, a.z, w};
}
inline float hash(int x, int z, int n = 0) {
  uint32_t h = x * 374761393u + z * 668265263u + n * 1597334677u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return ((h ^ (h >> 16)) >> 8) * 0x1p-24f;
}
inline float noise(float x, float z) {
  int i = floorf(x), j = floorf(z);
  float a = smooth(0, 1, x - i), b = smooth(0, 1, z - j);
  return lerp(lerp(hash(i, j), hash(i + 1, j), a), lerp(hash(i, j + 1), hash(i + 1, j + 1), a), b);
}
struct Stop {
  float x, z, angle, pitch, anchor;
  const char *label, *subtitle;
};
constexpr Stop spots[] = {{6520, 11938, 72, 5, 72, "Tunnel View", "YOSEMITE VALLEY"},
                          {7848, 11783, 64, 7, 64, "Valley View", "RIO MERCED"},
                          {10556, 10937, 344, 11, 344, "El Capitan", "EL CAPITAN MEADOW"},
                          {13977, 8889, 345, 14, 345, "Yosemite Falls", "YOSEMITE CREEK"},
                          {17718, 8366, 52, 7, 52, "Mirror Lake", "TENAYA CANYON"},
                          {18108, 10632, 84, 17, 84, "Vernal Fall", "MIST TRAIL"},
                          {15609, 10273, 51, 0, 51, "Glacier Point", "SIERRA NEVADA"},
                          {15717, 9473, 86, 3, 86, "Curry Village", "CABANAS DO VALE"},
                          {18172, 10615, 109, 13, 105, "Mist Trail", "BASE DE VERNAL FALL"},
                          {6631, 11898, 232, 5, 72, "Pinheiral", "BOSQUE DE TUNNEL VIEW"}};
constexpr int forestStop = 9;
constexpr int stopCount = sizeof(spots) / sizeof(Stop);
struct Cabin {
  float x, z, half;
  int side;
  bool canvas;
};
inline vector<Cabin> camp() {
  vector<Cabin> v;
  for (int s : {-1, 1})
    for (int j = 0; j < 10; j++) {
      float x = 15668 + 15 * j + hash(j, s) * 3;
      if (fabsf(x - 15760) < 7)
        continue;
      bool tent = j >= 6 || (s == 1 && j == 4);
      v.push_back({x, 9473 + s * (13 + hash(j, s, 8) * 4), tent ? 2.65f : 4.32f, s, tent});
    }
  return v;
}
inline const auto cabins = camp();
inline bool built(float x, float z) {
  if (fabsf(z - 9473) > 26 || fabsf(x - 15740) > 93)
    return false;
  for (auto h : cabins)
    if (fabsf(x - h.x) < h.half + 1.15f && fabsf(z - h.z) < 6.85)
      return true;
  return false;
}
constexpr float falls[][5] = {{13579, 7350, 13553, 7423, 17},
                              {13566, 7961, 13558, 8024, 10},
                              {9218, 11840, 9131, 11781, 11},
                              {18255, 10613, 18202, 10630, 20},
                              {19163, 10910, 19046, 10880, 20}};
template <class T> vector<T> loadData(const std::string &path, size_t count = 0) {
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  if (!f)
    throw std::runtime_error(path);
  size_t size = f.tellg();
  if (size % sizeof(T) || (count && count * sizeof(T) != size))
    throw std::runtime_error("Dados incompletos " + path);
  vector<T> v(size / sizeof(T));
  f.seekg(0);
  if (!f.read((char *)v.data(), size))
    throw std::runtime_error(path);
  return v;
}
struct Route {
  uint8_t river = 0, path = 0;
};
struct Sample {
  float h, water, wet, path;
};
struct Stone {
  float x, z, r;
};
struct Instance {
  V4 pos, info;
};
struct Cell {
  int first = 0, n = 0;
  float x, z;
};
struct Land {
  vector<uint16_t> heights, routes;
  vector<Route> lines;
  vector<Instance> trees;
  vector<Cell> cells;
  vector<Stone> solid;
  Land(std::string dir)
      : heights(loadData<uint16_t>(dir + "/Land/granite.bin", NX * NZ)),
        routes(loadData<uint16_t>(dir + "/map/routes.bin")), lines(NX * NZ) {
    for (size_t i = 0; i < routes.size();) {
      float w = routes.at(i++);
      int n = routes.at(i++);
      for (int j = 1; j < n; j++) {
        int k = i + (j - 1) * 2;
        float x = routes[k], z = routes[k + 1], a = routes[k + 2] - x, b = routes[k + 3] - z;
        if (!a && !b)
          continue;
        float width = (w == 6 && sq(x - 17745) + sq(z - 8366) < sq(163)) ? 21 : w;
        float pad = width + 6;
        for (int iz = std::max(0, int((z + std::min(b, 0.f) - pad) / dz));
             iz <= std::min(NZ - 1, int((z + std::max(b, 0.f) + pad) / dz)); iz++) {
          for (int ix = std::max(0, int((x + std::min(a, 0.f) - pad) / 2));
               ix <= std::min(NX - 1, int((x + std::max(a, 0.f) + pad) / 2)); ix++) {
            auto &r = lines[ix + iz * NX];
            float u = ix * 2 + 1 - x, v = (iz + .5f) * dz - z,
                  t = clamp((u * a + v * b) / (a * a + b * b), 0.f, 1.f);
            float d = hypotf(u - t * a, v - t * b);
            if (w)
              r.river = std::max(r.river, (uint8_t)roundf(255 * smooth(width + 4, width - 3, d)));
            else
              r.path = std::max(r.path, (uint8_t)roundf(255 * smooth(2.9f, .4f, d)));
          }
        }
      }
      i += 2 * n;
    }
    // Join the existing path through Curry Village. Feather the edges of its access lanes.
    for (int j = 4707; j < 4760; j++)
      for (int i = 7800; i < 7932; i++) {
        float x = i * 2 + 1, z = (j + .5f) * dz;
        float edge = smooth(15610, 15655, x) * (1 - smooth(15808, 15830, x));
        float path = edge * smooth(4.5, 2, fabsf(z - 9473));
        auto &l = lines[j * NX + i];
        for (auto h : cabins) {
          float offset = (z - h.z) * h.side;
          if (offset < 1 && offset > -18)
            path = std::max(path, smooth(2.4, .5, fabsf(x - h.x)));
        }
        l.path = std::max(l.path, uint8_t(path * 255));
      }
    // The steep reach immediately below Vernal Fall crosses boulders.
    // Blend the bed toward the longitudinal channel profile, not the tops of the rocks.
    for (int iz = 5260; iz < 5400; iz++)
      for (int ix = 9010; ix < 9140; ix++) {
        int k = iz * NX + ix;
        float x = ix * 2 + 1, z = dz * (iz + .5f);
        float w = lines[k].river / 255.f;
        if (w < .01f)
          continue;
        float reach = smooth(18078, 18124, x) * (1. - smooth(18203, 18235, x));
        float level = 1423.5f + 19.3f * smooth(18108, 18187, x) + .04f * (x - 18118);
        heights[k] = roundf(lerp(heights[k], level * 16, reach * smooth(.06, .46, w) * .988f));
      }
    // A continuous bank-side footpath between the two waterfall lookouts.
    for (int j = 5290; j < 5335; j++)
      for (int i = 9044; i < 9098; i++) {
        float x = i * 2 + 1, z = (j + .5f) * dz;
        float axis = 10632.f - 17.f * smooth(18107, 18155, x);
        float mask = smooth(18096, 18108, x) * (1 - smooth(18173, 18185, x));
        float u = fabsf(z - axis), w = mask * smooth(16.f, 3.15f, u);
        float river = 10657.f - (x - 18089) * .267f;
        float level = 1423.5f + 19.3f * smooth(18108, 18187, x) + .04f * (x - 18118);
        int k = i + j * NX;
        lines[k].path = std::max(lines[k].path, uint8_t(mask * smooth(2.35, .48, u) * 255));
        lines[k].river *= 1 - mask * smooth(6.5, 2.5, u);
        float target = level + lerp(6.3f, 2.4f, smooth(18102, 18167, x)) + .018 * (x - 18108) +
                       std::max(0.f, axis - z - 2.f) * .63f;
        if (z >= axis) {
          w = mask * (1 - smooth(river - 6, river + 3, z));
          target = lerp(target, level, smooth(axis + 1.65f, river - 9, z));
        }
        heights[k] = roundf(lerp(heights[k], target * 16, w));
      }
    // Keep calm reaches level, including where a DEM sample contains a rock
    // above the surface. Only the stream bed and its immediate margin are changed.
    for (int j : {1, 2, 3, 4}) {
      auto &s = spots[j];
      float level = j == 1 ? 1182.5f : j == 2 ? 1202.2f : j == 3 ? 1205.7f : 1245.65f;
      for (int iz = int(s.z / dz) - 100; iz < int(s.z / dz) + 100; iz++)
        for (int ix = int(s.x / 2) - 100; ix < int(s.x / 2) + 100; ix++) {
          int k = ix + NX * iz;
          float d = hypotf(ix * 2 + 1 - s.x, (iz + .5f) * dz - s.z);
          float weight = (1 - smooth(105, 188, d)) * smooth(0, .28f, lines[k].river / 255.f);
          heights[k] = roundf(lerp(heights[k], level * 16, weight));
        }
    }
  }
  Sample sample(float x, float z) const {
    float u = clamp(x * .5f - .5f, 0.f, float(NX - 2)), v = clamp(z / dz - .5f, 0.f, float(NZ - 2));
    int ix = int(u), iz = int(v), k = ix + iz * NX;
    u -= ix;
    v -= iz;
    auto q = [=](float a, float b, float c, float d) { return lerp(lerp(a, b, u), lerp(c, d, u), v); };
    float h = q(heights[k], heights[k + 1], heights[k + NX], heights[k + NX + 1]) / 16;
    auto r = lines[k], s = lines[k + 1], t = lines[k + NX], l = lines[k + NX + 1];
    float w = q(r.river, s.river, t.river, l.river) / 255, p = q(r.path, s.path, t.path, l.path) / 255;
    return {h - w * 1.26f, h - .49f - std::max(0.f, .44f - w) * 2, w, p};
  }
  float y(float x, float z) const { return sample(x, z).h; }
  float grade(float x, float z) const {
    return hypotf(y(x + 2, z) - y(x - 2, z), y(x, z + 2) - y(x, z - 2)) * .25f;
  }
  float opening(float x, float z) const {
    for (int j = 0; j < 7; j++) {
      auto &s = spots[j];
      float dx = x - s.x, dz = z - s.z;
      if (fabsf(dx) > 170 || fabsf(dz) > 170)
        continue;
      float d = hypotf(dx, dz);
      float a = s.angle * rad;
      float f = (sinf(a) * dx - cosf(a) * dz) / std::max(.1f, d);
      float open = j == 2 || j == 3 ? 36 : 11;
      return smooth(open * .74, open * 1.3, d) * (1 - smooth(.57, .87, f) * (1 - smooth(55, 156, d)));
    }
    return 1;
  }
  void plant(const uint8_t *ortho, int width, int height) {
    // Cells never move. Compress the more distant population into stable subsets.
    constexpr int S = 168;
    for (int a = 0; a < W; a += S)
      for (int b = 0; b < D; b += S) {
        Cell cell = {(int)trees.size(), 0, a + S * .5f, b + S * .5f};
        for (int i = a; i < a + S; i += 6)
          for (int j = b; j < b + S; j += 6) {
            float x = i + hash(i, j, 8) * 5.8f, z = j + hash(i, j, 4) * 5.8f;
            if (x >= W || z >= D)
              continue;
            const uint8_t *v = ortho + 4 * (int(x / W * width) + int(z / D * height) * width);
            float canopy =
                (1 - smooth(56, 137, (v[0] + v[1]) * .5f)) * (.41f + noise(x * .011, z * .011) * .64f);
            if (hash(i, j, 7) > canopy * .79f * opening(x, z))
              continue;
            Sample s = sample(x, z);
            if (hypotf(x - 18193, z - 10631) < 38 || built(x, z) || s.wet > .14f || s.path > .15f ||
                grade(x, z) > .96f)
              continue;
            float slope = hypotf(y(x + 12, z) - y(x - 12, z), y(x, z + 12) - y(x, z - 12)) / 24;
            if (slope > .86f)
              continue;
            float h = (5 + hash(i, j, 33) * 22 + noise(x * .022, z * .022) * 9) *
                      (1. - .58f * smooth(.43, .86, slope));
            // Riparian groves and occasional open-grown oaks at lower elevations.
            // Reserve the integer part of info.y for species, keeping info.w for distance thinning.
            float type = 0, roll = hash(i, j, 361);
            if (roll < .026f) {
              type = 2;
              h *= .81f;
            } else if (s.h < 1760 && slope < .54f) {
              float low = (1 - smooth(1380, 1760, s.h)) * (1 - smooth(.25, .54, slope));
              float bank = 0;
              for (int d : {-9, 9}) {
                bank = std::max(bank, std::max(sample(x + d, z).wet, sample(x, z + d).wet));
              }
              float grove = smooth(.29f, .8f, noise(.016f * x + 31, .016f * z + 24));
              if (roll < .026f + low * (.073f + .315f * grove + .51f * bank)) {
                type = 1;
                h = clamp(h * .51f + 3.1f, 6.2f, 19.5f);
              }
            }
            trees.push_back({{x, s.h, z, h},
                             {hash(i, j, 3) * 6.28f, type + std::min(.9999f, hash(i, j, 98)), hash(i, j, 65),
                              hash(i, j, 16)}});
          }
        cell.n = (int)trees.size() - cell.first;
        if (cell.n) {
          std::sort(trees.begin() + cell.first, trees.end(),
                    [](auto &a, auto &b) { return a.info.w < b.info.w; });
          cells.push_back(cell);
        }
      }
  }
  V2 safe(float x, float z) {
    float low = 9999;
    V2 pos = {x, z};
    for (int i = 0; i < 2000; i++) {
      float a = i * 2.399963f, d = 4 * sqrtf(i);
      float u = clamp(x + cosf(a) * d, 65.f, W - 65), v = clamp(z + sinf(a) * d, 65.f, D - 65);
      float score = (built(u, v) ? 100 : 0) + grade(u, v) + sample(u, v).wet + d * .0015f;
      if (score < low) {
        low = score;
        pos = {u, v};
      }
      if (low < .39f)
        break;
    }
    return pos;
  }
};
struct Walker {
  // Contact history in world space. Signed force distinguishes submerged steps.
  std::array<V4, 12> contacts{}, prints{};
  unsigned contactIndex = 0;
  float wheelTravel = 0, depth = 0;
  bool immersed = false;
  void impact(float force) {
    float side = cycling ? 0 : (contactIndex % 2 ? -.13f : .13f);
    prints[contactIndex % contacts.size()] = {cosf(yaw), sinf(yaw), cycling ? 1.f : 0.f, 1.f};
    contacts[contactIndex++ % contacts.size()] = {x + side * cosf(yaw), z + side * sinf(yaw), 0,
                                                  immersed ? force : -force};
  }
  float x = 0, y = 0, z = 0, yaw = 0, pitch = 0, vx = 0, vz = 0, vy = 0, dist = 0, steps = 0, speed = 0,
        wet = 0, zoom = 1, focus = 0, aperture = 0;
  void focusAt(float distance, float strength = 1) {
    focus = distance;
    aperture = strength;
  }
  bool grounded = true, border = false, cycling = false;
  float roll = 0, steer = 0, velocity = 0, ridden = 0;
  void mount() {
    cycling = !cycling;
    velocity = steer = roll = vx = vz = 0;
    if (cycling)
      pitch = clamp(pitch, -.22f, .08f);
  }
  int nearest = 0;
  void warp(Land &l, float a, float b, float angle, float up) {
    *this = Walker();
    x = a;
    z = b;
    y = l.y(x, z);
    yaw = angle * rad;
    pitch = up * rad;
    locate();
  }
  void spawn(Land &l, int i) {
    auto &s = spots[i];
    warp(l, s.x, s.z, s.angle, s.pitch);
  }
  // Ground-level starts for the two canopy shots, also available on foot.
  void canopy(Land &l, bool oak) {
    if (oak)
      warp(l, 13946.3f, 8876.1f, 215, 49);
    else
      warp(l, 6631, 11898, 201, 64);
  }
  int photoAnchor() const { return nearest == forestStop ? 0 : nearest; }
  float range(int i) const { return hypotf(x - spots[i].x, z - spots[i].z); }
  void locate() {
    for (int i = 0; i < stopCount; ++i)
      if (range(i) < range(nearest))
        nearest = i;
  }
  V3 eye() const {
    return {x,
            y + (cycling ? 1.52f + .013f * sinf(ridden * 3.06f) : 1.69f) +
                (!cycling && grounded ? .029f * sinf(steps * 6.283185f) * std::min(speed / 2, 1.f) : 0),
            z};
  }
  void jump() {
    if (grounded && !cycling) {
      vy = 5.4f;
      grounded = false;
    }
  }
  void move(Land &l, float dt, float f, float s, bool fast, bool brake = false) {
    int count = std::max(1, (int)ceilf(dt * 100));
    dt /= count;
    for (int k = 0; k < count; k++) {
      float scale = (fast ? 6.65f : 2.15f) * (1 - .54f * wet) / std::max(1.f, hypotf(f, s));
      float damp = 1 - expf(-dt * (grounded ? 14 : 3.7f));
      if (cycling) {
        steer = lerp(steer, s, 1 - expf(-dt * 6));
        float grade = (l.y(x + sinf(yaw), z - cosf(yaw)) - l.y(x - sinf(yaw), z + cosf(yaw))) * .5f;
        float road = l.sample(x, z).path;
        float drag = .31f + .32f * (1 - road) + .022f * sq(velocity) + wet * 3.4f;
        float drive = f > 0 ? (fast ? 4.8f : 3.1f) : f < 0 ? -6.f : 0;
        if (brake)
          drive = -11;
        velocity = clamp(velocity + dt * (drive - drag - (velocity > 0 ? clamp(grade * 6.f, -3.f, 5.f) : 0)),
                         0.f, fast ? 14.f : 10.f);
        yaw += dt * steer * (.72f + .53f * smooth(0, 4, velocity));
        roll = lerp(roll, steer * velocity * .011f, 1 - expf(-dt * 5));
        vx = sinf(yaw) * velocity;
        vz = -cosf(yaw) * velocity;
      } else {
        vx = lerp(vx, (f * sinf(yaw) + s * cosf(yaw)) * scale, damp);
        vz = lerp(vz, (-f * cosf(yaw) + s * sinf(yaw)) * scale, damp);
      }
      float a = x + vx * dt, b = z + vz * dt, h = l.y(x, z);
      if (l.y(a, b) - h > hypotf(vx, vz) * dt * (cycling ? .59f : 1.17f)) {
        float gx = l.y(x + .1f, z) - l.y(x - .1f, z), gz = l.y(x, z + .1f) - l.y(x, z - .1f);
        float dot = std::max(0.f, ((a - x) * gx + (b - z) * gz) / (gx * gx + gz * gz + 1e-8f));
        a -= gx * dot;
        b -= gz * dot;
      }
      if (fabsf(a - 15740) < 100 && fabsf(b - 9473) < 30)
        for (auto house : cabins) {
          float u = a - house.x, v = b - house.z;
          float ex = house.half + .31f - fabsf(u), ez = (house.canvas ? 3.12f : 3.69f) - fabsf(v);
          if (ex > 0 && ez > 0) {
            if (ex < ez)
              a += copysignf(ex, u);
            else
              b += copysignf(ez, v);
          }
        }
      for (auto &o : l.solid) {
        float dx = a - o.x, dz = b - o.z, r = o.r + .27f;
        if (dx * dx + dz * dz >= r * r)
          continue;
        float d = hypotf(dx, dz);
        a = o.x + (d < .0001 ? r : dx * r / d);
        b = o.z + (d < .0001 ? 0 : dz * r / d);
      }
      border = a < 60 || b < 60 || a > W - 60 || b > D - 60;
      a = clamp(a, 60.f, W - 60);
      b = clamp(b, 60.f, D - 60);
      float travel = hypotf(x - a, z - b);
      x = a;
      z = b;
      if (cycling) {
        ridden += travel;
        if (travel < velocity * dt * .49f)
          velocity *= expf(-dt * 12.f);
      }
      dist += travel;
      speed = lerp(speed, travel / dt, damp);
      Sample g = l.sample(x, z);
      wet = g.wet;
      depth = std::max(0.f, g.water - g.h);
      bool inWater = immersed, wasGrounded = grounded;
      float fallSpeed = -vy;
      if (grounded && h - g.h < .19f)
        y = g.h;
      else {
        vy = std::max(-28.f, vy - dt * 13.5f);
        y += vy * dt;
        grounded = false;
        if (y <= g.h) {
          vy = 0;
          y = g.h;
          grounded = true;
        }
      }
      for (auto &c : contacts)
        c.z += dt;
      immersed = depth > .008f && y < g.water;
      bool strike = !wasGrounded && grounded && fallSpeed > 1.75f;
      bool step = false;
      if (grounded && !cycling) {
        int prior = int(steps);
        steps += travel / lerp(.85f, 1.71f, smooth(2, 6.6f, speed));
        step = prior != int(steps);
      }
      if (grounded && cycling)
        wheelTravel += travel;
      if (step || strike || (!inWater && immersed) || (cycling && wheelTravel > .38f)) {
        wheelTravel = 0;
        impact(strike ? 1.44f : cycling ? .65f : .86f + .24f * smooth(1, 6, speed));
      }
    }
    locate();
  }
};
