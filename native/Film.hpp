#pragma once
#include "Renderer.hpp"

// Deterministic in-engine capture. No display or third-party runtime required.
// The frame stream on stdout is raw BGRA. See scripts/demo.sh for encoding.
inline int film(bool contact, NSString *path, const char *logPath = nullptr, bool living = false,
                bool sierra = false, bool motion = false) {
  constexpr int width = 1920, height = 1080;
  const int fps = motion ? 60 : 30, frames = 6 * fps;
  sierra |= motion;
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
  const bool weather = logPath != nullptr || living || sierra;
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
  if (sierra) {
    places[0] = places[1] = places[2] = 2;
    places[3] = 3;
    places[4] = forestStop;
    places[5] = 3;
    places[6] = 1;
    places[7] = 6;
    places[8] = 1;
  }
  if (motion) {
    places[7] = forestStop;
    places[8] = 6;
  }
  int total = weather && !sierra ? 6 : 9;
  for (int shot = 0; shot < total; shot++) {
    auto &p = e.player;
    p.spawn(e.land, places[shot]);
    e.weather = !sierra && shot >= 6 ? 1 : 0;
    e.refresh = true;
    if (sierra) {
      if (shot == 1)
        p.warp(e.land, 10552.25f, 10933.65f, 0, -3);
      if (shot == 2)
        e.time = 3.95;
      if (shot == 5)
        p.warp(e.land, 13974.3f, 8889, 345, 0);
      if (shot == 3)
        p.warp(e.land, 13945.46, 8875.11, 215, 29);
    } else if (living) {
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
    // During the two tracking shots, the simulation follows the visitor
    // independently of the camera. An animal never chases its own lens.
    Walker visitor;
    float elevation = 0;
    // Let the normal simulation settle before a take, without posing animals.
    if (motion) {
      if (shot == 2) {
        e.fauna = Wildlife();
        for (int i = 0; i < 84; i++)
          e.advance(1. / fps);
        visitor = p;
      }
      if (shot == 3) {
        p.warp(e.land, 13951.55f, 8868.6f, 215, 20);
        e.time = 12.95;
      }
      if (shot == 4) {
        // A continuous first-person ride into the pines, using the same
        // visitor, acceleration and tree collisions as the playable route.
        p.warp(e.land, 6596, 11909, 80, 14);
        p.mount();
      }
      if (shot == 6) {
        e.cinnamon = Bear(true);
        for (int i = 0; i < 214; i++)
          e.advance(1. / fps);
        visitor = p;
      }
    }
    if (!sierra && shot == 7)
      p.warp(e.land, 15721, 9474, 47, 3);
    fprintf(stderr, "[%d/%d] %s\n", shot + 1, total, spots[places[shot]].label);
    for (int j = 0; j < frames; j++)
      @autoreleasepool {
        float u = j / float(frames - 1), t = smooth(0, 1, u);
        float forward = 0;
        auto pointAt = [&](V3 point, float magnification, float pan) {
          V3 v = point - p.eye();
          float da = remainderf(atan2f(v.x, -v.z) - p.yaw, 2.f * float(M_PI));
          float blend = j == 0 ? 1.f : 1.f - expf(-pan / fps);
          p.yaw += da * blend;
          p.pitch = lerp(p.pitch, atan2f(v.y, hypotf(v.x, v.z)), blend);
          p.zoom = magnification;
          p.focusAt(simd_length(v));
        };
        if (motion && shot == 2) {
          if (j == 36)
            visitor.mount();
          if (j == 166)
            visitor.warp(e.land, 10556, 10969, 344, 3);
          p = visitor;
        } else if (motion && shot == 3) {
          // Follow the fork up into the light, then hold on the finer twigs.
          float rise = smooth(.1f, .91f, u);
          forward = .95f * (1.f - smooth(.58f, .86f, u));
          p.pitch = rad * (20 + 29 * rise);
          p.zoom = 1.16f + 2.24f * smooth(.36f, .92f, u);
        } else if (motion && shot == 4) {
          forward = 1;
          p.pitch = rad * (6 + 35 * t);
        } else if (motion && shot == 6) {
          if (j == 64)
            visitor.warp(e.land, e.cinnamon.pos.x - 4.93f, e.cinnamon.pos.y + .82f, 0, 0);
          p = visitor;
        } else if (motion && shot == 7) {
          forward = .87f * smooth(.12f, .23f, u) * (1.f - smooth(.33f, .42f, u));
          float zoom = 8.5f - 6.37f * smooth(.1f, .38f, u) + 5.15f * smooth(.74f, 1.f, u);
          pointAt(e.squirrels.focus(e.land, p), zoom, 10.f);
        } else if (motion && shot == 8) {
          p.zoom = 1.1f + .28f * t;
          p.yaw = rad * (52 + 6 * t);
          e.daylight = .76f + .46f * t;
          e.refresh = true;
        } else if (sierra) {
          switch (shot) {
          case 0:
            p.yaw = rad * (333 + 10 * t);
            p.pitch = rad * (-23 + 29 * t);
            p.zoom = 1.37f - .22f * t;
            break;
          case 1: {
            auto &buck = e.fauna.herd[0];
            auto aim = buck.pos + Wildlife::direction(buck.heading) * .43f +
                       Wildlife::direction(buck.heading + buck.look) * .20f;
            p.yaw = atan2f(aim.x - p.x, p.z - aim.y);
            p.pitch = atan2f(e.land.y(buck.pos.x, buck.pos.y) + 1.45f - p.eye().y,
                             hypotf(aim.x - p.x, aim.y - p.z));
            p.focusAt(hypotf(aim.x - p.x, aim.y - p.z));
            p.zoom = 5.65f + 1.05f * t;
            break;
          }
          case 2: {
            V3 aim = e.fauna.flight(e.land, 0, e.time + 1. / fps, e.fauna.climb) - p.eye();
            p.yaw = atan2f(aim.x, -aim.z);
            p.pitch = atan2f(aim.y, hypotf(aim.x, aim.z));
            p.focusAt(simd_length(aim));
            p.zoom = 5.4f + 3.3f * sinf(3.14159f * u);
            break;
          }
          case 3:
            p.yaw = rad * (204 + 19 * t);
            p.pitch = rad * (3 + 41 * t);
            forward = .17f;
            break;
          case 4:
          case 5:
          case 6: {
            V3 aim = shot == 4   ? e.squirrels.focus(e.land, p)
                     : shot == 5 ? e.bear.focus(e.land)
                                 : e.cinnamon.focus(e.land);
            auto v = aim - p.eye();
            p.focusAt(simd_length(v));
            float yaw = atan2f(v.x, -v.z), pitch = atan2f(v.y, hypotf(v.x, v.z));
            float following = j == 0 ? 1.f : motion ? .14f : shot == 4 ? .21f : .32f;
            p.yaw += remainderf(yaw - p.yaw, 2 * float(M_PI)) * following;
            p.pitch = lerp(p.pitch, pitch, following);
            if (shot == 4) {
              forward = .80f * smooth(.18f, .27f, u) * (1.f - smooth(.38f, .48f, u));
              p.zoom = 7.25f - 5.49f * smooth(.12f, .43f, u) + 6.6f * smooth(.77f, .99f, u);
            } else {
              p.zoom = shot == 6 ? 14.f * (1 - .76f * t) : 7.8f + 2.4f * t;
            }
            break;
          }
          case 7:
            p.zoom = 1.07f + .31f * t;
            p.yaw = rad * (52 + 6 * t);
            e.daylight = .69f + .49f * t;
            e.refresh = true;
            break;
          case 8:
            p.pitch = rad * (3 + 6 * t);
            p.yaw = rad * (66 - 4 * t);
            e.daylight = 1.074f + (Engine::twilightEnd - 1.074f) * smooth(.09, .93, u);
            e.refresh = true;
            break;
          }
        } else if (living) {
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
        if (motion && (shot == 2 || shot == 6)) {
          e.advance(1. / fps);
          bool meadow = shot == 2;
          V2 q = meadow ? e.fauna.herd[0].pos : e.cinnamon.pos;
          float ground = e.land.y(q.x, q.y);
          elevation = j == 0 ? ground : lerp(elevation, ground, .092f);
          float angle = meadow ? .15f - .36f * t : 1.21f + .34f * t;
          V2 camera = q + Wildlife::direction(angle) * 8.25f;
          p.warp(e.land, camera.x, camera.y, 0, 0);
          p.y = elevation - (meadow ? .36f : .24f);
          V2 ahead = q + Wildlife::direction(meadow ? -1.83f : -.17f) * (meadow ? .18f : .19f);
          V3 v = V3{ahead.x, elevation + (meadow ? .98f : .63f), ahead.y} - p.eye();
          p.yaw = atan2f(v.x, -v.z);
          p.pitch = atan2f(v.y, hypotf(v.x, v.z));
          p.zoom = meadow ? 3.66f : 4.54f;
          p.focusAt(simd_length(v));
          e.scatter();
        } else {
          e.scatter();
          p.move(e.land, 1.f / fps, forward, 0, false);
          e.advance(1. / fps);
        }
        if (logPath) {
          auto air = e.conditions();
          float pan = sinf(atan2f(air.pool.x - p.x, p.z - air.pool.z) - p.yaw);
          levels << shot << " " << air.gust << " " << air.distance << " " << air.facing << " " << air.spray
                 << " " << pan << " " << p.contactIndex << " " << p.immersed << "\n";
        }
        if (contact) {
          if (j == 0 || j == frames / 2 || j == frames - 1 ||
              (!motion && sierra && shot == 4 && j % 12 == 0) ||
              (motion && shot >= 2 && shot <= 7 && j % 60 == 0))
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
