#pragma once
#include "Renderer.hpp"

// Probe both sides of the crown boundaries without changing the time, eye
// height or lens. Restrict the pixel comparison to the top of the frame so
// parallax in the grass at the visitor's feet cannot hide a crown swap.
inline int checkForest(const std::string &dir) {
  Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
  // Expand each indexed draw and check all attributes, including UV
  // seams, against the exact triangle stream shipped with the game.
  const char *meshes[] = {"graniteRock", "fern", "grass", "sapling"};
  for (int i = 0; i < 4; i++) {
    auto original = loadData<Instance>(e.dir + "/Land/" + meshes[i] + ".mesh");
    auto &m = e.model[i];
    auto indices = (const uint16_t *)e.modelIndices[i].contents;
    auto vertices = (const Instance *)m.buf.contents;
    size_t unique = m.buf.length / sizeof(Instance);
    if (!indices || !vertices || m.count != original.size() ||
        e.modelIndices[i].length != original.size() * sizeof(uint16_t))
      return 105;
    for (size_t j = 0; j < original.size(); j++)
      if (indices[j] >= unique || memcmp(&original[j], &vertices[indices[j]], sizeof(Instance)))
        return 106;
    printf("%s: %zu shared vertices, %d triangle corners verified\n", meshes[i], unique, m.count);
  }
  // A stone beyond the right edge can still cast a shadow. Keep the
  // stone intersecting the edge and the one inside the wider mirror view.
  Frame view{};
  view.forward.z = -1;
  view.right = {1, 0, 0, 1};
  view.up = {0, 1, 0, 1};
  vector<Instance> rocks = {{{10.1f, 0, -10, .3f}, {}}, {{12.f, 0, -10, .3f}, {}},
                            {{0, 0, 4, .3f}, {}}, {{0, 0, -90, .3f}, {}}};
  Batch test = {e.buffer(rocks), int(rocks.size())};
  if (e.groundDraw(test, 2, view).count != 1)
    return 107;
  view.params.x = 1;
  view.right.w = .8f;
  if (e.groundDraw(test, 2, view).count != 2)
    return 108;
  view.params.x = 2;
  if (e.groundDraw(test, 2, view).count != 3)
    return 109;
  auto &p = e.player;
  constexpr int w = 1152, h = 648;
  auto desc =
      [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:finalFormat width:w height:h mipmapped:NO];
  desc.storageMode = MTLStorageModeShared;
  desc.usage = MTLTextureUsageRenderTarget;
  Texture image = [e.gpu newTextureWithDescriptor:desc];
  auto draw = [&]() {
    auto cmd = e.render(image);
    [cmd waitUntilCompleted];
    if (cmd.error)
      fail(cmd.error.localizedDescription);
    return 1000. * (cmd.GPUEndTime - cmd.GPUStartTime);
  };
  vector<uint8_t> a(w * h * 4), b(w * h * 4);
  auto capture = [&](vector<uint8_t> &out) {
    e.refresh = true;
    draw();
    [image getBytes:out.data() bytesPerRow:w * 4 fromRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0];
  };
  e.time = 12.95;
  int worst = 0, samples = 0;
  for (bool oak : {false, true}) {
    p.canopy(e.land, oak);
    e.scatter();
    auto trees = (const Instance *)e.local[1].buf.contents;
    const Instance *tree = nullptr;
    float closest = 15;
    for (int i = 0; i < e.local[1].count; ++i) {
      if (int(trees[i].info.y) != int(oak))
        continue;
      float d = simd_distance(p.eye().xz, trees[i].pos.xz);
      if (d < closest) {
        closest = d;
        tree = trees + i;
      }
    }
    if (!tree)
      return 100;
    V3 pivot = tree->pos.xyz + V3{0, .57f * tree->pos.w, 0};
    V2 axis = Wildlife::direction(oak ? -.74f : -2.42f);
    for (float d : {10.f, 19.f, 26.f, 32.f, 40.f, 48.f, 56.f, 64.f, 72.f})
      @autoreleasepool {
        V2 at = pivot.xz + axis * d;
        p.warp(e.land, at.x, at.y, 0, 0);
        V3 view = pivot - p.eye();
        p.yaw = atan2f(view.x, -view.z);
        p.pitch = atan2f(view.y, d);
        p.x = at.x - .001f * axis.x;
        p.z = at.y - .001f * axis.y;
        capture(a);
        p.x = at.x + .001f * axis.x;
        p.z = at.y + .001f * axis.y;
        capture(b);
        int diff = 0;
        for (int k = 0; k < w * h * 2 / 3; ++k)
          diff += abs(int(a[4 * k + 1]) - int(b[4 * k + 1])) > 40;
        ++samples;
        worst = std::max(worst, diff);
        if (d == 26.f || d == 40.f) {
          p.zoom = d / (oak ? 10.f : 18.f);
          p.focusAt(simd_length(view));
          e.capture(ns(dir + "/" + (oak ? "oak-" : "pine-") + std::to_string(int(d)) + "m.jpg"), 1600, 900);
        }
      }
  }
  float change = 100.f * worst / (w * h * 2 / 3);
  printf("%d oak/pine distances, peak %.3f%% green change >40/255 at 2 mm\n", samples, change);
  if (change > 2.f)
    return 101;
  // Use the normal player controller, collisions, wind, shadows and stream
  // of scenery cells. Simulate all steps, rendering a sample every 0.2 s.
  for (bool bike : {false, true}) {
    p.warp(e.land, 6596, 11909, 80, 14);
    if (bike)
      p.mount();
    float start = p.x;
    double cost = 0;
    int frames = 0;
    for (int k = 0; k < (bike ? 720 : 1800); k++)
      @autoreleasepool {
        e.scatter();
        p.move(e.land, 1.f / 60, 1, 0, false);
        e.advance(1. / 60);
        if (k % 12 == 0) {
          cost += draw();
          ++frames;
        }
        if (k == (bike ? 312 : 972))
          e.capture(ns(dir + (bike ? "/ride.jpg" : "/walk.jpg")), 1600, 900);
      }
    printf("%s: %.1f m traveled, %.1f m east, %d draws at %.2f ms GPU\n", bike ? "Ride" : "Walk", p.dist,
           p.x - start, frames, cost / frames);
    if (p.x - start < 40 || !std::isfinite(cost))
      return 102;
  }
  // Ride straight past a stem, reverse the instance order across a
  // scenery cell, then wait for the released sapling to settle.
  for (int hz : {24, 60}) {
    SaplingContact brush;
    Walker rider;
    rider.vx = 9.f;
    rider.z = -.12f;
    Instance stems[2] = {{{0, 0, 0, 2}, {}}, {{8, 0, 7, 2}, {}}};
    float peak = 0;
    for (int k = -hz / 4; k < 2 * hz; ++k) {
      rider.x = std::min(2.f, k * rider.vx / hz);
      if (!k)
        std::swap(stems[0], stems[1]);
      brush.advance(stems, 2, rider, 1.f / hz);
      if (!brush.active.empty()) {
        auto &s = brush.active[0];
        if (s.bend.y < 0 || s.bend.y > .55f || s.root.x != 0)
          return 103;
        peak = std::max(peak, s.bend.y);
      }
    }
    if (peak < .32f || !brush.active.empty())
      return 104;
    printf("Sapling cleared and released at %d Hz, peak %.3f rad\n", hz, peak);
  }
  return 0;
}
