#pragma once
#include "Renderer.hpp"

// Deterministic in-engine capture. No display or third-party runtime required.
// The frame stream on stdout is raw BGRA. See scripts/demo.sh for encoding.
inline int film(bool contact, NSString *path) {
  constexpr int width = 1920, height = 1080, fps = 30, frames = 6 * fps;
  Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
  auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:finalFormat
                                                                 width:width
                                                                height:height
                                                             mipmapped:NO];
  desc.storageMode = MTLStorageModeShared;
  desc.usage = MTLTextureUsageRenderTarget;
  Texture result = [e.gpu newTextureWithDescriptor:desc];
  vector<uint8_t> pixels(width * height * 4);
  int places[] = {0, 0, 1, 7, 5, 8, 4, 7, 6};
  for (int shot = 0; shot < 9; shot++) {
    auto &p = e.player;
    p.spawn(e.land, places[shot]);
    e.weather = shot >= 6 ? 1 : 0;
    e.refresh = true;
    if (shot == 1) {
      for (int i = 0; i < 1090; i++) {
        e.scatter();
        p.move(e.land, 1.f / 60, 1, 0, true);
      }
    }
    if (shot == 3) {
      p.warp(e.land, 15689, 9473, 90, -5);
      p.mount();
    }
    if (shot == 7)
      p.warp(e.land, 15721, 9474, 47, 3);
    fprintf(stderr, "[%d/9] %s\n", shot + 1, spots[places[shot]].label);
    for (int j = 0; j < frames; j++)
      @autoreleasepool {
        float u = j / float(frames - 1), t = smooth(0, 1, u);
        float forward = 0;
        switch (shot) {
        case 0:
          p.yaw = rad * (62 + 18 * t);
          p.pitch = rad * (3 + 4 * t);
          p.zoom = 1 + .14 * t;
          break;
        case 1:
          forward = 1;
          p.pitch = rad * (-16 + 19 * t);
          p.yaw = rad * (72 - 12 * t);
          break;
        case 2:
          p.yaw = rad * (53 + 21 * t);
          p.pitch = rad * (-3 + 14 * t);
          break;
        case 3:
          forward = 1;
          p.pitch = rad * (-7 + 7 * t);
          break;
        case 4:
          p.yaw = rad * (83 - 8 * t);
          p.pitch = rad * (8 + 15 * t);
          forward = 1;
          break;
        case 5:
          p.yaw = rad * (113 - 13 * t);
          p.pitch = rad * (11 + 35 * t);
          break;
        case 6:
          p.yaw = rad * (47 + 21 * t);
          p.pitch = rad * (-3 + 9 * t);
          break;
        case 7:
          p.yaw = rad * (39 + 29 * t);
          forward = .61f;
          p.pitch = rad * (1 + 5 * t);
          break;
        case 8:
          p.yaw = rad * (47 + 6 * t);
          p.pitch = rad * (-2 + 5 * t);
          p.zoom = 1 + .32 * t;
          break;
        }
        e.scatter();
        p.move(e.land, 1.f / fps, forward, 0, false);
        e.time += 1. / fps;
        if (contact) {
          if (j == 0 || j == frames / 2 || j == frames - 1)
            e.capture(
                [path stringByAppendingPathComponent:[NSString stringWithFormat:@"shot%d-%d.jpg", shot, j]],
                960, 540);
          continue;
        }
        auto cmd = e.render(result);
        [cmd waitUntilCompleted];
        if (cmd.error) {
          NSLog(@"%@", cmd.error);
          return 1;
        }
        [result getBytes:pixels.data()
             bytesPerRow:width * 4
              fromRegion:MTLRegionMake2D(0, 0, width, height)
             mipmapLevel:0];
        if (fwrite(pixels.data(), 1, pixels.size(), stdout) != pixels.size())
          return 2;
      }
  }
  return 0;
}
