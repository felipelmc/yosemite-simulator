#pragma once
#import <AVFoundation/AVFoundation.h>
#include "Renderer.hpp"

// Only one short natural call can be active. There is no birdsong loop.
struct Ambience {
  AVAudioPlayer *air, *river, *roar, *spray, *bell, *coast, *thrush, *step[3], *splash[3];
  bool enabled = true, birds = true, playing = false;
  float volume = .70f, delay = 24, period = .01f, heading = 0;
  unsigned lastContact = 0;
  float wind = 0, pressure = 0, stereo = 0, impact = 0;
  bool riding = false;
  AVAudioPlayer *load(NSString *file, bool loop = false) {
    NSURL *url =
        [NSURL fileURLWithPath:[NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:file]];
    AVAudioPlayer *p = [[AVAudioPlayer alloc] initWithContentsOfURL:url error:nil];
    p.volume = 0;
    p.numberOfLoops = loop ? -1 : 0;
    p.enableRate = YES;
    [p prepareToPlay];
    return p;
  }
  Ambience() {
    NSUserDefaults *settings = NSUserDefaults.standardUserDefaults;
    if ([settings objectForKey:@"park-volume"]) {
      volume = [settings floatForKey:@"park-volume"];
      enabled = [settings boolForKey:@"park-enabled"];
      birds = [settings boolForKey:@"park-birds"];
    }
    air = load(@"audio/wind.mp3", true);
    river = load(@"audio/stream.mp3", true);
    roar = load(@"Land/waterfall.mp3", true);
    spray = load(@"Land/spray.mp3", true);
    bell = load(@"Land/bell.wav");
    coast = load(@"Land/coast.wav", true);
    thrush = load(@"Land/thrush.mp3");
    for (int i = 0; i < 3; i++) {
      step[i] = load(@"audio/steps.mp3");
      splash[i] = load(@"audio/stream.mp3");
    }
  }
  void store() {
    NSUserDefaults *settings = NSUserDefaults.standardUserDefaults;
    [settings setFloat:volume forKey:@"park-volume"];
    [settings setBool:enabled forKey:@"park-enabled"];
    [settings setBool:birds forKey:@"park-birds"];
  }
  void ring() {
    if (!enabled)
      return;
    bell.currentTime = 0;
    bell.volume = volume * .18f;
    [bell play];
  }
  void pause() {
    [bell stop];
    [coast pause];
    [air pause];
    [river pause];
    [roar pause];
    [spray pause];
    [thrush stop];
    for (int i = 0; i < 3; i++) {
      [step[i] stop];
      [splash[i] stop];
    }
    playing = false;
    pressure = wind = impact = 0;
    period = 0;
  }
  void update(const Engine &e, float dt, bool menu = false) {
    if (!enabled) {
      if (playing)
        pause();
      return;
    }
    if (!playing) {
      [air play];
      [river play];
      [roar play];
      [spray play];
      [coast play];
      playing = true;
    }
    auto &p = e.player;
    auto airState = e.conditions();
    float rolling = p.cycling && !menu ? smooth(.15f, 12, p.speed) : 0;
    coast.volume = volume * rolling * .22;
    if (!p.cycling && bell.playing)
      [bell stop];
    float high = smooth(1290, 2350, p.y);
    float dx = airState.pool.x - p.x, dz = airState.pool.z - p.z;
    float side = sinf(atan2f(dx, -dz) - p.yaw);
    float headwind = airState.flow.x * cosf(p.yaw) + airState.flow.y * sinf(p.yaw);
    float damp = 1 - expf(-dt * 9);
    stereo = lerp(stereo, side, damp);
    wind = lerp(wind, airState.gust, 1 - expf(-dt * 4.2f));
    impact = lerp(impact, airState.spray * (.29f + .71f * airState.facing), damp);
    float waterfall =
        .47f * expf(-airState.distance * .0037f) + .51f * (1 - smooth(20, 150, airState.distance));
    pressure = lerp(pressure, waterfall, 1 - expf(-dt * 3.8f));
    air.pan = .32 * headwind * (.34 + wind * .66);
    air.volume = volume * (.135 + .38 * wind + .37 * rolling + .19 * high + .06 * (e.weather == 2));
    roar.volume = volume * pressure * (.78 + .19 * airState.facing);
    roar.pan = stereo * .69;
    spray.pan = stereo * .44;
    spray.volume = volume * impact * .72;
    if (menu && riding)
      [bell stop];
    riding = p.cycling && !menu;
    period -= dt;
    delay -= dt;
    if (period <= 0) {
      period = .32;
      float water = 0;
      for (int j = 0; j < 10; j++)
        for (int d = 0; d < 52; d += 5) {
          float a = j * .628319f;
          water = std::max(water, e.land.sample(p.x + sinf(a) * d, p.z + cosf(a) * d).wet * expf(-d * .067f));
        }

      if (rolling > 0)
        coast.rate = .72 + rolling * .65;

      [river setVolume:volume * .46 * water fadeDuration:.52];

      if (delay < 0) {
        delay = 32 + arc4random_uniform(43);
        if (birds && !menu && high < .95 && e.weather != 2 && waterfall < .42) {
          heading = arc4random_uniform(628) * .01f;
          thrush.currentTime = arc4random_uniform(2) ? 0 : 4.02;
          thrush.volume = volume * (e.weather == 0 ? .13 : .069) * (1 - water * .64);
          [thrush play];
        }
      }
      if (!birds || e.weather == 2 || waterfall > .61f)
        [thrush stop];
      if (thrush.playing) {
        thrush.pan = .72f * sinf(heading - p.yaw);
        if (thrush.currentTime > 2.96 && thrush.currentTime < 4.)
          [thrush stop];
      }
    }
    unsigned k = p.contactIndex;
    if (!menu && k != lastContact && k > 0 && (!p.cycling || p.immersed)) {
      bool wet = p.immersed;
      auto ground = e.land.sample(p.x, p.z);
      float grit = ground.path;
      float stride = std::min(1.4f, fabsf(p.contacts[(k - 1) % p.contacts.size()].w));
      if (!wet && airState.spray > .17f) {
        auto drop = splash[k % 3];
        drop.currentTime = hash(k, 42) * (drop.duration - 1);
        drop.rate = 1.55f;
        drop.volume = volume * airState.spray * .16f;
        [drop play];
        [drop setVolume:0 fadeDuration:.23];
      }
      AVAudioPlayer *clip = wet ? splash[k % 3] : step[k % 3];
      static constexpr float offsets[] = {.88, 2.2, 2.92, 3.53, 4.21, 4.91};
      clip.currentTime = wet ? hash(k, 11) * (clip.duration - 1) : offsets[k % 6];
      clip.rate = wet ? 1.27 : (e.weather == 2 ? .76 : .86 + .14 * grit) + hash(k, 3) * .11f;
      clip.pan = k % 2 ? .17 : -.17;
      clip.volume = volume * stride * (wet ? (p.cycling ? .19 : .43) : (.12 + .075 * grit));
      [clip play];
      [clip setVolume:0 fadeDuration:.46];
    }
    lastContact = k;
  }
};
