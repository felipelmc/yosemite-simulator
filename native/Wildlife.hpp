#pragma once
#include "Details.hpp"

// El Capitan Meadow. Positions and lengths in metres, angles in radians.
// Simulation and geometry are separate so shadows, reflections, stills and
// binoculars all use precisely the same animal and the same instant.
struct Wildlife {
  // A hoof is fixed to the terrain between touchdown and lift-off. Swing
  // state belongs to the simulation so camera passes cannot advance it.
  struct Foot {
    V2 point{}, start{}, target{};
    float heading = 0, startYaw = 0, yaw = 0, lift = 0, age = 0, duration = 0, amplitude = 0;
    bool raised = false, released = false;
  };
  struct Deer {
    V2 home;
    float heading, size;
    V2 pos = home, residue = {};
    float speed = 0, phase = 0, alert = 0, flee = 0, look = 0;
    float facing = heading, decision = 0, desiredSpeed = 0, pivot = 0;
    int sequence = 0;
    std::array<Foot, 4> feet{};
    bool posed = false;
    float feeding = 0, feedRate = 0, reach = 0, reachRate = 0;
    float walk = 0, bound = 0, roll = 0, rise = 0, riseRate = 0;
    float turnRate = 0, gazeRate = 0;
    float acceleration = 0, liftRate = 0, nod = 0, pitch = 0, lean = 0;
    float earL = 0, earR = 0, trot = 0, react = 0, warn = 0, attend = 0, interest = 0;
    float route = 0, clearance = 16.f, alarmTime = 0;
    int glance = 0;
    V2 patch{}, escape{};
  };
  std::array<Deer, 3> herd{{{{10552.1f, 10925.5f}, .09f, 1.085f},
                            {{10557.3f, 10923.1f}, 2.85f, .97f},
                            {{10546.9f, 10924.0f}, -.44f, .84f}}};
  vector<DetailVertex> vertices;
  // Rest coordinates are independent of motion and observer distance.
  std::array<vector<V2>, 3> coatUV;
  std::array<vector<float>, 3> legArea;
  double clock = 0;
  float alarm = 0, climb = 0;
  static constexpr float tau = 6.283185307f;
  static V2 direction(float a) { return {cosf(a), sinf(a)}; }
  static float turn(float angle) { return remainderf(angle, tau); }
  static V2 unit(V2 p) { return p / std::max(.001f, simd_length(p)); }
  static V3 blend(V3 a, V3 b, float t) { return a + (b - a) * t; }

  // A static cache of the trees surrounding the meadow, independent of which
  // player's collision cell happens to be loaded as an animal runs away.
  vector<Stone> timber;
  void index(const Land &land) {
    if (!timber.empty())
      return;
    for (auto cell : land.cells) {
      if (sq(cell.x - spots[2].x) + sq(cell.z - spots[2].z) > sq(224))
        continue;
      for (int i = cell.first; i < cell.first + cell.n; ++i) {
        auto &tree = land.trees[i];
        if (sq(tree.pos.x - spots[2].x) + sq(tree.pos.z - spots[2].z) < sq(102))
          timber.push_back({tree.pos.x, tree.pos.z,
                            tree.pos.w * (.012f + .008f * tree.info.z) *
                                (tree.info.y >= 1 && tree.info.y < 2 ? 1.66f : 1.f)});
      }
    }
  }
  bool clear(const Land &land, V2 p) const {
    if (sq(p.x - spots[2].x) + sq(p.y - spots[2].z) > sq(85) || built(p.x, p.y) ||
        land.sample(p.x, p.y).wet > .05f || land.grade(p.x, p.y) > .37f)
      return false;
    auto freeOf = [&](const vector<Stone> &objects) {
      for (auto &o : objects)
        if (sq(o.x - p.x) + sq(o.z - p.y) < sq(o.r + 1.07f))
          return false;
      return true;
    };
    return freeOf(timber) && freeOf(land.solid);
  }
  static float relax(float x, float target, float frequency, float dt) {
    return lerp(x, target, 1.f - expf(-frequency * dt));
  }
  static void spring(float &x, float &velocity, float target, float frequency, float dt) {
    float error = x - target, impulse = velocity + frequency * error;
    float decay = expf(-frequency * dt);
    x = target + (error + impulse * dt) * decay;
    velocity = (velocity - impulse * frequency * dt) * decay;
  }
  static V2 restOffset(bool rear, float side) {
    return {(rear ? -.447f : .382f) + (rear ? -.067f : .054f) * side, side * (rear ? .107f : .113f)};
  }
  static V2 footSite(const Deer &d, bool rear, float side, float yaw, float lead, float stride) {
    V2 rest = restOffset(rear, side);
    V2 x = direction(yaw), z = {-x.y, x.x};
    float home = lerp(rest.x, rear ? -.433f : .36f, stride);
    return d.pos + d.size * (x * (home + lead) + z * rest.y);
  }
  void articulate(Deer &d, int id, float dt) {
    // Independent bouts of browsing. Alarm lifts the head promptly, then
    // the weight of the neck settles more slowly back into the grass.
    float t = float(clock);
    float browse = .55f +
                   .64f * sinf(t * (.672f + .041f * id) + 2.46f * id - 1.58f + .42f * sinf(.37f * t + id)) +
                   .18f * sinf(t * 1.33f + id);
    float wanted = smooth(.12f, .86f, browse) * (1.f - d.alert) * (1.f - smooth(.15f, .83f, d.speed));
    if (!d.posed) {
      d.feeding = wanted;
      d.reach = wanted;
    }
    spring(d.feeding, d.feedRate, wanted, wanted < d.feeding ? 9.8f : 5.8f, dt);
    spring(d.reach, d.reachRate, d.feeding, 14.f, dt);
    d.walk = relax(d.walk, smooth(.025f, .41f, d.speed), 12, dt);
    // Walk, diagonal trot, then the paired bounds of a fleeing mule
    // deer. Interpolate the timing as the animal gathers or slows down.
    d.trot = relax(d.trot, smooth(.76f, 2.04f, d.speed), 9.f, dt);
    d.bound = relax(d.bound, smooth(2.09f, 4.53f, d.speed), 9.f, dt);
    float speed = d.speed / d.size, run = d.bound;
    float step = lerp(lerp(.865f, 1.39f, d.trot), 2.18f, run);
    step *= 1.f + .024f * sinf(t * .89f + id * 2.f) + .016f * (id - 1);
    float cadence = speed / step + .105f * fabsf(d.turnRate) * (1.f - run);
    float stance = lerp(lerp(.652f, .429f, d.trot), .242f, run);
    d.phase = fmodf(d.phase + dt * cadence, 1.f);
    float heave = 0, rock = 0, foreLift = 0;
    for (int i = 0; i < 4; ++i) {
      Foot &f = d.feet[i];
      bool rear = i & 1;
      float side = i < 2 ? -1.f : 1.f;
      V2 neutral = footSite(d, rear, side, d.heading, 0, d.walk);
      if (!d.posed) {
        f.point = neutral;
        f.heading = d.heading;
      }
      V2 error = (f.point - neutral) / d.size;
      V2 facing = direction(d.heading), across = {-facing.y, facing.x};
      float fore = simd_dot(error, facing), lateral = simd_dot(error, across);
      float beat = (side < 0 ? .5f : 0) + (rear ? .25f : 0);
      float diagonal = (side < 0) != rear ? .5f : 0;
      float bound = (rear ? .018f : .146f) + side * (.026f + .009f * sinf(t * .76f + id));
      float cycle = d.phase + beat + d.trot * remainderf(diagonal - beat, 1.f) +
                    run * remainderf(bound - diagonal, 1.f);
      cycle -= floorf(cycle);
      bool released = cycle > stance;
      // When turning back on itself a deer can leave a hind hoof
      // ahead of its hip. Unload it before the pelvis crosses the foot.
      bool overdue = fore < -.298f || fore > .327f || (fore > .225f && fabsf(d.turnRate) > 1.23f) ||
                     fabsf(lateral) > .119f || side * lateral < -.068f;
      bool settle = speed < .04f && d.pivot < .05f && simd_length(error) > .179f;
      f.age += dt;
      if (!f.raised &&
          (overdue || (settle && f.age > .32f + .093f * i) || (released && !f.released && cadence > .07f))) {
        f.raised = true;
        f.start = f.point;
        f.startYaw = f.heading;
        f.age = 0;
        // A hoof which had to step early during a turn gently recovers
        // its beat over the next strides, rather than staying out of phase.
        float adjust = clamp(remainderf(stance - cycle, 1.f), -.12f, .13f);
        f.duration = clamp((1.f - stance + adjust * d.trot) / std::max(.1f, cadence), .16f, .376f);
        f.duration *= 1.f + .017f * side * clamp(d.turnRate, -1.f, 1.f);
        if (fabsf(d.turnRate) > 1.f)
          f.duration = lerp(f.duration, .155f, smooth(1.f, 3.9f, fabsf(d.turnRate)));
        if (settle)
          f.duration = .29f;
        float height = lerp(lerp(.072f, .139f, d.trot), rear ? .258f : .279f, run);
        f.amplitude = settle ? .042f : height * (.966f + .068f * hash(id, i, 788));
      }
      f.released = released;
      if (f.raised) {
        float u = clamp(f.age / f.duration, 0.f, 1.f), remain = f.duration * (1 - u);
        // Forecast the next footprint only while the hoof is in the air.
        // Freeze the landing point before contact to decouple tracking,
        // camera rate and the last few millimetres of the downswing.
        if (u < .91f) {
          float yaw = d.heading + clamp(d.turnRate * remain, -.45f, .45f);
          float ahead = std::min(.292f, speed * .5f * stance / std::max(.64f, cadence));
          ahead *= 1.f - .57f * smooth(1.f, 3.7f, fabsf(d.turnRate));
          // Follow the turn along a curved path. The body advances along
          // the mean tangent, whereas the hoof lands facing the new heading.
          V2 target = footSite(d, rear, side, yaw, ahead, d.walk) +
                      direction(.5f * (yaw + d.heading)) * (d.size * remain * speed);
          float follow = f.age == 0 ? 1.f : 1.f - expf(-dt * 41.f * (1.f - smooth(.66f, .91f, u)));
          f.target += (target - f.target) * follow;
          f.yaw = yaw;
        }
        float blend = smooth(.043f, .954f, u);
        f.point = f.start + (f.target - f.start) * blend;
        f.heading = f.startYaw + turn(f.yaw - f.startYaw) * blend;
        float arc = std::max(0.f, sinf(.5f * tau * u));
        float fold = 1.f + (rear ? -.10f : .13f) * cosf(u * tau * .5f);
        f.lift = f.amplitude * arc * sqrtf(arc) * fold;
        // Only steer the foot in mid-air. Keep it on its own side of
        // the body during tight turns and ease into the locked contact.
        float air = smooth(.05f, .78f, arc);
        V2 excursion = (f.point - neutral) / d.size;
        float out = side * simd_dot(excursion, across), reach = simd_dot(excursion, facing);
        float limit = out < 0 ? .053f : .107f;
        float slack = std::max(0.f, fabsf(reach) - .25f);
        float shorten = slack - .104f * tanhf(slack / .104f);
        f.point +=
            d.size * air *
            (across * (side * (limit * tanhf(out / limit) - out)) - facing * copysignf(shorten, reach));
        if (u >= 1.f) {
          f.age = 0;
          f.raised = false;
          f.lift = 0;
        }
      }
      heave += f.lift;
      rock += f.lift * side;
      foreLift += rear ? -f.lift : f.lift;
    }
    // Keep the centre of mass moving through the suspension phase.
    // Filtering the sum of the loads avoids a sharp cusp when the lowest
    // of four hooves changes. The shoulders settle before the haunches.
    float airborne = smooth(.083f, .827f, heave);
    float lift =
        run * (.169f * airborne - .039f) + d.walk * (1.f - run) * .012f * sinf((d.phase - .17f) * tau * 2);
    spring(d.rise, d.riseRate, lift, 29.f, dt);
    d.roll = relax(d.roll, rock * .068f, 16.f, dt);
    d.pitch = relax(d.pitch, .146f * foreLift + .005f * d.acceleration, 16.f, dt);
    d.lean = relax(d.lean, .075f * tanhf(d.speed * d.turnRate * .115f), 11.f, dt);
    spring(d.nod, d.liftRate, d.rise + .38f * d.pitch, 17.f, dt);
    d.posed = true;
  }
  // Reassess a short fan of routes before the animal commits its body
  // to a turn. Cost includes steering momentum as well as the destination.
  void steer(const Land &land, Deer &d, V2 goal, float dt) {
    d.route -= dt;
    if (d.route > 0)
      return;
    d.route = d.flee > 0 ? .126f : .274f;
    float yaw = turn(atan2f(goal.y, goal.x) - d.heading);
    if (fabsf(yaw) > 2.49f && fabsf(d.turnRate) > .45f)
      yaw = copysignf(fabsf(yaw), d.turnRate);
    float anticipate = clamp(d.turnRate * .18f, -.46f, .46f);
    float horizon = 1.57f + d.speed * (.32f + d.speed * .111f);
    float best = -10.f, bearing = d.heading;
    d.clearance = horizon;
    for (int k = 0; k < 21; k++) {
      float a = k ? yaw + ((k + 1) / 2) * (k % 2 ? .31f : -.31f) : anticipate;
      float bend = turn(a);
      float score = cosf(a - yaw) + .26f * cosf(a - anticipate) + .13f * cosf(a - d.facing + d.heading);
      if (k && score <= best)
        continue;
      V2 v = direction(d.heading + a);
      float free = horizon;
      for (float r = .28f; r < horizon; r += .46f)
        if (!clear(land, d.pos + v * r)) {
          free = r - .23f;
          break;
        }
      if (!k)
        d.clearance = free;
      score -= 3.f * (1.f - free / horizon);
      if (score > best) {
        best = score;
        bearing = d.heading + bend;
      }
    }
    d.facing = bearing;
  }
  void step(const Land &land, const Walker &visitor, int id, float dt) {
    auto &d = herd[id];
    V2 away = d.pos - V2{visitor.x, visitor.z};
    float distance = simd_length(away);
    float approach = simd_dot(unit(away), V2{visitor.vx, visitor.vz});
    float danger = (visitor.cycling ? 13.5f : 7.1f) + std::max(0.f, approach) * .89f;
    float time = float(clock);
    V2 facing = direction(d.heading);
    V2 toGroup = {}, flow = {}, avoid = {}, signal = {};
    float followers = 0, warning = 0;
    // Read where neighbours are going. Keep a personal space around
    // each animal and let a startled animal warn the others only once.
    for (auto &other : herd)
      if (&other != &d) {
        V2 delta = other.pos - d.pos;
        float r = simd_length(delta);
        V2 motion = direction(other.heading) * other.speed;
        V2 ahead = delta + (motion - facing * d.speed) * .33f;
        toGroup += .5f * delta;
        flow += motion * .5f;
        avoid -= unit(ahead) * (1.f - smooth(1.48f, 4.1f, simd_length(ahead)));
        avoid -= unit(delta) * (1.f - smooth(1.52f, 3.25f, r));
        if (other.warn > 0 && r < 17.f) {
          warning = std::max(warning, smooth(17.f, 5.f, r));
          signal += other.escape;
        }
        followers += smooth(.45f, 2.f, other.speed);
      }
    bool direct = distance < danger;
    bool alarmed = direct || warning > .13f;
    d.warn = std::max(0.f, d.warn - dt);
    if (direct)
      d.warn = .46f;
    float previous = d.flee;
    d.flee = std::max(0.f, d.flee - dt);
    if (alarmed) {
      if (previous <= 0) {
        d.react = direct ? .065f + .06f * id : .24f + .083f * id;
        d.alarmTime = 0;
        d.decision = 0;
        d.route = 0;
      }
      d.flee = std::max(d.flee, direct ? 3.06f + .26f * id : 2.43f + .21f * id);
      V2 escape = direct ? unit(away) : unit(signal + unit(away) * .36f);
      if (previous <= 0)
        d.escape = escape;
      else
        d.escape += (escape - d.escape) * (1.f - expf(-dt * 4.2f));
    }
    d.react = std::max(0.f, d.react - dt);
    bool fleeing = d.flee > 0;
    float vigilance = fleeing ? 1.f : 1.f - smooth(danger + 3.f, danger + (id == 0 ? 11.f : 6.f), distance);
    d.alert = relax(d.alert, vigilance, vigilance > d.alert ? 7.3f : 1.33f, dt);
    d.decision -= dt;
    V2 home = d.home - d.pos;
    float drift = simd_length(home);
    float separation = simd_length(toGroup);
    V2 goal;
    if (fleeing) {
      d.alarmTime += dt;
      d.decision = 0;
      // The first bounds commit to an escape line. As the threat recedes,
      // gather alongside the herd rather than brake and spin to face home.
      float gather = smooth(2.28f, .14f, d.flee);
      V2 axis = unit(d.escape);
      V2 flank = {-axis.y, axis.x};
      float fan = .24f * sinf(id * 2.12f - .56f + d.alarmTime * .41f);
      goal = axis * (1.f - .79f * gather) + flank * fan + facing * (.38f + .49f * gather) +
             unit(flow) * (.25f + .15f * followers) +
             unit(toGroup) * smooth(5.f, 17.f, separation) * (.29f + .62f * gather) +
             unit(home) * smooth(45.f, 70.f, drift) * 2.4f;
      float sprint = 5.76f * (.96f + .036f * cosf(d.alarmTime * 1.29f + id) + .021f * (1 - id));
      d.desiredSpeed = lerp(1.21f, sprint, smooth(.13f, 2.03f, d.flee));
    } else {
      // Browse, walk a few paces to a new patch, or drift back together.
      // A decision lasts several seconds, independent of path avoidance.
      if (d.decision <= 0) {
        int n = d.sequence++;
        bool walking = drift > 10 || separation > 12 || (n && hash(n, id, 77) < .48f);
        d.decision = walking ? 2.4f + hash(id, n, 47) * 3.16f : 3.18f + hash(id, n, 73) * 4.92f;
        float wander = d.heading + (hash(id, n, 13) - .5f) * 2.4f;
        V2 aim = direction(wander) + unit(home) * smooth(5, 14, drift) * 1.81f +
                 unit(toGroup) * smooth(6, 13, separation) * 1.33f;
        d.patch = d.pos + unit(aim) * (2.f + hash(id, n, 82) * 4.f);
        d.desiredSpeed = walking ? .56f + hash(id, n, 12) * .53f : 0.f;
        d.route = 0;
      }
      V2 patch = d.patch - d.pos;
      goal = unit(patch) + .26f * facing + unit(flow) * smooth(5, 13, separation) * .39f;
      if (simd_length(patch) < .66f)
        d.desiredSpeed = 0;
    }
    goal += avoid * 1.37f;
    if (d.desiredSpeed > .02f || d.speed > .1f)
      steer(land, d, goal, dt);
    float yaw = turn(d.facing - d.heading);
    float target = d.desiredSpeed * (1.f - (fleeing ? .655f : .46f) * smooth(.27f, 2.49f, fabsf(yaw)));
    if (!fleeing)
      target *= 1.f - smooth(.28f, .82f, d.alert);
    if (d.react > 0)
      target = 0;
    // Brake before an obstacle and load the outside legs before a bend.
    float safe = sqrtf(2.f * 4.6f * std::max(0.f, d.clearance - .24f));
    target = std::min(target, std::max(.26f, safe));
    float push = clamp(4.48f * (target - d.speed), -4.95f, fleeing ? 6.36f : 1.26f);
    d.acceleration = relax(d.acceleration, push, 11.f, dt);
    d.speed = std::max(0.f, d.speed + dt * d.acceleration);
    if (d.speed < .007f && target < .007f)
      d.speed = d.acceleration = 0;
    float maxTurn = std::min(d.speed * 1.38f, lerp(fleeing ? 2.43f : 1.28f, 1.32f, d.bound));
    float wanted = clamp(yaw * 3.36f, -maxTurn, maxTurn);
    d.turnRate += clamp((wanted - d.turnRate) * (1.f - expf(-dt * 9.4f)), -dt * 9.f, dt * 9.f);
    d.turnRate = clamp(d.turnRate, -maxTurn, maxTurn);
    float rotation = d.turnRate * dt;
    d.pivot = relax(d.pivot, smooth(.33f, 1.48f, fabsf(d.turnRate)), 9.f, dt);
    if (d.speed > 0) {
      V2 delta = direction(d.heading + .5f * rotation) * (d.speed * dt) + d.residue;
      V2 next = d.pos + delta;
      bool free = clear(land, next);
      for (auto &other : herd)
        if (&d != &other && simd_length_squared(other.pos - next) < 2.25f)
          free = false;
      if (free) {
        d.heading += rotation;
        d.residue = delta - (next - d.pos);
        d.pos = next;
      } else {
        d.route = d.decision = 0;
        // Last-resort sidestep for a moving neighbour entering the
        // corridor after the route check. Never move through an obstacle.
        bool found = false;
        for (int k = 1; k <= 8 && !found; k++) {
          float angle = d.heading + (k % 2 ? 1 : -1) * ((k + 1) / 2) * .48f;
          V2 path = direction(angle);
          V2 test = d.pos + path * std::max(.08f, d.speed * dt);
          if (!clear(land, test))
            continue;
          bool room = true;
          for (auto &other : herd)
            if (&d != &other && simd_length_squared(other.pos - test) < 2.25f)
              room = false;
          if (!room)
            continue;
          V2 step = path * (dt * std::min(d.speed, .54f)) + d.residue;
          V2 next = d.pos + step;
          if (!clear(land, next))
            continue;
          d.facing = angle;
          d.route = .33f;
          d.speed = std::max(.0f, d.speed - dt * 5.1f);
          d.acceleration = -5.1f;
          d.heading += clamp(turn(angle - d.heading), -d.speed * dt, d.speed * dt);
          d.residue = step - (next - d.pos);
          d.pos = next;
          found = true;
        }
        if (!found) {
          d.speed = d.acceleration = d.turnRate = 0;
          d.residue = {};
        }
      }
    }
    // Attend to separate sounds, carry the eyes into a turn before the
    // chest, and glance back once the first rush has passed.
    d.attend -= dt;
    if (d.attend <= 0) {
      int n = d.glance++;
      d.attend = 1.16f + 2.96f * hash(n, id, 33);
      d.interest = (hash(id, n, 83) - .5f) * .94f;
    }
    float look = clamp(turn(atan2f(-away.y, -away.x) - d.heading), -1.04f, 1.04f);
    float aim = lerp(d.interest, look, d.alert);
    if (fleeing) {
      float check = smooth(1.85f, .97f, d.flee) * smooth(.05f, .47f, d.flee);
      aim = lerp(clamp(.29f * yaw + .092f * d.turnRate, -.58f, .58f), look, .73f * check);
    }
    spring(d.look, d.gazeRate, aim, 8.9f, dt);
    d.earL = relax(d.earL, clamp(-look, -.73f, .99f) * d.alert + .43f * d.interest, 14.f, dt);
    d.earR = relax(d.earR, clamp(look, -.73f, .99f) * d.alert - .43f * d.interest, 11.f, dt);
    articulate(d, id, dt);
  }
  void advance(const Land &land, const Walker &visitor, double dt) {
    if (visitor.range(2) > 550)
      return;
    index(land);
    // Substeps avoid tunnelling and keep gait stable even during slow frames.
    int steps = std::max(1, (int)ceil(dt * 60));
    for (int n = 0; n < steps; n++) {
      float delta = dt / steps;
      clock += delta;
      bool startled = false;
      for (int i = 0; i < 3; i++) {
        step(land, visitor, i, delta);
        startled |= herd[i].flee > 0;
      }
      // Two successive filters ramp the birds' vertical speed up and down.
      // A short burst of powered flight, then a much slower gliding descent.
      alarm = lerp(alarm, startled ? 1.f : 0.f, 1 - expf(-delta * (startled ? 2.7f : .29f)));
      climb = lerp(climb, alarm, 1 - expf(-delta * .84f));
    }
  }
  // A skin is lofted through asymmetric cross sections. Body-space X runs
  // from the rump to the muzzle, Y is up, Z crosses the animal's back.
  struct Section {
    V3 p;
    float depth, width;
    V3 colour;
  };
  struct Skin {
    vector<DetailVertex> &output;
    V3 origin, forward, up, right;
    float scale;
    bool close;
    float detail = 0;
    V3 rotate(V3 v) const { return forward * v.x + up * v.y + right * v.z; }
    // Local for rendering. The terrain queries continue to use the absolute origin.
    V3 reference{};
    vector<float> *bindAreas = nullptr;
    V3 world(V3 v) const { return (origin - reference) + rotate(v) * scale; }
    static V3 norm(V3 v) { return v / sqrtf(std::max(1e-14f, simd_length_squared(v))); }
    DetailVertex at(V3 p, V3 n, V3 c, int material) const {
      return {vec(world(p), p.x + .23f * p.z), vec(rotate(n), p.y - .21f * p.x + .48f * p.z),
              vec(c, float(material))};
    }
    void triangle(const DetailVertex &a, const DetailVertex &b, const DetailVertex &c) {
      output.push_back(a);
      output.push_back(b);
      output.push_back(c);
    }
    enum Marking { Plain, Pelt, Bib, Face, Ear, Haunch, Shoulder, Beam, Jaw, Muzzle };
    static V3 marked(Marking style, V3 c, float vertical, float u) {
      V3 ivory = {.595, .526, .432};
      switch (style) {
      case Pelt:
        c *= 1.f - .39f * smooth(.31, .99, vertical);
        c = blend(c, ivory, .69f * smooth(-.62, -.96, vertical));
        return blend(c, ivory, smooth(.19, .035, u) * smooth(.57, .15, vertical));
      case Haunch:
        return blend(c, ivory,
                     .68f * smooth(-.66, -.98, vertical) * smooth(.44, .07, u) * smooth(.06, .19, u));
      case Bib:
        c *= 1.f - .39f * smooth(.21, .89, vertical) * smooth(.18, .59, u);
        return blend(c, ivory * .75f, smooth(-.39, -.95, vertical) * smooth(.4, .88, u));
      case Face: {
        // Forehead shield, pale orbital halo and chin transition on the skin
        // itself so the markings taper away without separate raised patches.
        float mask = smooth(.29f, .91f, vertical) * smooth(.05, .33, u) * smooth(.77, .48, u);
        c = blend(c, V3{.035, .024, .015}, mask * .82f);
        float halo = sq((u - .387f) * 6.11f) + sq((vertical - .31f) * 2.52f);
        c = blend(c, ivory, .51f * smooth(1.06f, .12f, halo));
        float cheek = smooth(-.38, -.89, vertical) * smooth(.23, .74, u);
        return blend(c, ivory * .83f, cheek);
      }
      case Ear: {
        float rim = smooth(.67, .17, vertical);
        V3 inner = blend({.034, .022, .015}, {.29, .136, .071}, smooth(.08, .71, u));
        inner = blend(inner, ivory * .83f, smooth(.91, .31, vertical));
        c = blend(c, inner, smooth(-.05, .22, vertical));
        return blend(c, {.034, .025, .019},
                     .86f * std::max(smooth(.78, .99, u), rim * smooth(-.32, .0, vertical)));
      }
      case Beam:
        return c;
      case Jaw:
        return blend(c, ivory, smooth(.01, -.89, vertical) * .43f);
      default:
        return c;
      }
    }
    void skin(std::initializer_list<Section> shape, int sides = 10, Marking style = Plain,
              V3 lateral = {0, 0, 1}, int material = 12) {
      auto rings = shape.begin();
      int count = int(shape.size());
      if (count < 2 || count > 18 || sides < 3 || sides > 32)
        return;
      // Interpolate a smooth silhouette between the anatomical landmarks
      // without changing the actual locations of joints or the hoof soles.
      Section smoothed[35];
      if (close && (style != Plain || (material == 14 && sides >= 8))) {
        for (int i = 0; i < count; i++) {
          smoothed[i * 2] = rings[i];
          if (i == 0)
            continue;
          const auto &a = rings[std::max(i - 2, 0)], &b = rings[i - 1], &c = rings[i],
                     &d = rings[std::min(count - 1, i + 1)];
          auto cubic = [](auto a, auto b, auto c, auto d) { return .5625f * (b + c) - .0625f * (a + d); };
          smoothed[i * 2 - 1] = {
              cubic(a.p, b.p, c.p, d.p), std::max(.001f, cubic(a.depth, b.depth, c.depth, d.depth)),
              std::max(.001f, cubic(a.width, b.width, c.width, d.width)), .5f * (b.colour + c.colour)};
        }
        rings = smoothed;
        count = 2 * count - 1;
      }
      if (!close)
        sides = std::max(5, sides * 2 / 3);
      V2 angles[32];
      for (int j = 0; j < sides; j++)
        angles[j] = direction(j * tau / sides);
      // UV is measured in metres along a central streamline and around
      // the surface. Unwrap the seam on the last strip, not across every ring.
      float band = style == Beam                                      ? 2
                   : style == Ear                                     ? 3
                   : style == Face || style == Muzzle || style == Jaw ? 1
                                                                      : 0;
      float radius = .001f;
      for (int i = 0; i < count; ++i)
        radius += .5f * (rings[i].width + rings[i].depth) / count;
      float offset = band * 2.f + .023f;
      float arc = 0;
      V3 pts[35][32];
      for (int i = 0; i < count; ++i) {
        V3 axis = norm(rings[std::min(count - 1, i + 1)].p - rings[std::max(0, i - 1)].p);
        V3 vertical = norm(simd_cross(lateral, axis));
        V3 wide = simd_cross(axis, vertical);
        for (int j = 0; j < sides; ++j) {
          float depth = angles[j].x * rings[i].depth;
          float width = angles[j].y * rings[i].width;
          float u = float(i) / (count - 1);
          if (style == Ear) {
            float raised = smooth(.03, .27, u) * smooth(1, .81, u);
            depth += raised * (.034f * sq(angles[j].y) - .019f);
          } else if (style == Beam) {
            float ridge = 1.f + .052f * sinf(j * tau * 6 / sides + u * 3.6f) +
                          .046f * cosf(j * tau * 3 / sides + u * 1.3f);
            width *= ridge;
            depth *= ridge;
          } else if (style == Face) {
            float orbit = sq((u - .387f) * 7.8f) + sq((angles[j].x - .31f) * 3.31f);
            width *= 1.f - .05f * smooth(.95, .0, orbit);
          }
          pts[i][j] = rings[i].p + vertical * depth + wide * width;
        }
      }
      DetailVertex rows[2][32];
      for (int i = 0; i < count; i++) {
        if (i > 0)
          arc += simd_length(rings[i].p - rings[i - 1].p);
        auto *now = rows[i % 2], *prev = rows[1 - i % 2];
        for (int j = 0; j < sides; ++j) {
          V3 along = pts[std::min(count - 1, i + 1)][j] - pts[std::max(0, i - 1)][j];
          V3 around = pts[i][(j + 1) % sides] - pts[i][(j + sides - 1) % sides];
          V3 normal = norm(simd_cross(around, along));
          float u = float(i) / (count - 1);
          if (style == Shoulder || style == Haunch) {
            // The contour flows from flank to scapula / rump without a hard
            // lighting seam, even as the joint moves under the skin.
            V3 flow = norm(V3{normal.x * .52f, normal.y * .68f, rings[i].p.z * 8.f});
            normal = norm(blend(normal, flow, .93f * smooth(.33f, .08f, u)));
          }
          V3 color = marked(style, rings[i].colour, angles[j].x, u);
          if (style == Bib || style == Pelt) {
            // The lower neck and brisket share one broad mass. Use its
            // normal at the boundary even when the animal turns its head.
            float weight = style == Bib ? smooth(.49, .19, u) : smooth(.54, .81, u);
            V3 center = style == Bib ? rings[1].p - V3{-.01f, .066f, 0} : rings[count - 7].p;
            V3 chest = norm((pts[i][j] - center) * V3{.89f, .77f, 1.38f});
            normal = norm(blend(normal, chest, .89f * weight));
          }
          now[j] = at(pts[i][j], normal, color, material);
          now[j].pos.w = arc;
          now[j].normal.w = offset + tau * radius * j / sides;
        }
        if (i == 0 || i == count - 1) {
          V3 n = norm(rings[i].p - rings[i ? i - 1 : 1].p);
          auto center = at(rings[i].p, n, rings[i].colour, material);
          center.pos.w = arc;
          center.normal.w = offset;
          for (int j = 0; j < sides; ++j) {
            int next = (j + 1) % sides;
            triangle(center, now[i ? j : next], now[i ? next : j]);
          }
        }
        if (i)
          for (int j = 0; j < sides; ++j) {
            int next = (j + 1) % sides;
            auto a = prev[next], b = now[next];
            if (!next) {
              a.normal.w += tau * radius;
              b.normal.w += tau * radius;
            }
            triangle(prev[j], a, now[j]);
            triangle(now[j], a, b);
            if (detail > 0 && material == 12 &&
                (style == Pelt || style == Bib || style == Ear || style == Face || style == Haunch ||
                 style == Shoulder || style == Jaw)) {
              // A scattered outer layer of guard hairs breaks the silhouette.
              // Each root stays at fixed barycentric coordinates on the skin.
              int samples = style == Pelt ? 4 : style == Bib || style == Ear ? 3 : 1;
              V3 dir = norm(rings[i].p - rings[i - 1].p);
              if (style == Pelt || style == Face || style == Jaw)
                dir = -dir;
              for (int k = 0; k < samples; k++) {
                float u = hash(i, j, 2 * k + 1), v = hash(j, i, 2 * k + 2);
                V3 root =
                    blend(blend(pts[i - 1][j], pts[i - 1][next], v), blend(pts[i][j], pts[i][next], v), u);
                V3 n = norm(simd_cross(pts[i][next] - pts[i][j], pts[i][j] - pts[i - 1][j]));
                V3 across = norm(simd_cross(n, dir));
                float len = style == Face ? .005f : style == Ear ? .012f : style == Bib ? .024f : .017f;
                float length = len * detail * (.4f + .6f * hash(i, k, j));
                V3 hair = norm(dir + across * (hash(k, j, i) - .5f) * .59f + n * (.26f + .51f * v));
                V3 width = across * (detail * (.00052f + .00085f * u));
                auto base = now[j];
                base.material.xyz = blend(prev[j].material.xyz, now[j].material.xyz, u) * (.62f + .61f * v);
                auto l = base, r = base, t = base;
                l.pos.xyz = world(root - width - n * .00034f);
                r.pos.xyz = world(root + width - n * .00034f);
                t.pos.xyz = world(root + hair * length);
                t.material.xyz *= 1.22f;
                triangle(l, r, t);
              }
            }
          }
      }
    }
    void bead(V3 p, V3 r, V3 tint, int material = 12) {
      skin({{p - V3{r.x, 0, 0}, r.y * .04f, r.z * .04f, tint},
            {p - V3{r.x * .74f, 0, 0}, r.y * .68f, r.z * .68f, tint},
            {p, r.y, r.z, tint},
            {p + V3{r.x * .74f, 0, 0}, r.y * .68f, r.z * .68f, tint},
            {p + V3{r.x, 0, 0}, r.y * .04f, r.z * .04f, tint}},
           8, Plain, {0, 0, 1}, material);
    }
    static V3 between(V3 a, V3 b, float t) { return a + (b - a) * t; }
    float ground(const Land &land, float x, float z) const {
      V3 w = origin + rotate({x, 0, z}) * scale;
      return (land.y(w.x, w.z) - w.y) / (scale * up.y);
    }
    // Torso and legs form one hide. Four windows in the rib and pelvic
    // girdles share an edge loop with the adjoining limb. The normal at
    // every point on a loop sees faces on both sides of the connection.
    struct HidePoint {
      V3 p, colour, sum;
      float u;
    };
    using Barrel = HidePoint[27][24];
    static constexpr int foreBase = 16, hindBase = 2, span = 7, topEdge = 4, bottomEdge = 10;
    static constexpr int rimSize = 2 * (span + bottomEdge - topEdge);
    static bool socket(int i, int j) {
      int angle = j < 12 ? j : 23 - j;
      return angle >= topEdge && angle < bottomEdge &&
             ((i >= hindBase && i < hindBase + span) || (i >= foreBase && i < foreBase + span));
    }
    template <int Rows, int Sides> void surface(HidePoint (&grid)[Rows][Sides], bool barrel, bool draw) {
      // Over the rib cage the coat lies back towards the rump. On a leg
      // the growth axis runs downwards. The first pose binds the chart.
      for (int i = 0; i < Rows - 1; i++) {
        float girth = 0;
        if (draw)
          for (int j = 0; j < Sides; j++)
            girth += simd_distance(grid[i][j].p, grid[i][(j + 1) % Sides].p);
        float band = !barrel && i >= 13 ? 2.f : 0.f;
        auto vertex = [&](const HidePoint &v, int j) {
          auto q = at(v.p, norm(v.sum), v.colour, 12);
          q.pos.w = v.u;
          q.normal.w = band + .027f + girth * (float(j) / Sides);
          return q;
        };
        for (int j = 0; j < Sides; j++) {
          if (barrel && socket(i, j))
            continue;
          int k = (j + 1) % Sides;
          auto &a = grid[i][j], &b = grid[i][k], &c = grid[i + 1][j], &d = grid[i + 1][k];
          if (draw) {
            auto A = vertex(a, j), B = vertex(b, j + 1), C = vertex(c, j), D = vertex(d, j + 1);
            triangle(A, B, C);
            triangle(C, B, D);
          } else {
            // The same area-weighted normal for all four corners avoids
            // diagonal lighting lines across the moving shoulder blade.
            V3 n = simd_cross(b.p - c.p, d.p - a.p);
            a.sum += n;
            b.sum += n;
            c.sum += n;
            d.sum += n;
          }
        }
      }
    }
    template <int N> void cap(HidePoint (&ring)[N], bool reverse) {
      V3 center = {}, normal = {}, colour = {};
      for (auto &p : ring) {
        center += p.p;
        colour += p.colour;
      }
      // The normal of a sealed end follows the winding of the closing
      // loop. Averaging outward side normals reverses flared coronets.
      center /= float(N);
      for (int j = 0; j < N; j++)
        normal += simd_cross(ring[j].p - center, ring[(j + 1) % N].p - center);
      normal = norm(normal) * (reverse ? -1.f : 1.f);
      auto a = at(center, normal, colour / float(N), 12);
      a.pos.w = ring[0].u;
      a.normal.w = .01f;
      for (int j = 0; j < N; j++) {
        auto &p = ring[j], &q = ring[(j + 1) % N];
        auto b = at(p.p, normal, p.colour, 12), c = at(q.p, normal, q.colour, 12);
        b.pos.w = c.pos.w = a.pos.w;
        b.normal.w = c.normal.w = .01f;
        if (reverse)
          triangle(a, c, b);
        else
          triangle(a, b, c);
      }
    }
    void barrelShape(Barrel &barrel, const Section (&shape)[14], const Deer &d) {
      auto ring = shape;
      V2 facing = direction(d.heading);
      float pressBySide[2], reachBySide[2], hipBySide[2];
      for (int side = 0; side < 2; side++) {
        auto &hoof = d.feet[side * 2];
        auto &hind = d.feet[side * 2 + 1];
        float protract = d.posed ? simd_dot(hind.point - d.pos, facing) / d.size + .433f : 0.f;
        hipBySide[side] = .044f + .026f * tanhf((protract + .56f * hind.lift) / .215f);
        pressBySide[side] = 1.f - smooth(.001f, .15f, hoof.lift);
        reachBySide[side] =
            d.posed ? clamp(simd_dot(hoof.point - d.pos, facing) / d.size - .36f, -.36f, .36f) : 0.f;
      }
      for (int i = 0; i < 27; i++) {
        int k = i / 2;
        Section station = ring[k];
        if (i & 1) {
          auto &a = ring[std::max(k - 1, 0)], &b = ring[k], &c = ring[k + 1], &e = ring[std::min(13, k + 2)];
          auto spline = [](auto a, auto b, auto c, auto e) { return .5625f * (b + c) - .0625f * (a + e); };
          station = {spline(a.p, b.p, c.p, e.p), spline(a.depth, b.depth, c.depth, e.depth),
                     spline(a.width, b.width, c.width, e.width), .5f * (b.colour + c.colour)};
        }
        for (int j = 0; j < 24; j++) {
          V2 r = direction(tau * j / 24);
          float x = station.p.x;
          // A raised spine, hollow flank and a deeper, narrower brisket.
          float brisket = smooth(.08f, .31f, x) * smooth(-.16f, -.88f, r.x);
          float flank = smooth(-.34f, -.19f, x) * smooth(.01f, -.19f, x) * smooth(.58f, -.44f, r.x);
          float withers = smooth(-.18f, .23f, x) * smooth(.49f, .19f, x) * smooth(.72f, 1.f, r.x);
          float side = smooth(-.58f, .58f, r.y);
          float press = lerp(pressBySide[0], pressBySide[1], side);
          V3 p =
              station.p +
              V3{0, station.depth * r.x + withers * (.009f + .006f * press) + flank * .009f + brisket * .022f,
                 (station.width - brisket * .016f - flank * .016f + withers * .009f * press) * r.y};
          // Leave a narrow central strip of brisket and belly. It meets
          // the inner surfaces of the limbs with a rounded undercut.
          int angle = std::min(j, 24 - j);
          float outer = j > 12 ? -1.f : 1.f;
          float roots = std::max(smooth(.036f, .16f, x) * smooth(.513f, .408f, x),
                                 smooth(-.589f, -.539f, x) * smooth(-.108f, -.219f, x));
          if (angle >= 10) {
            p.z = lerp(p.z, station.p.z + outer * (12 - angle) * .011f, roots);
            p.y += roots * (angle == 10 ? .004f : angle == 11 ? .026f : .033f);
          }
          float scapula = smooth(.07f, .27f, x) * smooth(.50f, .26f, x) * smooth(.76f, .97f, p.y - d.rise);
          float travel = lerp(reachBySide[0], reachBySide[1], side);
          // Carry the skin of the flank over the advancing thigh.
          float hip = smooth(-.50f, -.238f, x) * smooth(.04f, -.241f, x);
          p.x += hip * lerp(hipBySide[0], hipBySide[1], side);
          float slide = smooth(-.059f, .142f, x) * smooth(.34f, .139f, x);
          p.x -= slide * (.024f - .018f * tanhf(travel / .19f));
          p.x += scapula * (.012f - .084f * travel);
          p.z += outer * scapula * (.005f + .009f * press) * fabsf(r.y);
          V3 tint = marked(Pelt, station.colour, r.x, i / 26.f);
          barrel[i][j] = {p, tint, {}, x + .592f};
        }
      }
      surface(barrel, true, false);
    }
    // In-plane area constraints. A soft band allows the coat to move
    // over a flexing joint but resists collapse on the inside of a bend.
    // End rings are fixed to the barrel and coronet. No change to winding,
    // UV or identity of any follicle, and no pose history to feed back.
    template <int Rows, int Sides> void preserveArea(HidePoint (&grid)[Rows][Sides], int foot) {
      if (!bindAreas)
        return;
      constexpr int faces = (Rows - 1) * Sides * 2;
      size_t first = faces * foot;
      auto &bind = *bindAreas;
      bool capture = bind.size() < first + faces;
      if (capture)
        bind.resize(first + faces);
      V3 normals[faces];
      int pass = 0;
      auto project = [&](V3 &a, V3 &b, V3 &c, int key, float wa, float wb, float wc) {
        V3 ab = b - a, ac = c - a, n = simd_cross(ab, ac);
        float area2 = simd_length_squared(n);
        float &reference = bind[first + key];
        if (capture) {
          reference = sqrtf(area2);
          return;
        }
        if (pass == 0) {
          normals[key] = norm(n);
          return;
        }
        float area = simd_dot(n, normals[key]);
        // The broad shoulder needs a firmer restraint than the long
        // narrow strips along the cannon bone and flexor tendons.
        bool upperLimb = key < 12 * Sides;
        float lower = (upperLimb ? .81f : .738f) * reference, upper = 1.64f * reference;
        if (area >= lower && area <= upper)
          return;
        n = normals[key];
        V3 db = simd_cross(ac, n), dc = simd_cross(n, ab), da = -db - dc;
        float sum =
            wa * simd_length_squared(da) + wb * simd_length_squared(db) + wc * simd_length_squared(dc);
        float lambda =
            (upperLimb ? .701f : .49f) * (clamp(area, lower, upper) - area) / std::max(sum, 1.e-9f);
        a += da * (wa * lambda);
        b += db * (wb * lambda);
        c += dc * (wc * lambda);
      };
      for (pass = 0; pass < (capture ? 1 : 5); pass++) {
        for (int i = 0; i < Rows - 1; i++) {
          int r = pass & 1 ? Rows - 2 - i : i;
          if (pass == 4 && r >= 6)
            continue;
          float w0 = r > 0, w1 = r + 2 < Rows;
          for (int k = 0; k < Sides; k++) {
            int j = pass & 1 ? Sides - k - 1 : k, q = (j + 1) % Sides, base = 2 * (r * Sides + j);
            auto &a = grid[r][j].p, &b = grid[r][q].p, &c = grid[r + 1][j].p, &d = grid[r + 1][q].p;
            project(a, b, c, base, w0, w0, w1);
            project(c, b, d, base + 1, w1, w0, w1);
          }
        }
      }
    }
    // The hip, stifle, hock and rear fetlock flex in opposition to the
    // shoulder, elbow, carpus and front fetlock. The sole is pinned in stance.
    void limb(const Land &land, const Deer &d, V3 coat, float s, bool rear, float body, Barrel &barrel) {
      auto &f = d.feet[(s > 0 ? 2 : 0) + (rear ? 1 : 0)];
      V2 sole = d.posed ? f.point : footSite(d, rear, s, d.heading, 0, 0);
      float lift = f.lift;
      float terrain = land.y(sole.x, sole.y);
      V3 delta = {sole.x - d.pos.x, terrain - origin.y, sole.y - d.pos.y};
      V3 toe = V3{simd_dot(delta, forward), simd_dot(delta, up), simd_dot(delta, right)} / scale;
      // Reserve clearance under the upper limb. As the body rises the
      // hoof can tuck higher, without crushing the carpus into the elbow.
      float ceiling = std::max(.034f, body + (rear ? .238f : .203f) - toe.y);
      float excess = std::max(0.f, lift - ceiling);
      lift -= excess - .066f * tanhf(excess / .066f);
      toe.y += .032f + lift;
      float offset = toe.x - (rear ? -.433f : .36f);
      float progress = f.raised ? f.age / f.duration : 0;
      float tuck = lift * (.75f + .23f * cosf(progress * tau * .5f));
      float lateral = toe.z - s * .11f;
      float load = (1.f - smooth(.002f, .118f, lift)) * (.61f + .39f * smooth(.33f, .045f, fabsf(offset)));
      float push = load * smooth(.037f, -.278f, offset);
      V3 ankle = toe + V3{-.041f - .008f * load + tuck * .113f, .088f - .010f * load + tuck * .054f, 0};
      V3 joint = {(rear ? -.389f : .341f) + offset * .093f,
                  body + (rear ? .878f : .847f) + s * d.roll + .046f * lift, s * .095f + lateral * .16f};
      // Translate the shoulder blade with the forward reach. The stifle
      // moves forward as the hind hoof tucks, opposite to the carpus.
      V3 elbow = joint + V3{(rear ? .107f : -.052f) + offset * .24f + tuck * (rear ? .20f : -.045f),
                            (rear ? -.286f : -.308f) + .056f * lift, s * .023f + lateral * .16f};
      // The stifle stays under the pelvis and the elbow under the
      // scapula. The shoulder blade can still slide along the thorax.
      float neutral = rear ? -.309f : .299f;
      float reach = rear ? .094f : .077f;
      elbow.x = neutral + reach * tanhf((elbow.x - neutral) / reach);
      elbow.z = s * (.12f + .026f * tanhf((s * elbow.z - .12f) / .026f));
      elbow.y += d.pitch * elbow.x * .62f;
      elbow.z += d.lean * .26f;
      V3 axis = ankle - elbow;
      float len = std::max(.01f, simd_length(axis));
      float slack = sq(rear ? .27f : .214f) - sq(.5f * len);
      // A soft extension limit keeps the bend continuous at full reach.
      float height = sqrtf(.00039f + .5f * (slack + sqrtf(slack * slack + .000013f)));
      // A continuous angular stop limits the curvature of the inside
      // tendon. The falloff begins before the two bones touch.
      float bend = .494f * len;
      height -= .5f * ((height - bend) + sqrtf(sq(height - bend) + .00044f));
      V3 mid = between(elbow, ankle, rear ? .54f : .51f) +
               V3{-axis.y, axis.x, 0} * ((rear ? -1.f : 1.f) * height / len);
      mid.x += rear ? -.024f : -.011f;
      V3 pale = blend(coat, {.49, .376, .289}, .21f), dark = coat * .54f;
      float flex = smooth(.488f, .287f, len);
      float tension = .52f * load + .35f * flex + .22f * push;
      V3 forearm = between(elbow, mid, .29f) + V3{rear ? -.009f : .004f, 0, .003f * s};
      // Rounded carpus, hock and fetlock. Sweeping cross sections along
      // the arcs keeps the inside of each bend from turning inside out.
      float lower = simd_distance(ankle, mid);
      float arc = std::min(.089f, std::min(.67f * simd_distance(forearm, mid), .429f * lower));
      V3 in = mid + norm(forearm - mid) * arc, out = mid + norm(ankle - mid) * arc;
      V3 heel = ankle + norm(mid - ankle) * std::min(.052f, .244f * lower), cuff = between(ankle, toe, .51f);
      auto hinge = [&](V3 a, V3 pivot, V3 b, float t) {
        return between(between(a, pivot, t), between(pivot, b, t), t);
      };
      // Taper from the triceps or the thigh into the moving forearm or
      // calf, then into the narrow cannon bone and the flexor tendons.
      Section stations[] = {
          {elbow, (rear ? .080f : .060f) + .008f * flex, (rear ? .052f : .046f) + .005f * tension,
           coat * .91f},
          {between(elbow, forearm, .49f), rear ? .073f : .054f, rear ? .049f : .043f, coat * .87f},
          {forearm, (rear ? .062f : .047f) + .006f * tension, (rear ? .043f : .037f) + .004f * tension,
           coat * .89f},
          {between(forearm, in, .32f), rear ? .049f : .038f, rear ? .033f : .030f, pale * .81f},
          {between(forearm, in, .72f), .033f, .023f, pale * .93f},
          {in, .032f, .024f, coat * .97f},
          {hinge(in, mid, out, .25f), .035f, .026f, coat * .87f},
          {hinge(in, mid, out, .50f), .036f, .027f, coat * .68f},
          {hinge(in, mid, out, .75f), .032f, .024f, coat * .79f},
          {out, .026f, .019f, pale * .72f},
          {between(out, heel, .21f), .022f, .017f, pale * .86f},
          {between(out, heel, .54f), .020f, .015f, pale * .94f},
          {between(out, heel, .81f), .020f, .015f, pale * .96f},
          {heel, .024f, .019f, coat * .94f},
          {hinge(heel, ankle, cuff, .35f), .026f, .022f, coat * .76f},
          {hinge(heel, ankle, cuff, .68f), .023f, .020f, coat * .68f},
          {cuff, .018f, .018f, coat * .72f},
          {between(cuff, toe, .54f), .019f, .020f, coat * .78f},
          {toe, .022f, .024f, dark}};
      constexpr int upper = 6, sections = sizeof(stations) / sizeof(Section);
      HidePoint leg[upper + sections][rimSize];
      HidePoint *join[rimSize];
      V3 border[rimSize];
      V3 depth[sections];
      for (int k = 0; k < sections; k++) {
        V3 a = stations[std::max(0, k - 1)].p, b = stations[std::min(k + 1, sections - 1)].p;
        depth[k] = norm(V3{a.y - b.y, b.x - a.x, 0});
      }
      // Keep the inside and outside tendon profiles monotone along
      // every bone interval. Limit a bend by spreading its correction
      // over the adjacent cross sections, never by moving the hoof.
      depth[0] = norm(blend(V3{1, 0, 0}, depth[0], .72f));
      for (int k = 0; k < sections; k++)
        depth[k] *= stations[k].depth;
      for (int pass = 0; pass < 3; pass++) {
        for (int k = 0; k < sections - 1; k++) {
          V3 segment = stations[k + 1].p - stations[k].p;
          segment.z = 0;
          float l2 = std::max(simd_length_squared(segment), 1.e-9f);
          float travel = simd_dot(depth[k + 1] - depth[k], segment) / l2;
          V3 correction = segment * .5f * (travel - clamp(travel, -.38f, .38f));
          depth[k] += correction;
          depth[k + 1] -= correction;
        }
      }
      for (int j = 0; j < rimSize; j++) {
        int q = s > 0 ? j : (rimSize - j) % rimSize;
        int width = bottomEdge - topEdge;
        int col = q < span ? span - q : q < span + width ? 0 : q < 2 * span + width ? q - span - width : span;
        int row = q < span ? 0 : q < span + width ? q - span : q < 2 * span + width ? width : rimSize - q;
        int b = (rear ? hindBase : foreBase) + col;
        int angle = topEdge + row;
        auto &rim = barrel[b][s > 0 ? angle : 24 - angle];
        int di = col == 0 ? -1 : col == span ? 1 : 0;
        int dj = row == 0 ? -1 : row == width ? 1 : 0;
        border[j] = barrel[b + di][s > 0 ? angle + dj : 24 - angle - dj].p;
        join[j] = &rim;
        leg[0][j] = rim;
        leg[0][j].u = 1.f;
        // Map the four sides of the opening onto an oval, retaining the
        // ordering through flexion even when the leg folds under the belly.
        float u = 2.f * col / span - 1.f, v = 1.f - 2.f * row / width;
        float x = u * sqrtf(1.f - .5f * v * v), outside = v * sqrtf(1.f - .5f * u * u);
        float z = outside * s;
        for (int k = 0; k < sections; k++) {
          auto &station = stations[k];
          float tendon = (k >= 9 && k <= 14) ? smooth(-.08f, -.87f, x) : 0.f;
          float cleft = 1.f - .18f * tendon * (.69f + .31f * load);
          V3 p = station.p + depth[k] * x + V3{0, 0, z * station.width * cleft};
          V3 colour = station.colour * (1.f - .18f * tendon + .067f * outside);
          leg[upper + k][j] = {p, colour, {}, 0};
        }
        // Long oblique masses, rather than spheres centred on the joints.
        // The front of the scapula sweeps back as the hoof reaches. The
        // quadriceps shortens and thickens with stifle flexion.
        auto &distal = leg[upper][j];
        V3 from = rim.p, to = distal.p;
        float outer = smooth(-.53f, .58f, outside);
        float widthGain = (rear ? .034f : .026f) + .020f * tension;
        for (int k = 1; k < upper; k++) {
          float t = float(k) / upper;
          float arch = 4.f * t * (1.f - t);
          float sweep = rear ? (.062f - .089f * t) : (-.099f + .157f * t);
          float belly = x - sweep * 4.6f;
          float split = expf(-sq((belly + (rear ? .16f : -.08f)) * 3.6f));
          float longHead = expf(-sq((belly + (rear ? -.33f : .49f)) * 3.2f));
          V3 p = between(from, to, t);
          p.x += arch * ((rear ? .017f : .013f) * x + sweep * .21f + offset * .044f) * (.14f + .86f * outer);
          p.z += s * arch *
                 (outer * (widthGain + .008f * outside - (.017f + .005f * tension) * split +
                           longHead * (.007f + .014f * tension)) -
                  .007f * (1.f - outer));
          V3 tint = blend(rim.colour, distal.colour, t);
          tint *= 1.f + outer * arch * (.038f * tension - .175f * split + .092f * longHead);
          leg[k][j] = {p, tint, {}, 0};
        }
      }
      // Relax the sleeve as a sheet, easing the fold at the groin.
      for (int iter = 0; iter < 5; iter++) {
        V3 row[rimSize];
        for (int k = 1; k <= upper + 2; k++) {
          for (int j = 0; j < rimSize; j++) {
            V3 adjacent = leg[k][(j + rimSize - 1) % rimSize].p + leg[k][(j + 1) % rimSize].p;
            V3 axial = leg[k - 1][j].p + leg[k + 1][j].p;
            row[j] = blend(leg[k][j].p, .25f * (adjacent + axial),
                           k == 1           ? .73f
                           : k >= upper - 1 ? .78f
                                            : .39f);
          }
          for (int j = 0; j < rimSize; j++)
            leg[k][j].p = row[j];
        }
      }
      // Carry the folds of the flank into the leg. Round the four
      // corners of the edge loop and distribute the bend on both sides.
      V3 boundary[rimSize];
      for (int j = 0; j < rimSize; j++)
        boundary[j] = leg[0][j].p;
      for (int j = 0; j < rimSize; j++) {
        auto &root = leg[0][j];
        auto a = boundary[(j + rimSize - 1) % rimSize], b = boundary[(j + 1) % rimSize];
        float inner = smooth(.692f, .592f, root.p.y - body);
        root.p = blend(root.p, .5f * (a + b), .27f);
        root.p = blend(root.p, leg[1][j].p, .24f + .11f * inner);
        // Round the transition on both sides of the socket. The strip
        // outside the limb provides the missing proximal tangent.
        float bias = smooth(.926f, .79f, root.p.y - body);
        V3 bridge = between(border[j], leg[2][j].p, .56f);
        root.p = blend(root.p, bridge, .26f + .34f * bias);
        leg[1][j].p = blend(leg[1][j].p, between(root.p, leg[2][j].p, .5f), .76f);
        leg[2][j].p = blend(leg[2][j].p, between(root.p, leg[3][j].p, .667f), .49f);
        join[j]->p = root.p;
        root.sum *= .45f;
        for (int k = 1; k < upper + sections; k++) {
          auto &a = leg[k - 1][j], &b = leg[k][j];
          b.u = a.u - simd_distance(a.p, b.p);
        }
      }
      preserveArea(leg, (s > 0 ? 2 : 0) + (rear ? 1 : 0));
      surface(leg, false, false);
      for (int j = 0; j < rimSize; j++)
        join[j]->sum = leg[0][j].sum;
      surface(leg, false, true);
      cap(leg[upper + sections - 1], false);
      // A dark coronet over two flattened, separately tapered hoof walls.
      V3 horn = {.035f, .023f, .014f};
      float yaw = d.posed ? f.heading - d.heading : 0;
      V3 cross = {-sinf(yaw), 0, cosf(yaw)};
      float tilt = tuck * (rear ? 1.71f : 2.61f);
      V3 point = {cosf(tilt) * cosf(yaw), -sinf(tilt), cosf(tilt) * sinf(yaw)};
      V3 rise = simd_cross(cross, point);
      for (float claw : {-1.f, 1.f}) {
        auto edge = [&](float x, float y, float spread) {
          return toe + point * x + rise * y +
                 cross * (claw * (spread + .0018f * load * smooth(.006f, .049f, x)));
        };
        skin({{edge(-.034f, -.015f, .009f), .009f, .006f, horn * .82f},
              {edge(-.024f, -.009f, .010f), .020f, .013f, horn},
              {edge(-.007f, -.006f, .012f), .025f, .014f, horn * 1.23f},
              {edge(.013f, -.007f, .013f), .024f, .013f, horn * 1.18f},
              {edge(.031f, -.012f, .014f), .019f, .011f, horn},
              {edge(.047f, -.018f, .013f), .012f, .008f, horn * .91f},
              {edge(.056f, -.023f, .012f), .006f, .004f, horn * .79f}},
             10, Plain, cross, 13);
      }
    }
    // A mule deer's beam forks into paired Y-shaped tines.
    void rack(V3 skull, V3 front, V3 vertical, V3 side, float s) {
      auto point = [&](float a, float b, float c) {
        return skull + front * (a + .009f) + vertical * (b + .028f * smooth(.065, .255, b)) +
               side * ((c - .009f) * s * (1.f + .047f * s));
      };
      V3 base = {.061, .041, .027}, ivory = {.44, .349, .235};
      V3 burr = point(.046f, .097f, .053f);
      V3 fork = point(.019f, .256f + s * .009f, .217f);
      V3 branch = point(.111f, .322f, .243f + s * .01f);
      V3 rear = point(-.082f, .347f, .231f);
      skin({{point(.04f, .065f, .053f), .033f, .033f, base * .76f},
            {burr, .029f, .031f, base * .83f},
            {point(.04f, .118f, .065f), .029f, .029f, base * .71f},
            {point(.036f, .128f, .071f), .032f, .032f, base * .94f},
            {point(.029f, .138f, .083f), .025f, .025f, base},
            {point(.015f, .156f, .108f), .021f, .023f, base * 1.07f},
            {point(.002f, .204f, .168f), .019f, .021f, base * 1.4f},
            {fork, .019f, .019f, base * 1.72f},
            {point(.066f, .293f, .235f), .014f, .015f, base * 2.01f},
            {branch, .015f, .014f, base * 2.19f},
            {point(.176f, .352f, .246f), .011f, .011f, base * 2.6f},
            {point(.239f, .397f, .223f), .007f, .007f, base * 3.36f},
            {point(.263f, .466f + s * .019f, .179f), .001f, .001f, ivory}},
           16, Beam, front);
      auto tine = [&](V3 a, V3 b, V3 c, float r) {
        V3 bow = front * (.012f * s) + side * (.013f * s);
        skin({{a, r, r, base * 1.79f},
              {between(a, b, .42f) + bow * .48f, r * .74f, r * .82f, base * 2.2f},
              {b, r * .69f, r * .7f, base * 2.74f},
              {between(b, c, .49f) + bow * .56f, r * .4f, r * .42f, base * 3.28f},
              {c, .001f, .001f, ivory}},
             12, Beam, side);
      };
      tine(fork, rear, point(-.122f, .491f + s * .013f, .198f), .017f);
      tine(rear, point(-.046f, .411f, .228f), point(-.017f, .512f - s * .023f, .186f), .012f);
      tine(branch, point(.146f, .407f, .227f), point(.16f, .502f + s * .015f, .207f), .013f);
      tine(point(.025f, .145f, .089f), point(.063f, .183f, .076f), point(.084f, .238f, .055f), .009f);
    }
    void head(const Land &land, const Deer &d, V3 coat, int id, float time, float run, float body,
              float gait) {
      // Gaze leads the neck in a turn. The poll and lower jaw lag the
      // shoulder as the animal takes a bite or looks up from a graze.
      float feed = d.feeding, bite = d.reach;
      float angle = lerp(1.025f, -.849f, feed) - run * .493f + .023f * sinf(time * 2.17f) + gait * .05f +
                    .42f * d.pitch + .41f * (d.nod - d.rise) + .032f * d.alert;
      float yaw = d.look + .088f * sinf(time * .99f) + .043f * sinf(time * 1.61f + id) +
                  bite * (.164f * sinf(time * 1.96f + id) + .069f * sinf(time * 3.11f));
      float swivel = yaw * lerp(.53f, .77f, feed);
      V3 neckSide = {-sinf(swivel), 0, cosf(swivel)}, axis = {cosf(swivel), 0, sinf(swivel)};
      V3 side = {-sinf(yaw), 0, cosf(yaw)}, forward = {cosf(yaw), 0, sinf(yaw)};
      V3 vertical = {0, 1, 0};
      V3 base = {.358f + .018f * feed, .847f + body - .014f * feed + .358f * d.pitch,
                 d.roll * .64f + d.lean * .694f};
      float pitch = lerp(-.554f, -1.22f, bite) + .032f * cosf(2.93f * time) + .091f * d.alert;
      V3 front = forward * cosf(pitch) + vertical * sinf(pitch);
      V3 up = vertical * cosf(pitch) - forward * sinf(pitch);
      // Solve the grazing angle at constant neck length. Do not slide the
      // skull vertically through the chest while the muzzle is descending.
      V3 nose = base + axis * (.568f * cosf(angle)) + front * .318f;
      float target = ground(land, nose.x, nose.z) + .079f + .014f * cosf(4.7f * time);
      float graze = asinf(clamp((target - nose.y) / .568f, -.945f, .56f));
      angle = lerp(angle, graze, smooth(.69f, .995f, feed));
      V3 top = base + axis * (.568f * cosf(angle)) + vertical * (.568f * sinf(angle));
      V3 cream = {.429, .364, .28}, soot = {.018, .014, .013};
      V3 jaw = blend(cream, coat, .58f), deep = coat * .52f;
      V3 neck = between(base, top, .54f) + (vertical * cosf(angle) - axis * sinf(angle)) * .041f;
      float bulk = id == 0 ? 1.f : .92f;
      V3 mane = blend(coat, V3{.061, .049, .043}, .32f);
      // The neck begins inside the shoulder instead of on top of it.
      V3 rootAxis = norm(neck - base);
      skin({{base - rootAxis * .110f, .079f, .079f, coat},
            {base - rootAxis * .024f, .157f, .136f, coat},
            {between(base, neck, .23f), .174f * bulk, .14f * bulk, coat},
            {between(base, neck, .57f), .162f * bulk, .126f * bulk, coat * .92f},
            {neck, .138f * bulk, .108f * bulk, mane},
            {between(neck, top, .31f), .128f * bulk, .095f * bulk, mane * .91f},
            {between(neck, top, .61f), .113f * bulk, .084f * bulk, mane},
            {between(neck, top, .87f), .097f * bulk, .077f * bulk, coat * .79f},
            {top, .088f, .072f, coat * .84f},
            // Finish inside the cranium along the spine. Turning the
            // last ring towards the nose kinks the nape on a head lift.
            {top + norm(top - neck) * .039f, .041f, .047f, deep}},
           24, Bib, neckSide);
      auto pt = [&](float x, float y, float z) {
        return top + front * (x * .902f) + up * (y * .923f) + side * (z * .935f);
      };
      // Broad cheeks below the cranium and a narrow nasal bridge. The eye
      // sits in the shallow depression between the brow and cheekbone.
      skin({{pt(-.101f, -.029f, 0), .021f, .034f, deep},
            {pt(-.077f, -.018f, 0), .075f, .067f, coat * .86f},
            {pt(-.036f, -.009f, 0), .112f, .087f, coat * .87f},
            {pt(.014f, -.009f, 0), .122f, .094f, mane},
            {pt(.067f, -.009f, 0), .118f, .097f, coat * .76f},
            {pt(.11f, -.009f, 0), .108f, .09f, coat * .76f},
            {pt(.142f, -.012f, 0), .092f, .073f, coat * .78f},
            {pt(.174f, -.018f, 0), .075f, .061f, coat * .84f},
            {pt(.201f, -.021f, 0), .066f, .054f, coat * .8f},
            {pt(.243f, -.026f, 0), .057f, .044f, coat * .72f},
            {pt(.276f, -.029f, 0), .052f, .043f, coat * .93f},
            {pt(.304f, -.034f, 0), .048f, .046f, jaw},
            {pt(.326f, -.043f, 0), .035f, .043f, cream * .84f},
            {pt(.345f, -.056f, 0), .016f, .03f, jaw}},
           32, Face, side);
      // Hinge at the back of the cheek and grind sideways on each bite.
      float period = time * (8.26f + .39f * id) + .58f * sinf(2.41f * time);
      float chew = bite * (.013f + .012f * sinf(period));
      auto mandible = [&](float x, float y) {
        float a = x - .022f, b = y + .072f;
        return pt(.022f + a * cosf(chew) + b * sinf(chew), -.072f + b * cosf(chew) - a * sinf(chew),
                  .011f * a * bite * cosf(period));
      };
      skin({{mandible(.003f, -.072f), .035f, .053f, coat},
            {mandible(.064f, -.082f), .045f, .068f, coat * .84f},
            {mandible(.124f, -.087f), .039f, .059f, jaw * .66f},
            {mandible(.165f, -.093f), .03f, .047f, jaw * .85f},
            {mandible(.205f, -.09f), .023f, .038f, jaw},
            {mandible(.266f, -.088f), .019f, .033f, cream * .92f},
            {mandible(.307f, -.085f), .019f, .035f, cream},
            {mandible(.324f, -.082f), .016f, .032f, cream * .89f},
            {mandible(.337f, -.081f), .007f, .022f, jaw}},
           18, Jaw, side);
      // Short, flattened rhinarium. Keep a pale lower lip and the dark
      // philtrum under the septum, with the nostrils on the lateral planes.
      skin({{pt(.285f, -.012f, 0), .017f, .027f, deep},
            {pt(.307f, -.014f, 0), .021f, .036f, soot * 2.4f},
            {pt(.329f, -.022f, 0), .023f, .045f, soot * 1.83f},
            {pt(.343f, -.028f, 0), .022f, .045f, soot * 1.28f},
            {pt(.351f, -.036f, 0), .019f, .033f, soot},
            {pt(.354f, -.045f, 0), .009f, .019f, soot},
            {pt(.355f, -.048f, 0), .004f, .007f, soot}},
           28, Muzzle, side, 13);
      for (float s : {-1.f, 1.f}) {
        V3 shadow = {.003, .002, .001};
        V3 lip = {.041, .025, .019};
        skin({{pt(.318f, -.014f, s * .039f), .002f, .003f, soot},
              {pt(.332f, -.018f, s * .046f), .004f, .004f, shadow},
              {pt(.343f, -.023f, s * .047f), .006f, .005f, shadow},
              {pt(.351f, -.03f, s * .042f), .006f, .005f, shadow},
              {pt(.355f, -.036f, s * .036f), .003f, .003f, lip}},
             10, Muzzle, side, 13);
        skin({{pt(.23f, -.07f, s * .026f), .0007f, .001f, deep},
              {pt(.263f, -.074f, s * .029f), .0016f, .002f, deep},
              {pt(.291f, -.078f, s * .034f), .0018f, .003f, lip},
              {pt(.321f, -.079f, s * .034f), .0019f, .003f, lip},
              {pt(.337f, -.077f, s * .022f), .0017f, .002f, deep}},
             8, Muzzle, side, 13);
        float blink =
            1.f - .97f * smooth(.994f, .9996f, cosf(time * 1.073f + .49f * sinf(time * .463f) + 1.57f));
        V3 radial = norm(side * s + front * .39f + up * .204f);
        V3 horizontal = norm(front - side * (s * .458f) + up * .336f);
        V3 verticalEye = norm(simd_cross(radial, horizontal) * s);
        V3 center = pt(.109f, .027f, s * .091f);
        // Concentric, curved almond-shaped strips go from a convex cornea
        // through the moist eyelid margin and bury the rim in the brow.
        int slices = close ? 24 : 12;
        DetailVertex eye[2][24];
        int layer = 0;
        auto eyelid = [&](float w, float h, float height, V3 colour, int mat) {
          auto *row = eye[layer % 2], *prev = eye[1 - layer % 2];
          for (int n = 0; n < slices; n++) {
            V2 q = direction(n * tau / slices);
            float x = q.x * w, y = q.y * h * (1.f - .39f * sq(q.x)) - .002f * sq(q.x) * (w / .03f);
            V3 pos = center + horizontal * x + verticalEye * y + radial * height;
            V3 normal = norm(radial + horizontal * (x * 33) + verticalEye * (y * 46));
            V3 pigment = colour;
            if (layer == 3)
              pigment *= .81f - .38f * q.y;
            if (layer >= 6)
              pigment *= 1.f - .24f * q.y;
            row[n] = at(pos, normal, pigment, mat);
            row[n].pos.w = x;
            row[n].normal.w = 2.1f + y;
          }
          if (layer)
            for (int n = 0; n < slices; n++) {
              int next = (n + 1) % slices;
              triangle(prev[n], row[n], prev[next]);
              triangle(row[n], row[next], prev[next]);
            }
          layer++;
        };
        eyelid(.0001f, .0001f, .013f, shadow, 13);
        eyelid(.0115f, .0038f * blink, .0117f, shadow, 13);
        eyelid(.0155f, .008f * blink, .0094f, V3{.016, .008, .004}, 13);
        eyelid(.021f, .0125f * blink, .0073f, V3{.034, .015, .007}, 13);
        eyelid(.0235f, .0131f * blink, .0065f, shadow, 13);
        eyelid(.025f, .0137f * blink + .001f, .0066f, soot, 13);
        // The eyelid closes over the cornea. Only the inner margin
        // follows it all the way, leaving skin to roll over the brow.
        eyelid(.028f, .010f * blink + .008f, .0054f, deep * .92f, 12);
        eyelid(.034f, .023f, .002f, jaw * .73f, 12);
        eyelid(.044f, .036f, -.009f, jaw * .88f, 12);
        if (close) {
          // Outer upper lashes follow the opening lid. Their roots share
          // the eyelid frame and occlude the wet edge when the eye closes.
          for (int lash = 0; lash < 9; ++lash) {
            float r = -.92f + .138f * lash;
            float lift = sqrtf(1.f - r * r) * (.0137f * blink + .001f) * (1.f - .39f * r * r);
            V3 base =
                center + horizontal * (r * .025f) + verticalEye * (lift - .0017f * r * r) + radial * .0066f;
            V3 tip = base + radial * (.004f + .003f * hash(id, lash, 813)) +
                     verticalEye * (.002f + .003f * blink) - horizontal * .0024f;
            V3 w = horizontal * .00082f;
            triangle(at(base - w, radial, soot, 13), at(base + w, radial, soot, 13),
                     at(tip, radial, shadow, 13));
          }
          skin({{pt(.129f, .03f, s * .087f), .002f, .003f, soot},
                {pt(.139f, .026f, s * .081f), .003f, .003f, deep * .61f},
                {pt(.153f, .018f, s * .068f), .002f, .002f, deep * .77f},
                {pt(.159f, .014f, s * .061f), .001f, .001f, deep}},
               8, Jaw, side);
        }
        // Deep cup, rolled rim, narrow base. The ears swivel behind the
        // forward-facing branches and each has its own listening motion.
        float listen = s < 0 ? d.earL : d.earR;
        float flick = .38f * sinf(time * 17.2f + s) *
                      powf(.5f + .5f * sinf(1.77f * time + s * 2.46f + .64f * sinf(.74f * time)), 14.f);
        flick += .16f * listen + .098f * s * d.gazeRate + .38f * (d.rise - d.nod);
        flick = clamp(flick, -.48f, .48f);
        float spread = (id == 0 ? 1.16f : 1.04f) - (id == 0 ? .19f : .31f) * d.alert + flick * .61f +
                       .095f * sinf(time * 1.43f + s) + .078f * s;
        V3 root = pt(-.043f, .045f, s * .078f);
        V3 earDirection = norm(up * cosf(spread) + side * (s * sinf(spread)) -
                               front * (.39f + .47f * run - .19f * listen + .085f * gait));
        V3 rim = norm(simd_cross(earDirection, front + side * (s * (.37f + flick))));
        auto ear = [&](float t) { return root + earDirection * (t * .268f) - front * (t * t * .019f); };
        skin({{root, .026f, .019f, deep},
              {ear(.12f), .025f, .031f, coat},
              {ear(.29f), .014f, .056f, coat},
              {ear(.56f), .011f, .067f, coat * .91f},
              {ear(.74f), .009f, .058f, coat * .76f},
              {ear(.88f), .006f, .037f, deep},
              {ear(.96f), .004f, .015f, soot},
              {ear(1), .002f, .003f, soot}},
             24, Ear, rim);
        if (id == 0)
          rack(top, front, up, side, s);
      }
    }
    void deer(const Land &land, const Deer &d, int id, float t) {
      size_t first = output.size();
      V3 coat = id == 0 ? V3{.125, .087, .063} : id == 1 ? V3{.173, .105, .059} : V3{.214, .115, .067};
      float stride = d.walk;
      float run = d.bound;
      float gait = sinf((d.phase - .313f) * tau) * stride;
      float body = d.rise;
      float breath = .006f * cosf(t * 2.84f) + .004f * run * cosf(2.f * gait + d.phase * tau);
      auto pt = [&](float x, float y) {
        float shoulders = smooth(-.10f, .31f, x);
        return V3{x + .013f * d.feeding * shoulders, y + body - .015f * d.feeding * shoulders + x * d.pitch,
                  d.roll * (shoulders - .34f) + d.lean * (y - .15f)};
      };
      V3 deep = coat * .68f, rump = {.504, .44, .33};
      // Rounded croup, pronounced withers and a rib cage that draws up
      // into the flank. The brisket extends just beyond the foreleg.
      Barrel barrel;
      barrelShape(barrel,
                  {{pt(-.592f, .836f), .048f, .046f, rump},
                   {pt(-.558f, .823f), .148f, .117f, deep},
                   {pt(-.481f, .835f), .191f, .163f, coat * .94f},
                   {pt(-.389f, .836f), .213f, .181f, coat},
                   {pt(-.288f, .84f), .188f, .166f, coat * .94f},
                   {pt(-.202f, .836f), .176f, .158f, coat * .87f},
                   {pt(-.087f, .807f), .19f, .169f, coat},
                   {pt(.027f, .788f), .216f, .187f + breath, coat * 1.07f},
                   {pt(.139f, .79f), .234f, .19f + breath, coat},
                   {pt(.234f, .81f), .251f, .177f, coat * .88f},
                   {pt(.337f, .804f), .242f, .171f, coat * .96f},
                   {pt(.426f, .792f), .212f, .142f, coat * .84f},
                   {pt(.485f, .797f), .158f, .094f, coat * .83f},
                   {pt(.518f, .812f), .04f, .029f, deep}},
                  d);
      for (float s : {-1.f, 1.f})
        for (bool rear : {false, true})
          limb(land, d, coat, s, rear, body, barrel);
      surface(barrel, true, true);
      cap(barrel[0], true);
      cap(barrel[26], false);
      float tail = .063f * sinf(t * 9.2f) * powf(.5f + .5f * cosf(t * 1.77f), 6);
      skin({{pt(-.48f, .967f), .044f, .051f, deep},
            {pt(-.567f, .918f), .033f, .032f, rump},
            // The black-tipped tail hangs down even when bounding.
            {pt(-.606f, .843f + .009f * run) + V3{0, 0, tail}, .022f, .024f, rump},
            {pt(-.616f, .799f + .015f * run) + V3{0, 0, tail}, .018f, .019f, rump},
            {pt(-.619f, .779f + .02f * run) + V3{0, 0, tail}, .019f, .021f, {.026, .014, .009}},
            {pt(-.622f, .726f + .027f * run) + V3{0, 0, tail}, .003f, .004f, {.014, .009, .003}}},
           10);
      // Low-frequency guard-hair tones follow the body in local space.
      // Restrict them to the deer, leaving the shared Skin shader bands intact.
      for (size_t j = first; j < output.size(); ++j) {
        auto &v = output[j];
        if (v.material.w != 12)
          continue;
        V3 relative = (v.pos.xyz - world({})) / scale;
        float x = simd_dot(relative, forward), y = simd_dot(relative, up) - body;
        float stripe = smooth(.93f, 1.055f, y);
        float saddle = smooth(.56f, .84f, y) * (1.f - smooth(.83f, .99f, y));
        float shade = smooth(.53f, .2f, y) * (1.f - smooth(.2f, .1f, y));
        V3 warmth = V3{1.17f, 1.016f, .923f};
        float fleck = .048f * sinf(18.f * x - 13.f * y + id) + .056f * sinf(31.f * x + 17.f * y);
        v.material.xyz *= (1.f + fleck) * (V3{1, 1, 1} + (warmth - V3{1, 1, 1}) * saddle);
        v.material.xyz *= 1.f - .27f * stripe - .14f * shade;
      }
      head(land, d, coat, id, t, run, body, gait);
      // Carry a single lighting normal and guard-hair colour across the
      // overlapping collar and withers. Only blend within the shoulder mass.
      V3 collar = world(pt(.34f, .835f));
      for (size_t j = first; j < output.size(); ++j) {
        auto &v = output[j];
        if (v.material.w != 12 || v.normal.w >= 2.f)
          continue;
        V3 delta = (v.pos.xyz - collar) / scale;
        float h = simd_dot(delta, up), x = simd_dot(delta, forward);
        float weight = smooth(.302f, .118f, simd_length(delta)) * smooth(-.07f, .07f, h);
        if (weight <= 0)
          continue;
        V3 shoulder = norm(delta - forward * (x * .52f) - up * (h * .34f));
        v.normal.xyz = norm(blend(v.normal.xyz, shoulder, weight * .85f));
        v.material.xyz = blend(v.material.xyz, coat * (1.f - .26f * smooth(.01f, .17f, h)), .83f * weight);
      }
    }
    // Original common raven: a wedge-shaped tail, a heavy arched bill and
    // separated outer primaries. The wrist lags the shoulder during recovery.
    void raven(float t, float exertion, float bank) {
      V3 black = {.007, .009, .012}, blue = {.019, .026, .042}, bill = {.004, .003, .004};
      // Bursts of flapping separated by glides, modulated by the climb.
      float burst = sinf(.86f * t - .97f + .76f * sinf(.58f * t)) + .25f * sinf(2.13f * t);
      float pulse = lerp(smooth(.04f, .76f, burst), 1.f, exertion);
      float beat = t * 19.7f + .49f * sinf(t * 2.17f) + .8f * sinf(.73f * t);
      float sweep = beat + .17f * cosf(beat);
      float tuck = pulse * smooth(-.45, .92, cosf(sweep));
      float arm = .094f + .76f * pulse * sinf(sweep);
      float hand = arm + .43f * pulse * sinf(sweep - 1.81f) - .089f;
      float keel = .011f * pulse * cosf(sweep + .24f);
      // Keep the head stable while the keel lifts against the downstroke.
      origin += up * keel;
      skin({{{-.248f, .013f, 0}, .012f, .046f, black},
            {{-.145f, .00f, 0}, .038f, .066f, blue},
            {{-.08f, -.009f, 0}, .067f, .068f, black},
            {{.016f, -.014f, 0}, .083f, .076f, black},
            {{.075f, -.008f, 0}, .077f, .071f, blue},
            {{.124f, .0f, 0}, .065f, .057f, black},
            {{.163f, .018f - keel, 0}, .054f, .048f, black},
            {{.199f, .032f - keel, 0}, .055f, .047f, blue},
            {{.221f, .035f - keel, 0}, .052f, .044f, black},
            {{.242f, .035f - keel, 0}, .041f, .031f, bill},
            {{.266f, .033f - keel, 0}, .025f, .021f, bill},
            {{.302f, .03f - keel, 0}, .017f, .012f, bill},
            {{.328f, .022f - keel, 0}, .009f, .006f, bill},
            {{.333f, .011f - keel, 0}, .002f, .004f, bill}},
           12, Plain, {0, 0, 1}, 14);
      // Overlapping rectrices form the raven's wedge-shaped steering tail.
      float spread = .105f + .015f * sinf(t * 1.7f) + tuck * .02f;
      for (int i = -5; i <= 5; i++) {
        float f = i * .2f;
        V3 root = {-.119f, .004f, f * .048f};
        V3 tip = {-.39f + .089f * powf(fabsf(f), 1.21f),
                  .014f + .018f * tuck + .011f * f * f + .013f * sinf(t * 2.27f) +
                      .014f * f * sinf(t * 1.47f) - .056f * f * bank,
                  spread * f};
        V3 mid = between(root, tip, .69f) - V3{0, .002f, 0};
        V3 shade = blend(black, blue, hash(i, 9));
        skin({{root, .011f, .014f, black},
              {mid, .006f, .019f, shade},
              {between(mid, tip, .77f), .003f, .016f, shade},
              {tip, .001f, .005f, black}},
             5, Plain, {0, 0, 1}, 14);
      }
      for (float side : {-1.f, 1.f}) {
        bead({.218f, .046f - keel, .041f * side}, {.008f, .007f, .006f}, {.003, .002, .002}, 13);
        // The inside wing carries a shorter arc as the bird rolls.
        float trim = side * bank * (.11f + .13f * (1.f - pulse));
        auto span = [&](float a) {
          a = a * (1.f - side * bank * .18f) - trim;
          return V3{0, sinf(a), side * cosf(a)};
        };
        V3 shoulder = {.042f, .021f, side * .04f};
        V3 elbow = shoulder + .141f * span(arm) - V3{.025f + .027f * tuck, .009f, 0};
        V3 wrist = elbow + (.191f - .024f * tuck) * span(arm) + V3{.066f, .016f, 0};
        V3 knuckle = wrist + .121f * span(hand) - V3{.024f + .041f * tuck, .009f, 0};
        V3 back = {-1, 0, 0};
        skin({{shoulder, .042f, .103f, black},
              {elbow, .036f, .111f, blue},
              {between(elbow, wrist, .54f), .031f, .115f, blue},
              {wrist, .023f, .123f, black},
              {knuckle, .016f, .112f, blue},
              {knuckle + span(hand) * .096f + back * .054f, .008f, .099f, black},
              {knuckle + span(hand) * .153f + back * .08f, .002f, .046f, black}},
             10, Plain, back, 14);
        // Secondary feathers curve around the trailing edge up to the wrist.
        for (int j = 0; j < 12; j++) {
          float f = j / 11.f;
          V3 root = f < .43f ? between(shoulder, elbow, f / .43f) : between(elbow, wrist, (f - .43f) / .57f);
          V3 tip = root + back * (.153f + .041f * sinf(f * 2.76f)) + .025f * span(arm);
          tip.y += .009f * sinf(f * 3.f) - .022f * pulse * cosf(beat);
          V3 mid = between(root, tip, .69f) + V3{0, -.006f, 0};
          V3 shade = blend(black, blue, hash(j, 7));
          skin({{root, .012f, .024f, black},
                {mid, .007f, .025f, shade},
                {between(mid, tip, .8f), .003f, .019f, shade},
                {tip, .001f, .012f, black}},
               5, Plain, span(arm), 14);
        }
        // The outer primaries separate at their tips and bend under load.
        for (int j = 0; j < 9; j++) {
          float f = j / 8.f;
          V3 base = knuckle + back * (f * .206f - .096f);
          float reach = .162f + .095f * sinf(f * 4.08f + .16f) + .012f * hash(j, 731);
          V3 tip = base + span(hand - .026f * f) * reach + back * (.021f + .119f * f + .022f * tuck);
          tip.y -= .053f * pulse * cosf(beat - 1.2f) + .013f * f;
          V3 mid = between(base, tip, .62f) - back * (.019f * (1.f - f));
          mid.y += .007f;
          V3 shade = blend(black, blue, hash(j, 16));
          skin({{base, .008f, .023f, black},
                {mid, .004f, .021f, shade},
                {between(mid, tip, .63f), .003f, .012f, shade},
                {tip, .001f, .004f, black}},
               5, Plain, back, 14);
        }
      }
    }
    static float saturate01(float a) { return clamp(a, 0.f, 1.f); }
  };
  // A pair riding the same updraft in offset arcs fixed to the meadow.
  // Keep the entire orbit over open ground, clear of the surrounding pines.
  static V3 flight(const Land &land, int bird, float time, float rise = 0) {
    auto &valley = spots[2];
    // Use one carrier phase with bounded separation: no overtaking, even
    // after hours in the meadow. Slow drifting thermals distort each lap.
    float thermal = sinf(time * .139f - .92f);
    float phase = time * .451f - .21f - bird * (.69f + .14f * sinf(time * .158f));
    phase += thermal * .131f + .37f * rise;
    V2 ahead = {sinf(valley.angle * rad), -cosf(valley.angle * rad)};
    V2 across = {-ahead.y, ahead.x};
    float lobe = 1.65f * sinf(.63f * time + .87f * bird) + .68f * sinf(phase * 2.21f);
    float depth = 34.f + thermal * 1.4f + rise * 3.54f + (16.f - 1.5f * rise + lobe) * cosf(phase);
    float width =
        (16.f - 2.f * bird + thermal * .72f - 2.3f * rise - .54f * lobe - 1.4f * smooth(20, 25, depth)) *
        sinf(phase);
    V2 p = V2{valley.x, valley.z} + ahead * depth + across * width;
    float h = land.y(valley.x, valley.z) + 13.f + 3.5f * bird + 1.9f * sinf(1.61f * phase) + 1.24f * thermal +
              7.8f * rise;
    return {p.x, h, p.y};
  }
  const vector<DetailVertex> &mesh(const Land &land, const Walker &player, double time) {
    vertices.clear();
    if (player.range(2) > 560)
      return vertices;
    for (int bird = 0; bird < 2; bird++) {
      V3 p = flight(land, bird, time, climb);
      // Resolve acceleration along the span from the actual flight path.
      // A wide stencil keeps sub-millimetre world rounding out of the bank.
      constexpr float dt = .31f;
      float change = dt * .84f * (alarm - climb);
      V3 next = flight(land, bird, time + dt, climb + change);
      V3 prev = flight(land, bird, time - dt, climb - change);
      V3 tangent = Skin::norm(next - prev);
      V3 right = Skin::norm(simd_cross(tangent, V3{0, 1, 0}));
      V3 accel = ((next - p) + (prev - p)) / (dt * dt);
      float bank = clamp(atan2f(simd_dot(accel, right), 9.81f + accel.y), -.67f, .67f);
      V3 up = simd_cross(right, tangent);
      Skin birdSkin = {vertices,
                       p,
                       tangent,
                       up * cosf(bank) + right * sinf(bank),
                       right * cosf(bank) - up * sinf(bank),
                       bird ? .93f : 1.f,
                       true};
      birdSkin.reference = player.eye();
      birdSkin.raven(float(time) + bird * 3.13f, smooth(.03, .51, alarm - climb), bank);
    }
    for (int i = 0; i < 3; i++) {
      auto &d = herd[i];
      V2 f = direction(d.heading), p = d.pos;
      float h = land.y(p.x, p.y);
      float slope =
          (land.y(p.x + .47f * f.x, p.y + .47f * f.y) - land.y(p.x - .47f * f.x, p.y - .47f * f.y)) / .94f;
      V3 forward = Skin::norm({f.x, clamp(slope, -.29f, .29f), f.y});
      V3 right = {-f.y, 0, f.x};
      // Every pose and pass uses the same triangle order. The GPU groom
      // owns the silhouette, so there are no camera-dependent CPU tufts.
      Skin skin = {vertices, {p.x, h, p.y}, forward, simd_cross(right, forward), right, d.size, true};
      skin.reference = player.eye();
      skin.bindAreas = &legArea[i];
      size_t first = vertices.size();
      auto &uv = coatUV[i];
      if (uv.empty()) {
        // Bind in a standing pose even when a visitor first sees the herd
        // mid-stride. Sample once per animal, never once per render pass.
        Deer rest{p, d.heading, d.size};
        skin.deer(land, rest, i, 0.f);
        uv.reserve(vertices.size() - first);
        for (size_t j = first; j < vertices.size(); ++j)
          uv.push_back(V2{vertices[j].pos.w, vertices[j].normal.w});
        vertices.resize(first);
      }
      skin.deer(land, d, i, float(clock) + 8.91f * i);
      if (vertices.size() - first == uv.size()) {
        for (size_t j = first; j < vertices.size(); ++j) {
          vertices[j].pos.w = uv[j - first].x;
          vertices[j].normal.w = uv[j - first].y;
        }
      }
    }
    return vertices;
  }
};
