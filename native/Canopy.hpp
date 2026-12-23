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
  // share the light field even when their texture charts are separate.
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
    if (v.material.z < 0)
      continue; // Far-field stand-ins are absent near the tree.
    V3 a = cell(v.position.xyz), b = cell(tree.vertices[tree.indices[i + 1]].position.xyz),
       c = cell(tree.vertices[tree.indices[i + 2]].position.xyz);
    // Axial view of wood accounts for both sides of a tube. Perforated
    // sprays contribute only a fraction of their enclosing surface.
    float coverage = v.material.x < 0 ? .48f : v.material.x > 1 ? .75f : tree.prototype >= 8 ? .32f : .21f;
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
