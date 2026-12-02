// tools/test_space_move.cpp — floating in no gravity (sim/flight_model.h, sim/space_move.cpp): the flight model on its
// own (thrust builds up, the dampers stop you within a second and cancel drift sideways, drift with them off, boost,
// fuel, a dry pack, the numbers from data/space/flight.json), then a player out in open air with no gravity and a pack on
// (the look's frame, the sneak tap guard, the dampers stopping them, drift; it never runs out there), then the jetpack where
// there's gravity (sim/jetpack.h: the short boost, its tank running dry and filling again on the ground, hovering, free hops,
// the pack tech, aboard, floating, an airless world, the thruster pack too weak, the Leap Jets). Run: build/test_space_move
// (exit code = failures)
#include "core/init.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/flight_model.h"
#include "sim/jetpack.h"
#include "sim/tech.h"
#include "common/threadpool.h"
#include "world/world.h"
#include "world/dims.h"
#include <thread>
#include <cstdio>

using namespace dq;
static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static std::string f2(float v) { char b[32]; snprintf(b, sizeof b, "%.2f", v); return b; }

int main(int argc, char** argv) {
  std::string ud = "build/scratch/dq-test-space-move";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const float dt = 1.f / 60;

  printf("[the numbers]\n");
  const FlightModel& T = flightModel("suit_thruster");
  const FlightModel& J = flightModel("suit_jet");
  check(T.key == "suit_thruster" && J.key == "suit_jet", "the suit's two packs' models are in data/space/flight.json");
  check(flightModel("ship_standard").key == "ship_standard" && flightModel("ship_light").key == "ship_light" && flightModel("ship_heavy").key == "ship_heavy",
        "the ship's free flight has its three handling models ready in data");
  check(flightModel("no_such").key == "plain", "an unknown model: the built-in numbers");
  check(J.burn < T.burn, "the jetpack burns less in no gravity than the thruster pack (its tank is small)");

  // run the model for `secs` with this input; returns the fuel used
  auto run = [&](const FlightModel& m, FlightIn in, vec3& v, float secs, float* stopAt = nullptr) {
    float used = 0, t = 0;
    for (int i = 0; i < (int)std::round(secs / dt); i++) {
      used += flightStep(m, in, v, dt).fuel; t += dt;
      if (stopAt && *stopAt < 0 && glm::length(v) < 1e-4f) *stopAt = t;
    }
    return used;
  };

  printf("[thrust]\n");
  {
    vec3 v(0); FlightIn in; in.want = vec3(0, 0, -1);
    run(T, in, v, 0.1f);
    check(glm::length(v) > 0.3f && glm::length(v) < T.top * 0.25f, "thrust builds speed up, not all at once (" + f2(glm::length(v)) + " after 0.1 s)");
    run(T, in, v, 2.f);
    check(std::fabs(v.z + T.top) < 0.05f && std::fabs(v.x) < 1e-3f, "held, it carries you to top speed the way you push (" + f2(-v.z) + ")");
    vec3 h(0); FlightIn half = in; half.want *= 0.5f;
    run(T, half, h, 3.f);
    check(std::fabs(-h.z - T.top * 0.5f) < 0.05f, "a half push on the stick: half the top speed (" + f2(-h.z) + ")");
  }

  printf("[dampening on: let go and it stops you]\n");
  {
    vec3 v(0, 0, -T.top); FlightIn in; float stop = -1;
    vec3 v1 = v; run(T, in, v1, 0.25f);
    check(glm::length(v1) > 0.5f, "not at once: a quarter second after letting go you're still moving (" + f2(glm::length(v1)) + ")");
    run(T, in, v, 1.5f, &stop);
    check(glm::length(v) == 0.f, "from top speed the dampers bring you to a dead stop");
    check(stop >= 0.4f && stop <= 1.0f, "within half a second to a second (" + f2(stop) + " s)");
    vec3 b(0, 0, -T.boostTop); float stopB = -1;
    run(T, in, b, 2.f, &stopB);
    check(stopB > 0 && stopB <= 1.3f, "even from full boost, a stop in about a second (" + f2(stopB) + " s)");
    vec3 j(0, 0, -J.top); float stopJ = -1;
    run(J, in, j, 2.f, &stopJ);
    check(stopJ >= 0.4f && stopJ <= 1.0f, "the jetpack too (" + f2(stopJ) + " s)");
  }

  printf("[dampening on: drift sideways cancelled while you push]\n");
  {
    vec3 v(5, 0, 0); FlightIn in; in.want = vec3(0, 0, -1);
    run(T, in, v, 1.f);
    check(std::fabs(v.x) < 0.01f, "5 a second of sideways drift gone within a second of pushing ahead (" + f2(v.x) + ")");
    check(v.z < -T.top * 0.9f, "and you're going where you push (" + f2(-v.z) + ")");
    vec3 back(0, 0, 6); run(T, in, back, 1.2f);
    check(back.z < -T.top * 0.5f, "pushing against your way: the dampers help turn you round (" + f2(-back.z) + " ahead after 1.2 s)");
    vec3 over(0, 0, -T.boostTop); run(T, in, over, 1.f);
    check(std::fabs(-over.z - T.top) < 0.05f, "boost let go while still pushing: pulled back to top speed (" + f2(-over.z) + ")");
  }

  printf("[dampening off: drift]\n");
  {
    vec3 v(0, 0, -T.top); FlightIn in; in.damp = false;
    const float used = run(T, in, v, 3.f);
    check(std::fabs(v.z + T.top) < 1e-4f, "let go, you keep your speed (" + f2(-v.z) + " after 3 s)");
    check(used == 0.f, "and coasting burns nothing");
    vec3 s(5, 0, 0); FlightIn push = in; push.want = vec3(0, 0, -1);
    run(T, push, s, 1.f);
    check(std::fabs(s.x - 5) < 1e-4f && s.z < -T.top * 0.9f, "pushing ahead keeps the sideways drift (" + f2(s.x) + " sideways)");
    vec3 r(0, 0, -T.top); FlightIn against = in; against.want = vec3(0, 0, 1);
    float t = 0; while (r.z < 0 && t < 5) { flightStep(T, against, r, dt); t += dt; }
    check(t > 0.6f && t < 1.5f, "until you push against it (stopped in " + f2(t) + " s of pushing back)");
    vec3 c(0); push.want = vec3(0, 0, -1); run(T, push, c, 4.f);
    check(glm::length(c) <= T.top + 1e-3f, "thrust alone builds only to the pack's top speed (" + f2(glm::length(c)) + ")");
  }

  printf("[boost]\n");
  {
    vec3 v(0); FlightIn in; in.want = vec3(0, 0, -1); in.boost = true;
    const float used = run(T, in, v, 2.f);
    check(-v.z > T.top + 1 && std::fabs(-v.z - T.boostTop) < 0.05f, "sprint boosts you past top speed to " + f2(-v.z));
    vec3 n(0, 0, -T.top); FlightIn plain = in; plain.boost = false; vec3 nb(0, 0, -T.top);
    const float u1 = run(T, plain, n, 1.f), u2 = run(T, in, nb, 1.f);
    check(u2 > u1 * 1.8f, "and burns about twice the fuel (" + f2(u1) + " a second, boosting " + f2(u2) + ")");
    (void)used;
  }

  printf("[fuel]\n");
  {
    vec3 v(0); FlightIn in; in.want = vec3(0, 0, -1);
    const float u = run(T, in, v, 1.f);
    check(std::fabs(u - T.burn) < 0.02f, "a second of thrust burns the thruster pack's burn (" + f2(u) + " of " + f2(T.burn) + ")");
    vec3 j(0); const float uj = run(J, in, j, 1.f);
    check(std::fabs(uj - J.burn) < 0.02f, "and the jetpack's (" + f2(uj) + ")");
    FlightIn idle; vec3 s(0, 0, -T.top);
    const float ub = run(T, idle, s, 1.5f);
    check(ub > 0.f && ub < T.burn * T.dampBurn, "stopping costs some fuel, less than half a second's thrust (" + f2(ub) + ")");
    vec3 z(0); check(run(T, idle, z, 2.f) == 0.f, "floating still burns nothing");
    FlightIn dry; dry.want = vec3(0, 0, -1); dry.fuel = 0; vec3 d(2, 0, 0);
    const FlightOut o = flightStep(T, dry, d, dt);
    check(d == vec3(2, 0, 0) && !o.thrust && !o.correct && o.fuel == 0, "an empty pack: no thrust and no dampening, you drift");
  }

  // ---- a player in open air with no gravity and a pack on ----
  ThreadPool pool(2); EventBus bus;
  LevelInfo li; li.name = "SpaceMoveTest"; li.seedText = "space-move";
  auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
  Level* L = lvp.get();
  World& w = L->world();
  const float Y = (float)dimBase(DIM_OVERWORLD) + 230;
  Player* P; { auto p = std::make_unique<Player>(); p->name = "Tester"; p->pos = vec3(8.5f, Y, 8.5f); P = static_cast<Player*>(L->spawn(std::move(p))); }
  { double t0 = nowSeconds();
    while (nowSeconds() - t0 < 60) {
      w.stream({{P->pos, 2, false}}, 20);
      bool all = true;
      for (int cx = -1; cx <= 1; cx++) for (int cz = -1; cz <= 1; cz++) if (!w.chunk(DIM_OVERWORLD, cx, cz)) all = false;
      if (all) break;
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    } }
  check(w.chunk(DIM_OVERWORLD, 0, 0) != nullptr, "the test chunks load");
  for (int x = -8; x < 24; x++) for (int z = -8; z < 24; z++) for (int y = (int)Y - 6; y < (int)Y + 8; y++) w.setBlock(x, y, z, AIR);
  MoveOpts mo; mo.zeroG = true; mo.gravity = 0; mo.pack = 2; mo.flight = &T;
  auto reset = [&](float yaw = 0, float pitch = 0) { P->pos = vec3(8.5f, Y, 8.5f); P->vel = vec3(0); P->yaw = yaw; P->pitch = pitch; P->packFuel = 120; P->dampOff = false; P->sneakHeldT = 0; };
  auto steps = [&](PlayerInput in, float secs) { for (int i = 0; i < (int)std::round(secs / dt); i++) { if (glm::length(P->pos - vec3(8.5f, Y, 8.5f)) > 6) { P->pos = vec3(8.5f, Y, 8.5f); } P->move(w, in, dt, mo); } };

  printf("[floating with a thruster pack]\n");
  {
    reset();
    PlayerInput fwd; fwd.mz = -1;
    steps(fwd, 0.5f);
    check(P->adrift && P->packFiring, "out in no gravity, the pack fires as you push");
    steps(fwd, 1.0f);
    check(std::fabs(-P->vel.z - T.top) < 0.1f && std::fabs(P->vel.y) < 0.05f, "stick ahead: ahead along your look (" + f2(-P->vel.z) + ")");
    check(P->packFuel == 120, "out here it never runs out: a second and a half of thrust burns nothing from the tank (" + f2(P->packFuel) + ")");
    steps(PlayerInput(), 1.0f);
    check(glm::length(P->vel) == 0.f, "let go: the dampers stop you within a second");
    reset(0, 1.55f);   // looking straight up
    steps(fwd, 1.5f);
    check(P->vel.y > T.top * 0.9f, "looking up, ahead is up (" + f2(P->vel.y) + ")");
    reset();
    PlayerInput up; up.jump = true;
    steps(up, 1.0f);
    check(P->vel.y > T.top * 0.8f && std::fabs(P->vel.z) < 0.05f, "jump: up (" + f2(P->vel.y) + ")");
    reset();
    PlayerInput strafe; strafe.mx = 1;
    steps(strafe, 1.0f);
    check(P->vel.x > T.top * 0.8f, "strafe right: right (" + f2(P->vel.x) + ")");
  }
  printf("[sneak: a tap is a gesture, a hold goes down]\n");
  {
    reset();
    PlayerInput sn; sn.sneak = true;
    steps(sn, SNEAK_TAP * 0.8f);
    check(P->vel.y == 0.f, "a quick tap of sneak doesn't push you (the tap twice switches the dampening)");
    steps(sn, 0.8f);
    check(P->vel.y < -T.top * 0.5f, "held, it takes you down (" + f2(P->vel.y) + ")");
  }
  printf("[dampening off]\n");
  {
    reset(); P->dampOff = true;
    PlayerInput fwd; fwd.mz = -1;
    steps(fwd, 1.5f);
    const float s0 = glm::length(P->vel), f0 = P->packFuel;
    steps(PlayerInput(), 2.0f);
    check(std::fabs(glm::length(P->vel) - s0) < 1e-3f && s0 > T.top * 0.9f, "let go: you drift on at " + f2(glm::length(P->vel)));
    check(P->packFuel == f0, "drifting burns nothing");
    PlayerInput back; back.mz = 1;
    steps(back, 1.2f);
    check(P->vel.z > 0, "pushing back against it turns you round (" + f2(P->vel.z) + ")");
    P->dampOff = false;
    steps(PlayerInput(), 1.5f);
    check(glm::length(P->vel) == 0.f, "dampening back on: it stops you");
  }
  printf("[an empty tank, no pack]\n");
  {
    reset(); P->packFuel = 0; P->vel = vec3(3, 0, 0);
    PlayerInput fwd; fwd.mz = -1;
    steps(fwd, 1.0f);
    check(std::fabs(P->vel.x) < 0.01f && P->vel.z < -T.top * 0.9f && P->packFiring, "the tank empty from a boost at home: floating, the pack still flies you (" + f2(-P->vel.z) + ")");
    MoveOpts suit = mo; suit.flight = nullptr; suit.pack = 0; suit.suitPuffs = true;
    P->vel = vec3(0);
    for (int i = 0; i < 60; i++) P->move(w, fwd, dt, suit);
    check(P->vel.z < -0.5f && glm::length(P->vel) <= 1.2f + 1e-3f, "no pack: a suit's own puffs nudge you along, slowly (" + f2(-P->vel.z) + ")");
    MoveOpts bare = suit; bare.suitPuffs = false;
    P->vel = vec3(2, 0, 0);
    for (int i = 0; i < 60; i++) P->move(w, fwd, dt, bare);
    check(std::fabs(P->vel.x - 2) < 1e-3f && std::fabs(P->vel.z) < 1e-3f && !P->packFiring, "nothing at all: pushing does nothing and nothing stops you, you drift");
  }
  // ---- the jetpack where there's gravity (sim/jetpack.h): a short boost from a small tank, filling itself on the ground ----
  const JetModel& JM = jetModel();
  const float Yg = (float)dimBase(DIM_OVERWORLD) + 170;   // a stone floor here, open sky above it
  for (int x = -8; x < 24; x++) for (int z = -8; z < 24; z++) {
    w.setBlock(x, (int)Yg - 1, z, reg().blockId("stone"));
    for (int y = (int)Yg; y < (int)Y - 6; y++) w.setBlock(x, y, z, AIR);
  }
  P->cape[0] = ItemStack("jetpack", 1);
  for (auto& s : P->tech) s.clear();
  PackStats PS = packStats(*P);
  MoveOpts g; g.gravity = 1; g.pack = 1; g.packLift = 1.6f; g.packClimb = 6; g.packStats = &PS; g.flight = &flightModel(PS.flight);
  auto land = [&]() { P->pos = vec3(8.5f, Yg, 8.5f); P->vel = vec3(0); P->yaw = 0; P->pitch = 0; P->onGround = true; P->airT = 0; P->packBurning = false; P->packWasJump = false; P->leapT = 0; };
  // a step where there's gravity: the move, then the tank's refill (as sim/controller.cpp does)
  auto gstep = [&](const PlayerInput& in) { P->move(w, in, dt, g); jetpackRefill(*P, g, dt); };
  auto gsteps = [&](const PlayerInput& in, float secs) { for (int i = 0; i < (int)std::round(secs / dt); i++) gstep(in); };

  printf("[the jetpack's numbers]\n");
  check(PS.worn() && PS.kind == "jet" && std::fabs(PS.tank - 2.75f) < 1e-4f && std::fabs(JM.tank - 2.75f) < 1e-4f,
        "a jetpack worn: a 2.75 s tank, from data/space/flight.json and its item (" + f2(PS.tank) + ")");
  check(PS.flight == "suit_jet" && std::fabs(JM.hold - 34) < 1e-3f && JM.hold > GRAVITY, "its push held is a little stronger than gravity");

  printf("[a short boost]\n");
  {
    land(); P->packFuel = PS.tank;
    PlayerInput none; gsteps(none, 0.2f);
    check(P->onGround, "standing on the floor");
    PlayerInput jump; jump.jump = true;
    gstep(jump);   // (the jump off the ground)
    float lit = -1, tAir = 0, top = 0, burnt = -1;
    for (int i = 0; i < 60 * 8; i++) {
      gstep(jump); tAir += dt;
      if (lit < 0 && P->packFiring) lit = tAir;
      top = std::max(top, P->vel.y);
      if (lit >= 0 && burnt < 0 && !P->packFiring && P->packFuel <= 0) burnt = tAir - lit;
      if (P->onGround && tAir > 1) break;
    }
    check(lit >= 0 && lit < 0.45f, "jump held: the pack lights once you're in the air (" + f2(lit) + " s after the jump)");
    check(top > 10 && top <= JM.climb + 1e-3f, "it climbs up to its top climb (" + f2(top) + " b/s)");
    check(burnt > 2.75f && burnt < 3.6f, "the tank runs dry: 2.75 s of burn, the first hop off the ground free (" + f2(burnt) + " s lit)");
    check(burnt > 0 && P->onGround && P->packFuel < 0.05f, "then it's empty and you come down");
    const float yTop = P->pos.y;
    (void)yTop;
    gsteps(none, 0.1f);
    check(P->onGround, "back on the floor");
    const float f1 = P->packFuel;
    gsteps(none, 1.0f);
    check(std::fabs(P->packFuel - f1 - JM.refill) < 0.02f, "on the ground it fills itself again: half a second's burn a second (" + f2(P->packFuel - f1) + " in 1 s)");
    gsteps(none, 5.0f);
    check(std::fabs(P->packFuel - PS.tank) < 1e-3f, "and it fills up all the way (" + f2(P->packFuel) + ")");
    gsteps(none, 1.0f);
    check(P->packFuel <= PS.tank + 1e-4f, "never past its tank");
  }
  printf("[too little to light; hovering; free hops]\n");
  {
    land(); P->packFuel = JM.minLight * 0.6f;
    PlayerInput jump; jump.jump = true;
    bool fired = false;
    gstep(jump);
    for (int i = 0; i < 60; i++) { gstep(jump); fired |= P->packFiring; }
    check(!fired, "with less than half a second in the tank it won't light (a dry click)");
    land(); P->packFuel = PS.tank;
    PlayerInput none; gsteps(none, 0.1f);
    gstep(jump); gsteps(jump, 0.4f);
    check(P->packFiring && std::fabs(P->packFuel - PS.tank) < 0.02f, "hopping within 3 blocks of the ground burns nothing (" + f2(P->packFuel) + ")");
    gsteps(jump, 0.5f);
    PlayerInput hov; hov.jump = true; hov.sneak = true;
    const float f0 = P->packFuel;
    gsteps(hov, 0.6f);
    const float y0 = P->pos.y; gsteps(hov, 0.5f);
    check(std::fabs(P->pos.y - y0) < 0.25f && P->packFiring, "jump and sneak held: it hovers you where you are (" + f2(P->pos.y - y0) + " in half a second)");
    const float used = f0 - P->packFuel;
    check(std::fabs(used - 1.1f * JM.hover) < 0.08f, "hovering burns at its lower rate (" + f2(used) + " in 1.1 s)");
  }
  printf("[the pack tech]\n");
  {
    P->tech[PACK_TECH0] = ItemStack("jet_tuning_1", 1);
    PackStats a = packStats(*P);
    check(std::fabs(a.tank - 2.75f * 1.25f) < 1e-3f && std::fabs(a.burn - 0.925f) < 1e-4f && std::fabs(a.refill - 1.03f) < 1e-4f,
          "Jet Tuning Mk1 in a pack socket: the tank x1.25 (a multiplier, as the reference's), burn x0.925, refill x1.03 (" + f2(a.tank) + " s)");
    P->tech[PACK_TECH0 + 1] = ItemStack("jet_tuning_1", 1);
    check(std::fabs(packStats(*P).tank - a.tank) < 1e-4f, "the same one twice counts once");
    P->tech[PACK_TECH0 + 1] = ItemStack("jet_tuning_4", 1);
    P->tech[PACK_TECH0 + 2] = ItemStack("jet_reserve", 1);
    PackStats b = packStats(*P);
    check(std::fabs(b.tank - 2.75f * 1.25f * 2.18f * 1.1f) < 1e-3f && std::fabs(b.launch - 1.10f) < 1e-4f && b.fitted.size() == 3,
          "three sockets stack: Mk1, Mk4 and the Reserve Pump (" + f2(b.tank) + " s, launch x" + f2(b.launch) + ")");
    check(std::fabs(packTechAttr(*P, "stamina_regen", true) - 0.4f) < 1e-4f && std::fabs(packTechAttr(*P, "stamina", true) - 0.1f) < 1e-4f,
          "the Reserve Pump: your energy back 40% faster, 10% more of it");
    check(packTechItem("jet_tuning_2") && packTechItem("jet_tuning_3") && packTechItem("jet_updraft") && !packTechItem("tech_dash") && !packTechItem("stone"),
          "the pack tech items are known by their \"packTech\"");
    // a burn: a tuned tank lasts longer (under a roof, so the long climb stays in the cleared air)
    PS = packStats(*P);
    for (int x = -8; x < 24; x++) for (int z = -8; z < 24; z++) w.setBlock(x, (int)Yg + 8, z, reg().blockId("stone"));
    land(); P->packFuel = PS.tank;
    PlayerInput jump; jump.jump = true;
    gstep(jump);
    float lit = 0;
    for (int i = 0; i < 60 * 12 && !(P->packFuel <= 0 && !P->packFiring); i++) { gstep(jump); if (P->packFiring) lit += dt; }
    check(lit > 2.75f * 2.2f, "tuned, the same boost burns much longer (" + f2(lit) + " s lit, held under a roof)");
    for (int x = -8; x < 24; x++) for (int z = -8; z < 24; z++) w.setBlock(x, (int)Yg + 8, z, AIR);
    // the Updraft Recycler: the tank fills in the air
    for (int k = 0; k < PACK_TECH_SLOTS; k++) P->tech[PACK_TECH0 + k].clear();
    PS = packStats(*P);
    P->pos = vec3(8.5f, Yg + 30, 8.5f); P->vel = vec3(0); P->onGround = false; P->packFuel = 0;
    PlayerInput none; gsteps(none, 1.0f);
    check(P->packFuel == 0, "without it, falling, the tank doesn't fill");
    P->tech[PACK_TECH0] = ItemStack("jet_updraft", 1);
    PS = packStats(*P);
    P->pos = vec3(8.5f, Yg + 30, 8.5f); P->vel = vec3(0);
    gsteps(none, 1.0f);
    check(PS.airRefill && std::fabs(P->packFuel - JM.refillAir) < 0.02f && !P->onGround, "the Updraft Recycler: it fills in the air too (" + f2(P->packFuel) + " after a second's fall)");
    P->tech[PACK_TECH0].clear();
    PS = packStats(*P);
  }
  printf("[aboard, floating, airless, the thruster pack]\n");
  {
    land(); P->packFuel = 0;
    MoveOpts ab = g; ab.aboard = true;
    PlayerInput none;
    for (int i = 0; i < 60; i++) { P->move(w, none, dt, ab); jetpackRefill(*P, ab, dt); }
    check(std::fabs(P->packFuel - JM.refill * JM.refillShip) < 0.1f, "aboard a ship or station it fills five times as fast (" + f2(P->packFuel) + " in 1 s)");
    MoveOpts zg = mo; zg.packStats = &PS;
    reset(); P->packFuel = 0;
    PlayerInput fwd; fwd.mz = -1;
    for (int i = 0; i < 30; i++) { P->move(w, fwd, dt, zg); jetpackRefill(*P, zg, dt); }
    check(P->packFuel > 1.0f, "floating in no gravity it fills itself as it flies (" + f2(P->packFuel) + ")");
    // an airless world: a harder kick off the ground
    auto riseIn = [&](bool airless, float secs) {
      MoveOpts o = g; o.airless = airless;
      land(); P->packFuel = PS.tank;
      PlayerInput none2; for (int i = 0; i < 6; i++) { P->move(w, none2, dt, o); }
      PlayerInput j; j.jump = true;
      for (int i = 0; i < (int)std::round(secs / dt); i++) { P->move(w, j, dt, o); jetpackRefill(*P, o, dt); }
      return P->pos.y - Yg;
    };
    const float hAir = riseIn(false, 1.0f), hNone = riseIn(true, 1.0f);
    check(hNone > hAir + 0.5f, "on an airless world its kick and push are harder (" + f2(hNone) + " blocks up in a second, " + f2(hAir) + " in air)");
    // the thruster pack: too weak to lift you at home
    P->cape[0] = ItemStack("thruster_pack", 1);
    PackStats tp = packStats(*P);
    MoveOpts t = g; t.pack = 2; t.packLift = 0.8f; t.packStats = &tp;
    land(); P->packFuel = tp.tank;
    PlayerInput j; j.jump = true;
    bool fired = false;
    for (int i = 0; i < 60; i++) { P->move(w, j, dt, t); fired |= P->packFiring; }
    check(tp.worn() && tp.kind == "thruster" && !fired, "the thruster pack can't lift you where there's gravity");
    P->cape[0] = ItemStack("jetpack", 1);
    PS = packStats(*P);
  }
  printf("[the Leap Jets]\n");
  {
    auto leap = [&](bool fitted) {
      P->tech[TECH_LEGS] = fitted ? ItemStack("tech_leap_jets", 1) : ItemStack();
      PS = packStats(*P);
      land(); P->pos.z = 20.5f; P->packFuel = PS.tank;   // (room ahead on the floor)
      PlayerInput none, j; j.jump = true;
      gsteps(none, 0.1f);
      const float z0 = P->pos.z;
      gstep(j); gsteps(none, 0.1f); gstep(j);   // jump, let go, jump again just after
      const bool started = P->leapT > 0;
      gsteps(none, 1.5f);
      return std::make_pair(started, z0 - P->pos.z);
    };
    const auto off = leap(false), on = leap(true);
    check(PS.leap && on.first && !off.first, "with the Leap Jets fitted, jump twice quickly: it throws you into a leap");
    check(on.second > 10 && on.second > off.second + 8, "a long low leap ahead (" + f2(on.second) + " blocks in 1.6 s; " + f2(off.second) + " without)");
    P->tech[TECH_LEGS].clear();
    PS = packStats(*P);
  }

  printf("[saved]\n");
  {
    P->dampOff = true;
    Player q; q.load(P->save());
    check(q.dampOff, "the drift setting is kept in the save");
    P->dampOff = false;
    Player r; r.load(P->save());
    check(!r.dampOff && !P->save().contains("drift"), "and dampening on is the default");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
