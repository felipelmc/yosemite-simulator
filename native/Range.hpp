#pragma once
// Sun-aligned, world-centred light cache covering the entire 27 x 19 km
// elevation model at every sun angle. It only changes when the sun moves.
struct RangeLight {
  static constexpr int side = 3072;
  id<MTLComputePipelineState> sweep;
  Texture ridges;
  V4 basis{};
  V3 lastSun{};
  void load(id<MTLDevice> gpu, id<MTLLibrary> lib) {
    NSError *error = nil;
    auto fn = [lib newFunctionWithName:@"sweepRidges"];
    if (!fn)
      fail(@"sweepRidges");
    sweep = [gpu newComputePipelineStateWithFunction:fn error:&error];
    if (!sweep)
      fail(error.localizedDescription);
    auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
                                                                width:side
                                                               height:side
                                                            mipmapped:NO];
    d.storageMode = MTLStorageModePrivate;
    d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
    ridges = [gpu newTextureWithDescriptor:d];
    if (!ridges)
      throw std::runtime_error("Failed to allocate ridge lighting");
  }
  void update(Command cmd, Frame &f, Texture dem) {
    V3 sun = f.light.xyz;
    bool moved = simd_length(sun - lastSun) > .00001f;
    if (moved) {
      V2 axis = simd_normalize(-sun.xz);
      basis = {axis.x, axis.y, sun.y / simd_length(sun.xz), side * 11.f};
      lastSun = sun;
    }
    f.solar = basis;
    if (!moved)
      return;
    auto enc = [cmd computeCommandEncoder];
    [enc setComputePipelineState:sweep];
    [enc setBytes:&f length:sizeof(f) atIndex:0];
    [enc setTexture:dem atIndex:0];
    [enc setTexture:ridges atIndex:1];
    [enc dispatchThreadgroups:MTLSizeMake(1, side, 1) threadsPerThreadgroup:MTLSizeMake(256, 1, 1)];
    [enc endEncoding];
  }
};
