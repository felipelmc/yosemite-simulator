#pragma once
#import <AVFoundation/AVFoundation.h>
#include "Renderer.hpp"

// Only one short natural call can be active. There is no birdsong loop.
struct Ambience {
  AVAudioPlayer *air, *river, *roar, *bell, *coast, *thrush, *step[3], *splash[3];
  bool enabled = true, birds = true, playing = false;
  float volume = .70f, delay = 24, period = .01f, heading = 0;
  int lastStep = 0;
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
    [thrush stop];
    for (int i = 0; i < 3; i++) {
      [step[i] stop];
      [splash[i] stop];
    }
    playing = false;
    lastStep = 0;
  }
  void update(const Engine &e, float dt) {
    if (!enabled) {
      if (playing)
        pause();
      return;
    }
    if (!playing) {
      [air play];
      [river play];
      [roar play];
      [coast play];
      playing = true;
    }
    auto &p = e.player;
    float rolling = p.cycling ? smooth(.15f, 12, p.speed) : 0;
    coast.volume = volume * rolling * .22;
    if (!p.cycling && bell.playing)
      [bell stop];
    float high = smooth(1290, 2350, p.y);
    period -= dt;
    delay -= dt;
    if (period <= 0) {
      period = .32;
      float water = 0, waterfall = 0, pan = 0;
      for (int j = 0; j < 10; j++)
        for (int d = 0; d < 52; d += 5) {
          float a = j * .628319f;
          water = std::max(water, e.land.sample(p.x + sinf(a) * d, p.z + cosf(a) * d).wet * expf(-d * .067f));
        }
      for (auto &s : falls) {
        float dx = s[2] - p.x, dz = s[3] - p.z, amount = expf(-hypotf(dx, dz) * .0034);
        if (amount > waterfall) {
          waterfall = amount;
          pan = sinf(atan2f(dx, -dz) - p.yaw);
        }
      }
      if (rolling > 0)
        coast.rate = .72 + rolling * .65;
      [air setVolume:volume * (.25 + rolling * .55 + .26 * high + .07 * (e.weather == 2)) fadeDuration:.64];
      [river setVolume:volume * .46 * water fadeDuration:.52];
      [roar setVolume:volume * 1.06 * waterfall fadeDuration:.56];
      roar.pan = pan * .8;
      if (delay < 0) {
        delay = 32 + arc4random_uniform(43);
        if (birds && high < .95 && e.weather != 2 && waterfall < .6) {
          heading = arc4random_uniform(628) * .01f;
          thrush.currentTime = arc4random_uniform(2) ? 0 : 4.02;
          thrush.volume = volume * (e.weather == 0 ? .13 : .069) * (1 - water * .64);
          [thrush play];
        }
      }
      if (!birds || e.weather == 2)
        [thrush stop];
      if (thrush.playing) {
        thrush.pan = .72f * sinf(heading - p.yaw);
        if (thrush.currentTime > 2.96 && thrush.currentTime < 4.)
          [thrush stop];
      }
    }
    int k = (int)p.steps;
    if (!p.cycling && k != lastStep && k > 0) {
      bool wet = p.wet > .34;
      AVAudioPlayer *clip = wet ? splash[k % 3] : step[k % 3];
      static constexpr float offsets[] = {.88, 2.2, 2.92, 3.53, 4.21, 4.91};
      clip.currentTime = wet ? hash(k, 11) * (clip.duration - 1) : offsets[k % 6];
      clip.rate = wet ? 1.27 : (e.weather == 2 ? .78 : .91) + hash(k, 3) * .13f;
      clip.pan = k % 2 ? .17 : -.17;
      clip.volume = volume * (wet ? .36 : (.135 + .055 * e.land.sample(p.x, p.z).path));
      [clip play];
      [clip setVolume:0 fadeDuration:.46];
    }
    lastStep = k;
  }
};
