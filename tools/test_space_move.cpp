// tools/test_space_move.cpp — floating in no gravity (sim/flight_model.h, sim/space_move.cpp): the flight model on its
// own (thrust builds up, the dampers stop you within a second and cancel drift sideways, drift with them off, boost,
// fuel, a dry pack, the numbers from data/space/flight.json), then a player out in open air with no gravity and a pack on
// (the look's frame, the sneak tap guard, the dampers stopping them, drift, an empty pack). Run: build/test_space_move
// (exit code = failures)
#include "core/init.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/flight_model.h"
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
    check(P->packFuel < 120 - 1.4f && P->packFuel > 120 - 1.6f, "a second and a half of thrust burns as much fuel (" + f2(120 - P->packFuel) + ")");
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
  printf("[an empty pack]\n");
  {
    reset(); P->packFuel = 0; P->vel = vec3(3, 0, 0);
    PlayerInput fwd; fwd.mz = -1;
    steps(fwd, 1.0f);
    check(std::fabs(P->vel.x - 3) < 1e-3f && std::fabs(P->vel.z) < 1e-3f && !P->packFiring, "dry: pushing does nothing and nothing stops you, you drift");
    MoveOpts suit = mo; suit.suitPuffs = true;
    P->vel = vec3(0);
    for (int i = 0; i < 60; i++) P->move(w, fwd, dt, suit);
    check(P->vel.z < -0.5f && glm::length(P->vel) <= 1.2f + 1e-3f, "a suit's own puffs still nudge you along, slowly (" + f2(-P->vel.z) + ")");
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
