#pragma once
#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>
#import <ImageIO/ImageIO.h>
#include "Details.hpp"
#include "Elements.hpp"
#include "Canopy.hpp"
#include <map>
#include <memory>

using Texture = id<MTLTexture>;
using Buffer = id<MTLBuffer>;
using Pipeline = id<MTLRenderPipelineState>;
using Encoder = id<MTLRenderCommandEncoder>;
using Command = id<MTLCommandBuffer>;
using Depth = id<MTLDepthStencilState>;
constexpr auto hdr = MTLPixelFormatRGBA16Float;
constexpr auto finalFormat = MTLPixelFormatBGRA8Unorm_sRGB;
constexpr auto zformat = MTLPixelFormatDepth32Float;
struct Frame {
  V4 eye, forward, right, up, light, haze, sun, photo, exposure, params, shadowX, shadowY, shadowZ, anchor,
      flow, phase, pool, visitor, field, solar, subject, optics, coat;
  std::array<V4, 12> contacts, prints;
};
inline NSString *ns(const std::string &s) {
  return [NSString stringWithUTF8String:s.c_str()];
}
inline void fail(NSString *error) {
  throw std::runtime_error(error.UTF8String);
}
struct Bitmap {
  size_t w, h;
  vector<uint8_t> pixels;
  Bitmap(const std::string &path) {
    auto src = CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:ns(path)], nil);
    if (!src)
      throw std::runtime_error(path);
    CGImageRef im = CGImageSourceCreateImageAtIndex(src, 0, nil);
    CFRelease(src);
    if (!im)
      throw std::runtime_error(path);
    w = CGImageGetWidth(im);
    h = CGImageGetHeight(im);
    pixels.resize(w * h * 4);
    auto space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto ctx = CGBitmapContextCreate(pixels.data(), w, h, 8, w * 4, space,
                                     (CGBitmapInfo)kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), im);
    CGContextRelease(ctx);
    CGColorSpaceRelease(space);
    CGImageRelease(im);
  }
};
struct Batch {
  Buffer buf = nil;
  int count = 0;
};
#include "Bounce.hpp"
#include "Range.hpp"
#include "Scans.hpp"
#include "Flora.hpp"
#include "Wildlife.hpp"
#include "Bear.hpp"
#include "Squirrels.hpp"
#include "Groom.hpp"
struct Engine {
  Bounce bounce;
  RangeLight mountains;
  Wildlife fauna;
  Bear bear;
  Bear cinnamon{true};
  Squirrels squirrels;
  Batch animals;
  Groom groom;
  Scans scans;
  Flora flora;
  // 0...1 is the original 68-second afternoon. Continue for 24 seconds
  // through the last direct light on the high ridges into civil twilight.
  static constexpr float twilightEnd = 92.f / 68.f;
  float daylight = 0;
  bool sunsetRun = false;
  float sunDirection = 1;
  float sunset() const { return weather == 1 ? 1.f : weather == 2 ? 0.f : daylight; }
  void toggleSun() {
    if (!sunsetRun) {
      daylight = sunset();
      if (daylight >= twilightEnd)
        sunDirection = -1;
      else if (daylight < .001f)
        sunDirection = 1;
      weather = 0;
    }
    sunsetRun = !sunsetRun;
    refresh = true;
  }
  void climate() {
    weather = (weather + 1) % 3;
    sunsetRun = false;
    daylight = 0;
    sunDirection = 1;
    refresh = true;
  }
  std::string dir;
  Land land;
  Walker player;
  id<MTLDevice> gpu;
  id<MTLCommandQueue> queue;
  id<MTLLibrary> lib;
  Pipeline terrain, plant, shadePlant, sky, water, stream, post;
  Depth less, greater, readZ, always;
  Texture tex[32] = {}, skies[3] = {}, photos[7] = {}, reflectionZ = nil;
  Buffer grid = nil, indices = nil, forest = nil, cascades = nil;
  int ixCount = 0, waterCount = 0, dropCount = 0;
  Pipeline animalSurface, animalShadow;
  Pipeline detail, detailShadow, mist, spray, lens, shaft, flakes;
  Texture rays = nil, shade = nil;
  Pipeline horizons;
  LensWater drops;
  SaplingContact saplings;
  bool bentSaplings = false;
  double shadowTime = -1;
  double bounceTime = -1;
  Air conditions() const { return Air(land, player, time, weather); }
  void advance(double dt) {
    time += dt;
    saplings.advance((const Instance *)local[9].buf.contents, local[9].count, player, dt);
    fauna.advance(land, player, dt);
    bear.advance(land, player, dt);
    cinnamon.advance(land, player, dt);
    squirrels.advance(land, player, dt);
    if (sunsetRun) {
      daylight = clamp(daylight + float(dt) * sunDirection / 68.f, 0.f, twilightEnd);
      if (daylight >= twilightEnd || daylight <= 0.f)
        sunDirection = -sunDirection;
    }
    if (weather != 2)
      for (auto &mark : player.prints)
        mark.w = 0;
    drops.step(dt, conditions(), player);
  }
  Batch village, bike, steps;
  vector<Stone> outcrops;
  struct Crown {
    Buffer mesh = nil, indices = nil, target = nil;
    int counts[CrownDetail::levels]{}, start[CrownDetail::levels]{};
    float radius = 0, low = 1, high = 0;
    // A cylinder includes the outermost shoot, even above or behind
    // the lens. Account for the maximum gust deflection on each side.
    bool visible(const Instance &tree, const Frame &f) const {
      const float h = tree.pos.w, width = .79f + .46f * (tree.info.y - floorf(tree.info.y));
      const float r = 1.f + h * (width * radius + .083f);
      const float half = h * (high - low) * .5f + .065f * h;
      V3 v = tree.pos.xyz + V3{0, h * (high + low) * .5f, 0} - f.eye.xyz;
      auto outside = [&](V3 axis) {
        return simd_dot(v, axis) < -r * hypotf(axis.x, axis.z) - half * fabsf(axis.y);
      };
      V3 x = f.right.xyz * f.right.w, y = f.up.xyz * f.up.w;
      return !(outside(f.forward.xyz + x) || outside(f.forward.xyz - x) || outside(f.forward.xyz + y) ||
               outside(f.forward.xyz - y));
    }
  };
  std::array<Crown, PineMesh::variants> pines;
  Texture leafAtlas = nil;
  Batch local[12], model[4];
  Buffer modelIndices[4]{};
  int lastX = -999, lastZ = -999, weather = 0;
  bool lastSnow = false;
  double time = 0;
  float quality = 1.24f;
  V3 lightCenter{};
  bool refresh = true;
  vector<Cell> visible;
  Engine(id<MTLDevice> device, const std::string &resources) : dir(resources), land(resources), gpu(device) {
    queue = [gpu newCommandQueue];
    NSError *e = nil;
    auto text =
        [NSString stringWithContentsOfFile:ns(dir + "/Park.metal") encoding:NSUTF8StringEncoding error:&e];
    if (!text)
      fail(e.localizedDescription);
    lib = [gpu newLibraryWithSource:text options:nil error:&e];
    if (!lib)
      fail(e.localizedDescription);
    bounce.load(gpu, lib);
    mountains.load(gpu, lib);
    terrain = pipeline(@"landVertex", @"landFragment");
    sky = pipeline(@"fullscreen", @"skyFragment");
    plant = pipeline(@"foliageVertex", @"foliageFragment");
    shadePlant = pipeline(@"foliageVertex", @"shadowFragment", MTLPixelFormatInvalid);
    water = pipeline(@"landVertex", @"waterFragment", hdr, true);
    stream = pipeline(@"streamVertex", @"streamFragment", hdr, true);
    shaft = pipeline(@"fullscreen", @"shaftFragment", hdr, false, false);
    horizons = pipeline(@"fullscreen", @"horizonFragment", MTLPixelFormatRG16Float, false, false);
    flakes = pipeline(@"snowVertex", @"snowFragment", hdr, true);
    spray = pipeline(@"sprayVertex", @"sprayFragment", hdr, true);
    lens = pipeline(@"beadVertex", @"beadFragment", finalFormat, true);
    post = pipeline(@"fullscreen", @"finish", finalFormat);
    less = depth(MTLCompareFunctionLess, true);
    greater = depth(MTLCompareFunctionGreater, true);
    readZ = depth(MTLCompareFunctionGreaterEqual, false);
    always = depth(MTLCompareFunctionAlways, false);
    tex[0] = data(NX, NZ, MTLPixelFormatR16Unorm, land.heights.data(), 2);
    tex[1] = data(NX, NZ, MTLPixelFormatRG8Unorm, land.lines.data(), 2);
    tex[15] = data(1301, 7, MTLPixelFormatRGBA32Float,
                   loadData<V4>(dir + "/Land/calibration.bin", 1301 * 7).data(), 16);
    {
      Bitmap image(dir + "/map/valley.webp");
      tex[2] = upload(image, false);
      land.plant(image.pixels.data(), image.w, image.h);
    }
    tex[25] = load("Land/earth");
    tex[26] = load("Land/earthNormal", true);
    tex[27] = load("Land/litter");
    tex[28] = load("Land/barkNormal", true);
    tex[29] = load("Land/wood");
    tex[3] = load("Land/occlusion", true);
    const char *names[] = {"field", "path", "cliff", "rock",   "pine",     "lichen", "fir0",
                           "fir1",  "twig", "day",   "sunset", "overcast", "grass"};
    for (int i = 0; i < 13; i++) {
      auto t = i == 4 ? load("Land/trunk") : load(std::string("trail/") + names[i]);
      if (i < 9)
        tex[4 + i] = t;
      else if (i < 12)
        skies[i - 9] = t;
      else
        tex[20] = t;
    }
    const char *meshes[] = {"graniteRock", "fern", "grass", "sapling"};
    for (int i = 0; i < 4; i++) {
      auto name = std::string("Land/") + meshes[i];
      tex[i == 3 ? 30 : 21 + i] = load(name);
      auto v = loadData<V4>(dir + "/" + name + ".mesh");
      if (v.size() % 6 != 0)
        throw std::runtime_error("Incomplete ground mesh");
      // Share only bit-identical position, normal and UV records. Original
      // winding, triangle order, material seams and normals stay intact.
      std::map<std::array<uint32_t, 8>, uint16_t> keys;
      vector<V4> packed;
      vector<uint16_t> order;
      for (size_t j = 0; j < v.size(); j += 2) {
        std::array<uint32_t, 8> key;
        memcpy(key.data(), &v[j], sizeof(key));
        auto [entry, fresh] = keys.emplace(key, uint16_t(packed.size() / 2));
        if (fresh) {
          if (packed.size() / 2 > UINT16_MAX)
            throw std::runtime_error("Plant mesh index overflow");
          packed.push_back(v[j]);
          packed.push_back(v[j + 1]);
        }
        order.push_back(entry->second);
      }
      model[i] = {buffer(packed), int(order.size())};
      modelIndices[i] = buffer(order);
    }
    tex[16] = target(3072, 3072, zformat);
    auto names2 =
        std::array<const char *, 7>{"tunnel", "valley", "capitan", "falls", "mirror", "vernal", "glacier"};
    for (int i = 0; i < 7; i++)
      photos[i] = load(std::string("images/") + names2[i]);
    mist = pipeline(@"mistVertex", @"mistFragment", hdr, true);
    animalSurface = pipeline(@"animalVertex", @"detailFragment");
    animalShadow = pipeline(@"animalVertex", @"detailDepth", MTLPixelFormatInvalid);
    detail = pipeline(@"detailVertex", @"detailFragment");
    detailShadow = pipeline(@"detailVertex", @"detailDepth", MTLPixelFormatInvalid);
    Details houses, rider;
    Details stone;
    stone.steps(land);
    outcrops = std::move(stone.obstructions);
    steps = {buffer(stone.vertices), int(stone.vertices.size())};
    houses.village(land);
    rider.bike();
    village = {buffer(houses.vertices), int(houses.vertices.size())};
    bike = {buffer(rider.vertices), int(rider.vertices.size())};
    makeGrid();
    makeDrops();
    scans.load(*this);
    flora.load(*this);
    groom.load(*this);
    forest = buffer(land.trees);
    CrownAtlas atlas;
    for (int variant = 0; variant < PineMesh::variants; variant++) {
      PineMesh pine;
      pine.grow(variant);
      if (variant >= 8)
        atlas.project(pine);
      canopyShelter(pine);
      auto &dst = pines[variant];
      CrownDetail detail(pine);
      dst.target = buffer(detail.target);
      dst.start[CrownDetail::folded] = detail.start;
      dst.counts[CrownDetail::folded] = pine.indices.size() - detail.start;
      for (auto &v : pine.vertices) {
        dst.radius = std::max(dst.radius, simd_length_squared(v.position.xz));
        dst.low = std::min(dst.low, v.position.y);
        dst.high = std::max(dst.high, v.position.y);
      }
      dst.radius = sqrtf(dst.radius);
      dst.mesh = buffer(pine.vertices);
      dst.indices = buffer(pine.indices);
      for (int i = 0; i < 4; i++)
        dst.counts[i] = pine.ends[i];
    }
    leafAtlas = data(atlas.size, atlas.size, MTLPixelFormatRGBA8Unorm_sRGB, atlas.pixels.data(), 4, true);
    player.spawn(land, 0);
    fprintf(stderr, "Metal %s · %zu trees · %d terrain triangles\n", gpu.name.UTF8String, land.trees.size(),
            ixCount / 3);
  }
  Pipeline pipeline(NSString *v, NSString *p, MTLPixelFormat color = hdr, bool blend = false,
                    bool depthAttached = true) {
    MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new];
    d.vertexFunction = [lib newFunctionWithName:v];
    d.fragmentFunction = [lib newFunctionWithName:p];
    d.colorAttachments[0].pixelFormat = color;
    if (color != finalFormat && depthAttached)
      d.depthAttachmentPixelFormat = zformat;
    if (blend) {
      auto a = d.colorAttachments[0];
      a.blendingEnabled = YES;
      a.sourceAlphaBlendFactor = MTLBlendFactorZero;
      a.destinationAlphaBlendFactor = MTLBlendFactorOne;
      a.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
      a.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    }
    NSError *e = nil;
    auto result = [gpu newRenderPipelineStateWithDescriptor:d error:&e];
    if (!result)
      fail(e.localizedDescription);
    return result;
  }
  Depth depth(MTLCompareFunction fn, bool write) {
    auto d = [MTLDepthStencilDescriptor new];
    d.depthCompareFunction = fn;
    d.depthWriteEnabled = write;
    return [gpu newDepthStencilStateWithDescriptor:d];
  }
  template <class T> Buffer buffer(vector<T> const &v) {
    if (!v.size())
      return nil;
    return [gpu newBufferWithBytes:v.data() length:v.size() * sizeof(T) options:MTLResourceStorageModeShared];
  }
  Texture data(size_t w, size_t h, MTLPixelFormat fmt, const void *bytes, int stride, bool mip = false) {
    auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:mip];
    d.usage = MTLTextureUsageShaderRead;
    d.storageMode = MTLStorageModeShared;
    auto t = [gpu newTextureWithDescriptor:d];
    if (!t)
      throw std::runtime_error("Texture allocation");
    [t replaceRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0 withBytes:bytes bytesPerRow:w * stride];
    if (mip) {
      Command cmd = [queue commandBuffer];
      auto b = [cmd blitCommandEncoder];
      [b generateMipmapsForTexture:t];
      [b endEncoding];
      [cmd commit];
    }
    return t;
  }
  Texture upload(Bitmap &im, bool linear) {
    return data(im.w, im.h, linear ? MTLPixelFormatRGBA8Unorm : MTLPixelFormatRGBA8Unorm_sRGB,
                im.pixels.data(), 4, true);
  }
  Texture load(std::string name, bool linear = false) {
    Bitmap im(dir + "/" + name + ".webp");
    if (name.find("fir") != std::string::npos || name.find("twig") != std::string::npos ||
        name == "Land/fern" || name == "Land/grass" || name == "Land/sapling") {
      for (size_t i = 0; i < im.pixels.size(); i += 4) {
        int a = im.pixels[i + 3];
        if (!a) {
          im.pixels[i] = 57;
          im.pixels[i + 1] = 68;
          im.pixels[i + 2] = 38;
          continue;
        }
        for (int j = 0; j < 3; j++)
          im.pixels[i + j] = std::min(255, int(im.pixels[i + j]) * 255 / a);
      }
    }
    return upload(im, linear);
  }
  Texture target(int w, int h, MTLPixelFormat fmt) {
    auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
    d.storageMode = MTLStorageModePrivate;
    d.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
    return [gpu newTextureWithDescriptor:d];
  }
  void makeGrid() {
    // Snapped concentric meshes. Odd edge vertices collapse to the next ring.
    constexpr int n = 188, side = n * 2 + 1;
    vector<V4> vertices;
    vector<uint32_t> ids;
    for (float step = .5; step <= 128; step *= 2) {
      int start = vertices.size();
      for (int j = -n; j <= n; j++)
        for (int i = -n; i <= n; i++) {
          int radius = std::max(abs(i), abs(j));
          float mix = step == .5 ? 0 : 1 - smooth(n / 2, n / 2 + 4, radius);
          vertices.push_back(
              V4{float(abs(j) == n ? i - i % 2 : i), float(abs(i) == n ? j - j % 2 : j), step, mix});
          if (i == n || j == n || (step > .5 && i >= -n / 2 && i < n / 2 && j >= -n / 2 && j < n / 2))
            continue;
          uint32_t k = start + (j + n) * side + i + n;
          ids.insert(ids.end(), {k, k + side, k + 1, k + 1, k + side, k + side + 1});
        }
      if (step <= 4)
        waterCount = ids.size();
    }
    grid = buffer(vertices);
    indices = buffer(ids);
    ixCount = ids.size();
  }
  void makeDrops() {
    struct Drop {
      V4 pos, uv;
    };
    vector<Drop> v;
    for (auto &fall : falls) {
      float x = fall[0], z = fall[1], tx = fall[2], tz = fall[3], w = fall[4];
      float h = land.y(x, z), b = land.y(tx, tz), len = hypotf(tx - x, tz - z);
      // Across the lip, neighbouring channels leave the rock with different
      // horizontal speeds. Gravity acts along the squared flight time.
      constexpr int strips = 26, steps = 84;
      float duration = sqrtf(std::max(1.f, 2.f * (h - b) / 9.81f));
      for (int layer = 0; layer < 2; layer++) {
        auto vertex = [&](int i, int j) -> Drop {
          float u = i / float(strips), s = j / float(steps), t = s * s;
          float jet = noise(13.67f * u, x * .037f + .43f * layer) - .5f;
          float spread = 1.f + .195f * layer + .16f * t;
          float width = w * ((u - .5f) * 2.1f * spread + .036f * jet * s);
          float projected = s * (1.f + layer * .074f + jet * .048f);
          float dx = lerp(x, tx, projected), dz = lerp(z, tz, projected);
          float y = std::max(lerp(h, b - .8f, t), land.y(lerp(x, tx, s), lerp(z, tz, s)) + 1);
          return {{dx + width * (tz - z) / len, y, dz - width * (tx - x) / len, 1},
                  {u, t, float(layer), duration}};
        };
        for (int j = 0; j < steps; ++j)
          for (int i = 0; i < strips; ++i) {
            auto a = vertex(i, j), c = vertex(i + 1, j);
            auto d = vertex(i, j + 1), e = vertex(i + 1, j + 1);
            v.insert(v.end(), {a, d, c, c, d, e});
          }
      }
    }
    cascades = buffer(v);
    dropCount = v.size();
  }
  void scatter() {
    int cx = roundf(player.x / 10) * 10, cz = roundf(player.z / 10) * 10;
    if (cx == lastX && cz == lastZ && lastSnow == (weather == 2))
      return;
    lastSnow = weather == 2;
    lastX = cx;
    lastZ = cz;
    refresh = true;
    lightCenter = {float(cx), player.y, float(cz)};
    vector<Instance> v[12];
    land.solid.clear();
    vector<uint8_t> shade(1024 * 1024);
    // Habitat stays fixed. Only ground shading follows leaf loss.
    vector<uint8_t> winterShade(lastSnow ? shade.size() : 0);
    // Centimetre-scale ground occlusion. Only the stable core of each tuft contributes.
    vector<uint8_t> roots(1024 * 1024);
    auto rootShadow = [&](float x, float z, float h) {
      int u = 512 + roundf((x - cx) * 24), v = 512 + roundf((z - cz) * 24);
      if (u < 5 || u >= 1019 || v < 5 || v >= 1019)
        return;
      float dark = clamp(h * 359.f, 28.f, 147.f);
      for (int i = -4; i <= 4; ++i)
        for (int j = -4; j <= 4; ++j) {
          float a = std::max(0.f, 1.f - (i * i + j * j) / 20.f);
          auto &q = roots[(v + i) * 1024 + u + j];
          q = std::min(255.f, q + dark * a * a);
        }
    };
    auto dab = [&](float x, float z, float radius, float amount, float winter = 1.f) {
      const int ix = 512 + roundf((x - cx) * 2), iz = 512 + roundf((z - cz) * 2);
      int r = ceilf(radius * 2);
      if (r == 0 || ix - r < 0 || ix + r >= 1024 || iz - r < 0 || iz + r >= 1024)
        return;
      for (int u = -r; u <= r; u++)
        for (int v = -r; v <= r; v++) {
          float w = 1.f - float(u * u + v * v) / (r * r);
          if (w > 0) {
            auto index = (iz + v) * 1024 + ix + u;
            shade[index] = std::min(255.f, shade[index] + w * w * amount);
            if (lastSnow)
              winterShade[index] = std::min(255.f, winterShade[index] + w * w * amount * winter);
          }
        }
    };
    visible.clear();
    for (auto cell : land.cells) {
      float d = hypotf(cell.x - cx, cell.z - cz);
      if (d > 7800)
        continue;
      visible.push_back(cell);
      if (d > 420)
        continue;
      for (int k = cell.first; k < cell.first + cell.n; k++) {
        auto &tree = land.trees[k];
        float x = tree.pos.x, z = tree.pos.z, y = tree.pos.y, h = tree.pos.w;
        float range = hypotf(x - cx, z - cz);
        if (range <= 248) {
          bool oak = tree.info.y >= 1 && tree.info.y < 2;
          bool snag = tree.info.y >= 2;
          dab(x, z, h * (oak ? .49f : snag ? .15f : .29f), snag ? 62 : 120, oak ? .23f : 1.f);
          if (!snag)
            dab(x + h * .32f, z - h * .23f, h * (oak ? .48f : .32f), 82, oak ? .14f : 1.f);
        }
        if (range > 152)
          continue;
        v[1].push_back(tree);
        if (range > 65)
          continue;
        float girth = tree.info.y >= 1 && tree.info.y < 2 ? 1.66f : 1.f;
        land.solid.push_back({x, z, h * girth * (.012f + .008f * tree.info.z)});
        // Tapered, terrain-following roots. All randomness belongs to the tree.
        if (h > 9 && range < 53) {
          float r = h * girth * (.0116f + .008f * tree.info.z);
          for (int j = 0; j < 7; j++) {
            float az = tree.info.x + j * .8976f, length = r * (2.3 + 2.5 * hash(k, j, 48));
            V3 first = {x, y + .28f * r, z};
            for (int segment = 0; segment < 3; segment++) {
              float t = (segment + 1) / 3.f;
              float u = x + length * t * cosf(az), w = z + length * t * sinf(az);
              V3 last = {u, land.y(u, w) - r * .12f * t, w};
              v[8].push_back({vec(first, r * (.56f - .16f * segment)), vec(last, .64f - .15f * segment)});
              first = last;
              az += .37f * (hash(k, j, segment) - .5f);
            }
          }
        }
      }
    }
    // Low vegetation bridges the foreground and the distant forest. The broad
    // patches follow the soil, with denser stands along streams and in gaps.
    for (int i = cx - 144; i < cx + 144; i += 2)
      for (int j = cz - 144; j < cz + 144; j += 2) {
        float x = i + hash(i, j, 305) * 2, z = j + hash(i, j, 301) * 2;
        if (sq(x - cx) + sq(z - cz) > sq(143) || built(x, z))
          continue;
        auto g = land.sample(x, z);
        if (g.h > 2350 || g.wet > .35f || g.path > .14f)
          continue;
        float patch = noise(x * .082f, z * .082f);
        float canopy = shade[(512 + (j - cz) * 2) * 1024 + 512 + (i - cx) * 2] / 255.f;
        float riparian = std::max({g.wet, land.sample(x + 3, z).wet, land.sample(x - 3, z).wet,
                                   land.sample(x, z + 3).wet, land.sample(x, z - 3).wet});
        float cover = std::min(1.f, .083f + .61f * canopy + .71f * riparian + .27f * patch);
        if (hash(i, j, 398) > cover || patch < .43f - .24f * riparian || land.grade(x, z) > .84f)
          continue;
        float h = (.32f + .83f * patch) * (.43f + .98f * hash(i, j, 304)) * (1 + .16f * riparian);
        for (int t = 0; t < stopCount; ++t) {
          float near = sq(spots[t].x - x) + sq(spots[t].z - z);
          if (near < 36)
            h *= .53f + .47f * smooth(1.f, 36.f, near);
        }
        float gold = noise(x * .047f, z * .047f);
        int count = 1 + int(hash(i, j, 348) * 3.4f);
        for (int k = 0; k < count; k++) {
          float yaw = hash(i, j, 312 + k) * 6.283f;
          float px = x + k * .52f * cosf(yaw), pz = z + k * .52f * sinf(yaw);
          auto a = land.sample(px, pz);
          if (a.path > .17f || a.wet > .37f || built(px, pz))
            continue;
          float b = h * (1 - .20f * k);
          v[11].push_back({{px, a.h - .10f * b, pz, b}, {yaw, gold, hash(i, j, 330 + k), patch}});
          dab(px, pz, b * 1.09f, 164);
        }
      }
    for (int i = cx - 90; i < cx + 90; i += 2)
      for (int j = cz - 90; j < cz + 90; j += 2) {
        float x = i + hash(i, j) * 2, z = j + hash(i, j, 4) * 2;
        auto g = land.sample(x, z);
        float d = hypotf(x - cx, z - cz);
        if (d > 90 || built(x, z))
          continue;
        float rocky = noise(x * .074, z * .074);
        bool bank = g.wet > .015f;
        if (!bank && hash(i, j, 26) > .12 + .34 * rocky)
          continue;
        if (g.path > .32f || land.grade(x, z) > 1.4)
          continue;
        float size = (.07 + powf(hash(i, j, 6), 4) * (bank ? 1.35 : .17 + 1.36 * smooth(.38, .88, rocky))) *
                     (1 - .86f * g.path);
        // Broken granite in the rapids downstream of the plunge pool.
        float rapids = (1 - smooth(59, 97, hypotf(x - 18153, z - 10631))) * smooth(0, .55f, g.wet);
        size += rapids * powf(hash(i, j, 19), 7) * 3.45f;
        for (auto &s : spots)
          if (hypotf(x - s.x, z - s.z) < 2.6f)
            size *= .27f;
        // A walkable gap through the rocks straight ahead of the Mirror Lake stop.
        float mx = x - spots[4].x, mz = z - spots[4].z;
        if (mx > 0 && mx < 14 && fabsf(mx * .616f + mz * .788f) < 1.36f)
          size *= .22f;
        float h = .44 + .58 * hash(i, j, 2);
        if (size > .18)
          dab(x, z, size * 1.68f, 157);
        v[size > .35 ? 5 : 2].push_back(
            {{x, g.h - .25f * size, z, size},
             {hash(i, j, 13) * 6.28f, h, .63f + .53f * hash(i, j, 9), hash(i, j, 30)}});
        if (size * h > .53 && d < 38)
          land.solid.push_back({x, z, .88f * size});
      }
    // Talus on both sides of Mist Trail. Keep the walking corridor clear.
    if (hypotf(cx - 18172, cz - 10615) < 115) {
      for (const auto &rock : outcrops)
        if (sq(rock.x - cx) + sq(rock.z - cz) < sq(30))
          land.solid.push_back(rock);
      constexpr float ledge[][3] = {{18179, 10613.45f, 1.35f},    {18175.4f, 10618.35f, 1.8f},
                                    {18184, 10622.4f, 3.4f},      {18174.9f, 10618.7f, .79f},
                                    {18180.6f, 10611.65f, 1.13f}, {18171.3f, 10618.2f, 1.08f},
                                    {18164, 10618.4f, 1.42f},     {18155, 10618.76f, 1.69f},
                                    {18158, 10612.6f, 1.31f},     {18182, 10619.6f, 1.31f}};
      int j = 0;
      for (auto &r : ledge) {
        float x = r[0], z = r[1], size = r[2];
        v[5].push_back({{x, land.y(x, z) - .23f * size, z, size},
                        {hash(j, 673) * 6.28f, .89f, .81f + .26f * hash(j, 197), hash(j, 371)}});
        dab(x, z, size * 1.54f, 198);
        land.solid.push_back({x, z, .84f * size});
        ++j;
      }
    }
    for (int i = cx - 52; i < cx + 52; i++)
      for (int j = cz - 52; j < cz + 52; j++) {
        float d = hypotf(i - cx, j - cz);
        if (d > 51 || built(i, j) || land.grade(i, j) > .75f)
          continue;
        float tuft = noise(i * .169f, j * .169f), gold = noise(i * .069f, j * .069f);
        // Gravel banks up beside the footpath, with only scattered stones
        // remaining in the travelled strip. It never obstructs the walker.
        if (d < 31) {
          auto s = land.sample(i, j);
          if (s.path > .02f || s.wet > .012f || (i > 18102 && i < 18184 && j > 10609 && j < 10643)) {
            float edge = 1.f - smooth(.12f, .52f, fabsf(s.path - .41f));
            int count = 1 + int((2 + 9 * edge) * hash(i, j, 1129));
            for (int k = 0; k < count; k++) {
              float x = i + hash(i, j, 1130 + 4 * k), z = j + hash(i, j, 1131 + 4 * k);
              auto g = land.sample(x, z);
              if (g.wet > .41f)
                continue;
              float size = (.012f + .056f * sq(hash(i, j, 1132 + 4 * k))) * (.58f + .72f * edge);
              v[2].push_back({{x, g.h - size * .13f, z, size},
                              {6.28f * hash(i, j, 1133 + 4 * k), .34f + .076f * hash(i, j, k + 1239),
                               .58f + .23f * hash(i, j, k + 1298), hash(i, j, k + 1100)}});
            }
          }
        }
        // Wood on the forest floor follows the local slope, kept clear of paths.
        if (d < 49 && hash(i, j, 800) < .061f &&
            shade[(512 + (j - cz) * 2) * 1024 + 512 + (i - cx) * 2] > 25) {
          float a = hash(i, j, 801) * 6.283f;
          float scale = hash(i, j, 802), len = .26f + scale * .61f + powf(scale, 12) * 3.8f;
          float r = .014f + .018f * scale + powf(scale, 16) * .177;
          float u = i + cosf(a) * len, w = j + sinf(a) * len;
          auto a0 = land.sample(i, j), a1 = land.sample(u, w);
          if (std::max({a0.wet, a1.wet, a0.path, a1.path}) < .15f && fabsf(a0.h - a1.h) < len * .54f) {
            v[8].push_back({{float(i), a0.h + .54f * r, float(j), r}, {u, a1.h + .42f * r, w, .67f}});
            if (r > .115f)
              dab(i, j, len * .54f, 118);
          }
        }
        if (d < 48) {
          float x = i + hash(i, j, 90), z = j + hash(i, j, 63);
          auto g = land.sample(x, z);
          float group = noise(x * .33f, z * .33f);
          float cover = shade[(512 + (j - cz) * 2) * 1024 + 512 + (i - cx) * 2] / 255.f;
          if (g.wet < .10 && g.path < .1 && g.h < 2430 && cover > .09 && hash(i, j, 620) < .028f &&
              group > .35f && !built(x, z)) {
            float sap = .69f + 1.97f * hash(i, j, 548);
            v[9].push_back({{x, g.h - .083f, z, sap}, {hash(i, j, 365) * 6.283f, 0, tuft, 0}});
          }
          if (g.h < 2090 && g.path < .32f && g.wet < .32f && group > .31) {
            bool fern = group > .56 && hash(i, j, 34) < .32 + .53 * cover && g.wet < .14;
            float size = fern ? .89f + hash(i, j, 37) * 1.5f : .84f + tuft * 1.28f;
            v[fern ? 6 : 7].push_back(
                {{x, g.h - .044f, z, size}, {hash(i, j, 92) * 6.28f, group, tuft, gold}});
          }
        }
        // Patch boundaries, species and size follow the soil, independent of cell updates.
        if (d < 33 && tuft > .17f && shade[(512 + (j - cz) * 2) * 1024 + 512 + (i - cx) * 2] < 125) {
          float meadow = noise(i * .32f + 4.31f, j * .32f - 1.17f);
          bool bloom = meadow > .69f;
          if (hash(i, j, 883) < (bloom ? .66f : .36f)) {
            float species = bloom ? (noise(i * .099f, j * .099f) < .52f ? 1.f : 2.f) : 0.f;
            float ox = i + hash(i, j, 884), oz = j + hash(i, j, 885);
            int stems = 2 + int(5 * hash(i, j, 886));
            for (int s = 0; s < stems; s++) {
              int k = 900 + 6 * s;
              float a = hash(i, j, k) * 6.283f;
              float spread = hash(i, j, k + 1) * (bloom ? .45f : .29f);
              float x = ox + spread * cosf(a), z = oz + spread * sinf(a);
              auto g = land.sample(x, z);
              if (g.path > .18f || g.wet > .15f || g.h > 2240 || built(x, z))
                continue;
              float h = (.20f + .50f * tuft) * (.77f + .52f * hash(i, j, k + 2));
              v[10].push_back({{x, g.h - .023f, z, h}, {a, hash(i, j, k + 3), gold, species}});
            }
          }
        }
        int count = d < 31 ? 16 : 6;
        for (int b = 0; b < count; b++) {
          float x = i + hash(i, j, 3 * b + 5), z = j + hash(i, j, 4 * b + 2);
          auto g = land.sample(x, z);
          if (g.path > .43 || g.wet > .29 || g.h > 2600)
            continue;
          float h = (.085f + .47f * tuft) * (.46f + .74f * hash(i, j, b + 10));
          if (g.h > 1920 || shade[(512 + (j - cz) * 2) * 1024 + 512 + (i - cx) * 2] > 99)
            h *= .65f;
          if (d < 24)
            rootShadow(x, z, h);
          int blades = d < 23 && b < 9 ? 10 : 6;
          float tint = .68f * gold + .24f * hash(i, j, b + 182);
          for (int n = 0; n < blades; n++) {
            int r = b * 10 + n;
            float a = hash(i, j, r + 66) * 6.28f;
            float spread = .018f + .072f * hash(j, i, r + 34);
            float tier = n >= 6 ? 2.f : b >= 6 ? 1.f : 0.f;
            v[3].push_back({{x + spread * cosf(a), g.h - .026f, z + spread * sinf(a),
                             h * (.48f + .77f * hash(i, j, r + 43))},
                            {a, .14f + .72f * hash(j, i, r), tint + .08f * hash(i, j, r + 13),
                             hash(i, j, r + 81) + tier}});
          }
        }
      }
    bounce.scatter(gpu, land, lightCenter, v);
    flora.scatter(*this, cx, cz, shade, dab);
    scans.scatter(*this, cx, cz, v[5], dab);
    tex[31] = data(1024, 1024, MTLPixelFormatR8Unorm, roots.data(), 1);
    tex[24] = data(1024, 1024, MTLPixelFormatR8Unorm, (lastSnow ? winterShade : shade).data(), 1);
    for (int i = 1; i < 12; i++)
      local[i] = {buffer(v[i]), (int)v[i].size()};
  }

  Frame frame(int width, int height) {
    bool snow = weather == 2;
    float phase = sunset();
    float dusk = smooth(.17f, 1.f, phase);
    float night = smooth(.985f, twilightEnd, phase);
    float gold = smooth(.82f, 1.20f, phase);
    float az = lerp(232, 276, phase) * rad, alt = lerp(43, 9, phase) * rad;
    V3 sun = {cosf(alt) * sinf(az), sinf(alt), -cosf(alt) * cosf(az)};
    V3 sunX = simd_normalize(simd_cross(sun, V3{0, 1, 0}));
    V3 sunY = simd_cross(sunX, sun);
    V3 front = {sinf(player.yaw) * cosf(player.pitch), sinf(player.pitch),
                -cosf(player.yaw) * cosf(player.pitch)};
    V3 right = {cosf(player.yaw), 0, sinf(player.yaw)};
    V3 up = simd_cross(right, front);
    if (player.cycling) {
      auto side = right;
      right = side * cosf(player.roll) - up * sinf(player.roll);
      up = up * cosf(player.roll) + side * sinf(player.roll);
    }
    int anchor = player.photoAnchor();
    auto &a = spots[anchor];
    float aspect = width / (float)height;
    float focal = player.zoom / tanf(clamp(46.f / aspect + 2.7f, 22.f, 40.f) * rad);
    float cutoff[] = {.816, .506, .607, .59, .474, 0, .954, 0, 0};
    Frame f = {};
    auto s = land.sample(player.x, player.z);
    float plane = s.h + s.wet * 1.26 - .49;
    bool reflection = false;
    if (player.pitch < .67f) {
      float best = 48;
      for (float dist = 0; dist <= 40; dist += 2) {
        for (int j = -3; j <= 3; j++) {
          float theta = player.yaw + j * .28f;
          auto channel = land.sample(player.x + sinf(theta) * dist, player.z - cosf(theta) * dist);
          if (channel.wet > .50 && dist < best) {
            reflection = true;
            best = dist;
            plane = channel.water;
          }
        }
      }
    }
    auto air = conditions();
    f.flow = air.flow;
    f.phase = air.phase;
    f.pool = air.pool;
    f.visitor = {player.x, player.z, player.grounded ? 1.f : 0.f, player.cycling ? .72f : 1.f};
    f.contacts = player.contacts;
    f.prints = player.prints;
    // Fade the tail before reusing the oldest tracks.
    float fraction = player.cycling ? player.wheelTravel / .38f : player.steps - floorf(player.steps);
    for (unsigned k = 0; k < 4; k++) {
      auto idx = (player.contactIndex + k) % f.prints.size();
      f.prints[idx].w *= smooth(0.f, 4.f, float(k + 1) - fraction);
    }
    f.eye = vec(player.eye(), time);
    // Animal positions are generated relative to the viewer, even for
    // the mirrored and shadow passes. W converts depth into metres per pixel.
    f.coat = vec(player.eye(), 2.f / (height * focal));
    f.optics = {player.focus, player.aperture * smooth(1.8f, 3.7f, player.zoom), player.zoom, 0};
    f.field = vec(bounce.origin, bounce.enabled ? 1.f : 0.f);
    float gap = 10000;
    for (int j = 0; j < stopCount; j++)
      if (j != anchor && j != forestStop)
        gap = std::min(gap, player.range(j) - player.range(anchor));
    f.forward = vec(front, smooth(0, 390, gap));
    f.right = vec(right, focal / aspect);
    f.up = vec(up, focal);
    f.light = vec(sun, az);
    V3 direct = V3{1.82, 1.544, 1.184} * (1 - dusk) + V3{1.68, .892, .38} * dusk;
    direct += gold * V3{.24, -.30, -.244};
    direct *= 1.f - smooth(1.14f, 1.28f, phase);
    f.sun = snow ? V4{.13, .135, .14, 0} : vec(direct, night);
    V4 airlight = V4{.35, .506, .69, .000068} * (1 - dusk) + V4{.39, .313, .347, .000095} * dusk;
    f.haze =
        snow ? V4{.53, .60, .69, .00027} : airlight * (1 - night) + V4{.056, .084, .159, .000139} * night;
    f.photo = {a.x, land.y(a.x, a.z) + 1.69f, a.z, a.anchor * rad};
    f.exposure = {snow ? 1.53f : lerp(.91f, .70f, dusk) * (1 - .681f * night), dusk, float(snow),
                  float(anchor)};
    f.params = {0, plane, 0, cutoff[anchor]};
    // Keep the shadow grid on world-space texels when the scenery cell changes.
    auto shadowAxis = [&](V3 axis) {
      double texels = .5 * tex[16].width;
      double origin =
          (double(axis.x) * lightCenter.x + double(axis.y) * lightCenter.y + double(axis.z) * lightCenter.z) *
          texels / 84.;
      return vec(axis / 84, float((origin - std::round(origin)) / texels));
    };
    f.shadowX = shadowAxis(sunX);
    f.shadowY = shadowAxis(sunY);
    f.shadowZ = vec(-sun / 368);
    f.anchor = vec(lightCenter, reflection ? 1 : 0);
    return f;
  }
  Encoder begin(Command cmd, Texture color, Texture z, bool shadow = false) {
    auto d = [MTLRenderPassDescriptor renderPassDescriptor];
    if (color) {
      auto c = d.colorAttachments[0];
      c.texture = color;
      c.loadAction = MTLLoadActionClear;
      c.storeAction = MTLStoreActionStore;
      c.clearColor = MTLClearColorMake(.09, .18, .22, 1);
    }
    if (z) {
      auto a = d.depthAttachment;
      a.texture = z;
      a.loadAction = MTLLoadActionClear;
      a.clearDepth = shadow ? 1 : 0;
      a.storeAction = MTLStoreActionStore;
    }
    return [cmd renderCommandEncoderWithDescriptor:d];
  }
  void constants(Encoder enc, Frame &f) {
    [enc setVertexBytes:&f length:sizeof(f) atIndex:0];
    [enc setFragmentBytes:&f length:sizeof(f) atIndex:0];
  }
  void terrainDraw(Encoder enc, bool wet) {
    [enc setRenderPipelineState:wet ? water : terrain];
    [enc setVertexBuffer:grid offset:0 atIndex:1];
    [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                    indexCount:wet ? waterCount : ixCount
                     indexType:MTLIndexTypeUInt32
                   indexBuffer:indices
             indexBufferOffset:0];
  }
  // Reject only fully collapsed or completely off-screen instances.
  // Reflections have a different eye and a wider lens. Objects behind
  // the camera can cast visible shadows, so never use camera planes there.
  Batch groundDraw(const Batch &items, uint32_t kind, const Frame &f) {
    if (!items.count)
      return items;
    vector<Instance> kept;
    kept.reserve(items.count);
    auto plants = (const Instance *)items.buf.contents;
    V3 x = f.right.xyz * f.right.w, y = f.up.xyz * f.up.w;
    V3 planes[] = {f.forward.xyz + x, f.forward.xyz - x, f.forward.xyz + y, f.forward.xyz - y};
    for (V3 &axis : planes)
      axis = simd_normalize(axis);
    bool shadow = f.params.x == 2, mirror = f.params.x == 1;
    for (int i = 0; i < items.count; ++i) {
      auto &ob = plants[i];
      float h = ob.pos.w;
      // The same endpoints as foliageVertex, plus a margin for rounding.
      // The 21 m cutoff only applies to the smaller stones.
      float limit = kind == 2 ? (ob.info.y < .65f && h < .14f ? 21.f : 80.f)
                   : kind == 5 ? 80.f : kind == 9 ? 39.f : 38.f;
      V3 delta = ob.pos.xyz - f.eye.xyz;
      if (simd_length_squared(delta.xz) > sq(limit + .25f))
        continue;
      if (!shadow) {
        float radius = .2f + h * (kind == 5 ? 2.5f : 2.f);
        if (mirror && ob.pos.y + radius < f.params.y - .19f)
          continue;
        if (simd_dot(planes[0], delta) < -radius || simd_dot(planes[1], delta) < -radius ||
            simd_dot(planes[2], delta) < -radius || simd_dot(planes[3], delta) < -radius)
          continue;
      }
      kept.push_back(ob);
    }
    if (kept.size() == items.count)
      return items;
    return {buffer(kept), int(kept.size())};
  }
  void scene(Command cmd, Frame f, Texture color, Texture depth, int pass) {
    auto enc = begin(cmd, color, depth, pass == 2);
    f.params.x = pass;
    if (pass == 1) {
      f.eye.y = 2 * f.params.y - f.eye.y;
      f.forward.y *= -1;
      f.up.y *= -1;
      f.right.y *= -1;
      // Overscan keeps the reflected bank visible through the last ripple.
      f.up.w *= .86f;
      f.right.w *= .86f;
    }
    constants(enc, f);
    for (int i = 0; i <= 31; i++)
      if (i < 16 || i >= 20 || (i == 16 && pass != 2) || (i == 17 && pass == 0)) {
        if (i < 2)
          [enc setVertexTexture:tex[i] atIndex:i];
        [enc setFragmentTexture:tex[i] atIndex:i];
      }
    if (pass != 2) {
      bounce.bind(enc);
      [enc setFragmentTexture:mountains.ridges atIndex:36];
      [enc setFragmentTexture:groom.sunDepth atIndex:39];
      [enc setFragmentTexture:groom.underside atIndex:40];
      [enc setFragmentTexture:groom.skylight atIndex:41];
      [enc setFragmentTexture:skies[1] atIndex:35];
      [enc setRenderPipelineState:sky];
      [enc setDepthStencilState:always];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
      [enc setDepthStencilState:greater];
      terrainDraw(enc, false);
    } else
      [enc setDepthStencilState:less];
    [enc setRenderPipelineState:pass == 2 ? shadePlant : plant];
    uint32_t kind = 0;
    [enc setVertexBytes:&kind length:4 atIndex:2];
    [enc setFragmentBytes:&kind length:4 atIndex:2];
    [enc setVertexBuffer:model[0].buf offset:0 atIndex:3];
    [enc setVertexBuffer:forest offset:0 atIndex:1];
    [enc setVertexBuffer:pines[0].mesh offset:0 atIndex:4];
    [enc setVertexBuffer:pines[0].target offset:0 atIndex:5];
    [enc setFragmentTexture:leafAtlas atIndex:38];
    float sx = sinf(player.yaw), sz = -cosf(player.yaw);
    // Bound the horizontal footprint of all four viewport rays, including
    // bike roll, binocular zoom and the extra margin in the reflection pass.
    float lateral =
        fabsf((f.right.x * sz - f.right.z * sx) / f.right.w) + fabsf((f.up.x * sz - f.up.z * sx) / f.up.w);
    float nearAxis = cosf(player.pitch) - fabsf((f.right.x * sx + f.right.z * sz) / f.right.w) -
                     fabsf((f.up.x * sx + f.up.z * sz) / f.up.w);
    float cellMargin = 139.f * hypotf(nearAxis, lateral); // 168 m square plus the widest crowns.
    for (auto &cell : visible) {
      float x = cell.x - player.x, z = cell.z - player.z, d2 = x * x + z * z;
      if (pass == 2 && d2 > sq(312))
        continue;
      if (pass != 2 && nearAxis > 0 &&
          fabsf(x * sz - z * sx) * nearAxis - (x * sx + z * sz) * lateral > cellMargin)
        continue;
      int n = cell.n;
      // Subsets end at the exact stable seed used by the shader. A cell
      // closer than its radius to a fade boundary keeps the denser list.
      if (d2 > sq(2970) || d2 > sq(1550)) {
        float threshold = d2 > sq(2970) ? .225f : .52f;
        auto it = land.trees.begin() + cell.first;
        n = std::upper_bound(it, it + n, threshold, [](float x, const Instance &t) { return x < t.info.w; }) -
            it;
        if (!n)
          continue;
      }
      [enc setVertexBufferOffset:sizeof(Instance) * cell.first atIndex:1];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle
              vertexStart:0
              vertexCount:d2 < sq(307) ? 18 : 6
            instanceCount:n];
    }
    // Keep a full crown through the morph. Shadow texels cover many
    // needles, so use the same folded silhouette throughout the light pass.
    if (local[1].count) {
      vector<Instance> buckets[PineMesh::variants][CrownDetail::levels];
      auto plants = (const Instance *)local[1].buf.contents;
      for (int i = 0; i < local[1].count; i++) {
        auto &ob = plants[i];
        float x = ob.pos.x - player.x, z = ob.pos.z - player.z, d2 = x * x + z * z;
        if (d2 > sq(142))
          continue;
        if (pass == 2) {
          // Cull using the light frustum, including overhanging crowns.
          V3 fromCenter = ob.pos.xyz + V3{0, .5f * ob.pos.w, 0} - f.anchor.xyz;
          float edge = 1.f + (1.f + 1.14f * ob.pos.w) / 84.f;
          if (fabsf(simd_dot(fromCenter, f.shadowX.xyz)) > edge ||
              fabsf(simd_dot(fromCenter, f.shadowY.xyz)) > edge)
            continue;
        }
        int k = PineMesh::variant(ob);
        if (pass != 2 && !pines[k].visible(ob, f))
          continue;
        int tier = d2 < sq(72) ? 1 : 0;
        if (d2 < sq(64)) {
          bool bare = k >= 12 || (k >= 8 && weather == 2) || (pass == 2 && d2 >= sq(32));
          tier = bare ? 2 : (pass != 2 && d2 < sq(32)) ? 3 : CrownDetail::folded;
        }
        buckets[k][tier].push_back(ob);
      }
      vector<Instance> list;
      list.reserve(local[1].count);
      for (auto &group : buckets)
        for (auto &bucket : group)
          list.insert(list.end(), bucket.begin(), bucket.end());
      if (!list.empty()) {
        kind = 4;
        [enc setVertexBytes:&kind length:4 atIndex:2];
        [enc setFragmentBytes:&kind length:4 atIndex:2];
        [enc setVertexBuffer:buffer(list) offset:0 atIndex:1];
        int first = 0;
        for (int k = 0; k < PineMesh::variants; k++) {
          auto &shape = pines[k];
          [enc setVertexBuffer:shape.mesh offset:0 atIndex:4];
          [enc setVertexBuffer:shape.target offset:0 atIndex:5];
          for (int tier = 0; tier < CrownDetail::levels; tier++) {
            int n = buckets[k][tier].size();
            if (!n)
              continue;
            [enc setVertexBufferOffset:sizeof(Instance) * first atIndex:1];
            [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                            indexCount:shape.counts[tier]
                             indexType:MTLIndexTypeUInt32
                           indexBuffer:shape.indices
                     indexBufferOffset:sizeof(uint32_t) * shape.start[tier]
                         instanceCount:n];
            first += n;
          }
        }
      }
    }
    const int lengths[] = {0, 6 * 16 * 5, 324, 12, 0};
    for (kind = 1; kind <= 11; kind++) {
      if (kind == 9)
        [enc setVertexBuffer:model[3].buf offset:0 atIndex:3];
      else if (kind >= 5 && kind <= 7)
        [enc setVertexBuffer:model[kind - 5].buf offset:0 atIndex:3];
      if (kind == 10 && (pass == 1 || weather == 2))
        continue;
      if (kind == 3 && pass != 0)
        continue;
      bool imported = kind == 9 || (kind >= 5 && kind <= 7);
      Batch b = (imported || kind == 2) ? groundDraw(local[kind], kind, f) : local[kind];
      if (!b.count)
        continue;
      [enc setVertexBuffer:b.buf offset:0 atIndex:1];
      [enc setVertexBytes:&kind length:4 atIndex:2];
      [enc setFragmentBytes:&kind length:4 atIndex:2];
      if (imported) {
        int k = kind == 9 ? 3 : kind - 5;
        [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                        indexCount:model[k].count
                         indexType:MTLIndexTypeUInt16
                       indexBuffer:modelIndices[k]
                 indexBufferOffset:0
                     instanceCount:b.count];
        continue;
      }
      [enc drawPrimitives:MTLPrimitiveTypeTriangle
              vertexStart:0
              vertexCount:(kind == 11   ? 72
                           : kind == 10 ? 90
                           : kind == 8  ? 48
                                        : lengths[kind])
            instanceCount:b.count];
    }
    flora.draw(enc, pass, weather);
    scans.draw(enc, pass);
    if (animals.count) {
      [enc setRenderPipelineState:pass == 2 ? animalShadow : animalSurface];
      [enc setVertexBuffer:animals.buf offset:0 atIndex:1];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:animals.count];
      if (!pass)
        groom.draw(enc);
    }
    if (hypotf(18142 - player.x, 10622 - player.z) < 340) {
      [enc setRenderPipelineState:pass == 2 ? detailShadow : detail];
      [enc setVertexBuffer:steps.buf offset:0 atIndex:1];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:steps.count];
    }
    if (hypotf(15740 - player.x, 9473 - player.z) < 1800) {
      [enc setRenderPipelineState:pass == 2 ? detailShadow : detail];
      [enc setVertexBuffer:village.buf offset:0 atIndex:1];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:village.count];
    }
    if (!pass) {
      f.params.z = 1;
      constants(enc, f);
      terrainDraw(enc, true);
    }
    if (pass != 2) {
      [enc setDepthStencilState:readZ];
      [enc setRenderPipelineState:stream];
      [enc setVertexBuffer:cascades offset:0 atIndex:1];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:dropCount];
    }
    if (pass == 0) {
      [enc setRenderPipelineState:mist];
      for (auto &fall : falls) {
        float x = fall[2], z = fall[3];
        if (hypotf(x - player.x, z - player.z) > 1700)
          continue;
        V4 pool = {x, land.y(x, z), z, fall[4]};
        [enc setVertexBytes:&pool length:sizeof(pool) atIndex:1];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:704];
      }
    }
    if (pass == 0 && weather == 2) {
      [enc setRenderPipelineState:flakes];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:27000];
    }
    if (pass == 0 && f.flow.w > .001) {
      [enc setRenderPipelineState:spray];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:2450];
    }
    if (pass == 0 && player.cycling && player.zoom < 1.75f) {
      f.params.z = -1;
      f.params.y = player.steer;
      f.params.w = player.ridden;
      constants(enc, f);
      [enc setDepthStencilState:greater];
      [enc setRenderPipelineState:detail];
      [enc setVertexBuffer:bike.buf offset:0 atIndex:1];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:bike.count];
    }
    [enc endEncoding];
  }
  Command render(Texture output, id<CAMetalDrawable> drawable = nil, bool updateCells = true) {
    int w = output.width * quality, h = output.height * quality;
    if (w > 5760 || h > 3800) {
      float scale = std::min(5760.f / w, 3800.f / h);
      w *= scale;
      h *= scale;
    }
    if (!tex[18] || tex[18].width != w || tex[18].height != h) {
      tex[17] = target(w / 2, h / 2, hdr);
      reflectionZ = target(w / 2, h / 2, zformat);
      tex[18] = target(w, h, hdr);
      tex[19] = target(w, h, zformat);
      rays = target(std::max(1, w / 4), std::max(1, h / 4), hdr);
      shade = target(std::max(1, w / 2), std::max(1, h / 2), MTLPixelFormatRG16Float);
    }
    if (updateCells)
      scatter();
    // Pack the lean in the two unused sapling channels. Never modify an
    // instance buffer that Metal could still be drawing in an earlier frame.
    auto &batch = local[9];
    if (batch.count && (!saplings.active.empty() || bentSaplings)) {
      auto roots = (const Instance *)batch.buf.contents;
      vector<Instance> posed(roots, roots + batch.count);
      for (auto &tree : posed) {
        tree.info.yw = V2{};
        for (auto &s : saplings.active)
          if (simd_distance_squared(tree.pos.xz, s.root) < 1.e-8f)
            tree.info.yw = s.bend;
      }
      batch.buf = buffer(posed);
      bentSaplings = !saplings.active.empty();
    }
    fauna.mesh(land, player, time);
    size_t deerEnd = fauna.vertices.size();
    bear.append(land, player, time, fauna.vertices);
    cinnamon.append(land, player, time, fauna.vertices);
    size_t bearEnd = fauna.vertices.size();
    squirrels.append(land, player, time, fauna.vertices);
    const auto &faunaMesh = fauna.vertices;
    animals = faunaMesh.empty() ? Batch{} : Batch{buffer(faunaMesh), int(faunaMesh.size())};
    auto f = frame(w, h);
    tex[13] = skies[weather == 2 ? 2 : 0];
    tex[14] = photos[std::min(6, player.photoAnchor())];
    Command cmd = [queue commandBuffer];
    // Sun and shadow caster transforms must correspond to the very same
    // pose as the color pass. Only the broad diffuse bounce can lag a frame.
    mountains.update(cmd, f, tex[0]);
    if (refresh || time != shadowTime) {
      scene(cmd, f, nil, tex[16], 2);
      shadowTime = time;
    }
    if (refresh || time < bounceTime || time - bounceTime >= 1. / 30. - 1.e-6) {
      bounce.solve(cmd, f, tex);
      bounceTime = time;
    }
    refresh = false;
    groom.prepare(*this, f, cmd, deerEnd, bearEnd);
    if (f.anchor.w > .5)
      scene(cmd, f, tex[17], reflectionZ, 1);
    scene(cmd, f, tex[18], tex[19], 0);
    auto contact = begin(cmd, shade, nil);
    constants(contact, f);
    [contact setRenderPipelineState:horizons];
    [contact setFragmentTexture:tex[19] atIndex:19];
    [contact drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [contact endEncoding];
    auto light = begin(cmd, rays, nil);
    constants(light, f);
    [light setRenderPipelineState:shaft];
    [light setFragmentTexture:mountains.ridges atIndex:36];
    [light setFragmentTexture:bounce.relief atIndex:34];
    [light setFragmentTexture:tex[18] atIndex:18];
    [light setFragmentTexture:tex[16] atIndex:16];
    [light setFragmentTexture:tex[19] atIndex:19];
    [light setFragmentTexture:tex[24] atIndex:24];
    [light drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [light endEncoding];
    auto enc = begin(cmd, output, nil);
    [enc setFragmentTexture:rays atIndex:20];
    [enc setFragmentTexture:shade atIndex:21];
    constants(enc, f);
    [enc setRenderPipelineState:post];
    [enc setFragmentTexture:tex[18] atIndex:18];
    [enc setFragmentTexture:tex[19] atIndex:19];
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    if (drops.enabled) {
      std::array<LensWater::Bead, 40> active;
      size_t n = 0;
      for (auto &b : drops.beads)
        if (b.shape.z > 0 && b.shape.w > .001f)
          active[n++] = b;
      if (n) {
        float aspect = float(w) / h;
        [enc setRenderPipelineState:lens];
        [enc setVertexBytes:active.data() length:n * sizeof(active[0]) atIndex:1];
        [enc setVertexBytes:&aspect length:4 atIndex:2];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:n];
      }
    }
    [enc endEncoding];
    if (drawable)
      [cmd presentDrawable:drawable];
    [cmd commit];
    return cmd;
  }
  vector<uint8_t> capture(NSString *path, int w = 1800, int h = 1060) {
    auto desc =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:finalFormat width:w height:h mipmapped:NO];
    desc.storageMode = MTLStorageModeShared;
    desc.usage = MTLTextureUsageRenderTarget;
    Texture result = [gpu newTextureWithDescriptor:desc];
    auto cmd = render(result);
    [cmd waitUntilCompleted];
    if (cmd.error)
      fail(cmd.error.localizedDescription);
    vector<uint8_t> rgba(w * h * 4);
    [result getBytes:rgba.data() bytesPerRow:w * 4 fromRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0];
    auto color = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto ctx =
        CGBitmapContextCreate(rgba.data(), w, h, 8, w * 4, color,
                              (CGBitmapInfo)kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    auto picture = CGBitmapContextCreateImage(ctx);
    auto dest = CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:path],
                                                CFSTR("public.jpeg"), 1, nil);
    if (!dest)
      throw std::runtime_error("Failed to save capture");
    CGImageDestinationAddImage(
        dest, picture,
        (__bridge CFDictionaryRef)
            @{(__bridge NSString *)kCGImageDestinationLossyCompressionQuality : @.96});
    bool ok = CGImageDestinationFinalize(dest);
    CFRelease(dest);
    CGImageRelease(picture);
    CGContextRelease(ctx);
    CGColorSpaceRelease(color);
    if (!ok)
      throw std::runtime_error("Failed to save capture");
    return rgba;
  }
};
