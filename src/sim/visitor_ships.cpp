// sim/visitor_ships.cpp — see visitor_ships.h
#include "sim/visitor_ships.h"
#include "sim/traveller.h"
#include "sim/ship.h"
#include "sim/ship_builder.h"
#include "sim/ship_modules.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/content.h"
#include "sim/way_net.h"
#include "sim/ship_paint.h"
#include "sim/events.h"
#include "gen/ship_realm.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/region.h"
#include "world/dims.h"
#include "world/land.h"
#include <algorithm>
#include <map>
#include <mutex>

namespace dq {

using glm::dvec3;

namespace {

constexpr double CLOSE_AFTER = 2.5;   // seconds a gone ship's realm stays open (anyone still aboard set down outside first)

int bandBase() { return dimBase(DIM_OVERWORLD); }
constexpr double VISIT_GAP = 10;   // blocks kept clear between a visiting ship and any other standing ship

// two hulls' footprints on the ground (their boxes about their anchors, turned to their yaw) closer than `gap`: the
// separating-axis test on the four sides
bool footprintsOverlap(glm::dvec3 pa, float ya, const ShipFootprint& fa, glm::dvec3 pb, float yb, const ShipFootprint& fb, double gap) {
  struct Box { glm::dvec2 c, ax[2]; double h[2]; };
  auto box = [&](glm::dvec3 p, float yaw, const ShipFootprint& f) {
    Box b;
    const glm::dmat3 R = airTurn(yaw, 0, 0);
    const glm::dvec3 X = R * glm::dvec3(1, 0, 0), Z = R * glm::dvec3(0, 0, 1);
    const glm::dvec3 mid = p + R * glm::dvec3((f.lo.x + f.hi.x) * 0.5, 0, (f.lo.z + f.hi.z) * 0.5);
    b.c = glm::dvec2(mid.x, mid.z); b.ax[0] = glm::normalize(glm::dvec2(X.x, X.z)); b.ax[1] = glm::normalize(glm::dvec2(Z.x, Z.z));
    b.h[0] = (f.hi.x - f.lo.x) * 0.5 + gap * 0.5; b.h[1] = (f.hi.z - f.lo.z) * 0.5 + gap * 0.5;
    return b;
  };
  const Box A = box(pa, ya, fa), B = box(pb, yb, fb);
  const glm::dvec2 d = B.c - A.c;
  for (const Box* o : {&A, &B}) for (int i = 0; i < 2; i++) {
    const glm::dvec2 n = o->ax[i];
    const double ra = A.h[0] * std::fabs(glm::dot(A.ax[0], n)) + A.h[1] * std::fabs(glm::dot(A.ax[1], n));
    const double rb = B.h[0] * std::fabs(glm::dot(B.ax[0], n)) + B.h[1] * std::fabs(glm::dot(B.ax[1], n));
    if (std::fabs(glm::dot(d, n)) > ra + rb) return false;
  }
  return true;
}
json& visitorsOf(Level& lv) { json& v = lv.info.data["visitors"]; if (!v.is_object()) v = json::object(); return v; }
const json* visitorsIf(const Level& lv) {
  const json& d = lv.info.data;
  if (!d.is_object() || !d.contains("visitors") || !d["visitors"].is_object()) return nullptr;
  return &d["visitors"];
}

// a ship's layout and assembly from its record (cached by what it is)
struct ShipShape { ShipLayout L; ShipAssembly A; bool hasA = false; ShipFootprint fp; };
const ShipShape& shapeOf(const json& v) {
  static std::map<std::string, ShipShape> cache;   // (its entries never move; the host's and a guest's game may share it: one process)
  static std::mutex mu;
  std::lock_guard<std::mutex> lk(mu);
  const json rec = v.value("rec", json::object());
  const std::string design = v.value("design", rec.value("design", std::string("scout")));
  const json shifts = rec.is_object() && rec.contains("rowShifts") ? rec["rowShifts"] : json();
  const json asmJ = v.value("assembly", json());
  const json custom = rec.is_object() && rec.contains("custom") ? rec["custom"] : json();
  const std::string key = design + "|" + shifts.dump() + "|" + asmJ.dump() + "|" + custom.dump() + "|" + v.value("owner", std::string());
  auto it = cache.find(key);
  if (it != cache.end()) return it->second;
  ShipShape S;
  S.L = design == "custom" && custom.is_object() ? customLayoutFromJson(custom) : shipLayout(design);
  if (shifts.is_array()) for (const json& s : shifts) {   // (the builder's moved rows, as sim/ship_builder.cpp shipLayoutOf moves them)
    if (!s.is_array() || s.size() < 2) continue;
    const int z0 = s[0].get<int>(), dz = s[1].get<int>();
    auto mv = [&](ivec3& p) { if (p.z >= z0) p.z += dz; };
    mv(S.L.pad); mv(S.L.breaker); mv(S.L.status); mv(S.L.fabricator); mv(S.L.computer);
    for (auto& p : S.L.lamps) mv(p);
    for (auto& p : S.L.emergency) mv(p);
    for (auto& [k, p] : S.L.faults) mv(p);
    for (auto& p : S.L.airlocks) mv(p);
    for (auto& p : S.L.doorways) mv(p);
    if (dz > 0) S.L.hi.z += dz; else if (S.L.hi.z >= z0) S.L.hi.z += dz;
  }
  S.hasA = asmJ.is_object() && shipAssemblyFromJson(asmJ, S.A);
  if (!S.hasA) S.hasA = design == "corvette" ? corvetteAssembly(v.value("seed", 0), S.A, rec.value("cuts", json())) : shipAssembly(design, v.value("seed", 0), S.A, rec.value("cuts", json()));
  // its owner's paint (the scheme its assembly carries); a ship never painted wears a scheme from the paint rack's own,
  // picked by its owner's name, so two ships of the same make stand apart (drawn so here; its record is untouched)
  const std::string owner = v.value("owner", std::string());
  if (S.hasA && (S.A.paint.empty() || S.A.paint == "bare") && !owner.empty()) {
    std::vector<std::string> sch;
    for (const std::string& k : shipPaintsOf("player")) if (const ShipPaint* sp = shipPaint(k); sp && !sp->bare) sch.push_back(k);
    if (!sch.empty()) S.A.paint = sch[std::hash<std::string>()(owner) % sch.size()];
  }
  S.fp = shipFootprintOf(S.L, S.hasA ? &S.A : nullptr);
  return cache.emplace(key, std::move(S)).first->second;
}

// the land of a realm under a column (as the world's ship's flight reads it)
GroundFn groundOf(Level& lv, int realm) {
  World* w = &lv.world(realm);
  const int base = bandBase();
  return [w, base](double x, double z) {
    GroundSample g;
    const int xi = (int)std::floor(x), zi = (int)std::floor(z);
    if (!w->isLoaded(xi, base + 64, zi)) return g;
    g.known = true; g.top = base + 1;
    const Registry& R = reg();
    for (int y = base + 254; y > base; y--) {
      const BlockId b = w->getBlock(xi, y, zi);
      if (b == AIR) { if (landInside(w->getDens(xi, y, zi))) { g.top = y + 1; return g; } continue; }
      if (R.tLiquid[b]) { g.top = y + 1; g.water = true; return g; }
      if (R.tSolid[b] || landInside(w->getDens(xi, y, zi))) { g.top = y + 1; return g; }
    }
    return g;
  };
}
int realmOfBody(const std::string& key) { if (key == "home") return REALM_MAIN; const BodyCard* b = bodyCard(key); return b ? b->realm : -1; }
float gravityOf(const std::string& key) { const BodyCard* b = bodyCard(key); return b ? b->gravity : 1.f; }

HelmIn helmFrom(const PlayerInput& in) {   // (as the world's ship's helm reads the controller: sim/ship_fly.cpp)
  HelmIn h;
  h.thrust = std::clamp(std::max(0.f, -in.mz) + (in.attack ? 1.f : 0.f), 0.f, 1.f);
  h.brake = std::clamp(std::max(0.f, in.mz) + (in.use ? 1.f : 0.f), 0.f, 1.f);
  h.roll = std::clamp(in.mx, -1.f, 1.f);
  h.up = in.jump ? 1.f : 0.f; h.down = in.sneak ? 1.f : 0.f;
  h.boost = in.sprint; h.pulse = false; h.land = in.sneak;
  h.aimYaw = -in.lookX; h.aimPitch = -in.lookY;
  return h;
}

ShipPose lerpPose(const ShipPose& a, const ShipPose& b, float k) {
  if (a.mode != b.mode || a.realm != b.realm) return b;
  ShipPose o = b;
  o.p = a.p + (b.p - a.p) * (double)k;
  auto ang = [&](float x, float y) { float d = std::fmod(y - x + 3 * PI, 2 * PI) - PI; return x + d * k; };
  o.yaw = ang(a.yaw, b.yaw); o.pitch = ang(a.pitch, b.pitch); o.roll = ang(a.roll, b.roll);
  o.gear = glm::mix(a.gear, b.gear, std::min(1.f, k));
  return o;
}

Player* playerNamed(Level& lv, const std::string& name) {
  Player* best = nullptr;
  for (auto& e : lv.entities()) if (!e->removed && e->isPlayer()) { auto* p = static_cast<Player*>(e.get()); if (p->name == name) { if (!p->ghost) return p; best = p; } }
  return best;
}

}  // namespace

// ---- the system: each visiting ship's pose, flown by its owner (the host), smoothed (a guest) ----
struct VisitorFly : LevelSystem {
  struct V {
    ShipPose pose, prev; bool loaded = false;
    HelmIn helm; float aimY = 0, aimP = 0; double helmAt = -10; u32 pilot = 0;
    bool autoLand = false; double searchT = 0; int searchN = 0; dvec3 searchAt{0};
    ShipPose netFrom, netTo; double netAt = -1, netGap = 0.05;
    std::string lastSay; double sayAt = -10, storeT = 0;
    float lift = -1;   // its launch thrusters' charge (-1: not read from its record yet)
    std::string lastWhy;
    glm::dvec3 flankFrom{0}, flankDir{0}; double flankDist = 0; int flankN = -1;   // (coming down beside another ship: where to look first)
  };
  Level& lv;
  std::map<std::string, V> ships;
  std::map<int, double> closing;   // realms of ships gone, shut once they're empty
  double tickAt = 0;
  int hAct = 0, hBreak = 0, hPlace = 0;
  explicit VisitorFly(Level& l) : lv(l) {
    if (!lv.events) return;
    hAct = lv.events->on("netAction", [this](const json& a) {
      if (!a.is_array() || a.size() < 3 || a[1] != "content" || !a[2].is_object() || a[2].value("k", std::string()) != "vhelm") return true;
      const std::string who = a[0].is_string() ? a[0].get<std::string>() : std::string();
      Player* p = playerNamed(lv, who);
      if (!p || !visitorAtHelm(lv, *p)) return true;
      const json& m = a[2];
      HelmIn h;
      h.thrust = std::clamp(m.value("t", 0.f), 0.f, 1.f); h.brake = std::clamp(m.value("b", 0.f), 0.f, 1.f);
      h.roll = std::clamp(m.value("r", 0.f), -1.f, 1.f); h.up = std::clamp(m.value("u", 0.f), 0.f, 1.f); h.down = std::clamp(m.value("d", 0.f), 0.f, 1.f);
      h.boost = m.value("bo", false); h.land = m.value("l", false);
      feed(*p, h, std::clamp(m.value("ay", 0.f), -1.f, 1.f), std::clamp(m.value("ap", 0.f), -1.f, 1.f));
      return true;
    });
    // a visiting ship is its owner's: nobody else breaks or builds in it (the host's own player and its guests alike)
    auto guard = [this](const json& a) {
      if (!a.is_array() || a.empty() || !a[0].is_string()) return true;
      Player* p = playerNamed(lv, a[0].get<std::string>());
      if (!p || visitorMayChange(lv, *p, p->realm)) return true;
      lv.fx->message(p->id, "This ship is " + visitorOwnerOf(lv, p->realm) + "'s: only they can change it", "warn");
      return false;
    };
    hBreak = lv.events->on("blockBreak", guard);
    hPlace = lv.events->on("blockPlace", guard);
  }
  ~VisitorFly() override { if (lv.events) { if (hAct) lv.events->off(hAct); if (hBreak) lv.events->off(hBreak); if (hPlace) lv.events->off(hPlace); } }
  const char* name() const override { return "visitorShips"; }

  V& of(const std::string& owner) {
    V& v = ships[owner];
    if (!v.loaded) {
      v.loaded = true;
      if (const json* r = visitorRecord(lv, owner)) { v.pose = ShipPose::fromJson(r->value("pose", json())); v.autoLand = r->value("autoLand", false); v.searchAt = v.pose.p; }
      v.prev = v.netFrom = v.netTo = v.pose;
    }
    return v;
  }
  void feed(Player& p, const HelmIn& h, float ay, float ap) {
    V& v = of(p.name);
    v.helm = h; v.aimY += ay; v.aimP += ap; v.helmAt = nowSeconds(); v.pilot = p.id;
  }
  void say(const std::string& owner, V& v, const std::string& m, const char* tone = "") {
    if (m.empty() || (m == v.lastSay && nowSeconds() - v.sayAt < 3)) return;
    v.lastSay = m; v.sayAt = nowSeconds();
    if (Player* p = playerNamed(lv, owner)) lv.fx->message(p->id, m, tone);
  }

  void tick(Level&, double dt) override {
    const json* vis = visitorsIf(lv);
    // ships gone: their state let go
    for (auto it = ships.begin(); it != ships.end();) { if (!vis || !vis->contains(it->first)) it = ships.erase(it); else ++it; }
    if (lv.isRemote()) return;
    tickAt = nowSeconds();
    // anyone in a visiting ship's realm that has gone (its owner left, or a save made while aboard): set down outside it
    for (auto& e : lv.entities()) {
      if (e->removed || !e->isPlayer() || !isVisitorRealm(e->realm)) continue;
      if (!visitorOwnerOf(lv, e->realm).empty()) continue;
      Player& p = *static_cast<Player*>(e.get());
      vec3 out = lv.info.spawn.y >= 0 ? lv.info.spawn : vec3(0.5f, (float)bandBase() + 100, 0.5f);
      int realm = REALM_MAIN;
      if (auto c = lastPlace.find(e->realm); c != lastPlace.end()) { realm = c->second.first; out = c->second.second; }
      p.riding = 0; p.realm = realm; p.pos = out; p.prevPos = out; p.vel = vec3(0); p.fallDist = 0; p.hasFallStart = false;
      lv.world(realm);
    }
    for (auto it = closing.begin(); it != closing.end();) {
      bool anyone = false;
      for (auto& e : lv.entities()) if (!e->removed && e->isPlayer() && e->realm == it->first) anyone = true;
      if (!anyone && nowSeconds() >= it->second) { lv.closeRealm(it->first, true); lastPlace.erase(it->first); it = closing.erase(it); } else ++it;
    }
    if (!vis) return;
    for (auto& [owner, rec] : vis->items()) step(owner, dt);
  }

  void step(const std::string& owner, double dt) {
    V& v = of(owner);
    v.prev = v.pose;
    json& vr = visitorsOf(lv)[owner];
    const int shipRealm = vr.value("realm", -1);
    HelmIn in;
    if (nowSeconds() - v.helmAt < 0.3) if (Entity* e = lv.entity(v.pilot); e && e->isPlayer() && visitorAtHelm(lv, *static_cast<Player*>(e))) { in = v.helm; in.aimYaw = v.aimY; in.aimPitch = v.aimP; }
    v.aimY = v.aimP = 0;
    ShipPose& s = v.pose;
    if ((s.mode == FlyMode::Air || s.mode == FlyMode::Landed) && s.realm >= 0) {
      const ShipFlightNums& N = shipFlightNums();
      const GroundFn G = groundOf(lv, s.realm);
      const ShipFootprint fp = visitorFootprint(lv, owner);
      if (v.autoLand && s.mode == FlyMode::Air && s.phase == FlyPhase::Air) {   // (coming in: lands by itself once the ground's in)
        const float qy = quarterYaw(s.yaw);
        LandCheck c = landingCheck(N, s.p, qy, G, fp);
        if (c.ok && crowded(owner, s, fp)) { c.ok = false; c.why = "another ship stands there"; }   // (never down on top of another ship)
        if (std::getenv("DQ_FLY_DEBUG") && c.why != v.lastWhy) { v.lastWhy = c.why; DQ_LOG("visitors: %s's ship coming down at %.0f %.0f: %s", owner.c_str(), s.p.x, s.p.z, c.ok ? "ok" : c.why.c_str()); }
        if (c.ok) {
          s.phase = FlyPhase::Landing; s.t = 0; s.from = s.p; s.to = landingSpot(s.p, qy, c.footY, fp);
          s.fromYaw = s.yaw; s.toYaw = qy; s.speed = s.climb = 0; v.autoLand = false; vr["autoLand"] = false;
        } else if (c.why.find("isn't in sight") == std::string::npos && (v.searchT -= dt) <= 0 && v.searchN < 96) {
          v.searchT = 0.2;
          if (v.flankN >= 0 && v.flankN < 16) {   // beside the host's ship first: out along its flank a step at a time, then the other flank
            v.searchT = 0.4;   // (each step only a little way on from the last: the land under it comes in round where it was)
            v.flankN++;
            const double side = v.flankN <= 8 ? 1.0 : -1.0, d = v.flankDist + ((v.flankN - 1) % 8 + (v.flankN <= 8 ? 1 : 0)) * 6.0;
            s.p.x = v.flankFrom.x + v.flankDir.x * side * d; s.p.z = v.flankFrom.z + v.flankDir.z * side * d;
          } else {   // then round about, a widening spiral
            v.searchN++;
            const double a = v.searchN * 0.7, r = 6.0 + v.searchN * 2.5;
            s.p.x = v.searchAt.x + std::cos(a) * r; s.p.z = v.searchAt.z + std::sin(a) * r;
          }
        }
      }
      json& rec = vr["rec"];
      if (!rec.is_object()) rec = json::object();
      // its launch thrusters' charge, as its own record keeps it (filling again by themselves, as at home)
      if (v.lift < 0) v.lift = std::clamp(rec.value("lift", N.launch.charge), 0.f, N.launch.charge);
      v.lift = std::min(N.launch.charge, v.lift + N.launch.charge / std::max(1.f, N.launch.regenSeconds) * (float)dt);
      FlyEvents ev;
      flyAir(N, s, in, G, fp, bandBase(), gravityOf(s.body), v.lift, (float)dt, ev);
      if (ev.launch > 0) v.lift = std::max(0.f, v.lift - ev.launch);
      if ((int)std::floor(v.lift) != rec.value("lift", -1)) rec["lift"] = (int)std::floor(v.lift);
      if (ev.exited) {   // (a visiting ship keeps to the air of the world it came to: the edge holds it)
        s.mode = FlyMode::Air; s.phase = FlyPhase::Air; s.p.y = bandBase() + N.edge.exitY - 6; s.climb = std::min(0.f, s.climb);
        say(owner, v, "The edge of the air: your ship keeps to this world's sky here", "warn");
      }
      if (ev.cells > 0) rec["fuel"] = std::max(0, rec.value("fuel", 0) - ev.cells);
      if (ev.tookOff) say(owner, v, "Lifting off", "rare");
      if (ev.landed) say(owner, v, "Touchdown. The ramp is down.", "rare");
      if (!ev.say.empty()) say(owner, v, ev.say, ev.dry ? "warn" : "");
      if (s.realm >= 0 && shipRealm >= 0) lastPlace[shipRealm] = {s.realm, vec3(s.p + dvec3(0, 1, 0))};
    }
    if ((v.storeT += dt) >= 1.0) { v.storeT = 0; vr["pose"] = s.toJson(); }
  }
  // another ship (the world's own, another traveller's) standing or flying too near where this one would come down
  bool crowded(const std::string& owner, const ShipPose& s, const ShipFootprint& fp) {
    auto nearOne = [&](const ShipPose& o, const ShipFootprint& of) {
      if (o.realm != s.realm || (o.mode != FlyMode::Landed && o.mode != FlyMode::Air)) return false;
      return footprintsOverlap(s.p, quarterYaw(s.yaw), fp, o.p, o.yaw, of, VISIT_GAP);
    };
    if (lv.info.rules.is_object() && lv.info.rules.value("shipStart", false) && nearOne(shipPoseOf(lv), shipFootprint(lv))) return true;
    if (const json* vis = visitorsIf(lv)) for (auto& [o, v] : vis->items()) if (o != owner && nearOne(of(o).pose, visitorFootprint(lv, o))) return true;
    return false;
  }
  std::map<int, std::pair<int, vec3>> lastPlace;   // a ship's realm -> where it last stood (realm, place): where those aboard are set down
};

namespace {
VisitorFly* flyOf(Level& lv) { return lv.system<VisitorFly>(); }
}  // namespace

// ---- the host ----
int visitorArrive(Level& lv, const std::string& owner, const json& ship, int* standRealm, vec3* standAt) {
  if (!ship.is_object() || owner.empty()) return -1;
  visitorLeave(lv, owner);   // (an old one of theirs: gone first)
  json& vis = visitorsOf(lv);
  int realm = -1;
  for (int i = 0; i < VISIT_SLOTS && realm < 0; i++) {
    const int r = REALM_VISIT0 + i;
    bool used = false;
    for (auto& [k, v] : vis.items()) if (v.value("realm", -1) == r) used = true;
    if (VisitorFly* f = flyOf(lv)) if (f->closing.count(r)) used = true;
    if (!used) realm = r;
  }
  if (realm < 0) return -1;
  lv.closeRealm(realm, true);   // (a clean slate: anything left there by a crash)
  const json rec = ship.value("rec", json::object());
  json v = {{"realm", realm}, {"owner", owner}, {"design", ship.value("design", rec.value("design", std::string("scout")))}, {"seed", ship.value("seed", 0)}, {"rec", rec}};
  if (ship.contains("assembly")) v["assembly"] = ship["assembly"];
  vis[owner] = v;
  // its rooms: the design made again here, the chunks it brought laid in before any of them loads
  World& w = lv.world(realm);
  int n = 0;
  if (RegionStore* rs = w.regionStore()) for (const ShipChunkRec& c : shipChunksFromJson(ship.value("chunks", json()))) { rs->store({c.dim, c.cx, c.cz}, c.rec); n++; }
  // where it comes down: beside the host's ship when that stands in a world, else on the land under it
  const bool shipWorld = lv.info.rules.is_object() && lv.info.rules.value("shipStart", false);
  ShipPose hs = shipWorld ? shipPoseOf(lv) : ShipPose();
  std::string body = "home"; int outer = REALM_MAIN; dvec3 near(lv.info.spawn.x, 0, lv.info.spawn.z); float yaw = 0; double hostHalf = 6;
  if (shipWorld && (hs.mode == FlyMode::Landed || hs.mode == FlyMode::Air) && hs.realm >= 0) {
    body = hs.body; outer = hs.realm; near = hs.p; yaw = hs.yaw;
    const ShipFootprint hf = shipFootprint(lv); hostHalf = std::max(std::fabs(hf.lo.x), std::fabs(hf.hi.x));
  } else if (shipWorld) {
    body = shipOrbitKey(lv); outer = realmOfBody(body);
    if (outer < 0 || body != "home") { const int r = shipOrbitRealm(lv); outer = r >= 0 && r != REALM_SHIP ? r : REALM_MAIN; }
    near = body == "home" || outer == REALM_MAIN ? dvec3(lv.info.spawn.x + 24, 0, lv.info.spawn.z) : dvec3(0.5, 0, 0.5);   // (where its own ship would land)
    if (outer == REALM_MAIN) body = "home";
  }
  const ShipFootprint fp = visitorFootprint(lv, owner);
  const double mine = std::max(std::fabs(fp.lo.x), std::fabs(fp.hi.x));
  const int slot = realm - REALM_VISIT0;
  // beside the host's ship, flank to flank (square to its length, alternate sides for each newcomer), a clear gap between
  const glm::dvec3 side = airTurn(quarterYaw(yaw), 0, 0) * glm::dvec3((slot & 1) ? -1 : 1, 0, 0);
  const double dist = hostHalf + mine + VISIT_GAP + 2 + (slot / 2) * (2 * mine + VISIT_GAP + 2);
  ShipPose s; s.mode = FlyMode::Air; s.phase = FlyPhase::Air; s.body = body; s.realm = outer; s.gear = 0; s.yaw = quarterYaw(yaw);
  s.p = dvec3(near.x + side.x * dist, bandBase() + 200, near.z + side.z * dist);
  vis[owner]["pose"] = s.toJson(); vis[owner]["autoLand"] = true;
  if (VisitorFly* f = flyOf(lv)) {
    f->ships.erase(owner); VisitorFly::V& vv = f->of(owner); vv.autoLand = true; vv.searchAt = s.p;
    vv.flankFrom = near; vv.flankDir = side; vv.flankDist = dist; vv.flankN = 0;
  }
  lv.world(outer);
  const ShipLayout& L = visitorLayout(lv, owner);
  if (standRealm) *standRealm = realm;
  if (standAt) *standAt = L.stand() + vec3(0, (float)bandBase(), 0);
  DQ_LOG("visitors: %s's ship arrives (realm %d, %d chunks of its own, coming down over realm %d)", owner.c_str(), realm, n, outer);
  return realm;
}

void visitorLeave(Level& lv, const std::string& owner) {
  json& vis = visitorsOf(lv);
  if (!vis.contains(owner)) return;
  const int realm = vis[owner].value("realm", -1);
  VisitorFly* f = flyOf(lv);
  // anyone aboard is set down by it in the world it stood in (the system's tick, as its realm no longer has a ship)
  if (f && realm >= 0) {
    const ShipPose s = visitorPose(lv, owner);
    if (s.realm >= 0 && (s.mode == FlyMode::Landed || s.mode == FlyMode::Air)) {
      ShipXform X; X.on = true; X.realm = s.realm; X.p = s.p; X.R = s.turn(); X.anchor = visitorFootprint(lv, owner).anchor;
      const ShipLayout& L = visitorLayout(lv, owner);
      const dvec3 side = X.toOuter(dvec3((L.lo.x + L.hi.x) * 0.5 + (L.hi.x - L.lo.x) * 0.5 + 4, X.anchor.y + 1, (L.lo.z + L.hi.z) * 0.5));
      f->lastPlace[realm] = {s.realm, vec3(side)};
    }
    f->closing[realm] = nowSeconds() + CLOSE_AFTER;
    f->ships.erase(owner);
  }
  vis.erase(owner);
  if (!f && realm >= 0) lv.closeRealm(realm, true);
  DQ_LOG("visitors: %s's ship leaves with them", owner.c_str());
}

void visitorWipeLeftovers(Level& lv) {
  std::error_code ec;
  for (int i = 0; i < VISIT_SLOTS; i++) {
    const fs::path dir = lv.folder / ("realm" + std::to_string(REALM_VISIT0 + i));
    if (fs::exists(dir, ec)) { lv.closeRealm(REALM_VISIT0 + i, true); DQ_LOG("visitors: a visiting ship's leftover rooms wiped (realm %d)", REALM_VISIT0 + i); }
  }
  if (lv.info.data.is_object()) lv.info.data.erase("visitors");
}

// ---- both sides ----
std::vector<std::string> visitorOwners(Level& lv) {
  std::vector<std::string> v;
  if (const json* vis = visitorsIf(lv)) for (auto& [k, x] : vis->items()) v.push_back(k);
  return v;
}
const json* visitorRecord(Level& lv, const std::string& owner) {
  const json* vis = visitorsIf(lv);
  if (!vis || !vis->contains(owner)) return nullptr;
  return &(*vis)[owner];
}
int visitorRealmOf(Level& lv, const std::string& owner) { const json* r = visitorRecord(lv, owner); return r ? r->value("realm", -1) : -1; }
std::string visitorOwnerOf(Level& lv, int realm) {
  if (!isVisitorRealm(realm)) return std::string();
  if (const json* vis = visitorsIf(lv)) for (auto& [k, v] : vis->items()) if (v.value("realm", -1) == realm) return k;
  return std::string();
}
bool visitorMayChange(Level& lv, const Player& p, int realm) {
  if (!isVisitorRealm(realm)) return true;
  const std::string o = visitorOwnerOf(lv, realm);
  return o.empty() || o == p.name;
}
std::string visitorDesignOfRealm(const json& data, int realm) {
  if (!data.is_object() || !data.contains("visitors") || !data["visitors"].is_object()) return std::string();
  for (auto& [k, v] : data["visitors"].items()) if (v.value("realm", -1) == realm) return v.value("design", std::string("scout"));
  return std::string();
}
const ShipLayout& visitorLayout(Level& lv, const std::string& owner) {
  const json* r = visitorRecord(lv, owner);
  static const json none = json::object();
  return shapeOf(r ? *r : none).L;
}
ShipFootprint visitorFootprint(Level& lv, const std::string& owner) {
  const json* r = visitorRecord(lv, owner);
  static const json none = json::object();
  return shapeOf(r ? *r : none).fp;
}
bool visitorAssembly(Level& lv, const std::string& owner, ShipAssembly& out) {
  const json* r = visitorRecord(lv, owner);
  if (!r) return false;
  const ShipShape& S = shapeOf(*r);
  if (!S.hasA) return false;
  out = S.A;
  return true;
}
ShipPose visitorPose(Level& lv, const std::string& owner) {
  if (VisitorFly* f = flyOf(lv)) {
    if (!visitorRecord(lv, owner)) return ShipPose();
    VisitorFly::V& v = f->of(owner);
    return lv.isRemote() ? v.netTo : v.pose;
  }
  const json* r = visitorRecord(lv, owner);
  return r ? ShipPose::fromJson(r->value("pose", json())) : ShipPose();
}
ShipPose visitorPoseDrawn(Level& lv, const std::string& owner, double now) {
  VisitorFly* f = flyOf(lv);
  if (!f || !visitorRecord(lv, owner)) return visitorPose(lv, owner);
  VisitorFly::V& v = f->of(owner);
  if (lv.isRemote()) {
    if (v.netAt < 0) return v.netTo;
    const float k = (float)std::clamp((now - v.netAt) / std::max(0.02, v.netGap), 0.0, 1.5);
    return lerpPose(v.netFrom, v.netTo, k);
  }
  const float k = (float)std::clamp((now - f->tickAt) / TICK_DT, 0.0, 1.0);
  return lerpPose(v.prev, v.pose, k);
}
bool visitorXform(Level& lv, const std::string& owner, ShipXform& out, const ShipPose* pose) {
  const ShipPose s = pose ? *pose : visitorPose(lv, owner);
  out = ShipXform();
  if ((s.mode != FlyMode::Air && s.mode != FlyMode::Landed) || s.realm < 0) return false;
  out.on = true; out.realm = s.realm; out.p = s.p; out.R = s.turn(); out.anchor = visitorFootprint(lv, owner).anchor;
  return true;
}
json visitorShipRec(Level& lv, const std::string& owner) {
  const json* r = visitorRecord(lv, owner);
  return r ? r->value("rec", json::object()) : json();
}

// ---- the helm ----
bool visitorAtHelm(Level& lv, const Player& p) {
  if (!p.riding || !isVisitorRealm(p.realm) || visitorOwnerOf(lv, p.realm) != p.name) return false;
  const Entity* se = lv.entity(p.riding);
  if (se && !se->removed && se->type == "seat" && se->data.is_object()) return reg().block(reg().blockId(se->data.value("block", std::string()))).has("helm");
  // a seat a guest's own game sat them in (it goes to the host as a new thing and isn't theirs to hold after; the host
  // never had theirs): sat right in the captain's seat
  World* w = lv.worldIfOpen(p.realm);
  if (!w) return false;
  const ivec3 c(ifloor(p.pos.x), ifloor(p.pos.y + 0.3f), ifloor(p.pos.z));
  for (int dy = -1; dy <= 0; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++)
    if (reg().block(w->getBlock(c.x + dx, c.y + dy, c.z + dz)).has("helm") && std::abs(dx) + std::abs(dz) <= 1) return true;
  return false;
}

namespace { struct GuestHelm { double at = -10; float ay = 0, ap = 0; std::string sig; }; GuestHelm g_vhelm; }

bool visitorHelmInput(Level& lv, Player& p, const PlayerInput& in, float dt, bool* ownsSneak) {
  if (ownsSneak) *ownsSneak = false;
  if (!visitorAtHelm(lv, p)) return false;
  const ShipPose s = visitorPose(lv, p.name);
  const bool flying = s.mode == FlyMode::Air;
  if (ownsSneak) *ownsSneak = flying;
  HelmIn h = helmFrom(in);
  if (!flying) { h.aimYaw = h.aimPitch = 0; h.thrust = std::max(0.f, -in.mz); h.brake = std::max(0.f, in.mz); }
  if (lv.isRemote()) {   // to the host, 15 times a second (the look's turn summed between)
    GuestHelm& G = g_vhelm;
    G.ay += h.aimYaw; G.ap += h.aimPitch;
    const json m = {{"t", h.thrust}, {"b", h.brake}, {"r", h.roll}, {"u", h.up}, {"d", h.down}, {"bo", h.boost}, {"l", h.land}};
    const std::string sig = m.dump();
    const double now = nowSeconds();
    if ((now - G.at > 1.0 / 15 && (sig != G.sig || G.ay != 0 || G.ap != 0)) || now - G.at > 0.2) {
      json a = m; a["ay"] = G.ay; a["ap"] = G.ap;
      contentAction(lv, p, "vhelm", a);
      G.at = now; G.ay = G.ap = 0; G.sig = sig;
    }
  } else if (VisitorFly* f = flyOf(lv)) f->feed(p, h, h.aimYaw, h.aimPitch);
  (void)dt;   // (the head: sim/controller.cpp's helm look alone, as at your own ship's helm)
  return flying;
}
bool visitorHelmSteers(Level& lv, const Player& p) { return visitorAtHelm(lv, p) && visitorPose(lv, p.name).mode == FlyMode::Air; }

void visitorCrossing(Level& lv, Player& p, float dt) {
  (void)dt;
  const json* vis = visitorsIf(lv);
  if (!vis) return;
  for (auto& [owner, v] : vis->items()) {
    const int realm = v.value("realm", -1);
    const ShipPose s = visitorPose(lv, owner);
    if (p.realm != realm && p.realm != s.realm) continue;
    const int was = p.realm;
    ShipXform X;
    const bool on = visitorXform(lv, owner, X, &s);
    const ShipGroundAt ground = [&lv, X, on](dvec3 q, double& oy, double& gy) {   // (its ramp's foot let down to the land, as it's drawn)
      if (!on || !lv.worldIfOpen(X.realm)) return false;
      const dvec3 o = X.toOuter(q);
      const GroundSample g = groundOf(lv, X.realm)(o.x, o.z);
      if (!g.known) return false;
      oy = o.y; gy = g.top; return true;
    };
    shipCrossingOf(lv, p, realm, s, visitorLayout(lv, owner), visitorFootprint(lv, owner), ground);
    if (p.realm != was) return;
  }
}

bool visitorSearching(Level& lv, const std::string& owner, glm::dvec3& centre) {
  VisitorFly* f = flyOf(lv);
  if (!f || lv.isRemote() || !visitorRecord(lv, owner)) return false;
  VisitorFly::V& v = f->of(owner);
  if (!v.autoLand) return false;
  centre = v.searchAt;
  return true;
}

bool visitorLandNow(Level& lv, const std::string& owner) {
  VisitorFly* f = flyOf(lv);
  if (!f || !visitorRecord(lv, owner)) return false;
  VisitorFly::V& v = f->of(owner);
  if (v.pose.mode == FlyMode::Landed) return true;
  if (v.pose.realm < 0) return false;
  const ShipFootprint fp = visitorFootprint(lv, owner);
  const LandCheck c = landingCheck(shipFlightNums(), v.pose.p, quarterYaw(v.pose.yaw), groundOf(lv, v.pose.realm), fp);
  if (!c.ok) return false;
  v.pose.mode = FlyMode::Landed; v.pose.phase = FlyPhase::Landed; v.pose.yaw = quarterYaw(v.pose.yaw); v.pose.pitch = v.pose.roll = 0;
  v.pose.p = landingSpot(v.pose.p, v.pose.yaw, c.footY, fp); v.pose.gear = 1; v.pose.speed = v.pose.climb = 0; v.pose.v = vec3(0);
  v.prev = v.pose; v.autoLand = false;
  json& vr = visitorsOf(lv)[owner]; vr["pose"] = v.pose.toJson(); vr["autoLand"] = false;
  return true;
}

// ---- the network ----
json visitorPosesNet(Level& lv) {
  const json* vis = visitorsIf(lv);
  if (!vis || vis->empty()) return json();
  json out = json::object();
  for (auto& [owner, v] : vis->items()) out[owner] = visitorPose(lv, owner).toJson();
  return out;
}
void visitorPosesFromNet(Level& lv, const json& j) {
  VisitorFly* f = flyOf(lv);
  if (!f || !j.is_object()) return;
  const double now = nowSeconds();
  for (auto& [owner, pj] : j.items()) {
    VisitorFly::V& v = f->of(owner);
    v.netFrom = visitorPoseDrawn(lv, owner, now);
    v.netTo = ShipPose::fromJson(pj);
    if (v.netAt > 0) v.netGap = std::clamp(now - v.netAt, 0.02, 0.25);
    v.netAt = now;
    v.pose = v.netTo;
  }
}

bool visitorFollow(Level& lv, const std::string& owner, int realm, const std::string& place, glm::dvec3 at, vec3 front, std::string& said) {
  VisitorFly* f = flyOf(lv);
  const int shipRealm = visitorRealmOf(lv, owner);
  if (!f || shipRealm < 0 || lv.isRemote()) return false;
  if (realm == shipRealm) return true;   // (a hop aboard it: it stays where it is)
  for (auto& e : lv.entities())
    if (!e->removed && e->isPlayer() && e->realm == shipRealm && static_cast<Player*>(e.get())->name != owner && !static_cast<Player*>(e.get())->dead) {
      said = "Your ship stays where it is: " + static_cast<Player*>(e.get())->name + " is aboard"; return true;
    }
  const bool land = realm == REALM_MAIN ? (place.empty() || place == "home") : bodyOfRealm(realm) != nullptr;
  if (!land) { said = "Your ship can't follow you there: it waits where it stood"; return true; }
  VisitorFly::V& v = f->of(owner);
  const ShipPose& s = v.pose;
  if ((s.mode == FlyMode::Landed || s.mode == FlyMode::Air) && s.realm == realm && glm::length(glm::dvec2(s.p.x - at.x, s.p.z - at.z)) < 160) return true;   // (there already)
  // out in front of the stone, coming down by itself (the landing spirals out from there to flat clear ground)
  ShipPose n; n.mode = FlyMode::Air; n.phase = FlyPhase::Air; n.realm = realm; n.body = realm == REALM_MAIN ? std::string("home") : place;
  n.gear = 0; n.yaw = s.yaw;
  n.p = glm::dvec3(at.x + front.x * 26.0, bandBase() + 200, at.z + front.z * 26.0);
  v.pose = n; v.prev = n; v.autoLand = true; v.searchAt = n.p; v.searchN = 0; v.searchT = 0;
  json& vr = visitorsOf(lv)[owner]; vr["pose"] = n.toJson(); vr["autoLand"] = true;
  lv.world(realm);
  said = "Your own ship came with you: it's coming down by the waystone";
  DQ_LOG("visitors: %s's ship follows them through a waystone to realm %d", owner.c_str(), realm);
  return true;
}

void registerVisitorShips() {
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> { return std::make_shared<VisitorFly>(lv); });
  // a waystone hop (sim/way_net.h): a traveller's own ship follows them; the world's ship is left to its own crew
  setWayShipHook([](Level& lv, Player& p, const WayStone& to, std::string& said) {
    if (!visitorRecord(lv, p.name)) return false;
    return visitorFollow(lv, p.name, to.realm, to.place, glm::dvec3(to.pos) + glm::dvec3(0.5, 0, 0.5), wayFront(to.facing), said);
  });
}

} // namespace dq
