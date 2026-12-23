#pragma once
#include "Ambience.hpp"
#include <set>
using Color = NSColor *;
inline Color ink(float rgb, int a = 100) {
  int c = rgb;
  return [NSColor colorWithSRGBRed:(c >> 16) / 255.
                             green:((c >> 8) & 255) / 255.
                              blue:(c & 255) / 255.
                             alpha:a * .01];
}
inline NSRect box(float x, float y, float w, float h) {
  return NSMakeRect(x, y, w, h);
}
inline void fill(NSRect r, Color c, float radius = 0, Color line = nil) {
  NSBezierPath *p = [NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius];
  [c setFill];
  [p fill];
  if (line) {
    [line setStroke];
    [p stroke];
  }
}
inline void label(NSString *msg, float x, float y, float w, float size, Color c, bool center = false,
                  bool serif = false, float spacing = 0) {
  NSFont *font = serif ? [NSFont fontWithName:@"Georgia" size:size]
                       : [NSFont systemFontOfSize:size weight:NSFontWeightMedium];
  auto style = [NSMutableParagraphStyle new];
  style.alignment = center ? NSTextAlignmentCenter : NSTextAlignmentLeft;
  style.lineBreakMode = NSLineBreakByTruncatingTail;
  [msg drawInRect:box(x, y, w, size * 1.62)
      withAttributes:@{
        NSFontAttributeName : font,
        NSForegroundColorAttributeName : c,
        NSParagraphStyleAttributeName : style,
        NSKernAttributeName : @(spacing)
      }];
}
inline void drawImage(NSImage *im, NSRect rect, CGFloat fraction = 1) {
  [im drawInRect:rect
            fromRect:NSZeroRect
           operation:NSCompositingOperationSourceOver
            fraction:fraction
      respectFlipped:YES
               hints:@{
                 NSImageHintInterpolation : @(NSImageInterpolationHigh)
               }];
}
inline void symbol(NSString *name, NSRect r) {
  NSImage *icon = [NSImage imageWithSystemSymbolName:name accessibilityDescription:name];
  auto cfg = [NSImageSymbolConfiguration configurationWithHierarchicalColor:NSColor.whiteColor];
  icon = [icon imageWithSymbolConfiguration:cfg];
  float scale = std::min(r.size.width / icon.size.width, r.size.height / icon.size.height);
  float w = icon.size.width * scale, h = icon.size.height * scale;
  drawImage(icon, box(NSMidX(r) - w / 2, NSMidY(r) - h / 2, w, h));
}
inline void playerPin(float x, float y, float a) {
  [NSGraphicsContext saveGraphicsState];
  auto t = [NSAffineTransform transform];
  [t translateXBy:x yBy:y];
  [t rotateByRadians:a];
  [t concat];
  auto path = [NSBezierPath bezierPath];
  [path moveToPoint:{0, -12}];
  [path lineToPoint:{8, 9}];
  [path lineToPoint:{0, 5}];
  [path lineToPoint:{-8, 9}];
  [path closePath];
  [ink(0xffd899) setFill];
  [path fill];
  [ink(0x092026) setStroke];
  path.lineWidth = 1.25;
  [path stroke];
  [NSGraphicsContext restoreGraphicsState];
}
enum Action {
  Map = 1,
  Camera,
  Lens,
  Climate,
  Sound,
  Panel,
  Close,
  Quality,
  Bird,
  More,
  Less,
  Teleport,
  Mark,
  Fullscreen,
  Guide,
  Recenter,
  Droplets,
  Cycle,
  Spot = 40
};
struct Hit {
  NSRect rect;
  int action;
};
struct UI {
  vector<Hit> hit;
  bool hidden = false, locked = false, hasGoal = false;
  int page = 0, selection = -1;
  V2 target{}, goal{};
  NSRect atlas;
  NSImage *relief = nil;
  NSString *note = nil;
  double intro = 8, toast = 0;
  float quality = 1;
  UI() {
    relief = [[NSImage alloc] initWithContentsOfFile:[NSBundle.mainBundle.resourcePath
                                                         stringByAppendingPathComponent:@"map/relief.webp"]];
  }
  void notice(NSString *s) {
    note = s;
    toast = 2.3;
  }
  void open(int mode) {
    page = mode;
    hidden = false;
    selection = hasGoal ? -2 : -1;
    if (hasGoal)
      target = goal;
  }
  void pill(float x, float y, float w, NSString *text, int action, bool gold = false) {
    NSRect r = box(x, y, w, 38);
    fill(r, gold ? ink(0xffdfa7) : ink(0x365155, 70), 19, gold ? nil : ink(0xffffff, 22));
    label(text, x, y + 10, w, 13, gold ? ink(0x122523) : ink(0xffffff), true);
    hit.push_back({r, action});
  }
  void control(float x, float y, NSString *icon, int action) {
    NSRect r = box(x, y, 40, 40);
    fill(r, ink(0x102326, 67), 20, ink(0xffffff, 29));
    symbol(icon, box(x + 10, y + 10, 20, 20));
    hit.push_back({r, action});
  }
  void mapView(Engine &e, float w, float h) {
    fill(box(0, 0, w, h), ink(0x081818, 92));
    float mw = std::min(w - 72, (h - 175) * 1.4f), mh = mw / 1.4f, left = (w - mw) / 2, top = (h - mh) * .47;
    atlas = box(left, top, mw, mh);
    label(@"VALE DE YOSEMITE", left, top - 45, mw - 48, 16, ink(0xffdc9f), false, false, 2);
    control(left + mw - 40, top - 58, @"xmark", Close);
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:atlas xRadius:15 yRadius:15] addClip];
    drawImage(relief, atlas);
    fill(atlas, ink(0x0e1f1c, 27));
    NSBezierPath *paths = [NSBezierPath bezierPath], *streams = [NSBezierPath bezierPath];
    auto &r = e.land.routes;
    for (size_t i = 0; i < r.size();) {
      auto b = r[i++] ? streams : paths;
      int n = r[i++];
      for (int j = 0; j < n; j++) {
        NSPoint p = {left + mw * r[i] / W, top + mh * r[i + 1] / D};
        i += 2;
        if (j == 0)
          [b moveToPoint:p];
        else
          [b lineToPoint:p];
      }
    }
    [ink(0xffe2a6, 52) setStroke];
    paths.lineWidth = .85;
    [paths stroke];
    [ink(0x92dcff, 71) setStroke];
    streams.lineWidth = 1.17;
    [streams stroke];
    for (int i = 0; i < stopCount; i++) {
      float x = left + mw * spots[i].x / W, y = top + mh * spots[i].z / D;
      float lx = x - 46, ly = y - 35;
      if (i == 0) {
        lx = x - 95;
        ly = y + 13;
      }
      if (i == 1) {
        lx = x - 93;
        ly = y - 42;
      }
      if (i == 2) {
        lx = x - 32;
        ly = y + 55;
      }
      if (i == 3) {
        lx = x - 85;
        ly = y - 47;
      }
      if (i == 4) {
        lx = x + 7;
        ly = y - 56;
      }
      if (i == 5) {
        lx = x + 41;
        ly = y + 32;
        y += 6;
      }
      if (i == 6) {
        lx = x - 42;
        ly = y + 34;
      }
      if (i == 7) {
        lx = x - 113;
        ly = y - 18;
      }
      if (i == 8) {
        lx = x + 29;
        ly = y - 20;
        y -= 6;
      }
      if (i == forestStop) {
        lx = x - 23;
        ly = y + 54;
        x += 7;
      }
      if (i >= 4 || i == 2) {
        NSBezierPath *leader = [NSBezierPath bezierPath];
        [leader moveToPoint:NSMakePoint(x, y)];
        [leader lineToPoint:NSMakePoint(lx + 49, ly + 12)];
        [ink(0xffdfa7, 75) setStroke];
        [leader stroke];
      }
      NSRect text = box(lx, ly, 98, 24);
      fill(box(x - 6, y - 6, 12, 12), ink(0xffffff), 6, ink(0x0a201f, 70));
      fill(text, selection == i ? ink(0xffe4a9) : ink(0x08191a, 91), 10);
      label(ns(spots[i].label), lx, ly + 5, 98, 11.4, selection == i ? ink(0x142a21) : ink(0xffffff), true);
      hit.push_back({text, Spot + i});
      hit.push_back({box(x - 10, y - 10, 20, 20), Spot + i});
    }
    if (selection != -1) {
      float x = left + mw * target.x / W, y = top + mh * target.y / D;
      fill(box(x - 13, y - 13, 26, 26), ink(0xffcc72, 25), 13, ink(0xffd580));
    }
    playerPin(left + mw * e.player.x / W, top + mh * e.player.z / D, e.player.yaw);
    [NSGraphicsContext restoreGraphicsState];
    float line = top + mh + 15;
    if (selection != -1) {
      NSString *text = [NSString stringWithFormat:@"%@  ·  %.0f m",
                                                  selection >= 0 ? ns(spots[selection].label) : @"Destino",
                                                  simd_distance(target, V2{e.player.x, e.player.z})];
      label(text, left, line + 9, mw - 249, 13, NSColor.whiteColor);
      pill(left + mw - 245, line, 132, selection == -2 ? @"Remover destino" : @"Marcar destino", Mark);
      pill(left + mw - 104, line, 104, @"Ir até lá", Teleport, true);
    } else
      label(@"Clique no mapa para escolher um destino ou use as teclas de 0 a 9.", left, line + 6, mw, 13,
            NSColor.whiteColor);
  }
  void settings(Engine &e, Ambience &a, float w, float h) {
    fill(box(0, 0, w, h), ink(0x081817, 66));
    float width = std::min(720.f, w - 48), height = std::min(490.f, h - 30);
    float x = (w - width) * .5, y = (h - height) * .5;
    fill(box(x, y, width, height), ink(0x102326, 98), 24, ink(0xf8fff6, 25));
    x += 32;
    y += 26;
    label(@"Yosemite", x, y, 300, 31, ink(0xffffff), false, true);
    control(x + width - 100, y, @"xmark", Close);
    label(@"EXPLORAÇÃO LIVRE", x, y + 46, 300, 10, ink(0xfedba5), false, false, 2);
    NSArray *keys = @[
      @"W A S D", @"Shift", @"Espaço", @"E", @"Mouse", @"B  /  Roda", @"O", @"M  /  0 a 9", @"C  /  H",
      @"T  /  F", @"L", @"G", @"I", @"Esc"
    ];
    NSArray *desc = @[
      @"Caminhar", @"Correr", @"Pular ou frear", @"Montar ou descer da bicicleta",
      @"Clique para olhar livremente", @"Binóculos e zoom até 16×", @"Acompanhar um animal",
      @"Mapa e viagem rápida", @"Fotografar e ocultar painel", @"Clima e tela cheia",
      @"Limpar gotas da lente", @"Mover ou parar o sol", @"Luz indireta", @"Soltar o mouse ou pausar"
    ];
    float row = (height - 179) / keys.count;
    for (NSUInteger i = 0; i < keys.count; i++) {
      label(keys[i], x, y + 86 + i * row, 88, 13, ink(0xffdfae));
      label(desc[i], x + 86, y + 86 + i * row, 212, 13, ink(0xf1f4ef));
    }
    float r = x + width - 316;
    label(@"Qualidade de renderização", r, y + 83, 240, 13, ink(0xdfede9));
    pill(r, y + 108, 239,
         e.quality > 1.3   ? @"Ultra  ·  150%"
         : e.quality > 1.1 ? @"Muito alta  ·  124%"
                           : @"Nativa  ·  100%",
         Quality);
    label(@"Volume do ambiente", r, y + 165, 239, 13, ink(0xdfede9));
    pill(r, y + 192, 48, @"−", Less);
    pill(r + 56, y + 192, 126,
         a.enabled ? [NSString stringWithFormat:@"Som   %.0f%%", a.volume * 100] : @"Desligado", Sound);
    pill(r + 191, y + 192, 48, @"+", More);
    pill(r, y + 246, 239, a.birds ? @"Som das aves   ·   Ocasional" : @"Som das aves   ·   Desligado", Bird);
    pill(r, y + 296, 239, e.drops.enabled ? @"Gotas na lente   ·   Sim" : @"Gotas na lente   ·   Não",
         Droplets);
    pill(r, y + 346, 239, @"Mapa e viagem rápida", Map);
    pill(x, y + height - 91, 161, @"Continuar", Close, true);
    label(@"Metal    /    Apple silicon", x + 184, y + height - 80, 256, 11, ink(0xb2c9c2));
  }
  void draw(Engine &e, Ambience &sound, float w, float h) {
    hit.clear();
    if (page == 1) {
      mapView(e, w, h);
      return;
    }
    if (page == 2) {
      settings(e, sound, w, h);
      return;
    }
    if (hidden)
      return;
    auto &p = e.player;
    auto &s = spots[p.nearest];
    auto gradient = [[NSGradient alloc] initWithStartingColor:ink(0x03101a, 59) endingColor:ink(0x061319, 0)];
    [gradient drawInRect:box(0, 0, w, 120) angle:90];
    [gradient drawInRect:box(0, h - 180, w, 180) angle:-90];
    float mid = w / 2;
    auto heading = fmodf(p.yaw / rad, 360);
    if (heading < 0)
      heading += 360;
    if (w > 1050 || locked) {
      for (int i = -8; i <= 8; i++) {
        int degree = 5 * int(roundf(heading / 5)) + 5 * i;
        float x = mid + 3.5 * (degree - heading);
        int alpha = std::max(0, int(100 - std::powf(fabsf(x - mid) / 155, 3) * 100));
        fill(box(x, 47, 1, degree % 15 == 0 ? 10 : 5), ink(0xf9fffb, alpha));
        if (degree % 45 == 0)
          label((@[ @"N", @"NE", @"L", @"SE", @"S", @"SO", @"O", @"NO" ])[((degree + 360) % 360) / 45],
                x - 17, 27, 34, 11, ink(0xffffff, alpha), true);
      }
      fill(box(mid - 2, 62, 4, 4), ink(0xffd39a), 2);
    }
    if (!locked) {
      control(w - 360, 25, @"bicycle", Cycle);
      control(w - 312, 25, @"map", Map);
      control(w - 264, 25, @"binoculars", Lens);
      control(w - 216, 25, @"camera", Camera);
      control(w - 168, 25, e.weather == 0 ? @"sun.max" : e.weather == 1 ? @"sunset" : @"snowflake", Climate);
      control(w - 120, 25, sound.enabled ? @"speaker.wave.2" : @"speaker.slash", Sound);
      control(w - 72, 25, @"slider.horizontal.3", Panel);
    }
    float x = 32, y = h - 125;
    if (!locked) {
      auto circle = box(x, y, 94, 94);
      [NSGraphicsContext saveGraphicsState];
      [[NSBezierPath bezierPathWithOvalInRect:circle] addClip];
      float scale = 94. / 1590;
      drawImage(relief, box(x + 47 - p.x * scale, y + 47 - p.z * scale, W * scale, D * scale), .94);
      [NSGraphicsContext restoreGraphicsState];
      [ink(0xffffff, 75) setStroke];
      [[NSBezierPath bezierPathWithOvalInRect:circle] stroke];
      label(@"N", x, y + 4, 94, 10, NSColor.whiteColor, true);
      playerPin(x + 47, y + 47, p.yaw);
      hit.push_back({circle, Map});
      x += 115;
    }
    if (!locked || intro > 0 || p.cycling) {
      label(p.range(p.nearest) < 900 ? ns(s.subtitle) : @"SIERRA NEVADA", x, y + 8, 320, 10, ink(0xffd9a4),
            false, false, 1.8);
      label(p.range(p.nearest) < 900 ? ns(s.label) : @"Yosemite", x, y + 26, 360, 29, NSColor.whiteColor,
            false, true);
      label(
          p.border ? @"Limite da área explorável"
          : p.cycling
              ? [NSString stringWithFormat:@"%.0f km/h    ·    %.0f m de bicicleta", p.speed * 3.6f, p.ridden]
              : [NSString stringWithFormat:@"%.0f m de altitude    ·    %.0f m a pé", p.y, p.dist - p.ridden],
          x, y + 68, 300, 12, ink(0xf1f5f4));
    }
    if (intro > 0 && w > 795) {
      label(p.cycling ? @"W   Pedalar      A/D   Virar      Espaço   Frear      R   Campainha"
            : locked  ? @"Shift   Correr      Espaço   Pular      Esc   Liberar o mouse"
                      : @"Clique para olhar em volta     ·     WASD para caminhar",
            w - 449, h - 77, 434, 13, ink(0xffffff), true);
      label(@"O   Observar fauna     E   Bicicleta     M   Mapa     T   Clima     H   Ocultar", w - 449,
            h - 52, 434, 12, ink(0xffffff, 85), true);
    }
    if (hasGoal) {
      V2 diff = goal - V2{p.x, p.z};
      float a = atan2f(diff.x, -diff.y) - p.yaw;
      label([NSString stringWithFormat:@"Destino  ·  %.0f m", simd_length(diff)], mid - 69, 78, 152, 12,
            ink(0xffffff), true);
      playerPin(mid - 62, 86, a);
    }
    if (toast > 0 && note) {
      fill(box(mid - 191, h - 186, 382, 40), ink(0x081517, 88), 20);
      label(note, mid - 190, h - 175, 380, 13, ink(0xffffff), true);
    }
  }
};
