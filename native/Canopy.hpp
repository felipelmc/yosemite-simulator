#pragma once
#include "Forest.hpp"

// Diffuse sky visibility in the tree's rest pose. Accumulate the projected
// area of woody and leafy triangles into a small volume for each prototype.
// This describes shelter inside a single crown. The moving sun and shadows
// from the surrounding forest are evaluated separately at render time.
inline void canopyShelter(PineMesh &tree) {
  if (tree.prototype >= 12)
    return;
  constexpr int side = 44, row = side * side, count = row * side;
  const float scale = tree.prototype >= 8 ? 24.f : 36.f;
  vector<float> density(count), shade(count), beam(count);
  auto cell = [&](V3 point) {
    V3 v = point * scale + V3{side * .5f, 1, side * .5f};
    return simd_clamp(v, V3{1, 1, 1}, V3{side - 2, side - 2, side - 2});
  };
  // Splat and sample through the same trilinear footprint. Adjacent shoots
  // share the light field even on opposite sides of a branch.
  auto visit = [&](V3 p, auto op) {
    int x = int(p.x), y = int(p.y), z = int(p.z);
    float a = p.x - x, b = p.y - y, c = p.z - z;
    for (int j = 0; j < 2; j++)
      for (int k = 0; k < 2; k++) {
        float w = (j ? b : 1 - b) * (k ? c : 1 - c);
        int i = (y + j) * row + (z + k) * side + x;
        op(i, w * (1 - a));
        op(i + 1, w * a);
      }
  };
  for (size_t i = 0; i + 2 < tree.indices.size(); i += 3) {
    auto &v = tree.vertices[tree.indices[i]];
    if (v.material.x >= 0 && v.material.x <= 1)
      continue; // Far-field stand-ins are absent near the tree.
    V3 a = cell(v.position.xyz), b = cell(tree.vertices[tree.indices[i + 1]].position.xyz),
       c = cell(tree.vertices[tree.indices[i + 2]].position.xyz);
    // Count one side of a tube (wood or needles), both sides of an
    // open leaf share one surface. Allow skylight through the blade.
    float coverage = v.material.x < 0 ? .48f : tree.prototype >= 8 ? .97f : .49f;
    V3 area = simd_cross(b - a, c - a);
    float weight = .5f * coverage * (.56f * simd_length(area) + .44f * fabsf(area.y));
    V3 center = (a + b + c) / 3;
    visit(center, [&](int idx, float w) { density[idx] += weight * w; });
  }
  // Nine sky directions. March down by one layer from the zenith and the
  // surrounding slopes, broadening the footprint to suppress voxel bands.
  for (int k = 0; k < 9; k++) {
    int step = (k % 3 - 1) + (k / 3 - 1) * side;
    float w = k == 4 ? .2f : .1f;
    std::fill(beam.begin(), beam.end(), 1.f);
    for (int y = side - 2; y >= 1; y--)
      for (int z = 1; z < side - 1; z++)
        for (int x = 1; x < side - 1; x++) {
          int i = y * row + z * side + x;
          float incoming = .24f * beam[i + row] + .76f * beam[i + row + step];
          float through = incoming / (1.f + .74f * density[i]);
          beam[i] = through;
          shade[i] += w * (1.f - .5f * (through + incoming));
        }
  }
  for (auto &v : tree.vertices) {
    float occ = 0;
    visit(cell(v.position.xyz), [&](int i, float w) { occ += shade[i] * w; });
    // Integer = original tier. The fractional part stays below every
    // half-integer LOD threshold. No extra vertex buffer or texture read.
    v.material.w += .375f * clamp(occ, 0.f, 1.f);
  }
}

// The medium mesh is a contraction of the close mesh. At the end of
// the morph every surviving triangle uses exactly the same three points,
// texture coordinates, lights and wind pivots as the next draw range.
struct CrownDetail {
  static constexpr int levels = 5, folded = 4;
  vector<uint32_t> target;
  int start = 0;
  explicit CrownDetail(PineMesh &m) {
    const int close = m.ends[3], support = m.ends[2];
    start = close;
    target.resize(m.vertices.size());
    bool oak = m.prototype >= 8;
    if (!oak)
      m.vertices.reserve(m.vertices.size() + m.bladeStarts.size() * 5);
    for (uint32_t base : m.bladeStarts) {
      if (oak) {
        // Keep the petiole, the full spine and four irregular points on
        // each side. Collapse the fine notches onto the neighbouring lobes.
        for (int i = 0; i < 8; i++)
          target[base + i] = base + i;
        for (int side = 0; side < 2; side++) {
          uint32_t first = base + 8 + 14 * side;
          for (int j = 0; j < 14; j++)
            target[first + j] = first + (j < 4 ? 2 : j < 8 ? 5 : j < 12 ? 9 : 12);
        }
      } else {
        // The central needle retains the common socket, tip and triangular
        // cross section. Broaden its ridge as its neighbours converge.
        uint32_t center = base + 5, out = m.vertices.size();
        V3 axis = (m.vertices[center + 1].position.xyz + m.vertices[center + 2].position.xyz) * .5f;
        for (int i = 0; i < 5; i++) {
          PineVertex v = m.vertices[center + i];
          v.material.w += 1; // A collapsed fascicle is already in its final shape.
          if (i > 0 && i < 4)
            v.position.xyz = axis + 2.35f * (v.position.xyz - axis);
          m.vertices.push_back(v);
          for (int j = 0; j < 3; j++)
            target[base + 5 * j + i] = out + i;
        }
      }
    }
    // The low frequency silhouette and wood are shared across tiers.
    auto &ix = m.indices;
    ix.reserve(close + support + (close - support) / 2);
    for (int i = 0; i < support; i++)
      ix.push_back(ix[i]);
    for (int i = support; i < close; i += 3) {
      // The three coincident needles need only one set of faces.
      if (!oak && ((i - support) / 18) % 3 != 1)
        continue;
      uint32_t a = target[ix[i]], b = target[ix[i + 1]], c = target[ix[i + 2]];
      if (a != b && b != c && c != a)
        ix.insert(ix.end(), {a, b, c});
    }
  }
};

// Preserve the side of contact as the visitor passes the stem. A change of
// streaming cell can reorder the batch, so identify active stems by root.
struct SaplingContact {
  struct Stem {
    V2 root, side, bend{}, rate{};
  };
  vector<Stem> active;
  void advance(const Instance *trees, int count, const Walker &p, float dt) {
    const V2 foot = {p.x, p.z}, velocity = {p.vx, p.vz};
    float speed = simd_length(velocity);
    V2 forward = speed > .1f ? velocity / speed : V2{sinf(p.yaw), -cosf(p.yaw)};
    V2 right = {-forward.y, forward.x};
    vector<Stem> next;
    for (int i = 0; i < count; ++i) {
      V2 root = trees[i].pos.xz, offset = root - foot;
      if (simd_length_squared(offset) > 100.f)
        continue;
      auto it = std::find_if(active.begin(), active.end(),
                             [&](auto &s) { return simd_distance_squared(s.root, root) < 1.e-8f; });
      // Riders reach the branches with the front wheel before their body.
      float ahead = clamp(simd_dot(offset, forward), 0.f, std::min(.85f, speed * .085f));
      float gap = simd_length(offset - ahead * forward);
      if (gap >= 1.03f && it == active.end())
        continue;
      Stem s = it != active.end() ? *it : Stem{root, simd_dot(offset, right) < 0 ? -right : right};
      float pressure = 1.f - smooth(.17f, 1.03f, gap);
      V2 target = s.side * (.48f * pressure);
      // Critically damped response, fast on contact and slower on release.
      float omega = simd_length_squared(target) > simd_length_squared(s.bend) ? 39.f : 9.f;
      V2 error = s.bend - target, impulse = s.rate + omega * error;
      float decay = expf(-omega * dt);
      s.bend = target + (error + dt * impulse) * decay;
      s.rate = (s.rate - dt * omega * impulse) * decay;
      if (pressure > 0 || simd_length_squared(s.bend) > 1.e-8f)
        next.push_back(s);
    }
    active.swap(next);
  }
};
