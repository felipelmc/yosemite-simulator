#pragma once
#include "Wildlife.hpp"

// Two colour phases of the same species. Each individual keeps its own
// foraging range, reaction, foot cycle and tree index across fast travel.
struct Bear {
  using Skin = Wildlife::Skin;
  using Section = Wildlife::Section;
  static constexpr float tau = Wildlife::tau;
  bool cinnamon;
  int site;
  float scale;
  V2 home, pos, residue = {};
  float heading, course, speed = 0, desired = 0, phase = 0, pivot = 0;
  float alert = 0, flee = 0, turnHead = 0, decision = 0;
  int choice = 0;
  double clock = 0;
  vector<Stone> timber;
  bool indexed = false;

  explicit Bear(bool brown = false)
      : cinnamon(brown), site(brown ? 1 : 3), scale(brown ? .92f : 1.06f),
        home(brown ? V2{7909.05f, 11759.9f} : V2{13972.7f, 8869.8f}), pos(home),
        heading(brown ? 1.63f : .44f), course(heading) {}
  V3 focus(const Land &land) const { return {pos.x, land.y(pos.x, pos.y) + .562f * scale, pos.y}; }
  void cache(const Land &land) {
    if (indexed)
      return;
    indexed = true;
    for (auto &cell : land.cells) {
      if (sq(cell.x - home.x) + sq(cell.z - home.y) > sq(198))
        continue;
      for (int i = cell.first; i < cell.first + cell.n; ++i) {
        auto &tree = land.trees[i];
        if (sq(tree.pos.x - home.x) + sq(tree.pos.z - home.y) > sq(66))
          continue;
        float radius = tree.pos.w * (.012f + .008f * tree.info.z);
        if (tree.info.y >= 1 && tree.info.y < 2)
          radius *= 1.66f;
        timber.push_back({tree.pos.x, tree.pos.z, radius});
      }
    }
    // Engine::scatter retains only boulders within 38 m of the visitor.
    // Reproduce its world-aligned 2 m placement for the full home range so
    // a newly loaded collision cell cannot trap an animal inside a rock.
    for (int i = int(home.x / 2) * 2 - 64; i <= home.x + 64; i += 2)
      for (int j = int(home.y / 2) * 2 - 64; j <= home.y + 64; j += 2) {
        float x = i + hash(i, j) * 2, z = j + hash(i, j, 4) * 2;
        auto sample = land.sample(x, z);
        float roughness = noise(x * .074, z * .074);
        bool bank = sample.wet > .015f;
        if ((!bank && hash(i, j, 26) > .12 + .34 * roughness) || sample.path > .32f ||
            land.grade(x, z) > 1.4f)
          continue;
        float size =
            (.07 + powf(hash(i, j, 6), 4) * (bank ? 1.35 : .17 + 1.36 * smooth(.38, .88, roughness))) *
            (1 - .86f * sample.path);
        if (hypotf(x - spots[site].x, z - spots[site].z) < 2.6f)
          size *= .27f;
        if (size * (.44 + .58 * hash(i, j, 2)) > .53f)
          timber.push_back({x, z, .88f * size});
      }
  }
  bool clear(const Land &land, V2 p) const {
    if (simd_length_squared(p - home) > sq(59) || land.sample(p.x, p.y).wet > .045f ||
        land.grade(p.x, p.y) > .375f || built(p.x, p.y))
      return false;
    auto vacant = [&](const vector<Stone> &objects) {
      for (auto &o : objects)
        if (sq(o.x - p.x) + sq(o.z - p.y) < sq(o.r + 1.18f * scale))
          return false;
      return true;
    };
    return vacant(timber) && vacant(land.solid);
  }
  // Each bout has a purpose and its own bearing. Steering and footfall
  // prediction follow that bearing, without pinning the body to a path.
  float yawRate = 0, acceleration = 0, bearing = 0, routeTime = 0, pause = 0;
  float forage = 0, scent = 0, glance = 0, attentionTime = 0, listen = 0;
  float roll = 0, pitch = 0, rise = 0, headRise = 0, planAge = 0;
  bool escaping = false;

  void plan(const Land &, V2 away) {
    int k = choice++;
    float random = hash(k, site, 137), another = hash(site, k, 53);
    float drift = simd_length(home - pos);
    V2 toward = Wildlife::unit(home - pos);
    V2 forward = Wildlife::direction(heading);
    // Once clear, continue on the last safe bearing for a few strides
    // before slowing to investigate a new patch or checking behind.
    if (flee > 0) {
      decision = .43f + .23f * random;
      V2 goal = away + forward * .26f + toward * (1.43f * smooth(35.f, 54.f, drift));
      bearing = atan2f(goal.y, goal.x);
      desired = lerp(1.17f, 4.08f, smooth(.5f, 2.9f, flee));
      scent = 0;
      escaping = true;
    } else {
      bool stop = escaping || (k == 0 && !cinnamon) || (desired > .15f && random < .42f);
      scent = stop ? .98f : (another > .61f ? .54f : .17f);
      decision = stop ? 1.64f + 1.86f * another : 4.64f + 3.35f * another;
      desired = stop ? 0.f : (.58f + .44f * random) * (1 - .41f * scent);
      float delta = (random - .5f) * 2.24f;
      if (k == 0 && cinnamon) { // Trace the open shoreline before turning inland.
        delta = -1.63f;
        desired = .65f;
        decision = 7.2f;
        scent = .89f;
      }
      V2 goal = Wildlife::direction(heading + delta) + toward * (1.58f * smooth(5.f, 13.f, drift)) +
                away * (1.51f * alert);
      bearing = stop ? heading : atan2f(goal.y, goal.x);
      escaping = false;
    }
    routeTime = 0;
    planAge = 0;
  }
  // Choose a clear arc, not just a clear ray from the current position.
  // This takes the turning radius and the distance needed to stop into
  // account, including at the edge of the home range.
  void steer(const Land &land, float direction) {
    float best = -1e6f, selected = direction;
    float look = 1.12f + .42f * speed + .112f * speed * speed;
    float distance = 0;
    for (int i = 0; i <= 20; ++i) {
      float goal = direction + ((i + 1) / 2) * (i % 2 ? .282f : -.282f);
      float delta = Wildlife::turn(goal - heading);
      float reach = 0;
      V2 p = pos;
      float turnRadius = .36f + .19f * speed + .079f * speed * speed;
      for (float r = .21f; r <= look + .21f; r += .21f) {
        float a = heading + clamp(delta, -r / turnRadius, r / turnRadius);
        p += Wildlife::direction(a) * .21f;
        if (!clear(land, p))
          break;
        reach = r;
      }
      float score = 4.3f * std::min(1.f, reach / look) + 1.7f * cosf(goal - direction) + .62f * cosf(delta) +
                    .36f * cosf(goal - course);
      if (score > best) {
        best = score;
        distance = reach;
        selected = goal;
      }
      if (i == 0 && reach >= look && fabsf(delta) < .83f)
        break;
    }
    course = selected;
    clearance = distance;
    routeTime = .135f;
  }
  float clearance = 5, sidestep = 0, blocked = 0;
  // A short lateral step frees the forequarters in a blind corner.
  // Search behind the shoulders as well, never pulling the standing
  // paws across the ground to turn around a tree or river bank.
  bool makeRoom(const Land &land) {
    float best = -1e6f, aim = heading;
    for (int j = 0; j < 12; j++) {
      float angle = heading + (j + 1) * tau / 12;
      V2 dir = Wildlife::direction(angle);
      if (!clear(land, pos + .04f * dir) || !clear(land, pos + .15f * dir) || !clear(land, pos + .33f * dir))
        continue;
      float score = cosf(angle - bearing) + .78f * cosf(angle - course) - .49f * cosf(angle - heading);
      if (clear(land, pos + dir))
        score += .62f;
      if (score > best) {
        best = score;
        aim = angle;
      }
    }
    if (best < -10)
      return false;
    course = aim;
    clearance = .64f;
    routeTime = sidestep = 1.02f;
    return true;
  }
  float travelHeading() const { return sidestep > 0 ? course : heading; }
  float strideLength() const {
    float walk = lerp(.596f, .976f, smooth(.29f, 1.30f, speed));
    return lerp(walk, 1.79f, smooth(1.18f, 3.79f, speed));
  }
  // Positions in the horizontal plane use the animal's home as a fixed
  // reference. This preserves sub-millimetre precision in a 20 km valley.
  // A planted paw is never recomputed relative to the moving shoulders.
  struct Paw {
    V2 place{}, from{}, goal{};
    float angle = 0, startAngle = 0, endAngle = 0;
    float progress = 1, duration = 0, age = 1, height = 0, roll = 0;
    float pressure = 1;
    bool swinging() const { return progress < 1; }
  };
  std::array<Paw, 4> paws{};
  bool grounded = false, walking = false;
  float gaitSpeed = 0, sway = 0, support = 0;
  static bool hind(int i) { return (i & 1) != 0; }
  static float sideOf(int i) { return i < 2 ? -1.f : 1.f; }
  static V2 offset(int i, float yaw) {
    V2 axis = Wildlife::direction(yaw);
    float s = sideOf(i);
    return axis * ((hind(i) ? -.393f : .376f) + .032f * s) +
           V2{-axis.y, axis.x} * (s * (hind(i) ? .153f : .145f));
  }
  V2 footprint(int i) const { return pos - home + offset(i, heading) * scale; }
  void plant() {
    for (int i = 0; i < 4; i++) {
      paws[i].place = footprint(i);
      paws[i].angle = heading;
    }
    grounded = true;
  }
  void trackPaws(float dt, float omega, float wanted) {
    const bool moving = speed > .01f || fabsf(omega) > .052f;
    gaitSpeed = lerp(gaitSpeed, speed, 1.f - expf(-dt * 9.4f));
    float run = smooth(1.2f, 3.37f, gaitSpeed);
    // Shorten the stride before increasing the lift. During a tight
    // pivot, tracking the angular error also releases the inside paw.
    float translation = speed / (strideLength() * scale);
    // Short recovery steps prevent the paw staying behind a retreating hip.
    float cadence = clamp(hypotf(translation, omega * .66f), sidestep > 0 ? 1.18f : .52f, 2.72f);
    float change = moving ? cadence * dt : 0;

    phase = fmodf(phase + change, 1.f);
    float contacts = 0, lean = 0;
    int airborne = 0;
    for (auto &foot : paws)
      airborne += foot.swinging();
    for (int i = 0; i < 4; i++) {
      Paw &foot = paws[i];
      float s = sideOf(i);
      V2 neutral = footprint(i);
      float distance = simd_length(foot.place - neutral) / scale;
      float angleError = fabsf(Wildlife::turn(heading - foot.angle));
      // Lateral-sequence walk. As the bear accelerates the hind pair
      // pushes off just ahead of the fore pair and flight becomes possible.
      constexpr float walkPhase[] = {0, .746f, .50f, .246f};
      constexpr float gallopPhase[] = {0, .436f, .118f, .561f};
      float event = lerp(walkPhase[i], gallopPhase[i], run);
      float since = phase - event;
      since -= floorf(since);
      float strideTime = 1.f / cadence;
      bool due = moving && ((!walking && i == 0) || since < change + 1.e-6f);
      V2 limb = offset(i, heading);
      V2 velocity = Wildlife::direction(travelHeading()) * speed + V2{-limb.y, limb.x} * (omega * scale);
      bool late = simd_dot(foot.place - neutral, velocity) < 0;
      bool extended = late && (distance > lerp(.29f, .329f, run) || angleError > .365f);
      bool settle = !moving && airborne == 0 && (distance > .115f || angleError > .35f);
      // A safety step in a tight corner can throw one leg out of
      // phase. Feed the phase error back over subsequent swings rather
      // than postponing a necessary landing or snapping an anchor.
      float correction = run * .109f * tanhf(remainderf(since - .5f * change, 1.f) * 5.6f);
      float duration = clamp((lerp(.366f, .685f, run) - correction) * strideTime, .217f, .438f);
      bool ready = foot.age > strideTime * lerp(.23f, .149f, run);
      if (!foot.swinging() && (ready || extended) && (due || extended || settle) &&
          (airborne < (run > .38f ? 4 : 2) || distance > .319f || angleError > .52f)) {
        foot.from = foot.place;
        foot.startAngle = foot.angle;
        foot.progress = 0;
        foot.duration = settle ? .267f : duration;
        foot.age = 0;
        ++airborne;
      }
      if (foot.swinging()) {
        float u = foot.progress;
        // Predict the position of the body halfway through the NEXT
        // stance. A recovery can be shortened if the bear brakes, but the
        // landing point freezes before the paw starts to take weight.
        if (u < .74f) {
          float remaining = foot.duration * (1 - u);
          float lead = .5f * std::max(.04f, strideTime - foot.duration);
          float turn = clamp(omega * (remaining + lead), -.29f, .29f);
          if (turn * Wildlife::turn(course - heading) > 0)
            turn = copysignf(std::min(fabsf(turn), fabsf(Wildlife::turn(course - heading))), turn);
          if (!moving)
            turn = 0;
          float yaw = heading + turn;
          float next =
              speed + clamp(wanted - speed, -5.3f * remaining, (flee > 0 ? 4.28f : 1.16f) * remaining);
          float reach = .5f * (speed + next) * remaining + std::min(.269f * scale, next * lead);
          V2 aim = pos - home + Wildlife::direction(sidestep > 0 ? course : heading + turn * .44f) * reach +
                   offset(i, yaw) * scale;
          float blend = u == 0 ? 1.f : (1.f - expf(-dt * 31.f)) * smooth(.74f, .4f, u);
          foot.goal += (aim - foot.goal) * blend;
          foot.endAngle += Wildlife::turn(yaw - foot.endAngle) * blend;
        }
        foot.progress = std::min(1.f, u + dt / foot.duration);
        u = foot.progress;
        // Integrate a smooth ramp to a steady swing speed and decelerate
        // symmetrically. The foot can travel further at a gallop without a
        // spike in speed halfway through the swing. Velocity and acceleration
        // both vanish at either contact.
        float ramp = lerp(.33f, .20f, run);
        float half = std::min(u, 1.f - u);
        float t = std::min(half / ramp, 1.f);
        float travel = (ramp * t * t * t * (1.f - .5f * t) + std::max(0.f, half - ramp)) / (1.f - ramp);
        float blend = u < .5f ? travel : 1.f - travel;
        // A forepaw folds earlier; the hind heel lingers on push-off.
        float timing = u + (hind(i) ? -.10f : .081f) * u * (1 - u);
        float arc = sq(sinf(tau * .5f * timing));
        float size = smooth(.025f, .49f, simd_length(foot.goal - foot.from) / scale);
        float flex = arc * size;
        foot.angle = foot.startAngle + Wildlife::turn(foot.endAngle - foot.startAngle) * blend;
        V2 side = {-sinf(foot.angle), cosf(foot.angle)};
        foot.place = foot.from + (foot.goal - foot.from) * blend + side * (s * .036f * flex * scale);
        foot.height = (.021f + size * (hind(i) ? .049f : .062f) + run * .047f) * arc;
        foot.roll = flex * lerp(hind(i) ? -.38f : -.49f, .151f, smooth(.24f, .79f, u));
        if (!foot.swinging()) {
          foot.place = foot.goal;
          foot.angle = foot.endAngle;
          foot.height = foot.roll = 0;
          --airborne;
        }
      } else
        foot.age += dt;
      float loading = foot.swinging() ? 1.f - smooth(0.f, .036f, foot.height) : 1.f;
      // Separate the load transfer through the shoulder or hip from
      // the instant of first contact. The sole stays locked to its print.
      foot.pressure = lerp(foot.pressure, loading, 1.f - expf(-dt * 17.f));
      lean += s * loading;
      contacts += loading;
    }
    sway = lerp(sway, lean / std::max(1.f, contacts), 1 - expf(-13.f * dt));
    support = lerp(support, 1.f - contacts * .25f, 1 - expf(-16.f * dt));
    walking = moving;
  }

  void step(const Land &land, const Walker &visitor, float dt) {
    if (!grounded) {
      plant();
      bearing = course;
    }
    V2 away = pos - V2{visitor.x, visitor.z};
    float distance = simd_length(away);
    away = Wildlife::unit(away);
    float closing = std::max(0.f, simd_dot(away, V2{visitor.vx, visitor.vz}));
    float trigger = (visitor.cycling ? 20.6f : 12.9f) + closing * .91f;
    if (distance < trigger) {
      if (flee <= 0) {
        decision = 0;
        pause = lerp(.062f, .29f, smooth(1.f, trigger, distance));
        listen = .72f;
      }
      flee = 4.3f;
    } else
      flee = std::max(0.f, flee - dt);
    float attention = flee > 0 ? 1.f : 1.f - smooth(trigger + .42f, trigger + 9.4f, distance);
    auto follow = [&](float &v, float target, float frequency) {
      v = lerp(v, target, 1 - expf(-frequency * dt));
    };
    follow(alert, attention, attention > alert ? 5.7f : 1.08f);
    decision -= dt;
    routeTime -= dt;
    planAge += dt;
    sidestep = std::max(0.f, sidestep - dt);
    pause = std::max(0.f, pause - dt);
    listen = std::max(0.f, listen - dt);
    if (decision <= 0 || (escaping && flee == 0))
      plan(land, away);

    // An unhurried animal sweeps the ground rather than maintaining a
    // fixed compass course. The head starts the turn before the shoulders.
    float t = float(clock) + (cinnamon ? .47f : 2.7f);
    float wander = .151f * sinf(t * 1.07f) + .093f * sinf(.58f * t + .61f);
    float direction = bearing + (flee > 0 ? .16f : 1.f) * wander;
    if (sidestep <= 0 && routeTime <= 0 && (desired > 0 || speed > .01f))
      steer(land, direction);
    if (sidestep <= 0 && blocked > .81f)
      makeRoom(land);
    float yaw = Wildlife::turn(course - heading);
    float pace = desired * (flee > 0 ? 1.f + .027f * sinf(3.49f * t)
                                     : .97f + .092f * sinf(2.31f * t) + .071f * cosf(1.18f * t));
    if (flee <= 0)
      pace *= 1.f - .43f * smooth(.29f, .82f, alert);
    if (pause > 0)
      pace = 0;
    if (sidestep > 0)
      pace = .193f;
    float turning = smooth(.22f, 1.8f, fabsf(yaw));
    float target = lerp(pace, std::min(pace, flee > 0 ? .55f : .32f), turning);
    float brake = flee > 0 ? 5.3f : 2.12f;
    target = std::min(target, sqrtf(2 * brake * std::max(0.f, clearance - .23f)));
    float accelerationLimit = flee > 0 ? 4.28f : 1.16f;
    float wanted = clamp((target - speed) * (flee > 0 ? 4.67f : 3.32f), -brake, accelerationLimit);
    follow(acceleration, wanted, flee > 0 ? 12.1f : 7.6f);
    float before = speed;
    speed = clamp(speed + acceleration * dt, 0.f, 4.25f);
    float turnLimit = (flee > 0 ? lerp(1.97f, 1.08f, smooth(.6f, 3.9f, speed)) : 1.09f);
    if (sidestep > 0)
      turnLimit = .89f;
    float steering = clamp(yaw * 3.25f, -turnLimit, turnLimit);
    // Translate through the turn. A stationary bear turns only its head.
    steering *= smooth(.045f, .32f, speed);
    follow(yawRate, steering, 7.1f);
    float rotation = dt * yawRate * smooth(.036f, .15f, speed);
    float travel = .5f * (speed + before) * dt;
    V2 start = pos;
    if (travel > 1.e-6f) {
      V2 delta = Wildlife::direction(sidestep > 0 ? course : heading + .5f * rotation) * travel + residue;
      V2 next = pos + delta;
      if (clear(land, next)) {
        residue = delta - (next - pos);
        pos = next;
        heading += rotation;
        clearance = std::max(0.f, clearance - travel);
      } else {
        sidestep = 0;
        routeTime = decision = 0;
        speed = std::max(0.f, speed - brake * dt);
        rotation = 0;
      }
    }
    if (desired > 0 && simd_length(pos - start) < .025f * dt)
      blocked += dt;
    else
      blocked = 0;
    follow(pivot, turning * smooth(.06f, .52f, speed), 7.f);
    trackPaws(dt, rotation / std::max(.00001f, dt), target);

    // Fore/hind load differences set the pitch, lateral transfer and
    // acceleration move the shoulder mass. Head motion lags the withers.
    float run = smooth(1.18f, 3.8f, gaitSpeed);
    float moving = smooth(.06f, .62f, gaitSpeed);
    float beat = phase * tau;
    float fore = paws[0].pressure + paws[2].pressure;
    float aft = paws[1].pressure + paws[3].pressure;
    float imbalance = paws[2].pressure - paws[0].pressure + paws[1].pressure - paws[3].pressure;
    follow(roll, .017f * imbalance + .011f * sinf(beat) * moving + .006f * yawRate * speed, 10.f);
    follow(pitch, .019f * (aft - fore) + .006f * acceleration + .067f * run * sinf(beat + .55f), 16.5f);
    float vertical = lerp(.015f * sinf(2 * beat - .5f),
                          .017f + .026f * cosf(2 * beat + .87f) + .022f * sinf(beat - .18f), run) *
                     moving;
    follow(rise, vertical + .019f * support - .016f * forage, 21.f);
    follow(headRise, rise + .42f * pitch, 9.8f);

    float visitorYaw = Wildlife::turn(atan2f(-away.y, -away.x) - heading);
    attentionTime -= dt;
    if (attentionTime <= 0) {
      float r = hash(int(clock * 13.f), choice, site + 23);
      attentionTime = .87f + 1.53f * r;
      glance = (hash(choice, int(clock * 11.f), site + 71) - .5f) * .61f;
    }
    float look = glance * (1 - run) + .34f * clamp(yaw, -.98f, .98f) + .12f * yawRate;
    if (flee <= 0)
      look = lerp(look, clamp(visitorYaw, -.67f, .67f), smooth(.09f, .94f, alert));
    if (listen > .46f)
      look = clamp(visitorYaw, -.45f, .45f);
    follow(turnHead, clamp(look, -.57f, .57f), 5.22f);
    float sweep = .5f + .5f * sinf(1.24f * t + .64f * sinf(2.17f * t));
    float search = scent * (.64f + .36f * smooth(.12f, .75f, sweep));
    if (scent > .72f)
      search = std::max(search, scent * smooth(.4f, 1.14f, planAge) * smooth(3.78f, 2.55f, planAge));
    // A turn interrupts the scent sweep. Bring the nose level while
    // negotiating the bend, then lower it once the forefeet have settled.
    search *= 1 - .76f * smooth(.18f, .92f, fabsf(yawRate));
    follow(forage, search * (1 - smooth(.26f, .89f, alert)) * (1 - run), flee > 0 ? 6.7f : 3.42f);
  }
  void advance(const Land &land, const Walker &player, double dt) {
    if (dt <= 0 || player.range(site) > 490)
      return;
    cache(land);
    int steps = std::max(1, int(ceil(dt * 60)));
    for (int i = 0; i < steps; ++i) {
      step(land, player, dt / steps);
      clock += dt / steps;
    }
  }
  struct Model : Skin {
    V3 coat, under;
    struct Limb {
      V3 hip, joint, hock, wrist, heel, front, vertical, lateral;
      float reach, pressure;
    };
    std::array<Limb, 4> limbs{};
    // Skin::skin supplies the ring surface and its transverse coordinate.
    // Replace its changing arc length by the longitudinal coordinate of
    // the rest pose. Preserve its cap / triangle-strip order for the groom.
    void tube(float rest, std::initializer_list<Section> rings, int sides, Marking style = Plain,
              V3 lateral = {0, 0, 1}, int mat = 12) {
      size_t first = output.size();
      skin(rings, sides, style, lateral, mat);
      int count = int((output.size() - first) / (6 * sides));
      if (count < 2)
        return;
      float zero = rest < 0 ? -rest : 0;
      auto *v = output.data() + first;
      for (int k = 0; k < 3 * sides; k++)
        (v++)->pos.w = zero;
      for (int i = 1; i < count; i++) {
        float a = zero + rest * (i - 1) / (count - 1), b = zero + rest * i / (count - 1);
        if (i == count - 1)
          for (int k = 0; k < 3 * sides; k++)
            (v++)->pos.w = b;
        for (int j = 0; j < sides; j++, v += 6) {
          v[0].pos.w = v[1].pos.w = v[4].pos.w = a;
          v[2].pos.w = v[3].pos.w = v[5].pos.w = b;
        }
      }
    }
    void fur(std::initializer_list<Section> rings, int sides, V3 lateral) {
      size_t start = output.size();
      tube(.308f, rings, sides, Muzzle, lateral);
      for (size_t i = start; i < output.size(); ++i) {
        auto &v = output[i];
        v.material.xyz *= .61f + .57f * smooth(-.72f, .94f, v.normal.y);
      }
    }
    V3 inverse(V3 v) const { return {simd_dot(v, forward), simd_dot(v, up), simd_dot(v, right)}; }
    // Tilt the rigid sole into the sampled ground plane, then articulate
    // the elbow / stifle and hock back from the planted ankle. Do this
    // before the local-to-render transform, independently of the camera.
    void leg(const Land &land, const Bear &bear, int i, float body, float rock) {
      bool rear = hind(i);
      float side = sideOf(i);
      auto &paw = bear.paws[i];
      V2 p = bear.grounded ? paw.place : bear.footprint(i);
      float heading = bear.grounded ? paw.angle : bear.heading;
      V2 f = Wildlife::direction(heading), r = {-f.y, f.x};
      auto floor = [&](float x, float z) {
        V2 at = bear.home + (p + (x * f + z * r) * scale);
        return land.y(at.x, at.y);
      };
      float slope = (floor(.108f, 0) - floor(-.108f, 0)) / (.216f * scale);
      float camber = (floor(0, .069f) - floor(0, -.069f)) / (.138f * scale);
      V3 along = norm({f.x, clamp(slope, -.47f, .47f), f.y});
      V3 across = norm({r.x, clamp(camber, -.47f, .47f), r.y});
      V3 vertical = norm(simd_cross(across, along));
      V3 lateral = inverse(simd_cross(along, vertical));
      V3 forward = inverse(along * cosf(paw.roll) + vertical * sinf(paw.roll));
      V3 soleUp = norm(simd_cross(lateral, forward));
      V2 delta = p - (bear.pos - bear.home);
      float lift = paw.height;
      float dy = floor(0, 0) - land.y(bear.pos.x, bear.pos.y);
      V3 center = inverse({delta.x, dy, delta.y}) / scale;
      center += inverse(vertical) * .045f + inverse({0, lift, 0});
      float length = rear ? .185f : .153f;
      V3 toe = center + forward * (length * .5f), heel = center - forward * (length * .5f);
      V3 wrist = heel + forward * .041f + soleUp * .096f;
      float sway = (rear ? -1.f : 1.f) * rock;
      float offset = clamp(center.x - (rear ? -.393f : .376f), -.497f, .497f);
      V3 hip = {(rear ? -.385f : .318f) + offset * (rear ? .16f : .27f), body + .671f + side * sway,
                .122f * side + sway * .72f};
      V3 bone = wrist - hip;
      float span = std::max(.05f, simd_length(bone));
      float a = rear ? .261f : .282f, b = rear ? .343f : .305f;
      float projection = clamp((a * a - b * b + span * span) / (2 * span), span * .33f, span * .55f);
      float flex = sqrtf(std::max(.001f, a * a - projection * projection));
      float bend = (rear ? .192f : .139f) * tanhf(flex / (rear ? .194f : .178f));
      V3 axis = norm(V3{-bone.y, bone.x, 0});
      V3 joint = hip + bone * (projection / span) + axis * (rear ? bend : -bend);
      V3 hock = between(joint, wrist, .553f) + axis * (rear ? -.068f - .161f * lift : .026f + .234f * lift);
      V3 shade = coat * .79f;
      // Retain room at the carpus under compression. A bent joint
      // should move to the trailing or leading side instead of pinching
      // the skin to zero width against a planted sole on an incline.
      hock.y = wrist.y + clamp(hock.y - wrist.y, .107f, .146f);
      // A planted paw can cross the torso midline in a pivot. Absorb
      // that twist below the hock instead of folding the upper limb.
      hock.z = hip.z + .046f * tanhf(6.1f * (wrist.z - hip.z));
      hock.x = lerp(hock.x, hip.x, .36f);

      limbs[i] = {hip,         joint, hock, wrist, heel, forward, soleUp, lateral, tanhf(offset * 3.5f),
                  paw.pressure};
      V3 sole = {.008, .006, .004};
      for (int claw = -2; claw <= 2; claw++) {
        float spread = claw * (.033f - .003f * smooth(0, .057f, paw.height));
        V3 base = toe + lateral * spread + forward * (.014f - claw * claw * .005f - side * claw * .0017f) -
                  soleUp * .004f;
        V3 tip = base + forward * .046f + lateral * (spread * .081f) - soleUp * .007f;
        tube(.046f,
             {{base, .025f, .019f, shade},
              {base + forward * .027f - soleUp * .004f, .032f, .018f, under},
              {tip, .016f, .014f, under}},
             7, Plain, lateral);
        V3 horn = {.093, .067, .043};
        tube(.04f,
             {{tip - forward * .009f, .009f, .008f, horn},
              {tip + forward * .012f, .007f, .005f, horn},
              {tip + forward * .028f - soleUp * .024f, .001f, .001f, sole}},
             6, Plain, lateral, 13);
      }
    }
    // One skin from the pelvis through the neck to the upper lip. The
    // shoulder girdle and pelvis roll in opposite directions. Carry the
    // skull's axes gradually into the neck instead of rotating a rigid cap.
    void spine(const Bear &bear, V3 skull, V3 front, V3 up, V3 side, V3 muzzle, float body, float rock,
               float effort, float feed, float t) {
      float breath = .006f * cosf(t * 2.33f);
      // Lean onto the forequarters while feeding. Share the dorsal crest
      // between left and right so one blade cannot lift the whole spine.
      float meanReach = .5f * (limbs[0].reach + limbs[2].reach);
      float meanLoad = .5f * (limbs[0].pressure + limbs[2].pressure);
      float reach = bear.pitch;
      auto p = [&](float x, float y) {
        float flex = .039f * effort * sinf(tau * bear.phase - .46f);
        float arch = .014f * effort * cosf(tau * bear.phase + .13f);
        return V3{x * (1 + flex), y + body + reach * x + arch * smooth(.55f, .02f, fabsf(x)),
                  rock * x * 1.72f};
      };
      auto h = [&](float x, float y) { return skull + front * x + up * y; };
      V3 shoulder = p(.33f, .635f - .023f * feed);
      V3 nape = h(-.115f, .003f);
      V3 crest = between(shoulder, nape, .58f) + V3{.009f, .004f + feed * .012f, 0};
      V3 gold = coat * V3{1.37f, 1.28f, 1.16f};
      V3 chin = muzzle * .77f;
      // Section radii are independent in the dorsal and transverse axes.
      // The lower contour tucks in behind the rib cage and under the jaw.
      Section guide[] = {{p(-.731f, .664f), .012f, .024f, under},
                         {p(-.703f, .65f), .142f, .121f, coat},
                         {p(-.639f, .648f), .241f, .205f, coat},
                         {p(-.556f, .66f), .318f, .266f, gold},
                         {p(-.415f, .673f), .339f, .29f, coat},
                         {p(-.292f, .659f), .339f, .284f, coat * .89f},
                         {p(-.178f, .629f), .326f, .276f, coat * .78f},
                         {p(-.035f, .613f), .337f, .298f + breath, coat},
                         {p(.102f, .612f), .346f, .304f + breath, gold},
                         {p(.218f, .617f), .347f, .299f, coat},
                         {shoulder, .333f, .285f, coat},
                         {between(shoulder, crest, .48f), .29f + .021f * feed, .256f, gold},
                         {crest, .236f, .229f, gold},
                         {between(crest, nape, .5f), .204f, .207f, coat},
                         {nape, .186f, .182f, coat * .93f},
                         {h(-.052f, .006f), .171f, .17f, coat},
                         {h(.012f, .002f), .182f, .171f, coat},
                         {h(.068f, -.005f), .165f, .153f, coat},
                         {h(.101f, -.012f), .14f, .135f, coat * .94f},
                         {h(.134f, -.019f), .113f, .111f, under},
                         {h(.16f, -.024f), .097f, .097f, coat},
                         {h(.192f, -.03f), .085f, .084f, muzzle * .62f},
                         {h(.232f, -.034f), .077f, .074f, muzzle * .91f},
                         {h(.268f, -.039f), .068f, .073f, muzzle},
                         {h(.304f, -.046f), .06f, .074f, chin},
                         {h(.331f, -.051f), .042f, .065f, chin * .81f},
                         {h(.345f, -.058f), .028f, .044f, under},
                         {h(.35f, -.062f), .003f, .005f, under}};
      constexpr int controls = sizeof(guide) / sizeof(guide[0]);
      constexpr int sub = 2, count = (controls - 1) * sub + 1, sides = 30;
      V3 points[count][sides], paint[count][sides], normals[count][sides];
      // Rest coordinates keep the same follicle on the same piece of
      // skin when a shoulder advances or the neck folds toward the ground.
      constexpr float arc[controls] = {0,      .034f,  .101f,  .185f,  .327f,  .454f,  .575f,
                                       .719f,  .857f,  .973f,  1.083f, 1.146f, 1.207f, 1.261f,
                                       1.313f, 1.379f, 1.443f, 1.5f,   1.534f, 1.568f, 1.595f,
                                       1.628f, 1.668f, 1.704f, 1.741f, 1.77f,  1.788f, 1.795f};
      V2 circle[30];
      for (int j = 0; j < sides; j++)
        circle[j] = Wildlife::direction(j * tau / sides);

      for (int i = 0; i < count; i++) {
        int k = i / sub;
        float u = float(i) / sub;
        Section r = guide[k];
        if (i % sub) {
          auto &a = guide[std::max(0, k - 1)], &c = guide[k + 1], &d = guide[std::min(controls - 1, k + 2)];
          auto mid = [](auto a, auto b, auto c, auto d) { return .5625f * (b + c) - .0625f * (a + d); };
          r = {mid(a.p, r.p, c.p, d.p), mid(a.depth, r.depth, c.depth, d.depth),
               mid(a.width, r.width, c.width, d.width), .5f * (r.colour + c.colour)};
        }

        float w = smooth(9.75f, 16.f, u);
        V3 vertical = norm(between({0, 1, 0}, up, w));
        V3 across = norm(between({0, 0, 1}, side, w));
        float turn = rock * .29f * r.p.x;
        V3 tall = norm(vertical + across * turn), wide = norm(across - vertical * turn);
        for (int j = 0; j < sides; j++) {
          float y = circle[j].x, z = circle[j].y;
          // Sweep each shoulder and hip attachment into a curved arch.
          // Distribute the shift through the neighbouring rows to avoid
          // a straight edge across the coat where the limb changes UV charts.
          if (i < 28) {
            float front = smooth(5.1f, .0f, fabsf(float(i) - 19.6f));
            float rear = smooth(5.3f, .0f, fabsf(float(i) - 8.2f));
            float shift = copysignf((.401f * rear + .327f * front) * smooth(.17f, .97f, fabsf(z)), z);
            float cs = cosf(shift), sn = sinf(shift);
            float rotated = y * cs + z * sn;
            z = z * cs - y * sn;
            y = rotated;
          }
          float cheek = fabsf(z);
          float depth = r.depth * y, width = r.width * z;
          V3 c = r.colour;
          float torso = smooth(14.5f, 11.f, u);
          if (u < 15) {
            // Each blade slides forward with its own paw. Its dorsal tip
            // rolls back while the triceps takes up the load below it.
            auto &fore = limbs[z < 0 ? 0 : 2], &rear = limbs[z < 0 ? 1 : 3];
            float unilateral = smooth(0, .47f, cheek);
            float reachSide = lerp(meanReach, fore.reach, unilateral);
            float loadSide = lerp(meanLoad, fore.pressure, unilateral);
            float blade = r.p.x - .313f + .132f * y - reachSide * (.069f - .043f * y) - .014f * feed;
            float loin = r.p.x + .397f + .087f * y - rear.reach * .046f;
            float scap = smooth(.203f, .012f, fabsf(blade));
            float triceps = smooth(.157f, .019f, fabsf(blade + .102f - .042f * y)) * smooth(.67f, -.18f, y);
            float deltoid = smooth(.175f, .028f, fabsf(blade - .081f)) * smooth(.93f, .21f, y);
            float hip = smooth(.258f, .01f, fabsf(loin)) * smooth(-.77f, .1f, y);
            float flank = smooth(.153f, .014f, fabsf(loin - .215f));
            float ridge = smooth(.39f, .92f, y);
            float underside = smooth(-.27f, -.95f, y);
            float underarm = underside * smooth(.209f, .0f, fabsf(r.p.x - .304f));
            float tuck = underside * smooth(.233f, .026f, fabsf(r.p.x + .127f));
            width *= 1.f + torso * (.058f * scap + (.035f + .035f * loadSide + .018f * feed) * triceps +
                                    .073f * deltoid + (.039f + .034f * rear.pressure) * hip - .048f * flank);
            depth += torso * (ridge * (scap * (.015f + .012f * loadSide - .027f * reachSide) +
                                       hip * (.006f + .013f * rear.pressure)) +
                              .034f * underarm + .041f * tuck);
            c *= 1.f +
                 torso * (.106f * scap + .091f * deltoid - .147f * flank - .268f * ridge - .32f * underarm);
          }
          if (u >= 12 && u <= 17) {
            float mane = smooth(12.f, 14.7f, u) * smooth(17.f, 15.2f, u);
            width *= 1.f + .076f * mane * cheek;
            c *= 1.f - .31f * mane * smooth(-.03f, -.89f, y);
          }
          if (u >= 16) {
            float lower = smooth(.04f, -.56f, y);
            float mask = smooth(1.6f, .09f, sq((u - 19.f) * .63f) + sq((y - .415f) * 2.95f));
            float brow = smooth(1.2f, 0.f, sq((u - 18.7f) * .63f) + sq((y - .69f) * 4.13f));
            float jaw = smooth(16.2f, 17.4f, u) * smooth(20.55f, 18.3f, u);
            width *= 1.f - .094f * mask + .089f * brow + .073f * jaw * lower;
            depth += .009f * brow - .008f * jaw * lower;
            float saddle = smooth(16.f, 21.8f, u + .86f * y) * smooth(26.f, 23.f, u);
            float blaze = saddle * smooth(.31f, .96f, y);
            c = Wildlife::blend(c, muzzle * .91f, blaze * .79f);
            c = Wildlife::blend(c, coat * .47f, .63f * mask);
            c *= 1.f + .78f * brow - .28f * lower;
            float lips = smooth(21.f, 24.3f, u) * smooth(-.39f, -.92f, y);
            c = Wildlife::blend(c, V3{.021, .013, .009}, lips);
          }
          points[i][j] = r.p + tall * depth + wide * width;
          if (i < 10)
            points[i][j].x += .032f * smooth(-.08f, -.93f, y) * smooth(9, 2, i);
          float mottle = noise(u * .65f, 5.2f * z + 4.5f * y);
          float bleach = smooth(-.88f, .35f, y);
          paint[i][j] = c * (.53f + .54f * bleach) * (.76f + .49f * mottle);
        }
      }

      // Round the four openings before constructing the limbs.
      // Keep a clear throat at the inner edge even when a hind paw is
      // gathering under the body. A shared point and normal are used at
      // every station along the join.
      LimbSurface surfaces[4];
      for (int k = 0; k < 4; k++) {
        float sign = sideOf(k);
        const auto &limb = limbs[k];
        for (int j = 0; j < 28; j++) {
          auto [a, b] = rim(k, j);
          V2 q = Wildlife::direction(j * tau / 28.f);
          float t = smooth(.98f, -.82f, q.y);
          V3 &v = points[a][b];
          float floor = limb.hock.y + .122f;
          float low = std::max(.332f + body, floor);
          float high = .713f + body;
          V3 ring = {(hind(k) ? -.407f : .298f) + q.x * (hind(k) ? .217f : .185f),
                     lerp(low, high, .5f + .5f * q.y), sign * (.185f + .150f * q.y)};
          ring.x += .063f * limb.reach * (.51f + .49f * t);
          ring.y += .022f * q.x * q.x;
          if (!hind(k))
            ring.x -= .038f * feed * smooth(0, .85f, q.x);
          v = between(v, ring, .68f + .31f * t);
        }
      }
      for (int i = 4; i <= 24; i++) {
        if (i > 12 && i < 16)
          continue;
        V3 mid = .5f * (points[i][14] + points[i][16]);
        mid.y += .009f;
        points[i][15] = mid;
      }
      for (int k = 0; k < 4; k++)
        shapeLimb(k, points, paint, surfaces[k]);
      // Relax the whole junction, following the actual triangle diagonals.
      // Mirrored legs use the other diagonal. Stop above the wrist so no
      // smoothing can displace the anchored sole on uneven ground.
      for (int pass = 0; pass < 14; ++pass) {
        for (int k = 0; k < 4; k++) {
          auto &shape = surfaces[k].shape;
          int diagonalOffset = k < 2 ? 1 : 27;
          V3 temp[28];
          for (int j = 0; j < 28; j++) {
            auto [a, b] = rim(k, j);
            int left = hind(k) ? 4 : 16;
            int x = a + (a == left + 8) - (a == left);
            int z = b + (b == 14 || b == 22) - (b == 8 || b == 16);
            V3 outside = points[x][z];
            if (x != a && z != b)
              outside = .5f * (points[a][z] + points[x][b]);
            V3 around = shape[0][(j + 1) % 28] + shape[0][(j + 27) % 28];
            temp[j] = .32f * shape[0][j] + .13f * around + .16f * shape[1][j] + .23f * outside +
                      .03f * shape[1][(j + diagonalOffset) % 28];
          }
          for (int j = 0; j < 28; j++) {
            auto [a, b] = rim(k, j);
            points[a][b] = shape[0][j] = temp[j];
          }
          for (int i = 1; i < 6; i++) {
            for (int j = 0; j < 28; j++) {
              V3 around = shape[i][(j + 1) % 28] + shape[i][(j + 27) % 28];
              V3 diagonal =
                  shape[i + 1][(j + diagonalOffset) % 28] + shape[i - 1][(j + 28 - diagonalOffset) % 28];
              temp[j] = .36f * shape[i][j] + .07f * around + .156f * (shape[i + 1][j] + shape[i - 1][j]) +
                        .094f * diagonal;
            }
            for (int j = 0; j < 28; j++)
              shape[i][j] = temp[j];
          }
        }
        // Distribute the bend up the neck and into the underbelly.
        V3 temp[30];
        for (int i = 1; i < 33; i++) {
          for (int j = 0; j < 30; j++) {
            bool shoulder = (i >= 4 && i <= 12) || (i >= 16 && i <= 24);
            bool patch = shoulder && ((j >= 8 && j <= 14) || (j >= 16 && j <= 22));
            temp[j] = points[i][j];
            if (patch)
              continue;
            float strength = i >= 25 ? .89f : smooth(5, 12, std::min(j, 30 - j)) * .80f;
            V3 around = points[i][(j + 1) % 30] + points[i][(j + 29) % 30];
            temp[j] = between(temp[j],
                              .40f * temp[j] + .115f * around + .185f * (points[i + 1][j] + points[i - 1][j]),
                              strength);
          }
          for (int j = 0; j < 30; j++)
            points[i][j] = temp[j];
        }
      }
      for (int i = 0; i < count; i++)
        for (int j = 0; j < sides; j++) {
          V3 along = points[std::min(count - 1, i + 1)][j] - points[std::max(i - 1, 0)][j];
          V3 around = points[i][(j + 1) % sides] - points[i][(j + sides - 1) % sides];
          normals[i][j] = norm(simd_cross(around, along));
        }
      for (int k = 0; k < 4; k++)
        seamNormals(k, points, normals, surfaces[k]);
      DetailVertex rows[2][31];
      for (int i = 0; i < count; i++) {
        auto *now = rows[i % 2], *prev = rows[1 - i % 2];
        float radius = lerp(.247f, .083f, smooth(11.f, 23.f, float(i) / sub));
        for (int j = 0; j < sides; j++) {
          now[j] = at(points[i][j], normals[i][j], paint[i][j], 12);
          now[j].pos.w = i % sub ? .5f * (arc[i / sub] + arc[i / sub + 1]) : arc[i / sub];
          now[j].normal.w = .02f + radius * tau * j / sides;
        }
        now[sides] = now[0];
        now[sides].normal.w += radius * tau;
        for (int j = 0; j < sides; ++j) {
          // Four openings on the underside. Their boundary vertices are
          // also the first row of the corresponding limb, with shared normals.
          bool socket =
              ((i > 4 && i <= 12) || (i > 16 && i <= 24)) && ((j >= 8 && j < 14) || (j >= 16 && j < 22));
          if (i && !socket) {
            auto a = prev[j], b = prev[j + 1], c = now[j], d = now[j + 1];
            if (float(i) / sub > 16.5f) {
              a.normal.w += 2.f;
              b.normal.w += 2.f;
              c.normal.w += 2.f;
              d.normal.w += 2.f;
            }
            triangle(a, b, c);
            triangle(c, b, d);
          }
          if (i == 0 || i + 1 == count) {
            auto center = now[j];
            center.pos.xyz = world(guide[i ? controls - 1 : 0].p);
            triangle(center, now[i ? j : j + 1], now[i ? j + 1 : j]);
          }
        }
      }
      for (int k = 0; k < 4; ++k)
        attach(k, surfaces[k]);
    }
    // One sheet of skin from the rib cage or pelvis to the toe pads.
    // The rectangular boundary runs around the flank, brisket and belly.
    // A circular section further down lets the kneecap and elbow slide
    // under the coat without opening a seam when the stride lengthens.
    struct LimbSurface {
      V3 shape[19][28], tint[19][28], rootNormal[28];
    };
    static std::pair<int, int> rim(int id, int j) {
      int a = (hind(id) ? 12 : 24) - std::clamp(j - 3, 0, 8) + std::clamp(j - 17, 0, 8);
      int b = 8 + std::max(0, 3 - j) + std::clamp(j - 11, 0, 6) - std::max(0, j - 25);
      return {a, sideOf(id) < 0 ? 30 - b : b};
    }
    void shapeLimb(int id, const V3 (*points)[30], const V3 (*paint)[30], LimbSurface &surface) {
      constexpr int n = 28;
      auto &[shape, tint, rootNormal] = surface;
      bool rear = hind(id);
      float sign = sideOf(id);
      auto &leg = limbs[id];
      V3 down = leg.wrist - leg.joint;
      V3 radial = norm(V3{1, .52f * down.x, 0});
      V3 across = {0, 0, sign};
      float load = leg.pressure;
      float flex = 1.f - load;
      float length = rear ? .185f : .153f;
      float excursion = clamp(leg.hock.x - leg.hip.x, -.31f, .31f);
      float arc = clamp(leg.joint.x - lerp(leg.hip.x, leg.hock.x, .61f), -.088f, .101f);
      for (int j = 0; j < n; ++j) {
        // Start at the leading edge and walk eight axial and six
        // circumferential intervals twice, mirroring the opposite flank.
        auto [a, b] = rim(id, j);
        V3 root = points[a][b];

        V2 q = Wildlife::direction(j * tau / n);
        float x = q.x, z = q.y;
        float outer = smooth(-.87f, .93f, z);
        float back = smooth(.68f, -.78f, x);
        float fold = rear ? 1.f - back : back;
        V3 ankle = leg.hock + radial * ((rear ? .106f : .091f) * x) + across * (.088f * z);
        V3 carpus = leg.wrist + leg.front * (.074f * x) + leg.lateral * (.073f * sign * z);
        for (int i = 0; i <= 8; ++i) {
          float t = i * .125f;
          float belly = 4 * t * (1 - t);
          float lift = belly * belly;
          // The hamstrings form the trailing edge. The fuller quadriceps
          // run diagonally into the stifle, opposite the foreleg's elbow.
          float band = rear ? x - .51f + .68f * t : x + .50f - .81f * t;
          float bellyWidth = smooth(.69f, .08f, fabsf(band));
          V3 v = between(root, ankle, t);
          v.y -= .063f * belly * (.33f + .67f * outer);
          v.x += belly * arc * (.16f + .44f * outer);
          v.x += lift * x * (rear ? .013f : .009f) * (.42f + .58f * outer);
          v.y += belly * (.011f * outer - .005f);
          // Pull the web of skin into the armpit and inguinal fold.
          // Allow more of the limb to clear the belly as it reaches out.
          float tuck = lift * fold * (1.f - .69f * outer);
          v.x += tuck * ((rear ? -.016f : .021f) + excursion * .101f);
          float power = (rear ? .019f : .014f) + .014f * load;
          float ham = rear ? back * (.010f + .007f * flex) : back * (.007f + .008f * load);
          v.z += sign * (lift * outer * (.027f + power * bellyWidth + ham) + .007f * (1.f - outer) * belly);
          shape[i][j] = v;
          float value = .79f + .13f * outer + .17f * bellyWidth - .11f * back - .17f * fold * (1 - outer);
          tint[i][j] = between(paint[a][b], coat * value, smooth(.02f, .67f, t)) * (1 - .33f * t * t);
        }
        for (int i = 1; i <= 4; ++i) {
          float t = i * .25f;
          float bulge = 4 * t * (1 - t);
          // A taut posterior tendon outside the hock and a flatter wrist.
          V3 v = between(ankle, carpus, t);
          v.x += bulge * ((rear ? -.010f : .007f) - x * .003f);
          v.z -= sign * bulge * z * (rear ? .004f : .003f);
          shape[i + 8][j] = v;
          tint[i + 8][j] = between(tint[8][j], under * .85f, t);
        }
        // Roll the rear edge around the heel onto the sole. All points
        // below the wrist stay in the support plane's coordinate system.
        auto foot = [&](int i, float cx, float cy, float dx, float dy, float width) {
          shape[i][j] = leg.heel + leg.front * (cx + dx * x) + leg.vertical * (cy + dy * x) +
                        leg.lateral * (sign * z * width);
          tint[i][j] = under * (.69f + .17f * x);
        };
        foot(13, .046f, .061f, .081f, .022f, .075f);
        foot(14, .063f, .028f, .077f, .048f, .077f);
        foot(15, .61f * length, .011f, .042f, .056f, .080f);
        foot(16, length, .000f, .003f, .045f, .079f);
        foot(17, length + .025f, -.005f, .000f, .034f, .069f);
        foot(18, length + .042f, -.006f, .000f, .016f, .046f);
      }
      // Relax the transition in the two surface directions. The ribs
      // and the planted foot remain fixed throughout the smoothing.
      {
        V3 previous[n], row[n];
        for (int j = 0; j < n; j++)
          previous[j] = shape[0][j];
        for (int i = 1; i < 12; ++i) {
          for (int j = 0; j < n; j++) {
            V3 around = shape[i][(j + n - 1) % n] + shape[i][(j + 1) % n];
            row[j] = .34f * shape[i][j] + .21f * around + .12f * (shape[i + 1][j] + previous[j]);
          }
          for (int j = 0; j < n; j++) {
            previous[j] = shape[i][j];
            shape[i][j] = row[j];
          }
        }
      }
    }
    void seamNormals(int id, const V3 (*points)[30], V3 (*normals)[30], LimbSurface &surface) {
      constexpr int n = 28;
      auto &[shape, tint, rootNormal] = surface;
      float sign = sideOf(id);
      for (int j = 0; j < n; j++) {
        auto [a, b] = rim(id, j);
        int left = hind(id) ? 4 : 16;
        int x = a + (a == left + 8) - (a == left);
        int z = b + (b == 14 || b == 22) - (b == 8 || b == 16);
        V3 around = shape[0][(j + 1) % n] - shape[0][(j + n - 1) % n];
        V3 along = norm(shape[1][j] - shape[0][j]) + norm(shape[0][j] - points[x][z]);
        rootNormal[j] = normals[a][b] = norm(simd_cross(around, along) * sign);
      }
    }
    void attach(int id, const LimbSurface &surface) {
      constexpr int n = 28, rows = 19;
      const auto &[shape, tint, rootNormal] = surface;
      float sign = sideOf(id), length = hind(id) ? .185f : .153f;
      auto &leg = limbs[id];
      // Longitudinal UVs follow the same follicle from extension through
      // compression, including the turn under the heel. No live arc lengths.
      constexpr float chart[rows] = {.689f, .641f, .593f, .545f, .497f, .449f, .401f, .353f, .305f, .273f,
                                     .241f, .209f, .177f, .139f, .103f, .070f, .039f, .017f, 0};
      DetailVertex strips[2][n + 1];
      for (int i = 0; i < rows; i++) {
        auto *now = strips[i % 2], *prev = strips[1 - i % 2];
        for (int j = 0; j < n; j++) {
          V3 tangent = shape[std::min(i + 1, rows - 1)][j] - shape[std::max(0, i - 1)][j];
          V3 around = shape[i][(j + 1) % n] - shape[i][(j + n - 1) % n];
          V3 normal = norm(simd_cross(around, tangent) * sign);
          if (!i)
            normal = rootNormal[j];
          now[j] = at(shape[i][j], normal, tint[i][j], 12);
          now[j].pos.w = chart[i];
          now[j].normal.w = .02f + .791f * j / n + .106f * smooth(6, -2, i);
        }
        now[n] = now[0];
        now[n].normal.w += .791f;
        if (!i)
          continue;
        for (int j = 0; j < n; ++j) {
          int a = j + (sign < 0), b = j + (sign > 0);
          auto r = prev[a], s = prev[b], t = now[a], u = now[b];
          if (i > 11) {
            r.normal.w += 2.f;
            s.normal.w += 2.f;
            t.normal.w += 2.f;
            u.normal.w += 2.f;
          }
          triangle(r, s, t);
          triangle(t, s, u);
          if (i == rows - 1) {
            auto end = t;
            end.pos.xyz = world(leg.heel + leg.front * (length + .042f) - leg.vertical * .006f);
            triangle(t, u, end);
          }
        }
      }
    }
    void head(const Land &land, const Bear &bear, float t, float locomotion, float run, float body,
              float rock) {
      float feed = bear.forage;
      float breath = sinf(13.8f * t + .77f * sinf(t * 1.61f));
      float sample = .5f + .5f * cosf(3.97f * t + .84f * sinf(t * .81f));
      float sniff = .008f * sinf(t * 2.17f) + .009f * breath * sample * (feed + .09f);
      float yaw = .91f * bear.turnHead + .046f * sinf(1.7f * t) +
                  feed * (.142f * cosf(1.82f * t) + .031f * sinf(5.46f * t));
      float beat = tau * bear.phase;
      float nod = locomotion * (.049f * sinf(beat * 2 - 1.36f) * (1 - run) + .074f * sinf(beat - .83f) * run);
      V3 line = {cosf(yaw), 0, sinf(yaw)}, side = {-sinf(yaw), 0, cosf(yaw)}, vertical = {0, 1, 0};
      float angle =
          lerp(.036f, -.914f, feed) + .14f * bear.alert + .027f * sinf(t * 2.1f) - .413f * run + nod;
      V3 base = {.346f, .694f + bear.headRise, rock * .72f};
      V3 skull = base + .394f * (line * cosf(angle) + vertical * sinf(angle));
      // Protract the muzzle as the head dips. Otherwise the neck can
      // fold into the near shoulder while sniffing on a side slope.
      skull += line * (feed * (.139f + .022f * sample + .003f * breath));
      float pitch = lerp(-.329f, -.93f, feed) + .148f * bear.alert - .057f * run + sniff +
                    .027f * sinf(t * 1.16f) - .36f * nod;
      V3 front = line * cosf(pitch) + vertical * sinf(pitch);
      V3 up = vertical * cosf(pitch) - line * sinf(pitch);
      V3 nose = skull + front * .349f - up * .036f;
      // The muzzle follows the actual slope. Short paired inhalations
      // move it a few millimetres without snapping the entire spine.
      float height = ground(land, nose.x, nose.z) + .069f + .018f * sample + sniff * .51f;
      skull.y += smooth(.67f, 1.f, feed) * (height - nose.y);
      auto pt = [&](float x, float y, float z) { return skull + front * x + up * y + side * z; };
      V3 muzzle = bear.cinnamon ? V3{.21, .103, .054} : V3{.104, .058, .034};
      V3 lips = {.008, .005, .004}, soot = {.016, .013, .012};

      V3 bridge = Wildlife::blend(coat, muzzle, .27f);
      spine(bear, skull, front, up, side, muzzle, body, rock, run, feed, t);
      float jaw = feed * sample * (.003f + .004f * sinf(t * 7.22f));
      fur({{pt(.026f, -.093f, 0), .063f, .103f, under},
           {pt(.097f, -.105f, 0), .061f, .088f, under},
           {pt(.17f, -.107f, 0), .044f, .068f, bridge * .68f},
           {pt(.221f, -.108f - jaw, 0), .032f, .059f, muzzle * .62f},
           {pt(.286f, -.106f - jaw, 0), .026f, .057f, muzzle * .73f},
           {pt(.314f, -.101f - jaw, 0), .017f, .045f, bridge},
           {pt(.329f, -.09f - jaw, 0), .009f, .036f, lips}},
          16, side);
      // A tapered, nearly level nasal pad with two depressed nares.
      // Shape both recesses in the pad; there are no separate round plugs.
      int slices = close ? 32 : 16;
      constexpr int rows = 11;
      constexpr float pad[rows][4] = {
          {.276f, -.006f, .018f, .038f}, {.299f, -.009f, .035f, .051f}, {.317f, -.013f, .039f, .059f},
          {.329f, -.016f, .041f, .062f}, {.341f, -.018f, .041f, .06f},  {.349f, -.019f, .039f, .058f},
          {.357f, -.02f, .036f, .053f},  {.364f, -.022f, .033f, .046f}, {.369f, -.024f, .026f, .036f},
          {.372f, -.027f, .015f, .022f}, {.373f, -.028f, .001f, .003f}};
      V3 padP[rows][32], padC[rows][32];
      for (int i = 0; i < rows; i++)
        for (int j = 0; j < slices; j++) {
          V2 q = Wildlife::direction(j * tau / slices);
          float x = pad[i][0], y = q.x, z = q.y;
          float r = sq((x - .352f) / .016f) + sq((y - .032f - (.351f - x) * 16.f) / .34f);
          float nostril = smooth(1.15f, .31f, r);
          float lip = smooth(.95f, .0f, fabsf(r - 1.3f));
          float groove = smooth(.25f, .0f, fabsf(z)) * smooth(.13f, -.72f, y);
          float width = pad[i][3] * (1.f + .18f * y - .26f * nostril + .054f * lip);
          padP[i][j] = pt(x - .008f * nostril - .005f * groove, pad[i][1] + pad[i][2] * y, width * z);
          padC[i][j] = soot * (1.04f + .39f * y - .93f * nostril + .48f * lip - .35f * groove);
        }
      DetailVertex padV[2][32];
      for (int i = 0; i < rows; i++) {
        auto *prev = padV[1 - i % 2], *now = padV[i % 2];
        for (int j = 0; j < slices; j++) {
          V3 along = padP[std::min(rows - 1, i + 1)][j] - padP[std::max(0, i - 1)][j];
          V3 around = padP[i][(j + 1) % slices] - padP[i][(j + slices - 1) % slices];
          now[j] = at(padP[i][j], norm(simd_cross(around, along)), padC[i][j], 13);
          now[j].pos.w = pad[i][0];
          now[j].normal.w = 2.04f + .31f * j / slices;
        }
        if (i)
          for (int j = 0; j < slices; j++) {
            int k = (j + 1) % slices;
            triangle(prev[j], prev[k], now[j]);
            triangle(now[j], prev[k], now[k]);
          }
      }
      for (float s : {-1.f, 1.f}) {
        V3 dark = {.0015, .001, .001};
        tube(.183f,
             {{pt(.176f, -.095f, s * .061f), .001f, .001f, under},
              {pt(.215f, -.092f, s * .056f), .004f, .005f, lips},
              {pt(.27f, -.092f, s * .054f), .005f, .006f, lips},
              {pt(.304f, -.091f, s * .049f), .005f, .006f, lips},
              {pt(.329f, -.083f, s * .039f), .004f, .003f, lips},
              {pt(.343f, -.078f, s * .01f), .003f, .002f, lips}},
             9, Muzzle, up);
        float blink = 1.f - .948f * smooth(.993f, .9996f, cosf(t * 1.28f + .72f * cosf(t * .74f)));
        V3 outward = norm(front * .77f + side * s + up * .38f);
        V3 horizontal = norm(front - side * (s * .77f) + up * .11f);
        V3 axis = norm(simd_cross(outward, horizontal) * s);
        V3 center = pt(.136f, .026f, s * .091f);
        auto eye = [&](float x, float h, float inset) {
          return center + horizontal * x + axis * h + outward * inset;
        };
        int layer = 0, nseg = close ? 20 : 10;
        DetailVertex eyeV[2][20];
        auto lid = [&](float x, float height, float z, V3 tint, int mat) {
          auto *row = eyeV[layer % 2], *prev = eyeV[1 - layer % 2];
          for (int j = 0; j < nseg; j++) {
            V2 q = Wildlife::direction(j * tau / nseg);
            // Interpolate from arc spacing on the open eye to even
            // spacing along the lash line as the lids close. This keeps
            // the skin near the canthi from bunching up during a blink.
            float closed = (1 - blink) * (layer < 6 ? 1.f : layer == 6 ? .66f : 0.f);
            float u = x * lerp(q.x, asinf(q.x) * (4.f / tau), closed);
            float v = q.y * height * (1.f - .39f * q.x * q.x);
            V3 normal = norm(outward + horizontal * (u * 36.f) + axis * (v * 46.f));
            V3 pigment = tint;
            if (layer >= 2 && layer <= 5)
              pigment *= 1.f - .61f * q.y;
            row[j] = at(eye(u, v, z), normal, pigment, mat);
            row[j].pos.w = q.x * x;
            row[j].normal.w = 2.06f + q.y * x * .76f * (1.f - .39f * q.x * q.x);
          }
          if (layer)
            for (int j = 0; j < nseg; j++) {
              int k = (j + 1) % nseg;
              triangle(prev[j], row[j], prev[k]);
              triangle(row[j], row[k], prev[k]);
            }
          layer++;
        };
        lid(.0001f, .0001f, .012f, dark, 13);
        lid(.007f, .0069f * blink, .0113f, dark, 13);
        lid(.013f, .0112f * blink, .009f, V3{.018, .007, .003}, 13);
        lid(.017f, .0119f * blink, .0076f, V3{.032, .013, .004}, 13);
        lid(.02f, .0125f * blink, .006f, dark, 13);
        lid(.022f, .0138f * blink, .007f, lips, 12);
        lid(.025f, .0104f * blink + .0064f, .0063f, under * .53f, 12);
        lid(.032f, .023f, .002f, coat * .81f, 12);
        lid(.042f, .034f, -.013f, coat, 12);
        // A rounded, open concha faces forward and slightly outward. Fold
        // the rim back over the inner surface instead of stacking capsules.
        float angle = .525f + .067f * sinf(t * 2.7f + s) + .18f * run;
        V3 earDir = norm(up * cosf(angle) + side * (s * sinf(angle)) - front * (.19f + .58f * run));
        float flick = powf(.5f + .5f * sinf(t * 1.46f + 1.3f * s), 12.f) * sinf(t * 13.f + s);
        float listen = 1.02f + .20f * bear.alert + .38f * flick;
        V3 lateral = norm(simd_cross(earDir, front + side * (s * listen)));
        V3 earFront = norm(simd_cross(lateral, earDir));
        V3 root = pt(.012f, .119f, s * .096f);
        constexpr float shape[][4] = {{.0f, .028f, .026f, .0f},      {.023f, .043f, .023f, -.004f},
                                      {.052f, .059f, .015f, -.006f}, {.081f, .063f, .011f, -.01f},
                                      {.102f, .057f, .008f, -.014f}, {.122f, .042f, .008f, -.017f},
                                      {.133f, .025f, .006f, -.019f}, {.14f, .002f, .001f, -.021f}};

        V3 ep[8][24], ec[8][24];
        int cnt = close ? 24 : 12;
        for (int i = 0; i < 8; i++)
          for (int j = 0; j < cnt; j++) {
            V2 q = Wildlife::direction(j * tau / cnt);
            float depth = shape[i][3] + q.x * shape[i][2] * 1.49f;
            depth += smooth(0, 3, i) * (.022f * q.y * q.y + .012f * smooth(3, 7, i));
            ep[i][j] = root + earDir * shape[i][0] + lateral * (q.y * shape[i][1]) + earFront * depth;
            float inside = smooth(.29, .89, q.x) * smooth(7.f, 4.f, i);
            V3 c = Wildlife::blend(coat * .81f, muzzle * .53f, smooth(.16, .53, q.x));
            ec[i][j] = Wildlife::blend(c, under * .29f, inside) * lerp(1.f, .52f, smooth(4, 7, i));
          }
        DetailVertex earV[2][24];
        for (int i = 0; i < 8; i++) {
          auto *row = earV[i % 2], *prev = earV[1 - i % 2];
          for (int j = 0; j < cnt; j++) {
            V3 along = ep[std::min(7, i + 1)][j] - ep[std::max(i - 1, 0)][j];
            V3 around = ep[i][(j + 1) % cnt] - ep[i][(j + cnt - 1) % cnt];
            row[j] = at(ep[i][j], norm(simd_cross(around, along)), ec[i][j], 12);
            row[j].pos.w = .14f - shape[i][0];
            row[j].normal.w = 2.08f + .27f * j / cnt;
          }
          if (i)
            for (int j = 0; j < cnt; j++) {
              int k = (j + 1) % cnt;
              triangle(prev[j], prev[k], row[j]);
              triangle(row[j], prev[k], row[k]);
            }
        }
      }
    }
    void draw(const Land &land, const Bear &bear, float t) {
      float stride = smooth(.075f, .51f, bear.gaitSpeed);
      float run = smooth(1.18f, 3.8f, bear.gaitSpeed);
      float rock = bear.roll;
      float body = bear.rise;
      for (int i = 0; i < 4; i++)
        leg(land, bear, i, body, rock);
      head(land, bear, t, stride, run, body, rock);
    }
  };
  void append(const Land &land, const Walker &visitor, double, vector<DetailVertex> &destination) const {
    if (visitor.range(site) > 490)
      return;

    V2 f = Wildlife::direction(heading);
    float slope = land.y(pos.x + f.x * .5f, pos.y + f.y * .5f) - land.y(pos.x - f.x * .5f, pos.y - f.y * .5f);
    V3 forward = Skin::norm({f.x, clamp(slope, -.31f, .31f), f.y});
    V3 right = {-f.y, 0, f.x};
    V3 origin = {pos.x, land.y(pos.x, pos.y), pos.y};
    V3 coat = cinnamon ? V3{.078, .033, .016} : V3{.0165f, .0127f, .0109f};
    // Keep the topology and UV chart fixed even across binocular zoom.
    Skin skin = {destination, origin, forward, simd_cross(right, forward), right, scale, true, 0.f};
    skin.reference = visitor.eye();
    Model model = {skin, coat, coat * .58f};
    model.draw(land, *this, float(clock) + (cinnamon ? .21f : 0.f));
  }
};
