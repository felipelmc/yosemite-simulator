#pragma once
#include "Renderer.hpp"

// Deterministic in-engine capture. No display or third-party runtime required.
// The frame stream on stdout is raw BGRA. See scripts/demo.sh for encoding.
inline int film(bool contact, NSString *path, const char *logPath = nullptr, bool living = false) {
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
  std::ofstream levels;
  const bool weather = logPath != nullptr || living;
  if (logPath) {
    levels.open(logPath);
    if (!levels)
      return 3;
    places[1] = 2;
    places[2] = 4;
    places[3] = 5;
    places[4] = 8;
    places[5] = 7;
  }
  if (living) {
    places[0] = forestStop;
    places[1] = places[2] = 2;
    places[3] = forestStop;
    places[4] = 8;
    places[5] = 7;
  }
  int total = weather ? 6 : 9;
  for (int shot = 0; shot < total; shot++) {
    auto &p = e.player;
    p.spawn(e.land, places[shot]);
    e.weather = shot >= 6 ? 1 : 0;
    e.refresh = true;
    if (living) {
      if (shot == 1)
        e.time = 4.2;
      if (shot == 5)
        p.warp(e.land, 15721, 9474, 47, 3);
    } else if (weather) {
      if (shot == 0)
        p.warp(e.land, 6631, 11898, 232, 15);
      if (shot == 3)
        p.warp(e.land, 18128, 10632 - 17 * smooth(18107, 18155, 18128), 86, 6);
      if (shot == 5) {
        e.weather = 2;
        p.yaw = 90 * rad;
        for (int j = 0; j < 225; ++j) {
          e.scatter();
          p.move(e.land, 1.f / 60, 1, 0, false);
          e.advance(1. / 60);
        }
      }
    } else if (shot == 1) {
      for (int i = 0; i < 1090; i++) {
        e.scatter();
        p.move(e.land, 1.f / 60, 1, 0, true);
      }
    }
    if (!weather && shot == 3) {
      p.warp(e.land, 15689, 9473, 90, -5);
      p.mount();
    }
    if (shot == 7)
      p.warp(e.land, 15721, 9474, 47, 3);
    fprintf(stderr, "[%d/%d] %s\n", shot + 1, total, spots[places[shot]].label);
    for (int j = 0; j < frames; j++)
      @autoreleasepool {
        float u = j / float(frames - 1), t = smooth(0, 1, u);
        float forward = 0;
        if (living) {
          switch (shot) {
          case 0:
            p.pitch = (13 - 33 * t) * rad;
            p.yaw = (225 + 7 * t) * rad;
            forward = .17;
            break;
          case 1: {
            auto d = e.fauna.flight(e.land, 0, e.time + 1. / fps, e.fauna.climb) - p.eye();
            p.yaw = atan2f(d.x, -d.z);
            p.pitch = atan2f(d.y, hypotf(d.x, d.z));
            p.zoom = 3.2f + 1.8f * sinf(u * 3.14159f);
            break;
          }
          case 2: {
            auto pos = e.fauna.herd[0].pos;
            p.yaw = atan2f(pos.x - p.x, p.z - pos.y);
            p.pitch = (.75f + 1.4f * t) * rad;
            p.zoom = 4.5f - 2.95f * smooth(.05, .8, u);
            forward = .9f * smooth(.15, .51, u) * (1 - smooth(.71, .94, u));
            break;
          }
          case 3:
            p.pitch = (24 + 41 * t) * rad;
            p.yaw = (265 + 65 * t) * rad;
            break;
          case 4:
            p.pitch = (-11 + 41 * t) * rad;
            p.yaw = (122 - 15 * t) * rad;
            break;
          case 5:
            p.pitch = rad * (1 + 2 * t);
            p.yaw = rad * (43 + 9 * t);
            e.daylight = smooth(.02, .91, u);
            e.refresh = true;
            break;
          }
        } else if (weather) {
          switch (shot) {
          case 0:
            p.pitch = (13 + 11 * t) * rad;
            p.yaw = (218 + 8 * t) * rad;
            break;
          case 1:
            p.pitch = (-25 + 37 * t) * rad;
            p.yaw = (332 + 10 * t) * rad;
            forward = .6;
            break;
          case 2:
            p.pitch = (-9 - 58 * smooth(.08, .69, u)) * rad;
            forward = u < .8 ? .85 : 0;
            break;
          case 3:
            p.pitch = (3 + 18 * t) * rad;
            p.yaw = (62 + 5 * t) * rad;
            forward = 1;
            break;
          case 4:
            p.pitch = (-11 + 35 * t) * rad;
            p.yaw = (118 - 12 * t) * rad;
            break;
          case 5:
            p.yaw = -90 * rad;
            p.pitch = (-54 + 62 * smooth(.05, .88, u)) * rad;
            break;
          }
        } else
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
        e.advance(1. / fps);
        if (logPath) {
          auto air = e.conditions();
          float pan = sinf(atan2f(air.pool.x - p.x, p.z - air.pool.z) - p.yaw);
          levels << shot << " " << air.gust << " " << air.distance << " " << air.facing << " " << air.spray
                 << " " << pan << " " << p.contactIndex << " " << p.immersed << "\n";
        }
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
