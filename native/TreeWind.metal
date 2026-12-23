// Tree-space joints built by PineMesh. Position stays full precision. Half
// precision attributes and both pivots fit in the original 48-byte stride.
struct PineVertex {
  float4 position;
  half4 normal, material, fork, bud;
};

// A short forked oak bole and a bare snag carry less wind load than a
// tall, needled leader. Use the same compliance for all tiers and passes.
float2 treeLean(float2 root, float h, float seed, bool oak, bool snag, constant Frame &f) {
  return crownLean(root, h, seed, f) * (oak ? .36 : snag ? .41 : 1.);
}

// Normalised deflection of a cantilever. The derivative vanishes at the roots.
// Branches sample the *same chord* as the low-poly bole at their insertion.
float cantilever(float x) {
  return x * x * (1.5 - .5 * x);
}
float socketBend(float y, float h, bool oak) {
  float lo, hi;
  if (oak) {
    lo = .204;
    hi = .26;
  } else {
    lo = y < 1.48 / h ? .59 / h : y < .48 ? 1.48 / h : .48;
    hi = y < 1.48 / h ? 1.48 / h : y < .48 ? .48 : .997;
    if (y < .59 / h) {
      lo = 0.;
      hi = .59 / h;
    }
  }
  return mix(cantilever(lo), cantilever(hi), saturate((y - lo) / max(hi - lo, .001)));
}

// Second-order small-angle rotation. The quadratic term keeps the length of
// the lever arm constant to third order, unlike lateral displacement.
float3 swing(float3 v, float3 w) {
  float3 tangent = cross(w, v);
  return v + tangent + .5 * cross(w, tangent);
}

float3 windBranch(PineVertex b, float2 root, float h, float4 seed, bool oak, bool snag, float d,
                  constant Frame &f, thread float3 &n) {
  float rise = b.position.w;
  float2x2 rot = float2x2(cos(seed.x), sin(seed.x), -sin(seed.x), cos(seed.x));
  float width = .79 + .46 * seed.y;
  float3 local = b.position.xyz;
  local.xz = rot * (local.xz * width);
  n = float3(b.normal.xyz);
  n.xz = rot * n.xz;
  float3 socket = float3(0, rise, 0);
  float2 bend = treeLean(root, h, seed.y, oak, snag, f) / h;
  float2 slope = bend * (rise * (3. - 1.5 * rise));
  float3 rotation = float3(slope.y, 0, -slope.x);

  if (!snag) {
    float t = f.eye.w;
    float angle = seed.x + abs(float(b.fork.w));
    float2 axis = float2(cos(angle), sin(angle));
    float3 stream = float3(f.flow.x, 0, f.flow.y);
    float3 across = float3(stream.z, 0, -stream.x);
    float3 pitch = float3(axis.y, 0, -axis.x);
    float yaw = dot(pitch, stream);
    float flex = float(b.normal.w);
    // The heavy scaffold lags the exposed outer twigs. Sample a travelling
    // gust out on this limb, not at the camera or the centre of the tree.
    float2 sampleAt = root + axis * h * (oak ? .22 : .11);
    float gust = gustAt(sampleAt, f, .20 + .15 * flex);
    float energy = f.flow.z * (.27 + .63 * gust);
    float phase = dot(sampleAt, float2(.31, .17)) + seed.z * 5.7;
    float wave = sin(t * (2.24 + .41 * seed.y) + phase - flex * .7);
    float twist = sin(t * 3.61 + angle * 2.3 + phase * .8 - flex);
    float force = energy * flex * (oak ? .019 : .074);
    rotation += force * (across * (oak ? .87 : .31) + pitch * (.47 * wave + .23 * twist) +
                         float3(0, yaw * (.93 + .31 * wave), 0));

    // Follow the hierarchy from the tip inwards. Each child rotates about
    // its own socket before inheriting the parent's full motion.
    float detail = 1. - smoothstep(36., 84., d);
    if (b.fork.y < 0.h && b.material.x >= 0.h && detail > 0.) {
      // Opposite sides of the large conifer fans flex around their spine.
      float side = dot(pitch.xz, local.xz);
      float3 spine = float3(axis.x, 0, axis.y);
      float flap = sin(t * 5.46 + phase + side * h * 2.1 - flex);
      float3 roll = spine * (flap * .064 * energy * detail);
      float3 edge = pitch * side;
      local += swing(edge, roll) - edge;
      n = swing(n, roll);
    } else if (b.fork.y >= 0.h && detail > 0.) {
      float3 fork = float3(b.fork.xyz);
      fork.xz = rot * (fork.xz * width);
      float3 arm = local - fork;
      float travel = dot(fork, float3(3.3, 5.1, 1.91)) * h;
      travel += b.fork.w < 0.h ? 2.37 : 0.;
      // Small eddies vary across the fork while the large-scale load
      // on the parent limb remains continuous at the joint.
      energy *= .96 + .24 * sin(t * 2.63 + travel * .62 + phase);
      float sway = sin(t * 4.37 + phase + travel);
      float flick = sin(t * (5.73 + .8 * seed.w) + travel * 1.31 - angle);
      float3 lateral =
          (.033 * across + pitch * (.019 * sway + .011 * flick) + float3(0, .029 * yaw + .017 * flick, 0)) *
          energy * detail;
      float fine = 1. - smoothstep(15., 42., d);
      if (fine > 0.) {
        bool terminal = b.bud.y >= 0.h;
        float3 joint = float3(b.bud.xyz);
        joint.xz = rot * (joint.xz * width);
        float3 offset = terminal ? local - joint : arm;
        float seedling = float(b.bud.w) + travel * .72;
        float3 tip = float3(0);
        if (terminal) {
          float a = sin(t * (6.1 + seed.y) + seedling + .69 * sway);
          float c = sin(t * 8.43 + seedling * 2.7);
          tip = (.032 * a + .013 * flick) * across + .025 * c * stream + float3(0, .033 * c + .014 * a, 0);
        }
        // Flex the two wings of a spray independently. Spatial phase varies
        // continuously across the folds and is fixed in undeformed tree space.
        if (b.material.x >= 0.h && b.material.x <= 1.h) {
          float localPhase = dot(offset, float3(5.1, 3.7, 7.1)) * h;
          float ripple = sin(t * 10.7 + seedling + localPhase + flick * .63);
          float flutter = sin(t * 14.2 + localPhase * .73 + angle);
          float edge = oak ? abs(float(b.material.x) - .25) * 4. : .78;
          tip += edge * ((.010 * ripple + .007 * flutter) * stream + .007 * flutter * pitch);
        } else if (b.material.x > 1.h) {
          // Siblings share the bend of their twig. A phase stored in the
          // pigment separates individual blades. Zero displacement at the
          // base keeps every petiole and needle attached to its own joint.
          float a = seedling + 26.3 * float(b.material.z);
          float pulse = sin(t * (9.2 + 1.7 * seed.z) + a + .58 * flick);
          float curl = sin(t * 13.4 + 1.53 * a + .48 * pulse);
          float v = saturate(float(b.material.y));
          float u = float(b.material.x) - 2.5;
          float bend = (.76 * pulse + .56 * curl * u) * v * energy * fine;
          arm += (oak ? .0027 : .00058) * v * bend * (across + float3(0, .68, 0));
          n = swing(n, pitch * (bend * (oak ? .215 : .058)));
        }
        tip *= energy * fine;
        arm += swing(offset, tip) - offset;
        n = swing(n, tip);
      }
      local = fork + swing(arm, lateral);
      n = swing(n, lateral);
    }
  }

  local = socket + swing(local - socket, rotation);
  n = swing(n, rotation);
  local.xz += trunkLean(seed, rise) + bend * socketBend(rise, h, oak);
  if (oak) {
    // The oak stem has a permanent crook between rings .204 and .260.
    float crook = (.26 - rise) * (.027 * sin(.204 / .26 * PI) / .056);
    local.xz += float2(cos(seed.x), sin(seed.x)) * crook;
  }
  return local;
}
