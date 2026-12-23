#pragma once
// A 100 x 50 x 100 m cache, aligned to a fixed lattice in world space.
// Material cells are 1.25 m. A pair of irradiance lobes is stored every 2.5 m.
struct Bounce {
  using Compute = id<MTLComputePipelineState>;
  Compute horizon, inject, gather;
  Texture cells, relief, flux, upper, lower;
  V3 origin{};
  bool enabled = true;
  static constexpr int side = 80, rows = 40;
  static constexpr float unit = 1.25f;

  Texture volume(id<MTLDevice> gpu, int divisor, bool host = false) {
    auto d = [MTLTextureDescriptor new];
    d.textureType = MTLTextureType3D;
    d.pixelFormat = host ? MTLPixelFormatR8Uint : MTLPixelFormatRGBA16Float;
    d.width = d.depth = side / divisor;
    d.height = rows / divisor;
    d.storageMode = host ? MTLStorageModeShared : MTLStorageModePrivate;
    d.usage = host ? MTLTextureUsageShaderRead : (MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite);
    Texture t = [gpu newTextureWithDescriptor:d];
    if (!t)
      throw std::runtime_error("Light volume allocation failed");
    return t;
  }
  void load(id<MTLDevice> gpu, id<MTLLibrary> lib) {
    auto compile = [&](NSString *name) {
      NSError *error = nil;
      auto kernel = [lib newFunctionWithName:name];
      if (!kernel)
        fail(name);
      auto p = [gpu newComputePipelineStateWithFunction:kernel error:&error];
      if (!p)
        fail(error.localizedDescription);
      return p;
    };
    horizon = compile(@"valleyHorizon");
    inject = compile(@"lightSurfaces");
    gather = compile(@"gatherDiffuse");
    flux = volume(gpu, 1);
    upper = volume(gpu, 2);
    lower = volume(gpu, 2);
    auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
                                                                width:side
                                                               height:side
                                                            mipmapped:NO];
    d.storageMode = MTLStorageModePrivate;
    d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
    relief = [gpu newTextureWithDescriptor:d];
    if (!relief)
      throw std::runtime_error("Horizon allocation failed");
  }
  // This inexpensive proxy is independent of the view and of mesh LOD. The
  // GPU adds the measured topography, dynamic shadow map and material colors.
  void scatter(id<MTLDevice> gpu, const Land &land, V3 center, const vector<Instance> *objects) {
    origin = {center.x - 50.f, 5.f * roundf(center.y / 5.f) - 17.5f, center.z - 50.f};
    vector<uint8_t> grid(side * side * rows);
    auto stamp = [&](V3 world, V3 ext, uint8_t material, bool round) {
      V3 p = (world - origin) / unit - .5f, r = ext / unit;
      if (p.x + r.x < 0 || p.x - r.x >= side || p.z + r.z < 0 || p.z - r.z >= side || p.y + r.y < 0 ||
          p.y - r.y >= rows)
        return;
      r = simd_max(r, V3{.56f, .56f, .56f});
      for (int k = std::max(0, int(ceilf(p.z - r.z))); k <= std::min(side - 1, int(p.z + r.z)); ++k)
        for (int i = std::max(0, int(ceilf(p.x - r.x))); i <= std::min(side - 1, int(p.x + r.x)); ++i) {
          float t = sq((i - p.x) / r.x) + sq((k - p.z) / r.z);
          if (round && t > 1.f)
            continue;
          float h = round ? r.y * sqrtf(1.f - t) : r.y;
          for (int j = std::max(0, int(ceilf(p.y - h))); j <= std::min(rows - 1, int(p.y + h)); ++j)
            grid[(k * rows + j) * side + i] = material;
        }
    };
    for (auto &tree : objects[1]) {
      auto b = tree.pos;
      if (fabsf(b.x - center.x) > 60 || fabsf(b.z - center.z) > 60)
        continue;
      float h = b.w;
      if (tree.info.y < 1) {
        float width = h * (.09f + .065f * tree.info.y);
        stamp(V3{b.x, b.y + .55f * h, b.z}, V3{width, .29f * h, width}, 1, true);
        stamp(V3{b.x, b.y + .81f * h, b.z}, V3{width * .60f, .204f * h, width * .60f}, 1, true);
      } else if (tree.info.y < 2) {
        float width = h * (.27f + .14f * (tree.info.y - 1));
        stamp(V3{b.x, b.y + .68f * h, b.z}, V3{width, .29f * h, width}, 7, true);
      }
      stamp(V3{b.x, b.y + .37f * h, b.z}, V3{.37f, .37f * h, .37f}, 2, false);
    }
    for (auto &rock : objects[5]) {
      auto b = rock.pos;
      if (b.w > .68f)
        stamp(b.xyz, V3{b.w, b.w * rock.info.y, b.w * rock.info.z}, 3, true);
    }
    for (auto &house : cabins) {
      float fl = land.y(house.x, house.z);
      float depth = house.canvas ? 2.76f : 3.30f;
      stamp(V3{house.x, fl + 1.9f, house.z}, V3{house.half, 2.16f, depth}, house.canvas ? 5 : 4, false);
      for (int w : {-1, 1})
        stamp(V3{house.x + w * house.half * .55f, fl + 1.93f, house.z - house.side * (depth + .13f)},
              V3{.71f, .74f, .72f}, 6, false);
    }
    cells = volume(gpu, 1, true);
    [cells replaceRegion:MTLRegionMake3D(0, 0, 0, side, rows, side)
             mipmapLevel:0
                   slice:0
               withBytes:grid.data()
             bytesPerRow:side
           bytesPerImage:side * rows];
  }
  void solve(Command cmd, const Frame &f, Texture __strong *tex) {
    auto dispatch = [&](Compute pipeline, std::initializer_list<Texture> bindings, MTLSize size,
                        MTLSize group) {
      auto enc = [cmd computeCommandEncoder];
      [enc setComputePipelineState:pipeline];
      [enc setBytes:&f length:sizeof(f) atIndex:0];
      int n = 0;
      for (auto t : bindings)
        [enc setTexture:t atIndex:n++];
      [enc dispatchThreads:size threadsPerThreadgroup:group];
      [enc endEncoding];
    };
    dispatch(horizon, {tex[0], tex[1], relief}, MTLSizeMake(side, side, 1), MTLSizeMake(8, 8, 1));
    if (!enabled)
      return;
    dispatch(inject, {relief, cells, tex[16], tex[4], tex[25], tex[24], flux}, MTLSizeMake(side, rows, side),
             MTLSizeMake(8, 4, 2));
    dispatch(gather, {flux, relief, upper, lower}, MTLSizeMake(side / 2, rows / 2, side / 2),
             MTLSizeMake(8, 4, 2));
  }
  void bind(Encoder enc) {
    [enc setFragmentTexture:upper atIndex:32];
    [enc setFragmentTexture:lower atIndex:33];
    [enc setFragmentTexture:relief atIndex:34];
  }
};
