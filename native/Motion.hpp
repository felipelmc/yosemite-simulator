#pragma once
#include "Renderer.hpp"

// Exercise the actual render passes under a locked camera. Phase averages
// expose periodic pops that can be invisible in a pair of stills.
inline int checkMotion() {
  Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
  constexpr int w = 960, h = 540, frames = 180;
  auto d =
      [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:finalFormat width:w height:h mipmapped:NO];
  d.storageMode = MTLStorageModeShared;
  d.usage = MTLTextureUsageRenderTarget;
  Texture image = [e.gpu newTextureWithDescriptor:d];
  vector<uint8_t> buffer(w * h * 4), previous(w * h);
  const char *name[] = {"oak", "pines", "deer", "bear resting", "cinnamon walking"};
  auto &p = e.player;
  for (int shot = 0; shot < 5; shot++) {
    auto &bear = shot == 4 ? e.cinnamon : e.bear;
    if (shot == 0) {
      p.warp(e.land, 13946.3f, 8876.1f, 215, 34);
      e.time = 12.95;
    } else if (shot == 1) {
      p.spawn(e.land, forestStop);
      p.pitch = 34 * rad;
      p.yaw = 254 * rad;
      p.zoom = 1.25;
    } else if (shot == 2) {
      p.warp(e.land, 10552, 10931, 0, -6);
      p.zoom = 2.25;
    } else {
      if (shot == 3)
        p.warp(e.land, 13974.3f, 8889, 345, 0);
      else {
        // Catch the cinnamon bear mid-walk on the open riverbank.
        p.warp(e.land, 7888.8f, 11762.9f, 90, 0);
        for (int j = 0; j < 332; ++j)
          e.advance(1. / 60);
      }
      V3 m = bear.focus(e.land) - p.eye();
      p.yaw = atan2f(m.x, -m.z);
      p.pitch = atan2f(m.y, hypotf(m.x, m.z));
      p.zoom = 9.5f;
    }
    e.scatter();
    e.refresh = true;
    double delta[4] = {};
    int count[4] = {}, contacts = 0, moving = 0;
    float drift = 0;
    vector<V2> uv;
    size_t peak = 0;
    for (int i = 0; i < frames; i++)
      @autoreleasepool {
        auto feet = e.fauna.herd[0].feet;
        auto paws = bear.paws;
        e.advance(1. / 60);
        auto cmd = e.render(image);
        [cmd waitUntilCompleted];
        if (cmd.error)
          fail(cmd.error.localizedDescription);
        if (e.shadowTime != e.time)
          return 90;
        if (shot < 2) {
          [image getBytes:buffer.data()
              bytesPerRow:w * 4
               fromRegion:MTLRegionMake2D(0, 0, w, h)
              mipmapLevel:0];
          int diff = 0;
          for (int j = 0; j < w * h; j++) {
            auto b = buffer.data() + 4 * j;
            uint8_t y = (29 * b[0] + 150 * b[1] + 77 * b[2] + 128) >> 8;
            diff += abs(int(y) - int(previous[j]));
            previous[j] = y;
          }
          if (i) {
            delta[i % 4] += double(diff) / (w * h);
            count[i % 4]++;
          }
          continue;
        }
        // The strand seed addresses a triangle by index. Both that index
        // and the texture coordinates must survive joint flexion.
        auto &mesh = e.fauna.vertices;
        if (i == 0) {
          for (auto &v : mesh)
            uv.push_back(V2{v.pos.w, v.normal.w});
        }
        if (mesh.empty() || uv.size() != mesh.size())
          return 91;
        for (size_t j = 0; j < mesh.size(); j++) {
          auto &v = mesh[j];
          if (v.material.w == 12 && simd_distance(uv[j], V2{v.pos.w, v.normal.w}) > 1.e-5f)
            return 92;
        }
        peak = std::max(peak, e.groom.roots.size());
        if (!i)
          continue;
        for (int k = 0; k < 4; k++) {
          auto &foot = e.fauna.herd[0].feet[k];
          auto &paw = bear.paws[k];
          bool air = shot == 2 ? foot.raised : paw.swinging();
          moving += air;
          if (air || (shot == 2 ? feet[k].raised : paws[k].swinging()))
            continue;
          contacts++;
          drift = std::max(drift, shot == 2 ? simd_distance(foot.point, feet[k].point)
                                            : simd_distance(paw.place, paws[k].place));
        }
      }
    if (shot < 2) {
      for (int k = 0; k < 4; k++)
        delta[k] /= count[k];
      auto [lo, hi] = std::minmax_element(delta, delta + 4);
      printf("%s: %d shadow frames, phase means %.3f %.3f %.3f %.3f / 255\n", name[shot], frames, delta[0],
             delta[1], delta[2], delta[3]);
      if (*lo < .05 || *hi > 1.12 * *lo)
        return 93;
    } else {
      printf("%s: %zu vertices, %zu strands at peak, %d supports, %d swings (frame pairs), %.4f mm max "
             "anchor drift\n",
             name[shot], uv.size(), peak, contacts, moving, 1000 * drift);
      if (!peak || !contacts || (!moving && shot != 3) || drift > .0001f)
        return 94;
    }
  }
  return 0;
}
