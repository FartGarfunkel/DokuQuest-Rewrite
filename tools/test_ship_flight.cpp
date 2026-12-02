// tools/test_ship_flight.cpp — the ship's free flight (sim/ship_flight.h): the model on its own over a made-up land (take-off,
// hovering, cruise and boost, steering, the clearance over the land, unloaded land holding it, the edge, landing on flat
// ground, a gentle slope, refusals on steep ground, water and from too high), space (thrust, boost, the dampers, the pulse
// drive charging, running, stopping short of a body, braking, a dry tank), the handovers between the land and the globe,
// the home-to-Moon run timed; then the flight in a world (sim/ship_fly.cpp): the helm, the record, the handovers with real
// realms. Run: build/test_ship_flight (exit code = failures)
#include "core/init.h"
#include "sim/ship_flight.h"
#include "common/fs.h"
#include <cstdio>
#include <cmath>

using namespace dq;
using glm::dvec3;
static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static std::string f2(double v) { char b[32]; snprintf(b, sizeof b, "%.2f", v); return b; }
static double deg(double r) { return r * 180.0 / FPI; }
static float rad(double d) { return (float)(d * FPI / 180.0); }

int test_ship_fly_world(const std::string& ud);   // (below: the flight in a world)

int main(int argc, char** argv) {
  std::string ud = "build/scratch/dq-test-ship-flight";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const ShipFlightNums& N = shipFlightNums();
  const float dt = 1.f / 30;
  const int base = 512;   // (the band's base: the Overworld's)
  ShipFootprint fp; fp.anchor = dvec3(0.5, base + 126.05, 0.5);

  printf("[the numbers]\n");
  const float M2B = 7.f / 6.f;
  auto near = [](float a, float b) { return std::fabs(a - b) < 0.01f * std::max(1.f, std::fabs(b)); };
  check(N.blocksPerUnit == 50000 && N.pulse.charge == 2 && near(N.takeoff.height, 90 * M2B) && near(N.spaceEngine.maxSpeed, 180 * M2B) &&
        near(N.spaceEngine.boostMaxSpeed, 1100 * M2B) && near(N.planetEngine.maxSpeed, 130 * M2B) && near(N.planetEngine.minSpeed, 1 * M2B) &&
        near(N.planetEngine.boostMaxSpeed, 185 * M2B) && N.spaceEngine.turnStrength == 0.6f && N.planetEngine.turnStrength == 0.7f && N.steer.mouseMaxPx == 450,
        "data/space/ship_flight.json is read: the reference corvette's engines at 7/6 blocks a metre (space 180, boost 1,100; air 1 to 130, boost 185 m/s), its turns 0.6 / 0.7, the reticle's 450 px");

  // land: flat at y 600 (or a slope, or water) as the world's probe would give it
  double slope = 0; bool water = false, holeAhead = false;
  GroundFn flat = [&](double x, double z) {
    GroundSample g; g.known = !(holeAhead && x > 40); g.top = 600 + std::tan(slope) * z; g.water = water; return g;
  };
  auto run = [&](ShipPose& s, HelmIn in, float secs, FlyEvents* all = nullptr, float launch = 200) {
    for (int i = 0; i < (int)std::lround(secs / dt); i++) {
      FlyEvents ev; flyAir(N, s, in, flat, fp, base, 1.f, launch - (all ? all->launch : 0.f), dt, ev);
      if (all) { all->tookOff |= ev.tookOff; all->landed |= ev.landed; all->landingStarted |= ev.landingStarted; all->exited |= ev.exited; all->held |= ev.held; all->dry |= ev.dry; all->cells += ev.cells; all->launch += ev.launch; if (!ev.say.empty()) all->say = ev.say; }
      in.aimYaw = in.aimPitch = 0;   // (a look's turn is one step's)
    }
  };

  printf("[take-off]\n");
  {
    ShipPose s; s.mode = FlyMode::Landed; s.p = dvec3(10.5, 600, 20.5);
    HelmIn in; FlyEvents ev;
    run(s, in, 1.f, &ev);
    check(s.mode == FlyMode::Landed && s.p.y == 600 && s.gear == 1, "landed and left alone it stands on its legs");
    in.up = 1; ev = FlyEvents();
    run(s, in, 1.f, &ev);
    check(ev.tookOff && ev.launch == N.launch.cost && ev.cells == 0 && s.phase == FlyPhase::Takeoff && s.p.y > 620 && s.p.y < 690 && s.hover > 0.9f,
          "lift held: it rises on its launch thrusters, the hover jets under it (" + f2(s.p.y - 600) + " up after 1 s), 50 of their 200 charge spent, no fuel cell");
    run(s, HelmIn(), 1.1f, &ev);
    check(s.phase == FlyPhase::Air && std::fabs(s.p.y - (600 + N.takeoff.height)) < 0.5 && s.gear == 0, "in 2 s it hangs the reference's 90 m (105 blocks) up, the gear stowed");
    ShipPose d; d.mode = FlyMode::Landed; d.p = dvec3(0, 600, 0); FlyEvents e2;
    run(d, in, 1.f, &e2, 0);
    check(d.mode == FlyMode::Landed && e2.dry && !e2.say.empty(), "with the launch thrusters drained it can't lift off, and says why");
    ShipPose d2; d2.mode = FlyMode::Landed; d2.p = dvec3(0, 600, 0); FlyEvents e3;
    run(d2, in, 1.f, &e3, 49);
    check(d2.mode == FlyMode::Landed && e3.dry, "49 left of the charge: still not enough for a take-off (50)");
    check(N.launch.charge == 200 && N.launch.regenSeconds == 1440 && N.launch.cellCharge == 400, "the launch charge's numbers: 200, refilling over 1,440 s, a fuel cell 400");
  }

  printf("[the planet engine: its floor, cruise, boost, braking]\n");
  {
    ShipPose s; s.mode = FlyMode::Air; s.phase = FlyPhase::Air; s.p = dvec3(0, 650, 0);
    run(s, HelmIn(), 3.f);
    check(near(s.speed, N.planetEngine.minSpeed) && s.thr < 0.4f, "let go in the air the corvette all but hovers at its floor (1 m/s): the drive at a faint idle");
    HelmIn in; in.thrust = 1;
    run(s, in, 1.f);
    check(s.speed > 12 && s.speed < 30, "thrust builds speed up, not all at once (" + f2(s.speed) + " after 1 s)");
    run(s, in, 15.f);
    check(std::fabs(s.speed - N.planetEngine.maxSpeed) < 1.f, "held, it cruises at the reference's 130 m/s (" + f2(s.speed) + " blocks a second)");
    in.boost = true; run(s, in, 25.f);
    check(std::fabs(s.speed - N.planetEngine.boostMaxSpeed) < 1.5f && s.thr > 1.f, "boost: 185 m/s (" + f2(s.speed) + "), the drive flaring");
    HelmIn none; run(s, none, 2.f);
    check(std::fabs(s.speed - N.planetEngine.maxSpeed) < 3.f && s.thr < 0.2f, "let go, the boost's overspeed is braked off back to cruise (" + f2(s.speed) + "), the drive down to its idle");
    run(s, none, 3.f);
    check(s.speed > N.planetEngine.maxSpeed - 6, "and let go it keeps its way (" + f2(s.speed) + ")");
    HelmIn br; br.brake = 1; run(s, br, 4.f);
    check(near(s.speed, N.planetEngine.minSpeed) && s.retro > 0.5f, "braked, it slows to its floor in a few seconds, the retro jets firing");
  }

  printf("[steering: the reticle, the bank]\n");
  {
    const float reach = N.steer.mouseRadPerPx * N.steer.mouseMaxPx;   // (the look's radians that put the reticle at its full reach)
    ShipPose s; s.mode = FlyMode::Air; s.phase = FlyPhase::Air; s.p = dvec3(0, 650, 0); s.speed = 40;
    HelmIn in; in.aimYaw = reach * 20.f / 450.f;   // (20 px: inside the 30 px dead ring)
    run(s, in, 1.f);
    check(std::fabs(s.w.y) < 1e-4f && std::fabs(s.aimY - 20.f / 450.f) < 1e-4f, "the mouse 20 px off: inside the dead ring, no turn, the reticle stays where it was put");
    HelmIn more; more.aimYaw = reach * 430.f / 450.f; run(s, more, dt);   // (out to 450 px: full stick)
    const float full = N.steer.kTurn * N.planetEngine.turnStrength * N.steer.turnRudder;
    run(s, HelmIn(), 1.f);
    check(std::fabs(s.w.y - full) < 0.02f && s.yaw > 0.3f, "out at 450 px: the full stick, a steady turn left at the hull's rate (" + f2(deg(s.w.y)) + " deg/s) while it's held there");
    check(s.roll < -rad(30) && s.roll > -rad(46), "turning, it banks into the turn (" + f2(deg(s.roll)) + " deg)");
    HelmIn back; back.aimYaw = -reach; run(s, back, dt); run(s, HelmIn(), 1.5f);
    check(std::fabs(s.w.y) < 0.01f && std::fabs(s.roll) < 0.03f, "the reticle back in the middle: the turn eases out and the bank rights itself");
    HelmIn r; r.roll = 1; r.thrust = 1; const float y0 = s.yaw; run(s, r, 0.8f);
    check(s.roll > 0.4f && s.yaw < y0 - 0.02f, "rolled right with speed on, it banks and turns right (" + f2(deg(s.yaw - y0)) + " deg)");
    ShipPose q = s; q.roll = 0; q.w = vec3(0); q.aimY = q.aimP = 0;
    HelmIn up; up.aimPitch = reach; run(q, up, dt); run(q, HelmIn(), 3.f);
    check(std::fabs(deg(q.pitch) - N.air.pitchMax) < 0.1, "the nose comes up no further than 45 degrees in the air");
    // a pad: the stick is the reticle; let go, it's back in the middle and the turn stops
    ShipPose g; g.mode = FlyMode::Air; g.phase = FlyPhase::Air; g.p = dvec3(0, 650, 0); g.speed = 40;
    HelmIn st; st.stick = true; st.stickX = 1; run(g, st, 1.f);
    check(g.yaw < -0.2f && std::fabs(g.w.y + full) < 0.02f, "a pad's stick held right turns it right at the hull's rate (" + f2(deg(-g.w.y)) + " deg/s)");
    HelmIn let; let.stick = true; run(g, let, 1.f);
    check(std::fabs(g.w.y) < 0.01f, "let go, the turn eases out");
  }

  printf("[the land not loaded yet, the edge]\n");
  {
    holeAhead = true;
    ShipPose s; s.mode = FlyMode::Air; s.phase = FlyPhase::Air; s.p = dvec3(30, 650, 0); s.yaw = -1.5708f;   // (nose east)
    HelmIn in; in.thrust = 1; FlyEvents ev;
    run(s, in, 3.f, &ev);
    check(ev.held && s.p.x < 41, "flying into land not loaded yet it waits at its edge (x " + f2(s.p.x) + ")");
    holeAhead = false;
    ShipPose e; e.mode = FlyMode::Air; e.phase = FlyPhase::Air; e.p = dvec3(0, base + 240, 0); e.pitch = 0.7f; e.speed = 60;
    HelmIn up; up.thrust = 1; FlyEvents ee; run(e, up, 2.f, &ee);
    check(ee.exited, "climbing past band y 250: the edge, out to space");
  }

  printf("[landing]\n");
  {
    ShipPose s; s.mode = FlyMode::Air; s.phase = FlyPhase::Air; s.p = dvec3(3.3, 615, 7.8); s.yaw = 0.2f;
    HelmIn in; in.land = true; in.down = 1; FlyEvents ev;
    run(s, in, 0.6f, &ev);
    check(ev.landingStarted && s.phase == FlyPhase::Landing, "low and slow over flat ground, the land key held half a second: it comes in to land");
    run(s, in, 7.f, &ev);
    const dvec3 c = airTurn(s.yaw, 0, 0) * fp.anchor;
    check(ev.landed && s.mode == FlyMode::Landed && std::fabs(s.p.y - 600) < 0.01 && s.gear == 1, "it settles on its legs on the ground, the gear down");
    check(std::fabs(s.yaw) < 1e-4f && std::fabs(s.p.x - c.x - std::round(s.p.x - c.x)) < 1e-6 && std::fabs(s.p.z - c.z - std::round(s.p.z - c.z)) < 1e-6,
          "turned square to the land and set on whole blocks (its cells lie on the world's)");
    // a gentle slope
    slope = 18 * FPI / 180;
    ShipPose g; g.mode = FlyMode::Air; g.phase = FlyPhase::Air; g.p = dvec3(0, 620, 0); FlyEvents ge;
    run(g, in, 8.f, &ge);
    check(ge.landed, "on an 18-degree slope it lands (the uphill legs set a little in)");
    slope = 25 * FPI / 180;
    ShipPose st; st.mode = FlyMode::Air; st.phase = FlyPhase::Air; st.p = dvec3(0, 625, 0); FlyEvents se;
    run(st, in, 2.f, &se);
    check(!se.landingStarted && se.say.find("steep") != std::string::npos, "on a 25-degree slope it won't (the reference's most is 22): \"" + se.say + "\"");
    slope = 0; water = true;
    ShipPose w; w.mode = FlyMode::Air; w.phase = FlyPhase::Air; w.p = dvec3(0, 610, 0); FlyEvents we;
    run(w, in, 2.f, &we);
    check(!we.landingStarted && we.say.find("water") != std::string::npos, "over water it won't: \"" + we.say + "\"");
    water = false;
    ShipPose hi; hi.mode = FlyMode::Air; hi.phase = FlyPhase::Air; hi.p = dvec3(0, 760, 0); FlyEvents he;
    run(hi, in, 1.f, &he);
    check(!he.landingStarted && he.say.find("high") != std::string::npos, "too high it says so...");
    run(hi, in, 16.f, &he);
    check(he.landed, "...and holding the land key it comes down and lands");
    ShipPose f; f.mode = FlyMode::Air; f.phase = FlyPhase::Air; f.p = dvec3(0, 610, 0); f.speed = 150; FlyEvents fe;
    HelmIn fl; fl.land = true; run(f, fl, 0.6f, &fe);
    check(!fe.landingStarted && fe.say.find("fast") != std::string::npos, "too fast to land: \"" + fe.say + "\"");
    ShipPose a; a.mode = FlyMode::Air; a.phase = FlyPhase::Air; a.p = dvec3(0, 610, 0); FlyEvents ae;
    run(a, in, 0.7f, &ae);
    HelmIn pull; pull.up = 1; run(a, pull, 0.2f, &ae);
    check(a.phase == FlyPhase::Air && !ae.landed, "lift held during a landing calls it off");
  }

  printf("[space]\n");
  std::vector<SpaceBody> bodies = {{"home", dvec3(0), 1000, true}, {"moon", dvec3(400000, 0, 0), 465, true}};
  auto runS = [&](ShipPose& s, HelmIn in, float secs, FlyEvents* all = nullptr, int fuel = 10) {
    for (int i = 0; i < (int)std::lround(secs / dt); i++) {
      FlyEvents ev; flySpace(N, s, in, bodies, fuel - (all ? all->cells : 0), dt, ev);
      if (all) { all->pulseStart |= ev.pulseStart; all->pulseEnd |= ev.pulseEnd; all->entered |= ev.entered; all->dry |= ev.dry; all->cells += ev.cells; }
      in.aimYaw = in.aimPitch = 0;
    }
  };
  {
    ShipPose s; orbitToSpace(N, s, 1000);
    check(s.mode == FlyMode::Space && std::fabs(glm::length(s.p) - 1160) < 0.5, "from orbit it flies from the old orbit view's place (1.16 radii out)");
    HelmIn in; in.thrust = 1; runS(s, in, 12.f);
    check(std::fabs(s.speed - N.spaceEngine.maxSpeed) < 1.f, "thrust: the reference's 180 m/s in space (" + f2(s.speed) + " blocks a second)");
    in.boost = true; runS(s, in, 8.f);
    check(std::fabs(s.speed - N.spaceEngine.boostMaxSpeed) < 2.f, "boost: 1,100 m/s (" + f2(s.speed) + ")");
    runS(s, HelmIn(), 2.f);
    check(std::fabs(s.speed - N.spaceEngine.maxSpeed) < 5.f && s.thr < 0.2f, "let go after a boost its overspeed is braked off to cruise (" + f2(s.speed) + ")");
    runS(s, HelmIn(), 10.f);
    check(s.speed > N.spaceEngine.maxSpeed * 0.85f, "and let go it keeps its way (" + f2(s.speed) + ": only a slow drag)");
    HelmIn br; br.brake = 1; runS(s, br, 5.f);
    check(near(s.speed, N.spaceEngine.minSpeed) && s.retro > 0.5f, "braked, it slows to its floor (1 m/s), the retro jets firing");
    // drift: turned a quarter at speed, the old way dies off at directionBrake (an e-fold in 1 / 1.5 s)
    ShipPose dr = s; dr.speed = 0; dr.v = vec3(dr.q * dvec3(1, 0, 0)) * 200.f; dr.throttle = 0;
    runS(dr, HelmIn(), 1.f / N.spaceEngine.directionBrake);
    const float side = glm::dot(dr.v, vec3(dr.q * dvec3(1, 0, 0)));
    check(std::fabs(side - 200.f / 2.71828f) < 10.f, "drift: a way off the nose dies off at the reference's direction brake (" + f2(side) + " of 200 left after 1/1.5 s)");
    // the reticle turns it in space too, steadily, at the corvette's rate
    const float reach = N.steer.mouseRadPerPx * N.steer.mouseMaxPx;
    ShipPose r0 = s; r0.speed = 0; r0.v = vec3(0); r0.w = vec3(0); r0.aimY = r0.aimP = 0;
    ShipPose r = r0; HelmIn q; q.aimYaw = reach; runS(r, q, dt);
    double ang = 0, tq = 0;
    while (ang < FPI / 2 && tq < 20) { runS(r, HelmIn(), dt); tq += dt; ang = std::acos(std::clamp(glm::dot(r0.q * dvec3(0, 0, -1), r.q * dvec3(0, 0, -1)), -1.0, 1.0)); }
    const float spaceYaw = N.steer.kTurn * N.spaceEngine.turnStrength * N.steer.turnRudder;
    check(tq < 20 && std::fabs(r.w.y - spaceYaw) < 0.02f, "the reticle out full turns her steadily in space at the corvette's rate (" + f2(deg(r.w.y)) + " deg/s): a quarter turn in " + f2((float)tq) + " s");
    check(glm::distance(r.p, r0.p) <= N.spaceEngine.minSpeed * tq + 0.5, "turned a quarter in place: round about her own place, no further than her floor's drift (" + f2((float)glm::distance(r.p, r0.p)) + " blocks)");
  }

  printf("[the pulse drive]\n");
  {
    ShipPose s; orbitToSpace(N, s, 1000);
    // aim the nose at the Moon (+x)
    s.q = glm::angleAxis(-FPI / 2, dvec3(0, 1, 0));
    HelmIn p; p.pulse = true; FlyEvents ev;
    runS(s, p, 1.f, &ev);
    check(s.phase == FlyPhase::PulseCharge && !ev.pulseStart, "held, the pulse drive charges first");
    runS(s, p, 1.1f, &ev);
    check(ev.pulseStart && s.phase == FlyPhase::Pulse && ev.cells == 1, "charged in 2 s it fires (a fuel cell)");
    runS(s, HelmIn(), 0.6f, &ev);
    const float pulseTop = N.pulse.speed * N.pulse.corvetteBoost;
    check(std::fabs(s.pulseSpeed - pulseTop) < pulseTop * 0.01f, "at the reference's speed in a moment: 30,000 m/s x the corvette's 3, in blocks (" + f2(s.pulseSpeed) + " a second)");
    double t = 0;
    while (s.phase != FlyPhase::Space && t < 60) { runS(s, HelmIn(), dt, &ev); t += dt; }
    const double alt = glm::length(s.p - bodies[1].c) - 465;
    check(ev.pulseEnd && alt > N.pulse.marginPlanet * 0.6 && alt < N.pulse.marginPlanet * 1.6, "it drops out about its margin (5,000 m) short of the Moon's face (" + f2(alt) + " over it, " + f2(t) + " s of pulse)");
    // in the rest of the way and into its air
    HelmIn b; b.thrust = 1; b.boost = true; double t2 = 0; FlyEvents e2;
    while (!e2.entered && t2 < 40) { runS(s, b, dt, &e2); t2 += dt; }
    check(e2.entered && s.entryBody == "moon", "boosting in, low over the Moon it comes into its air (" + f2(t2) + " s)");
    check(t + 2 + t2 < 60, "home to the Moon's air in under a minute with the pulse drive (" + f2(t + 2 + t2) + " s)");
    // braked, it stops; dry, it won't go
    ShipPose q; orbitToSpace(N, q, 1000); q.q = glm::angleAxis(-FPI / 2, dvec3(0, 1, 0));
    FlyEvents qe; runS(q, p, 2.2f, &qe); runS(q, HelmIn(), 1.f, &qe);
    HelmIn br; br.brake = 1; runS(q, br, 0.2f, &qe);
    check(qe.pulseEnd && q.phase != FlyPhase::Pulse, "braking drops it out of the pulse");
    ShipPose d; orbitToSpace(N, d, 1000); FlyEvents de;
    runS(d, p, 2.5f, &de, 0);
    check(de.dry && d.phase != FlyPhase::Pulse, "with the tank dry the pulse won't fire");
    // near a station: no pulse (the reference's 2,000 m)
    std::vector<SpaceBody> withStation = bodies; withStation.push_back({"waystation", dvec3(0), 20, false, false, true});
    ShipPose ns; orbitToSpace(N, ns, 1000); withStation.back().c = ns.p + dvec3(0, 0, -500);
    FlyEvents ne; for (int i = 0; i < 90; i++) { FlyEvents e1; flySpace(N, ns, p, withStation, 10, dt, e1); ne.pulseStart |= e1.pulseStart; if (!e1.say.empty()) ne.say = e1.say; }
    check(!ne.pulseStart && ns.phase != FlyPhase::Pulse && ne.say.find("station") != std::string::npos, "within its reach of a station the pulse won't charge: \"" + ne.say + "\"");
  }

  printf("[the land and the globe]\n");
  {
    GlobeMark mark;
    ShipPose s; s.mode = FlyMode::Air; s.phase = FlyPhase::Air; s.realm = 7; s.p = dvec3(1234.5, base + 251, -321.25); s.yaw = 0.7f; s.speed = 40;
    airToSpace(N, s, 1000, mark);
    check(s.mode == FlyMode::Space && std::fabs(glm::length(s.p) - 1120) < 0.01 && mark.x == 1234.5, "out at the edge: over the globe, 0.12 radii up, the place it left marked");
    const glm::dvec3 up = glm::normalize(s.p);
    check(up.x > 0.85 && up.z < -0.2, "over the right part of the globe (east and north of the landing ground)");
    check(s.speed > 39 && s.speed < 41, "its way carried out of the air (" + f2(s.speed) + ")");
    spaceToAir(N, s, 1000, mark, 7, base);
    check(s.mode == FlyMode::Air && s.realm == 7 && std::fabs(s.p.x - 1234.5) < 1e-6 && std::fabs(s.p.z + 321.25) < 1e-6 && s.p.y == base + N.edge.entryY,
          "back in at once: the same land under it, at the entry height");
    check(std::fabs(s.yaw - 0.7f) < 1e-3f, "heading the same way (" + f2(s.yaw) + ")");
    // the far side of the globe: a whole turn east comes back to the land near the mark, not 6,283 blocks on
    ShipPose t = s; airToSpace(N, t, 1000, mark);
    t.p = glm::length(t.p) * glm::dvec3(std::sin(-0.2), std::cos(-0.2), 0.0);   // (moved round to 0.2 rad west of the landing ground)
    spaceToAir(N, t, 1000, mark, 7, base);
    check(std::fabs(t.p.x - (1234.5 + (-0.2 - 1.2345) * 1000)) < 1, "coming in elsewhere: the land that far round from where it left (" + f2(t.p.x) + ")");
  }

  test_ship_fly_world(ud);
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}

// ---- the flight in a world (sim/ship_fly.cpp): the helm, take-off from home, the edge, the pulse to the Moon, landing ----
#include "sim/ship_fly.h"
#include "sim/ship.h"
#include "core/itemstack.h"
#include "sim/station_kind.h"
#include "sim/station_dock.h"
#include "sim/space_places.h"
#include "gen/station_realm.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/system_model.h"
#include "sim/ship_builder.h"
#include "sim/creature.h"
#include "gen/ship_realm.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "common/threadpool.h"
#include "world/world.h"
#include "world/dims.h"
#include "gen/generator.h"
#include <thread>

static EventBus bus;

int test_ship_fly_world(const std::string& ud) {
  printf("[the flight in a world]\n");
  const int before = fails;
  ThreadPool pool(3);
  LevelInfo li; li.name = "FlyTest"; li.seedText = "hello";
  li.rules = json{{"_v", 1}, {"shipStart", true}, {"shipDesign", "scout"}, {"mobSpawning", false}, {"shipFaults", 0}, {"smoothTerrain", true}};
  fs::path folder;
  auto L = Level::create(fs::path(ud) / "saves", li, &pool, &bus);
  folder = L->folder;
  Level& lv = *L;
  Player* p = nullptr;
  { auto pp = std::make_unique<Player>(); pp->name = "Pilot"; p = static_cast<Player*>(lv.spawn(std::move(pp))); }
  const double T = TICK_DT;
  auto streamAt = [&](int realm, glm::dvec3 at, int r) { lv.world(realm).stream({{vec3(at), r, false}}, 6); };
  for (int i = 0; i < 10; i++) lv.tick(T);
  check(p->realm == REALM_SHIP, "a newcomer wakes aboard");
  shipDebugRepair(lv, p, 8); shipDebugFuel(lv, 30);
  check(shipFlyable(lv), "mended and powered, the ship can fly");
  // the captain's seat: found aboard and sat in
  const ShipLayout& Ly = shipLayoutOf(lv);
  World& sw = lv.world(REALM_SHIP);
  const int base = dimBase(DIM_OVERWORLD);
  for (int t = 0; t < 400; t++) { streamAt(REALM_SHIP, glm::dvec3((Ly.lo + Ly.hi) / 2) + glm::dvec3(0, base, 0), 3); bool all = true;
    for (int z = Ly.lo.z; z <= Ly.hi.z; z += 8) for (int x = Ly.lo.x; x <= Ly.hi.x; x += 8) all &= sw.isLoaded(x, base + SHIP_DECK_Y, z);
    if (all) break; std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
  ivec3 helm(0, -1, 0);
  for (int y = Ly.lo.y; y <= Ly.hi.y; y++) for (int z = Ly.lo.z; z <= Ly.hi.z; z++) for (int x = Ly.lo.x; x <= Ly.hi.x; x++)
    if (reg().block(sw.getBlock(x, base + y, z)).has("helm")) helm = ivec3(x, base + y, z);
  check(helm.y > 0, "the scout has its captain's seat (the helm) aboard");
  auto sit = [&] {
    auto se = createEntity("seat");
    se->realm = REALM_SHIP; se->pos = vec3(helm) + vec3(0.5f, 0.5f, 0.5f);
    se->data = {{"bx", helm.x}, {"by", helm.y}, {"bz", helm.z}, {"block", reg().block(sw.getBlock(helm.x, helm.y, helm.z)).key}, {"rider", p->id}};
    Entity* e = lv.spawn(std::move(se)); p->riding = e->id; p->pos = e->pos - vec3(0, 0.25f, 0);
  };
  sit();
  check(atHelm(lv, *p), "sat in it, the player is at the helm");
  // a frame of the pilot's: the input as the controller gives it
  double simT = 0;
  auto fly = [&](PlayerInput in, double secs, std::function<bool()> until = nullptr, std::function<void(PlayerInput&)> each = nullptr) {
    for (int i = 0; i < (int)std::lround(secs / T); i++) {
      PlayerInput f = in; if (each) each(f);
      shipHelmInput(lv, *p, f, (float)T);
      const ShipPose& s = shipPoseOf(lv);
      if (s.mode == FlyMode::Air || s.mode == FlyMode::Landed) {   // (the land comes in on the pool's threads, in real time)
        streamAt(s.realm, s.p, 3);
        World& w = lv.world(s.realm);
        for (int k = 0; k < 200 && !w.isLoaded((int)std::floor(s.p.x), base + 64, (int)std::floor(s.p.z)); k++) { std::this_thread::sleep_for(std::chrono::milliseconds(15)); streamAt(s.realm, s.p, 3); }
      }
      lv.tick(T); simT += T;
      if (std::getenv("DQ_FLY_DEBUG") && i % 15 == 0) { const ShipPose& q = shipPoseOf(lv); printf("  t %.1f %s/%s %s rl %d p %.1f %.1f %.1f sp %.1f ps %.0f\n", simT, flyModeName(q.mode), flyPhaseName(q.phase), q.body.c_str(), q.realm, q.p.x, q.p.y, q.p.z, q.speed, q.pulseSpeed); }
      if (until && until()) return true;
      if (i % 30 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
  };
  check(shipPoseOf(lv).mode == FlyMode::Orbit, "an older world's ship is parked in orbit");
  { PlayerInput w; w.mz = -1; fly(w, 0.2); }
  check(shipPoseOf(lv).mode == FlyMode::Space, "pushed from the helm in orbit, it flies (in space over home)");
  // down at home's landing ground, coming in to land on its own (as /ship touchdown)
  glm::dvec2 dry(0);   // (land, not sea: the generator's own heights, out from the middle)
  if (const DimGenerator* g = lv.world(REALM_MAIN).gen ? lv.world(REALM_MAIN).gen->forDim(DIM_OVERWORLD) : nullptr)
    for (int r = 0, found = 0; r < 2048 && !found; r += 48) for (int k = 0; k < 16 && !found; k++) {
      const double a = k * 0.3927, x = std::cos(a) * r, z = std::sin(a) * r;
      if (g->spawnHeight((int)x, (int)z) > 72 && g->spawnHeight((int)x + 12, (int)z) > 72 && g->spawnHeight((int)x, (int)z + 12) > 72) { dry = glm::dvec2(x, z); found = 1; }
    }
  shipFlightTouchdown(lv, "home", dry.x, dry.y, true);
  check(shipPoseOf(lv).mode == FlyMode::Air && shipPoseOf(lv).realm == REALM_MAIN, "set over home's land, in its air");
  if (std::getenv("DQ_FLY_DEBUG")) {
    World& mw = lv.world(REALM_MAIN); const glm::dvec3 at = shipPoseOf(lv).p;
    for (int t = 0; t < 3000 && !mw.isLoaded((int)at.x, base + 64, (int)at.z); t++) { streamAt(REALM_MAIN, at, 3); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
    printf("  base %d WORLD_H %d loaded %d pending %d\n", base, WORLD_H, (int)mw.isLoaded((int)at.x, base + 64, (int)at.z), mw.pendingGeneration());
  }
  const bool down = fly(PlayerInput(), 60, [&] { return shipPoseOf(lv).mode == FlyMode::Landed; });
  const ShipPose landed = shipPoseOf(lv);
  check(down, "it comes in to land on home's ground (" + f2(landed.p.x) + ", " + f2(landed.p.y) + ", " + f2(landed.p.z) + ")");
  ShipXform X; shipOuterXform(lv, X);
  const glm::dvec3 deck = X.toOuter(glm::dvec3(X.anchor.x, base + SHIP_DECK_Y, X.anchor.z));
  const double rise = (base + SHIP_DECK_Y) - shipFootprint(lv).anchor.y;
  check(X.on && X.realm == REALM_MAIN && std::fabs(deck.y - landed.p.y - rise) < 0.01 && rise > 1 && rise < 4, "the ship realm stands on the land: its deck " + f2(rise) + " over the legs' foot");
  // take off from home
  simT = 0;
  const int fuel0 = shipFuel(lv);
  { PlayerInput j; j.jump = true; fly(j, 2.4); }
  check(shipPoseOf(lv).mode == FlyMode::Air && shipPoseOf(lv).p.y > landed.p.y + 20 && shipFuel(lv) == fuel0 && shipFlightInfo(lv).launch < 151 && shipFlightInfo(lv).launch > 149,
        "lift held: it takes off, 24 blocks up in about 2 s, 50 of the launch charge spent (" + f2(shipFlightInfo(lv).launch) + " left), the tank untouched");
  {   // a fuel cell on the drive core fills the launch thrusters (the reference's launch fuel)
    p->inv[(size_t)p->selected] = ItemStack("fuel_cell", 2);
    const bool took = shipLaunchRefill(lv, *p);
    check(took && shipLaunchCharge(lv) == shipFlightNums().launch.charge && p->held().n == 1, "a fuel cell used on the drive core fills the launch thrusters (" + f2(shipLaunchCharge(lv)) + "), one cell gone");
    const float before = shipLaunchCharge(lv);
    shipLaunchRefill(lv, *p);
    check(p->held().n == 1 && shipLaunchCharge(lv) == before, "full, it takes no more");
  }
  // up and out: nose up, thrust on, lift held
  const bool out = fly(PlayerInput(), 40, [&] { return shipPoseOf(lv).mode == FlyMode::Space; }, [&](PlayerInput& f) {
    f.jump = true; f.mz = -1; f.sprint = true; if (shipPoseOf(lv).pitch < 0.6f) f.lookY = -0.03f; });
  check(out && shipPoseOf(lv).body == "home", "climbing past the edge it's out in space over home (" + f2(simT) + " s from the ground)");
  // ---- turned in place, only the ship turns: the system's bodies, its sun and stars, the ships out there stay where they
  // are; their bearings from her swing by just the turn, seen from the very same place ----
  {
    ShipPose P0 = shipPoseOf(lv); P0.v = vec3(0); P0.speed = 0;
    ShipPose P1 = P0; P1.q = glm::normalize(P0.q * glm::angleAxis(FPI / 2, dvec3(0, 1, 0)));   // (a quarter turn left)
    std::string pl0, pl1; SkyTurn T0, T1;
    const bool ok0 = shipFlightSkyTurn(lv, pl0, T0, &P0), ok1 = shipFlightSkyTurn(lv, pl1, T1, &P1);
    const SystemSkyView V0 = systemSkyView(lv.info, pl0, true, vec3(0.104f, -0.966f, 0.19f), 1.16f, &T0);
    const SystemSkyView V1 = systemSkyView(lv.info, pl1, true, vec3(0.104f, -0.966f, 0.19f), 1.16f, &T1);
    const glm::dmat3 Ry = glm::dmat3(glm::mat3_cast(glm::angleAxis(-FPI / 2, dvec3(0, 1, 0))));   // (seen from aboard, all swings the other way)
    double worst = 0, worstBearing = 0; int n = 0;
    for (const SkyBody& b0 : V0.bodies) for (const SkyBody& b1 : V1.bodies) if (b1.index == b0.index) {
      worst = std::max(worst, glm::length(dvec3(b1.dir) - Ry * dvec3(b0.dir))); n++;
      if (std::fabs(b0.dir.y) < 0.9f) {
        const double y0 = std::atan2(-b0.dir.x, -b0.dir.z), y1 = std::atan2(-b1.dir.x, -b1.dir.z);
        double d = y1 - y0; while (d > FPI) d -= 2 * FPI; while (d < -FPI) d += 2 * FPI;
        worstBearing = std::max(worstBearing, std::fabs(d + FPI / 2));
      }
    }
    double stars = 0;
    for (int c = 0; c < 3; c++) stars = std::max(stars, glm::length(dvec3(glm::dmat3(V1.eclToSky)[c]) - Ry * dvec3(glm::dmat3(V0.eclToSky)[c])));
    const double sun = glm::length(dvec3(V1.sunDir) - Ry * dvec3(V0.sunDir)), eye = glm::length(V1.eye - V0.eye);
    check(ok0 && ok1 && n >= 2 && worst < 1e-4 && stars < 1e-4 && sun < 1e-4 && eye < 1e-12 && worstBearing < 1e-3,
          "a quarter turn in place: every body (" + std::to_string(n) + "), the sun and the stars swing round by just the turn, each bearing by 90 degrees, seen from the very same place");
    const dvec3 w0 = shipPlaceToRealm(lv, P0.body, dvec3(500, 20, -300), false, &P0), w1 = shipPlaceToRealm(lv, P0.body, dvec3(500, 20, -300), false, &P1);
    check(glm::length(w1 - Ry * w0) < 1e-6 && std::fabs(glm::length(w1) - glm::length(w0)) < 1e-6, "a ship out there in the world's frame swings round her by the same turn: it stays where it is");
  }
  // ---- nothing alive rides along with her in space: an old save's jelly in the air outside her hull is taken away, and
  // across a 30 s cruise none comes ----
  {
    ivec3 zlo, zhi; shipZone(lv, zlo, zhi);
    spawnCreature(lv, REALM_SHIP, "drift_jelly", vec3((zlo.x + zhi.x) * 0.5f, (zlo.y + zhi.y) * 0.5f, (float)zlo.z - 25.f));
    const glm::dvec3 start = shipPoseOf(lv).p;
    PlayerInput c; c.mz = -1;
    int most = 0; const double cruiseT0 = simT;
    fly(c, 30, nullptr, [&](PlayerInput&) {
      int alive = 0;
      for (auto& e : lv.entities()) if (e && !e->removed && e->realm == REALM_SHIP && !e->isPlayer())
        if (auto* cr = dynamic_cast<Creature*>(e.get()); cr && !cr->tamed) alive++;
      if (simT - cruiseT0 > 3) most = std::max(most, alive);   // (after the first sweep)
    });
    check(most == 0 && glm::distance(start, shipPoseOf(lv).p) > 1000, "a 30 s cruise in space (" + f2((float)glm::distance(start, shipPoseOf(lv).p)) + " blocks): nothing alive rides along with her");
  }
  // aim at the Moon, the pulse drive, in to its air
  auto moonDir = [&] {
    glm::dvec3 ch, cm; glm::dmat3 Mh, Mm; double r;
    shipFlightFrame(lv.info, shipPoseOf(lv).body, ch, Mh, r); shipFlightFrame(lv.info, "moon", cm, Mm, r);
    return glm::normalize(Mh * (cm - ch) * shipFlightNums().blocksPerUnit - shipPoseOf(lv).p);
  };
  auto aim = [&](PlayerInput& f) {
    const glm::dvec3 d = glm::inverse(shipPoseOf(lv).q) * moonDir();
    const float ey = (float)std::atan2(-d.x, -d.z), ep = (float)std::asin(std::clamp(d.y, -1.0, 1.0));
    f.lookX = -std::clamp(ey, -0.05f, 0.05f); f.lookY = -std::clamp(ep, -0.05f, 0.05f);
  };
  fly(PlayerInput(), 8, [&] { const glm::dvec3 d = glm::inverse(shipPoseOf(lv).q) * moonDir(); return d.z < -0.999; }, aim);
  const double t0 = simT;
  { PlayerInput j; j.jump = true; fly(j, 2.2, nullptr, aim); }
  check(shipPoseOf(lv).phase == FlyPhase::Pulse, "aimed at the Moon, the pulse drive charged and fired");
  fly(PlayerInput(), 60, [&] { return shipPoseOf(lv).phase == FlyPhase::Space; });
  check(shipPoseOf(lv).body == "moon", "it drops out near the Moon, flying in its frame now (" + f2(simT - t0) + " s)");
  { PlayerInput b; b.mz = -1; b.sprint = true; fly(b, 40, [&] { return shipPoseOf(lv).mode == FlyMode::Air; }, aim); }
  const BodyCard* moon = bodyCard("moon");
  check(shipPoseOf(lv).mode == FlyMode::Air && moon && shipPoseOf(lv).realm == moon->realm && shipOrbitKey(lv) == "moon", "in to the Moon's air, over its land");
  // down and land: hold the land key (it waits for the land to come in)
  int tries = 0;   // (refused on broken ground: on a little and down again, as a pilot would)
  const bool ml = fly(PlayerInput(), 90, [&] { return shipPoseOf(lv).mode == FlyMode::Landed; }, [&](PlayerInput& f) {
    const ShipFlightInfo I = shipFlightInfo(lv);
    tries++;
    if (I.phase != FlyPhase::Landing && I.altitude >= 0 && I.altitude < 8 && (tries / 90) % 2 == 1) { f.mz = -0.6f; f.jump = true; } else f.sneak = true; });
  check(ml, "holding sneak it comes down and lands on the Moon");
  check(simT < 120, "home's ground to the Moon's in under two minutes (" + f2(simT) + " s, the take-off on)");
  // the pose goes out to guests and comes back the same
  const json net = shipFlightNetState(lv);
  const ShipPose back = ShipPose::fromJson(net);
  check(net.is_object() && back.mode == FlyMode::Landed && glm::distance(back.p, shipPoseOf(lv).p) < 1e-6 && back.realm == shipPoseOf(lv).realm, "the pose as a guest gets it");
  // ---- docking with the waystation by flight, out again; parked among a field's rocks and alongside the derelict ----
  {
    printf("[stations and places by flight]\n");
    const ShipPose onMoon = shipPoseOf(lv);
    auto aimAt = [&](const std::string& key) {
      return [&, key](PlayerInput& f) {
        glm::dvec3 c0, at; glm::dmat3 M0; double r;
        shipFlightFrame(lv.info, shipPoseOf(lv).body, c0, M0, r);
        if (const StationKind* k = stationKind(key, (i32)lv.info.seed)) stationPosition(*k, lv.info, at); else spacePlacePosition(lv.info, key, at);
        const glm::dvec3 d = glm::inverse(shipPoseOf(lv).q) * glm::normalize(M0 * (at - c0) * shipFlightNums().blocksPerUnit - shipPoseOf(lv).p);
        f.lookX = -std::clamp((float)std::atan2(-d.x, -d.z), -0.05f, 0.05f); f.lookY = -std::clamp((float)std::asin(std::clamp(d.y, -1.0, 1.0)), -0.05f, 0.05f);
        f.mz = -1; f.sprint = true;
      };
    };
    lv.info.data["ship"]["orbit"] = "home"; shipFlightToOrbit(lv); shipFlightSpace(lv);
    const bool docking = fly(PlayerInput(), 60, [&] { return shipPoseOf(lv).phase == FlyPhase::Docking; }, aimAt("waystation"));
    check(docking, "flown at the waystation, in its reach the docking takes her (" + std::string(flyPhaseName(shipPoseOf(lv).phase)) + ")");
    std::string st; DockPose dp;
    check(shipStationPose(lv.info, st, dp) && st == "waystation", "on the way in the station's own path has her (the sky and the station drawn from it)");
    const bool docked = fly(PlayerInput(), 30, [&] { return shipPoseOf(lv).mode == FlyMode::Orbit; });
    check(docked && shipOrbitKey(lv) == "waystation" && shipStationPose(lv.info, st, dp) && glm::distance(dp.origin, dockPath(1.f, STATION_BUILD_PAD).origin) < 0.01f,
          "docked on the build pad, as a nav-table trip leaves her (" + shipOrbitKey(lv) + ")");
    { PlayerInput w; w.mz = -1; fly(w, 0.3); }
    check(shipPoseOf(lv).mode == FlyMode::Orbit, "the push still held as she docked doesn't take her straight out");
    fly(PlayerInput(), 0.2);
    { PlayerInput w; w.mz = -1; fly(w, 0.3); }
    check(shipPoseOf(lv).phase == FlyPhase::Undocking, "a fresh push from the helm, she undocks");
    const bool out = fly(PlayerInput(), 30, [&] { return shipPoseOf(lv).phase == FlyPhase::Space; });
    check(out && shipOrbitKey(lv) == "home" && !lv.info.data["flight"].contains("dock"), "out through the mouth, flying free over home again");
    auto distTo = [&](const std::string& key) { glm::dvec3 c0, at; glm::dmat3 M0; double r; shipFlightFrame(lv.info, shipPoseOf(lv).body, c0, M0, r); spacePlacePosition(lv.info, key, at); return glm::length(M0 * (at - c0) * shipFlightNums().blocksPerUnit - shipPoseOf(lv).p); };
    const bool field = fly(PlayerInput(), 120, [&] { return shipPoseOf(lv).mode == FlyMode::Orbit; }, [&](PlayerInput& f) {
      aimAt("homeaf0")(f); f.jump = (int)(simT * 2) % 6 < 5 && distTo("homeaf0") > 1500; });
    check(field && shipOrbitKey(lv) == "homeaf0" && shipField(lv), "flown into the asteroid field: parked among its rocks (" + shipOrbitKey(lv) + (field ? "" : ", " + f2(distTo("homeaf0")) + " off it") + ")");
    fly(PlayerInput(), 0.2);
    { PlayerInput w; w.mz = -1; fly(w, 0.3); }
    check(shipPoseOf(lv).mode == FlyMode::Space && shipOrbitKey(lv) != "homeaf0", "pushed from the helm, away from the rocks, flying free");
    const bool der = fly(PlayerInput(), 120, [&] { return shipPoseOf(lv).mode == FlyMode::Orbit; }, [&](PlayerInput& f) {
      aimAt("homedr")(f); f.jump = (int)(simT * 2) % 6 < 5 && distTo("homedr") > 1500; });
    check(der && shipOrbitKey(lv) == "homedr", "flown at the derelict: alongside it, its hangar in the teleporter's reach (" + shipOrbitKey(lv) + (der ? "" : ", " + f2(distTo("homedr")) + " off it") + ")");
    (void)onMoon;
    shipFlightTouchdown(lv, "moon", onMoon.p.x, onMoon.p.z, true);   // (back down for the save check)
    fly(PlayerInput(), 60, [&] { return shipPoseOf(lv).mode == FlyMode::Landed; });
  }
  const ShipPose keep = shipPoseOf(lv);
  L->save(true); L->close(); L.reset();
  auto L2 = Level::open(folder, &pool, &bus);
  check(L2 && shipPoseOf(*L2).mode == FlyMode::Landed && glm::distance(shipPoseOf(*L2).p, keep.p) < 1e-6 && shipPoseOf(*L2).body == "moon", "saved and opened again: landed on the Moon where it was");
  if (L2) L2->close();
  return fails - before;
}
