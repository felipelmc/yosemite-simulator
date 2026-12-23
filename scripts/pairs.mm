// Compile against each release's unmodified renderer. Both receive the same
// pose, field of view, simulation time and weather. No UI or post-editing.
#include "Renderer.hpp"
int main(int argc, char **argv) {
  if (argc != 3)
    return 1;
  @autoreleasepool {
    Engine e(MTLCreateSystemDefaultDevice(), argv[1]);
    auto shoot = [&](std::string name, float x, float z, float yaw, float pitch, float zoom = 1,
                     int weather = 0) {
      e.player.warp(e.land, x, z, yaw, pitch);
      e.player.zoom = zoom;
      e.weather = weather;
      e.refresh = true;
      e.capture(ns(std::string(argv[2]) + "/" + name + ".jpg"), 1920, 1080);
    };
    shoot("herd", 10556, 10937, 344, 5, 1.3);
    shoot("portrait", 10552, 10931, 0, -6, 2.25);
    shoot("forest", 6631, 11898, 232, 5);
    shoot("needles", 6631, 11898, 330, 59);
    shoot("granite", 18172, 10615, 121, -5);
    shoot("timber", 6629.2f, 11899, 232, -17);
    shoot("bank", 7848, 11783, 64, 7);
    shoot("dusk", 15721, 9474, 47, 3, 1, 1);
  }
  return 0;
}
