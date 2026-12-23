#include "Interface.hpp"
#include "Film.hpp"
#include "Observation.hpp"
#include "Extremes.hpp"
#include "ForestWalk.hpp"

static bool testing = false;
static NSString *testDir = nil;
@class ParkView;
@interface Overlay : NSView
@property(nonatomic, weak) ParkView *park;
@end
@interface ParkView : MTKView <MTKViewDelegate, NSWindowDelegate> {
@public
  std::unique_ptr<Engine> engine;
  std::unique_ptr<Ambience> sound;
  UI ui;
  Overlay *hud;
  std::set<unsigned short> keys;
  double last, lastUI;
  bool running;
  bool taking;
  float lens;
  Observation watch;
}
- (void)unlock;
- (void)action:(int)id;
- (void)save;
@end
@implementation Overlay
- (BOOL)isFlipped {
  return YES;
}
- (NSView *)hitTest:(NSPoint)p {
  return nil;
}
- (void)drawRect:(NSRect)r {
  auto view = self.park;
  if (!view || !view->engine)
    return;
  view->ui.draw(*view->engine, *view->sound, self.bounds.size.width, self.bounds.size.height);
}
@end

@implementation ParkView
- (instancetype)initWithFrame:(NSRect)r device:(id<MTLDevice>)d {
  self = [super initWithFrame:r device:d];
  if (!self)
    return nil;
  self.colorPixelFormat = finalFormat;
  self.preferredFramesPerSecond = 75;
  self.autoResizeDrawable = YES;
  self.framebufferOnly = YES;
  self.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
  self.paused = YES;
  lens = 1;
  engine = std::make_unique<Engine>(d, NSBundle.mainBundle.resourcePath.UTF8String);
  sound = std::make_unique<Ambience>();
  if (!testing && [NSUserDefaults.standardUserDefaults objectForKey:@"park-scale"])
    engine->quality = clamp([NSUserDefaults.standardUserDefaults floatForKey:@"park-scale"], 1.f, 1.5f);
  if (!testing)
    engine->drops.enabled = ![NSUserDefaults.standardUserDefaults boolForKey:@"park-dry-lens"];
  hud = [[Overlay alloc] initWithFrame:self.bounds];
  hud.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
  hud.park = self;
  hud.wantsLayer = YES;
  [self addSubview:hud];
  self.delegate = self;
  self.paused = NO;
  return self;
}
- (BOOL)acceptsFirstResponder {
  return YES;
}
- (void)mtkView:(MTKView *)sender drawableSizeWillChange:(CGSize)size {
  [hud setNeedsDisplay:YES];
}
- (void)unlock {
  if (ui.locked) {
    CGAssociateMouseAndMouseCursorPosition(true);
    [NSCursor unhide];
    ui.locked = false;
  }
  keys.clear();
  engine->player.vx = engine->player.vz = 0;
  [hud setNeedsDisplay:YES];
}
- (void)lock {
  if (ui.locked || ui.page)
    return;
  if (CGAssociateMouseAndMouseCursorPosition(false) == kCGErrorSuccess) {
    [NSCursor hide];
    ui.locked = true;
    ui.intro = 4;
  } else
    ui.notice(@"Arraste o mouse para olhar em volta");
  [hud setNeedsDisplay:YES];
}
- (void)windowDidResignKey:(NSNotification *)note {
  [self unlock];
  [self stopAudio];
  self.paused = YES;
}
- (void)stopAudio {
  sound->pause();
}
- (void)windowDidBecomeKey:(NSNotification *)note {
  last = CACurrentMediaTime();
  self.paused = NO;
  [hud setNeedsDisplay:YES];
}
- (void)windowWillClose:(NSNotification *)note {
  [self unlock];
  sound->pause();
  self.paused = YES;
}
- (void)windowWillEnterFullScreen:(NSNotification *)n {
  [self unlock];
}
- (void)windowWillExitFullScreen:(NSNotification *)n {
  [self unlock];
}
- (void)save {
  NSString *folder = [NSHomeDirectory() stringByAppendingPathComponent:@"Pictures/Yosemite"];
  NSError *err = nil;
  if (![NSFileManager.defaultManager createDirectoryAtPath:folder
                               withIntermediateDirectories:YES
                                                attributes:nil
                                                     error:&err]) {
    ui.notice(@"Não foi possível criar a pasta de fotos");
    return;
  }
  NSDateFormatter *stamp = [NSDateFormatter new];
  stamp.dateFormat = @"yyyy-MM-dd HH.mm.ss.SSS";
  NSString *filename = [NSString stringWithFormat:@"%@ — %@.jpg", ns(spots[engine->player.nearest].label),
                                                  [stamp stringFromDate:NSDate.date]];
  try {
    float aspect = self.bounds.size.width / self.bounds.size.height;
    engine->capture([folder stringByAppendingPathComponent:filename], 3840, int(3840 / aspect));
    ui.notice(@"Foto salva em Imagens › Yosemite");
  } catch (...) {
    ui.notice(@"Não foi possível salvar a foto");
  }
}
- (void)action:(int)action {
  auto &e = *engine;
  auto &p = e.player;
  auto &a = *sound;
  running = true;
  if (action == Lens || action == Cycle || action == Teleport || action >= Spot)
    watch.stop();
  if (action >= Spot && action < Spot + stopCount) {
    int i = action - Spot;
    if (ui.page == 1) {
      ui.selection = i;
      ui.target = {spots[i].x, spots[i].z};
    } else {
      p.spawn(e.land, i);
      lens = 1;
      ui.page = 0;
      ui.intro = 4;
      ui.hasGoal = false;
    }
  } else
    switch (action) {
    case Cycle:
      p.mount();
      lens = 1;
      ui.intro = 6;
      ui.notice(p.cycling ? @"Bicicleta   ·   W pedala   ·   S ou espaço freia"
                          : @"A pé   ·   Vire com o mouse");
      break;
    case Map:
      [self unlock];
      ui.open(ui.page == 1 ? 0 : 1);
      break;
    case Panel:
      [self unlock];
      ui.open(ui.page == 2 ? 0 : 2);
      break;
    case Close:
      ui.page = 0;
      ui.intro = 3;
      break;
    case Sound:
      a.enabled = !a.enabled;
      if (a.enabled && a.volume < .01)
        a.volume = .5;
      ui.notice(a.enabled ? @"Som ativado" : @"Som desligado");
      break;
    case More:
    case Less:
      a.volume = clamp(a.volume + (action == More ? .1f : -.1f), 0.f, 1.f);
      a.enabled = a.volume > .01;
      break;
    case Droplets:
      e.drops.enabled = !e.drops.enabled;
      e.drops.clear();
      if (!testing)
        [NSUserDefaults.standardUserDefaults setBool:!e.drops.enabled forKey:@"park-dry-lens"];
      break;
    case Bird:
      a.birds = !a.birds;
      if (!a.birds)
        [a.thrush stop];
      break;
    case Lens:
      lens = lens > 1 ? 1 : 3.5;
      break;
    case Climate:
      e.climate();
      ui.notice((@[ @"Dia claro", @"Entardecer", @"Neve" ])[e.weather]);
      break;
    case Quality:
      e.quality = e.quality < 1.1 ? 1.24f : e.quality < 1.3 ? 1.5f : 1.f;
      break;
    case Camera:
      if (!ui.page)
        taking = true;
      break;
    case Fullscreen:
      [self.window toggleFullScreen:nil];
      break;
    case Teleport:
      if (ui.selection >= 0)
        p.spawn(e.land, ui.selection);
      else
        p.warp(e.land, ui.target.x, ui.target.y, p.yaw / rad, 6);
      lens = 1;
      ui.page = 0;
      ui.hasGoal = false;
      ui.intro = 5;
      break;
    case Mark:
      ui.hasGoal = ui.selection != -2;
      ui.goal = ui.target;
      ui.page = 0;
      break;
    case Guide:
      ui.hidden = !ui.hidden;
      break;
    }
  if (!testing) {
    if (action == Sound || action == More || action == Less || action == Bird)
      a.store();
    if (action == Quality)
      [NSUserDefaults.standardUserDefaults setFloat:e.quality forKey:@"park-scale"];
  }
  [hud setNeedsDisplay:YES];
}
- (void)mouseDown:(NSEvent *)ev {
  running = true;
  if (ui.locked)
    return;
  NSPoint p = [hud convertPoint:ev.locationInWindow fromView:nil];
  if (!ui.hidden) {
    for (auto hit : ui.hit)
      if (NSPointInRect(p, hit.rect)) {
        [self action:hit.action];
        return;
      }
    if (ui.page == 1 && NSPointInRect(p, ui.atlas)) {
      V2 safe = engine->land.safe((p.x - ui.atlas.origin.x) / ui.atlas.size.width * W,
                                  (p.y - ui.atlas.origin.y) / ui.atlas.size.height * D);
      ui.selection = -3;
      ui.target = safe;
      [hud setNeedsDisplay:YES];
      return;
    }
  }
  if (!ui.page)
    [self lock];
}
- (void)look:(NSEvent *)ev {
  auto &p = engine->player;
  if (ev.deltaX || ev.deltaY)
    watch.stop();
  p.yaw += ev.deltaX * .00235f / p.zoom;
  p.pitch = clamp(p.pitch - (float)ev.deltaY * .00235f / p.zoom, -1.48f, 1.48f);
}
- (void)mouseDragged:(NSEvent *)event {
  if (!ui.page)
    [self look:event];
}
- (void)mouseMoved:(NSEvent *)event {
  if (ui.locked)
    [self look:event];
}
- (void)rightMouseDown:(NSEvent *)event {
  if (!ui.page)
    [self action:Lens];
}
- (void)scrollWheel:(NSEvent *)event {
  if (ui.page)
    return;
  float scale = expf(event.scrollingDeltaY * (event.hasPreciseScrollingDeltas ? .007f : .085f));
  if (watch.active()) {
    float bias = watch.magnification;
    float base = lens / bias;
    watch.magnification = clamp(bias * scale, 1.f / base, Observation::maxZoom / base);
  } else {
    lens = clamp(lens * scale, 1.f, Observation::maxZoom);
  }
}
- (void)keyUp:(NSEvent *)event {
  keys.erase(event.keyCode);
}
- (void)keyDown:(NSEvent *)event {
  if (event.isARepeat)
    return;
  running = true;
  unsigned short k = event.keyCode;
  if (k == 53) {
    if (ui.locked)
      [self unlock];
    else if (ui.page)
      [self action:Close];
    else
      [self action:Panel];
    return;
  }
  if (k == 46) {
    [self action:Map];
    return;
  }
  if (k == 3) {
    [self action:Fullscreen];
    return;
  }
  static const int numbers[] = {18, 19, 20, 21, 23, 22, 26, 28, 25, 29};
  static_assert(sizeof(numbers) / sizeof(numbers[0]) == stopCount);
  for (int i = 0; i < stopCount; i++)
    if (numbers[i] == k) {
      [self action:Spot + i];
      if (ui.page == 1)
        [self action:Teleport];
      if ((event.modifierFlags & NSEventModifierFlagOption) && (i == 3 || i == forestStop)) {
        engine->player.canopy(engine->land, i == 3);
        lens = i == 3 ? 3.1f : 2.25f;
        ui.intro = 0;
        ui.notice(i == 3 ? @"Sob o carvalho   ·   Yosemite Creek" : @"Sob os pinheiros   ·   Tunnel View");
      }
      return;
    }
  if (ui.page) {
    if (k == 36 && ui.page == 1 && ui.selection != -1)
      [self action:Teleport];
    return;
  }
  keys.insert(k);
  if (watch.active() &&
      (k == 13 || k == 0 || k == 1 || k == 2 || k == 49 || (k >= 123 && k <= 126) || k == 116 || k == 121)) {
    watch.stop();
    lens = 1;
  }
  switch (k) {
  case 31:
    ui.notice(watch.toggle(*engine, lens));
    break;
  case 5:
    engine->toggleSun();
    ui.notice(engine->sunsetRun ? @"Passagem do tempo acelerada" : @"Sol em pausa");
    break;
  case 34:
    engine->bounce.enabled = !engine->bounce.enabled;
    engine->refresh = true;
    ui.notice(engine->bounce.enabled ? @"Luz indireta ligada" : @"Luz indireta desligada");
    break;
  case 37:
    engine->drops.clear();
    engine->drops.grace = 1.3f;
    break;
  case 15:
    if (engine->player.cycling)
      sound->ring();
    break;
  case 14:
    [self action:Cycle];
    break;
  case 49:
    engine->player.jump();
    break;
  case 11:
    [self action:Lens];
    break;
  case 8:
    [self action:Camera];
    break;
  case 17:
    [self action:Climate];
    break;
  case 9:
    [self action:Sound];
    break;
  case 4:
    [self action:Guide];
    break;
  case 44:
    [self action:Panel];
    break;
  }
}
- (void)drawInMTKView:(MTKView *)view {
  if (!engine)
    return;
  double now = CACurrentMediaTime();
  float dt = clamp(float(now - last), 0.f, .085f);
  last = now;
  auto &e = *engine;
  auto &p = e.player;
  if (!ui.page) {
    auto down = [&](int code) -> float { return keys.count(code) ? 1 : 0; };
    p.yaw += (down(124) - down(123)) * dt * 1.61f / p.zoom;
    p.pitch = clamp(p.pitch + dt * 1.32f * (down(116) - down(121)), -1.48f, 1.48f);
    watch.follow(e, lens, dt);
    p.zoom = lerp(p.zoom, lens, 1. - expf(-15 * dt));
    p.move(e.land, dt, down(13) + down(126) - down(1) - down(125), down(2) - down(0),
           NSEvent.modifierFlags & NSEventModifierFlagShift, down(49));
    e.advance(dt);
    ui.intro -= dt;
    ui.toast -= dt;
    if (ui.hasGoal && simd_distance(ui.goal, V2{p.x, p.z}) < 6) {
      ui.hasGoal = false;
      ui.notice(@"Você chegou ao destino");
    }
  }
  if (!testing && running && self.window.isKeyWindow)
    sound->update(e, dt, ui.page != 0);
  if (taking) {
    taking = false;
    [self save];
  }
  if (now - lastUI > .043) {
    [hud setNeedsDisplay:YES];
    lastUI = now;
  }
  id<CAMetalDrawable> drawable = view.currentDrawable;
  if (drawable)
    e.render(drawable.texture, drawable);
}
@end

@interface App : NSObject <NSApplicationDelegate>
@property(strong) NSWindow *window;
@property(strong) ParkView *park;
@end
@implementation App
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
  return YES;
}
- (void)applicationWillTerminate:(NSNotification *)note {
  [self.park unlock];
}
- (void)menuAction:(NSMenuItem *)item {
  [self.park action:(int)item.tag];
}
- (void)credits:(id)sender {
  [self.park unlock];
  [NSWorkspace.sharedWorkspace openURL:[NSBundle.mainBundle URLForResource:@"fontes" withExtension:@"txt"]];
}
- (void)applicationDidFinishLaunching:(NSNotification *)note {
  NSMenu *bar = [NSMenu new];
  NSMenu *menu = [[NSMenu alloc] initWithTitle:@"Yosemite"];
  NSMenuItem *heading = [bar addItemWithTitle:@"Yosemite" action:nil keyEquivalent:@""];
  heading.submenu = menu;
  [menu addItemWithTitle:@"Sobre Yosemite" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
  [menu addItemWithTitle:@"Fontes e licenças…" action:@selector(credits:) keyEquivalent:@""].target = self;
  [menu addItem:NSMenuItem.separatorItem];
  [menu addItemWithTitle:@"Ocultar Yosemite" action:@selector(hide:) keyEquivalent:@"h"];
  [menu addItemWithTitle:@"Sair do Yosemite" action:@selector(terminate:) keyEquivalent:@"q"];
  auto game = [[NSMenu alloc] initWithTitle:@"Explorar"];
  [bar addItemWithTitle:@"Explorar" action:nil keyEquivalent:@""].submenu = game;
  NSArray *items = @[
    @"Mapa", @"Ambiente", @"Binóculos", @"Tirar foto", @"Alternar som", @"Tela cheia", @"Controles e ajustes",
    @"Montar ou desmontar da bicicleta"
  ];
  int commands[] = {Map, Climate, Lens, Camera, Sound, Fullscreen, Panel, Cycle};
  for (int i = 0; i < int(items.count); i++) {
    auto item = [game addItemWithTitle:items[i] action:@selector(menuAction:) keyEquivalent:@""];
    item.tag = commands[i];
    item.target = self;
  }
  NSApp.mainMenu = bar;
  auto screen = NSScreen.mainScreen.visibleFrame;
  NSRect rect = NSMakeRect(0, 0, testing ? 1200 : std::min(1730., screen.size.width * .92),
                           testing ? 750 : std::min(990., screen.size.height * .90));
  self.window =
      [[NSWindow alloc] initWithContentRect:rect
                                  styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                            NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                    backing:NSBackingStoreBuffered
                                      defer:NO];
  self.window.title = @"Yosemite";
  self.window.releasedWhenClosed = NO;
  self.window.minSize = NSMakeSize(820, 565);
  self.window.acceptsMouseMovedEvents = YES;
  self.window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
  self.window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
  [self.window center];
  auto device = MTLCreateSystemDefaultDevice();
  try {
    if (!device)
      throw std::runtime_error("Metal indisponível");
    self.park = [[ParkView alloc] initWithFrame:rect device:device];
  } catch (const std::exception &e) {
    if (testing) {
      fprintf(stderr, "%s\n", e.what());
      exit(1);
    }
    NSAlert *alert = [NSAlert new];
    alert.messageText = @"Não foi possível abrir o mundo 3D";
    alert.informativeText = ns(e.what());
    [alert runModal];
    [NSApp terminate:nil];
    return;
  }
  self.window.contentView = self.park;
  self.window.delegate = self.park;
  [self.window makeFirstResponder:self.park];
  [self.window makeKeyAndOrderFront:nil];
  if (!testing)
    [NSApp activate];
  if (testing)
    [self performSelector:@selector(smoke) withObject:nil afterDelay:.8];
}
- (void)smoke {
  auto view = self.park;
  auto &e = *view->engine;
  if (!view.currentDrawable || !view->sound->thrush || !view->sound->river || !view->sound->air)
    exit(2);
  if (view->ui.hit.size() < 6)
    exit(8);
  if (!view->sound->spray || !view->sound->roar || !view->sound->bell || !view->sound->coast)
    exit(11);
  [view action:Bird];
  [view action:Bird];
  [view action:Droplets];
  if (e.drops.enabled)
    exit(18);
  [view action:Droplets];
  if (!e.drops.enabled)
    exit(19);
  [view action:Quality];
  if (e.quality < 1.4)
    exit(9);
  for (int action : {0, int(Map), int(Panel)}) {
    if (action)
      [view action:action];
    [view->hud displayIfNeeded];
    NSImage *image = [[NSImage alloc] initWithSize:view->hud.bounds.size];
    [image lockFocusFlipped:YES];
    view->ui.draw(e, *view->sound, view->hud.bounds.size.width, view->hud.bounds.size.height);
    [image unlockFocus];
    auto rep = [NSBitmapImageRep imageRepWithData:image.TIFFRepresentation];
    [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
        writeToFile:[testDir stringByAppendingPathComponent:[NSString stringWithFormat:@"hud%d.png", action]]
         atomically:YES];
  }
  [view action:Close];
  auto tap = [&](unsigned short code, NSString *key, NSEventModifierFlags modifiers = 0) {
    auto event = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                  location:NSZeroPoint
                             modifierFlags:modifiers
                                 timestamp:0
                              windowNumber:view.window.windowNumber
                                   context:nil
                                characters:key
               charactersIgnoringModifiers:key
                                 isARepeat:NO
                                   keyCode:code];
    [view keyDown:event];
    [view keyUp:event];
  };
  tap(21, @"4", NSEventModifierFlagOption);
  if (e.player.pitch < .8f || view->lens < 3.f || fabsf(e.player.x - 13946.3f) > .01f)
    exit(32);
  tap(29, @"0", NSEventModifierFlagOption);
  if (e.player.pitch < 1.f || view->lens < 2.f || fabsf(e.player.x - 6631.f) > .01f)
    exit(33);
  tap(29, @"0");
  tap(5, @"g");
  tap(34, @"i");
  if (e.player.nearest != forestStop || !e.sunsetRun || e.bounce.enabled)
    exit(20);
  tap(5, @"g");
  tap(34, @"i");
  if (e.sunsetRun || !e.bounce.enabled)
    exit(21);
  [view action:Spot + 2];
  tap(31, @"o");
  if (!view->watch.active())
    exit(22);
  tap(31, @"o");
  if (view->watch.active())
    exit(23);
  [view action:Spot + 7];
  [view action:Cycle];
  if (!e.player.cycling)
    exit(12);
  for (int i = 0; i < 360; i++) {
    e.scatter();
    e.player.move(e.land, 1.f / 60, 1, 0, false);
  }
  if (e.player.ridden < 25)
    exit(13);
  for (int i = 0; i < 90; i++)
    e.player.move(e.land, 1.f / 60, 0, 0, false, true);
  if (e.player.velocity > .03)
    exit(14);
  [view action:Cycle];
  [view action:Spot + 5];
  for (int i = 0; i < 720; i++) {
    e.scatter();
    float x = e.player.x + 2.f;
    float z = 10632.f - 17.f * smooth(18107, 18155, x);
    e.player.yaw = atan2f(2, e.player.z - z);
    e.player.move(e.land, 1.f / 60, 1, 0, true);
    if (e.player.x >= 18171)
      break;
  }
  printf("Mist Trail: %.1f m, %.1f m remaining\n", e.player.dist, e.player.range(8));
  if (e.player.range(8) > 3)
    exit(15);
  [view action:Spot + 4];
  [view action:Climate];
  [view action:Lens];
  if (e.player.nearest != 4 || e.weather != 1 || view->lens < 3)
    exit(3);
  e.capture([testDir stringByAppendingPathComponent:@"lake.jpg"], 1560, 920);
  printf("Window, HUD, audio, map and travel ready\n");
  [NSApp terminate:nil];
}
@end

int main(int argc, char **argv) {
  @autoreleasepool {
    if (argc == 3 && strcmp(argv[1], "--forest") == 0)
      return checkForest(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--extremes") == 0)
      return checkExtremes(argv[2]);
    if (argc == 2 && strcmp(argv[1], "--motion") == 0)
      return checkMotion();
    if (argc == 3 && strcmp(argv[1], "--motion-reel") == 0 && !isatty(fileno(stdout)))
      return film(false, nil, argv[2], false, false, true);
    if (argc == 3 && strcmp(argv[1], "--motion-board") == 0)
      return film(true, ns(argv[2]), nullptr, false, false, true);
    if (argc == 3 && strcmp(argv[1], "--sierra-reel") == 0 && !isatty(fileno(stdout)))
      return film(false, nil, argv[2], false, true);
    if (argc == 3 && strcmp(argv[1], "--sierra-board") == 0)
      return film(true, ns(argv[2]), nullptr, false, true);
    if (argc == 3 && strcmp(argv[1], "--living-reel") == 0 && !isatty(fileno(stdout)))
      return film(false, nil, argv[2], true);
    if (argc == 3 && strcmp(argv[1], "--living-board") == 0)
      return film(true, ns(argv[2]), nullptr, true);
    if (argc == 3 && strcmp(argv[1], "--weather-reel") == 0 && !isatty(fileno(stdout)))
      return film(false, nil, argv[2]);
    if (argc == 2 && strcmp(argv[1], "--film") == 0 && !isatty(fileno(stdout)))
      return film(false, nil);
    if (argc == 3 && strcmp(argv[1], "--storyboard") == 0)
      return film(true, ns(argv[2]));
    if (argc > 2 && strcmp(argv[1], "--test") == 0) {
      testing = true;
      testDir = ns(argv[2]);
    }
    if (argc == 3 && strcmp(argv[1], "--wildlife") == 0) {
      Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
      auto &p = e.player;
      auto save = [&](std::string file) {
        e.capture(ns(std::string(argv[2]) + "/" + file + ".jpg"), 1920, 1080);
      };
      Observation camera;
      float lens = 1;
      auto advance = [&](int count) {
        for (int j = 0; j < count; ++j) {
          e.advance(1. / 60);
          camera.follow(e, lens, 1.f / 60);
          p.zoom = lerp(p.zoom, lens, 1 - expf(-.25f));
        }
      };
      p.warp(e.land, 13974.3f, 8889, 345, 0);
      V3 muzzle = e.bear.focus(e.land) - p.eye();
      p.yaw = atan2f(muzzle.x, -muzzle.z);
      p.pitch = atan2f(muzzle.y, hypotf(muzzle.x, muzzle.z));
      p.zoom = 8.5f;
      p.focusAt(simd_length(muzzle));
      save("creek-bear");
      p.zoom = 16.f;
      p.yaw += .037f;
      p.pitch += .0085f;
      save("snout");
      for (auto b : {&e.bear, &e.cinnamon}) {
        V2 q = b->pos + Wildlife::direction(b->heading + (b->cinnamon ? .45f : .72f)) * 12.2f;
        V2 d = b->pos + Wildlife::direction(b->heading) * .794f * b->scale - q;
        p.warp(e.land, q.x, q.y, 0, 0);
        p.yaw = atan2f(d.x, -d.y);
        p.pitch = atan2f(e.land.y(b->pos.x, b->pos.y) + .771f * b->scale - p.eye().y, simd_length(d));
        p.zoom = 15.5f;
        p.focusAt(simd_length(d));
        save(b->cinnamon ? "cinnamon-close" : "black-bear");
      }
      for (int stop : {3, 1, forestStop, 5, 2})
        @autoreleasepool {
          p.spawn(e.land, stop);
          e.scatter();
          advance(12);
          NSString *notice = camera.toggle(e, lens);
          int target = camera.target;
          printf("%s: %s (subject %d)\n", spots[stop].label, notice.UTF8String, target);
          int expected = stop == 3 ? 5 : stop == 1 ? 6 : stop == 2 ? 0 : 7;
          if (target != expected)
            return 76;
          auto start = p.eye();
          advance(85);
          if (!camera.active() || p.zoom < 1.3f || simd_distance(p.eye(), start) > .001f)
            return 77;
          auto v = camera.get(e, target).point - p.eye();
          V3 view = {sinf(p.yaw) * cosf(p.pitch), sinf(p.pitch), -cosf(p.yaw) * cosf(p.pitch)};
          if (simd_dot(view, simd_normalize(v)) < .99f)
            return 78;
          save(stop == 3   ? "bear"
               : stop == 1 ? "cinnamon"
               : stop == 2 ? "stag"
               : stop == 5 ? "creek"
                           : "squirrel");
          if (!e.groom.hair.count || e.groom.roots.empty() || p.focus < .5f || p.aperture < .9f)
            return 86;
          auto tex = e.target(1920, 1080, finalFormat);
          double gpu = 0, startTime = CACurrentMediaTime();
          int frames = 20;
          for (int j = 0; j < frames; ++j)
            @autoreleasepool {
              advance(1);
              Command cmd = e.render(tex);
              [cmd waitUntilCompleted];
              if (cmd.error)
                fail(cmd.error.localizedDescription);
              gpu += cmd.GPUEndTime - cmd.GPUStartTime;
            }
          printf("  %d hair clusters, tracking GPU %.2f ms, loop %.2f ms (1920x1080)\n", e.groom.hair.count,
                 gpu * 1000 / frames, (CACurrentMediaTime() - startTime) * 1000 / frames);
          camera.toggle(e, lens);
          if (camera.active() || lens != 1.f)
            return 79;
          advance(20);
          if (p.aperture > 0)
            return 87;
        }
      p.spawn(e.land, 6);
      camera.toggle(e, lens);
      if (camera.active())
        return 80;
      p.warp(e.land, 13945.46, 8875.11, 215, 29);
      save("oak");
      p.warp(e.land, 17707.84, 8341.12, 215, 29);
      save("leaves");
      e.climate();
      e.climate();
      save("snow-oak");
      e.climate();
      p.warp(e.land, 10555, 10934.65, 322, -28);
      save("lupine");
      p.spawn(e.land, 2);
      e.time = 7.;
      auto d = Wildlife::flight(e.land, 0, e.time, e.fauna.climb) - p.eye();
      p.yaw = atan2f(d.x, -d.z);
      p.pitch = atan2f(d.y, hypotf(d.x, d.z));
      p.zoom = 8;
      p.focusAt(simd_length(d));
      save("raven");
      p.spawn(e.land, 1);
      e.refresh = true;
      e.daylight = 1.105f;
      save("merced");
      for (auto &animal : e.squirrels.animals) {
        auto point = Squirrels::home(e.land, animal);
        p.warp(e.land, point.x + 1.4f, point.z, 0, 0);
        advance(185);
        if (animal.action != Squirrels::Watching)
          return 81;
        if (animal.forest()) {
          V3 refuge = e.squirrels.focus(e.land, p);
          if (refuge.y < e.land.y(refuge.x, refuge.z) + 1.7f)
            return 82;
          p.spawn(e.land, forestStop);
          camera.toggle(e, lens);
          advance(64);
          if (camera.target != 7)
            return 83;
          save("climb");
          camera.toggle(e, lens);
        }
        p.spawn(e.land, animal.stop);
        advance(555);
        if (animal.action != Squirrels::Feeding || animal.phase != 0.f)
          return 84;
      }
      for (auto bear : {&e.bear, &e.cinnamon}) {
        auto origin = bear->pos;
        p.warp(e.land, origin.x + 5, origin.y, 0, 0);
        advance(145);
        if (bear->flee <= 0 || bear->alert < .8f || !(simd_distance(origin, bear->pos) > .1f))
          return 85;
      }
      printf("Five encounters, binoculars, escape, climb, return, foliage and snow OK\n");
      return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--sierra") == 0) {
      Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
      auto &p = e.player;
      auto save = [&](std::string file) {
        return e.capture(ns(std::string(argv[2]) + "/" + file + ".jpg"), 1920, 1080);
      };
      p.spawn(e.land, 2);
      p.pitch = -14 * rad;
      save("flowers");
      if (!e.flora.models[Flora::Lupine].instances.count || !e.flora.models[Flora::MulesEars].instances.count)
        return 71;
      p.spawn(e.land, 4);
      p.pitch = -13 * rad;
      save("shore");
      if (!e.flora.models[Flora::Sedge].instances.count)
        return 72;
      p.spawn(e.land, 0);
      e.climate();
      e.toggleSun();
      auto advance = [&](int n) {
        while (n-- > 0)
          e.advance(1. / 60);
      };
      advance(480);
      save("last-sun");
      p.spawn(e.land, 6);
      auto first = save("glow");
      advance(16 * 60);
      auto last = save("blue-hour");
      double darkening = 0;
      // Exclude the horizon and foreground and sample the Half Dome massif.
      for (int y = 450; y < 760; y++)
        for (int x = 900; x < 1600; x++)
          darkening += int(first[4 * (1920 * y + x) + 2]) - int(last[4 * (1920 * y + x) + 2]);
      darkening /= 310 * 700;
      if (darkening < 12 || fabsf(e.sunset() - Engine::twilightEnd) > .001f)
        return 73;
      advance(90);
      if (e.sunset() >= Engine::twilightEnd)
        return 74;
      e.toggleSun();
      p.spawn(e.land, 7);
      save("lanterns");
      printf("Late light over Half Dome: mean red channel fell %.1f/255; sunset reverses at 92 s\n",
             darkening);
      // At a fixed viewpoint only step the clock by a single 30 Hz frame.
      // Count discontinuities, excluding the grass near the visitor.
      p.spawn(e.land, 6);
      auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:finalFormat
                                                                     width:1280
                                                                    height:720
                                                                 mipmapped:NO];
      desc.usage = MTLTextureUsageRenderTarget;
      desc.storageMode = MTLStorageModeShared;
      auto result = [e.gpu newTextureWithDescriptor:desc];
      vector<uint8_t> prev(1280 * 720 * 4), next(prev.size());
      float worst = 0;
      double gpu = 0;
      for (int i = 0; i <= 120; i++)
        @autoreleasepool {
          e.daylight = 1.074f + i / (30.f * 68.f);
          e.refresh = true;
          auto cmd = e.render(result);
          [cmd waitUntilCompleted];
          if (cmd.error)
            fail(cmd.error.localizedDescription);
          [result getBytes:next.data()
               bytesPerRow:1280 * 4
                fromRegion:MTLRegionMake2D(0, 0, 1280, 720)
               mipmapLevel:0];
          if (i) {
            int n = 0;
            for (int k = 1280 * 190; k < 1280 * 570; k++)
              n += abs(int(next[4 * k + 2]) - int(prev[4 * k + 2])) > 40;
            worst = std::max(worst, n * 100.f / (1280 * 380));
            gpu += cmd.GPUEndTime - cmd.GPUStartTime;
          }
          prev.swap(next);
        }
      printf("120 moving-sun intervals over Glacier Point, 1280x720, %.2f ms GPU, peak %.4f%% changing "
             ">40/255 in red\n",
             gpu * 1000 / 120, worst);
      return worst > .75f ? 75 : 0;
    }
    if (argc == 3 && strcmp(argv[1], "--living") == 0) {
      Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
      auto &p = e.player;
      auto save = [&](std::string name) {
        return e.capture(ns(std::string(argv[2]) + "/" + name + ".jpg"), 1920, 1080);
      };
      auto advance = [&](int n) {
        while (n-- > 0)
          e.advance(1. / 60);
      };
      auto compare = [&](std::string name) {
        e.refresh = true;
        auto on = save(name);
        e.bounce.enabled = false;
        e.refresh = true;
        auto off = save(name + "-off");
        e.bounce.enabled = true;
        e.refresh = true;
        double delta = 0;
        for (size_t i = 0; i < on.size(); ++i)
          delta += abs(int(on[i]) - int(off[i]));
        delta /= on.size() * .75;
        printf("%s · mean absolute indirect light change %.3f/255\n", name.c_str(), delta);
        return delta > .08 && delta < 45;
      };
      p.spawn(e.land, forestStop);
      if (!compare("forest") || !e.scans.models[2].instances.count)
        return 61;
      p.warp(e.land, 6629.2f, 11899, 232, -17);
      save("timber");
      p.warp(e.land, 18172, 10615, 121, -5);
      save("scanned-boulders");
      if (!e.scans.models[0].instances.count || !e.scans.models[1].instances.count)
        return 62;
      p.warp(e.land, 15721, 9474, 47, 3);
      save("noon");
      e.toggleSun();
      advance(60 * 34);
      if (fabsf(e.sunset() - .5f) > .001f)
        return 63;
      e.toggleSun();
      float paused = e.sunset();
      advance(60);
      if (e.sunset() != paused)
        return 64;
      save("golden");
      e.toggleSun();
      advance(60 * 34);
      e.toggleSun();
      if (e.sunset() < .999f || !compare("dusk"))
        return 65;
      e.climate();
      e.climate();
      e.climate();
      if (e.sunset() != 0 || e.sunsetRun)
        return 66;
      p.spawn(e.land, 2);
      e.scatter();
      advance(120);
      save("herd");
      auto &buck = e.fauna.herd[0];
      if (buck.alert < .5f || buck.flee > 0)
        return 67;
      p.warp(e.land, 10552, 10931, 0, -6);
      p.zoom = 2.25f;
      save("portrait");
      V3 head = V3{10552.79f, e.land.y(buck.pos.x, buck.pos.y) + 1.41f, 10925.85f} - p.eye();
      p.yaw = atan2f(head.x, -head.z);
      p.pitch = atan2f(head.y, hypotf(head.x, head.z));
      p.zoom = 5.15f;
      p.focusAt(simd_length(head));
      save("buck");
      p.spawn(e.land, 2);
      p.mount();
      advance(90);
      save("escape");
      float distance = simd_length(buck.pos - buck.home);
      if (buck.flee <= 0 || distance < 1 || e.fauna.climb < .1f)
        return 68;
      // Once danger subsides they can settle again without hitting a tree,
      // stepping into deep water or leaving the meadow.
      p.mount();
      p.warp(e.land, 10556, 10969, 344, 3);
      e.scatter();
      for (int tick = 0; tick < 1500; tick++) {
        e.advance(1. / 60);
        for (auto &deer : e.fauna.herd)
          if (!e.fauna.clear(e.land, deer.pos))
            return 69;
      }
      if (buck.flee > 0 || e.fauna.climb > .1f)
        return 70;
      printf("Herd alert on foot, in flight on bike, buck moved %.2f m\n", distance);
      return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--elements") == 0) {
      Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
      auto &p = e.player;
      auto save = [&](std::string s) { e.capture(ns(std::string(argv[2]) + "/" + s + ".jpg"), 1920, 1080); };
      auto advance = [&](int n) {
        for (int i = 0; i < n; ++i)
          e.advance(1. / 60);
      };
      p.spawn(e.land, 5);
      if (e.conditions().spray > .001)
        return 50;
      advance(120);
      if (e.drops.sequence)
        return 51;
      save("approach");
      p.warp(e.land, 18133, 10632 - 17 * smooth(18107, 18155, 18133), 84, 9);
      save("steps");
      p.spawn(e.land, 8);
      auto near = e.conditions();
      if (near.spray < .15 || near.facing < .72)
        return 52;
      advance(210);
      if (!e.drops.sequence)
        return 53;
      save("spray");
      unsigned count = e.drops.sequence;
      auto front = e.conditions();
      p.yaw += M_PI;
      auto back = e.conditions();
      if (back.facing > front.facing * .18 || fabsf(back.spray - front.spray) > .001)
        return 54;
      p.yaw -= M_PI;
      e.drops.clear();
      save("wiped");
      e.drops.enabled = false;
      advance(120);
      if (count != e.drops.sequence)
        return 55;
      p.pitch = -.235f;
      p.yaw = 2.16f;
      save("granite");
      fprintf(stderr, "Spray %.3f facing %.3f -> %.3f, %u impacts in 3.5 s\n", front.spray, front.facing,
              back.facing, count);
      e.drops.enabled = true;
      p.spawn(e.land, 2);
      p.pitch = -.14f;
      float high = 0, low = 1;
      for (int j = 0; j < 720; ++j) {
        e.advance(1. / 60);
        auto a = e.conditions();
        high = std::max(high, a.gust);
        low = std::min(low, a.gust);
        if (j % 180 == 0)
          save("grass" + std::to_string(j / 180));
      }
      fprintf(stderr, "Meadow gust range %.3f to %.3f\n", low, high);
      if (high - low < .52)
        return 56;
      p.pitch = -.75f;
      save("meadow");
      p.warp(e.land, 6631, 11898, 231, 18);
      save("canopy");
      advance(88);
      save("canopy2");
      p.spawn(e.land, 4);
      for (int i = 0; i < 600; i++) {
        e.scatter();
        p.move(e.land, 1.f / 60, 1, 0, false);
        e.advance(1. / 60);
        if (p.immersed && p.depth > .18f)
          break;
      }
      fprintf(stderr, "At the water x %.2f z %.2f depth %.2f, %u contacts\n", p.x, p.z, p.depth,
              p.contactIndex);
      if (!p.immersed || !p.contactIndex)
        return 57;
      p.pitch = -1.37;
      for (int i = 0; i < 30; i++) {
        p.move(e.land, 1.f / 60, 0, 0, false);
        e.advance(1. / 60);
      }
      save("ripples");
      p.spawn(e.land, 7);
      if (p.contactIndex)
        return 58;
      advance(90);
      save("village");
      p.warp(e.land, 15780, 9472, 47, 2);
      save("tents");
      e.weather = 2;
      e.refresh = true;
      p.spawn(e.land, 7);
      p.yaw = rad * 90.f;
      for (int i = 0; i < 232; i++) {
        e.scatter();
        p.move(e.land, 1.f / 60, 1, 0, false);
        e.advance(1. / 60);
      }
      p.yaw = -90 * rad;
      p.pitch = -.9f;
      save("footprints");
      p.pitch = .03f;
      save("snow");
      e.weather = 0;
      e.refresh = true;
      p.warp(e.land, 6631, 11898, 218, 24);
      save("sun");
      p.warp(e.land, 15605, 9474, 265, 6);
      e.weather = 1;
      e.refresh = true;
      save("rays");
      return 0;
    }
    if (argc == 2 && strcmp(argv[1], "--continuity") == 0) {
      // Cross a cell boundary by two millimetres with wind and animation frozen.
      // A large change flags a whole object swapping mesh, orientation or shading.
      Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
      const int w = 1280, h = 720;
      auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:finalFormat
                                                                     width:w
                                                                    height:h
                                                                 mipmapped:NO];
      desc.storageMode = MTLStorageModeShared;
      desc.usage = MTLTextureUsageRenderTarget;
      auto out = [e.gpu newTextureWithDescriptor:desc];
      vector<uint8_t> a(w * h * 4), b(w * h * 4);
      float worst = 0, fixed = 0;
      for (int i = 0; i < 16; i++)
        @autoreleasepool {
          float x = i < 8 ? 6605 + 10 * i : 15695 + (i - 8) * 10;
          float z = i < 8 ? 11898 : 9473;
          if (i >= 12) {
            auto &s = spots[i < 14 ? 2 : 8];
            x = floorf(s.x / 10) * 10 + 5 + (i % 2 == 0 ? 0 : -10);
            z = s.z;
          }
          e.player.warp(e.land, x, z,
                        i < 8    ? 55 + i * 9
                        : i < 12 ? 90
                        : i < 14 ? 332
                                 : 110,
                        i % 2 ? -20 : -5);
          auto sample = [&](float offset, vector<uint8_t> &pixels, bool hold = false) {
            e.player.x = x + offset;
            e.scatter();
            if (hold)
              e.player.x = x;
            auto cmd = e.render(out, nil, false);
            [cmd waitUntilCompleted];
            if (cmd.error)
              fail(cmd.error.localizedDescription);
            [out getBytes:pixels.data()
                bytesPerRow:w * 4
                 fromRegion:MTLRegionMake2D(0, 0, w, h)
                mipmapLevel:0];
          };
          sample(-.001f, a);
          int center = e.lastX;
          sample(.001f, b);
          if (center == e.lastX)
            return 42;
          auto difference = [&]() {
            int changed = 0;
            for (int k = 0; k < w * h; k++)
              if (abs(int(a[4 * k + 1]) - int(b[4 * k + 1])) > 40)
                changed++;
            return 100.f * changed / (w * h);
          };
          worst = std::max(worst, difference());
          // Keep camera, light, and time identical across the two cell populations.
          sample(.001f, b, true);
          sample(-.001f, a, true);
          fixed = std::max(fixed, difference());
        }
      printf("16 cell crossings, max %.3f%% at 2 mm, %.3f%% fixed eye (green change >40/255)\n", worst,
             fixed);
      return worst > 2.f || fixed > .5f ? 43 : 0;
    }
    if (argc == 2 && (!strcmp(argv[1], "--benchmark") || !strcmp(argv[1], "--benchmark-ultra"))) {
      Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
      if (!strcmp(argv[1], "--benchmark-ultra"))
        e.quality = 1.5f;
      for (int i : {0, 1, 2, 4, 6, 8, 3, forestStop}) {
        bool crown = i == 3 || i == forestStop;
        if (crown) {
          e.player.canopy(e.land, i == 3);
          e.player.zoom = i == 3 ? 3.1f : 2.25f;
        } else
          e.player.spawn(e.land, i);
        Texture color = e.target(2560, 1080, finalFormat);
        double gpu = 0, total = 0;
        int n = 0;
        for (int j = 0; j < 126; j++)
          @autoreleasepool {
            double start = CACurrentMediaTime();
            e.advance(1. / 60);
            if (!crown)
              e.player.move(e.land, 1.f / 60, 1, 0, true);
            Command cmd = e.render(color);
            [cmd waitUntilCompleted];
            if (cmd.error) {
              NSLog(@"%@", cmd.error);
              return 7;
            }
            if (j > 5) {
              gpu += cmd.GPUEndTime - cmd.GPUStartTime;
              total += CACurrentMediaTime() - start;
              n++;
            }
          }
        printf("%s  GPU %.2f ms, loop %.2f ms (offscreen)\n",
               crown ? (i == 3 ? "Oak canopy" : "Pine canopy") : spots[i].label, gpu * 1000 / n,
               total * 1000 / n);
      }
      return 0;
    }
    if (argc > 2 && strcmp(argv[1], "--render") == 0) {
      Engine e(MTLCreateSystemDefaultDevice(), NSBundle.mainBundle.resourcePath.UTF8String);
      std::string dest = argv[2];
      for (int i = 0; i < stopCount; i++)
        @autoreleasepool {
          e.player.spawn(e.land, i);
          e.capture(ns(dest + "/place" + std::to_string(i) + ".jpg"), 1920, 1080);
        }
      e.player.warp(e.land, 15628, 9473, 90, -9);
      e.capture(ns(dest + "/road.jpg"), 1600, 900);
      e.player.spawn(e.land, 7);
      e.player.mount();
      e.player.pitch = -.11;
      e.capture(ns(dest + "/bike.jpg"), 1920, 1080);
      e.weather = 1;
      e.refresh = true;
      e.player.yaw = 56 * rad;
      e.capture(ns(dest + "/camp.jpg"), 1920, 1080);
      e.weather = 2;
      e.refresh = true;
      e.player.spawn(e.land, 6);
      e.capture(ns(dest + "/winter.jpg"), 1520, 900);
      e.weather = 1;
      e.refresh = true;
      e.capture(ns(dest + "/evening.jpg"), 1520, 900);
      e.weather = 0;
      e.refresh = true;
      e.player.spawn(e.land, 0);
      e.player.jump();
      for (int i = 0; i < 1200; i++) {
        e.scatter();
        e.player.move(e.land, 1.f / 60, 1, 0, true);
        e.advance(1. / 60);
        if (i == 10 && e.player.grounded)
          return 5;
      }
      printf("Free movement %.2fm\n", e.player.dist);
      if (e.player.dist < 60)
        return 6;
      e.capture(ns(dest + "/woods.jpg"), 1560, 900);
      e.player.pitch = -.54;
      e.capture(ns(dest + "/ground.jpg"), 1600, 900);
      return 0;
    }
    auto app = [NSApplication sharedApplication];
    App *delegate = [App new];
    app.delegate = delegate;
    [app setActivationPolicy:testing ? NSApplicationActivationPolicyAccessory
                                     : NSApplicationActivationPolicyRegular];
    [app run];
    return 0;
  }
}
