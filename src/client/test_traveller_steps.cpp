// client/test_traveller_steps.cpp — travellers' playtest steps (sim/traveller.h, sim/visitor_ships.h); client/test_script.cpp
// hands on the ones it doesn't know:
//   {"do":"holdPut","item":K,"n":N}                 N of an item put in the world's ship's hold (a home's setting up)
//   {"do":"visitorLand","owner":NAME}               (the host) that traveller's ship set down where it would land
//   {"do":"visitorBoard","owner":NAME}              stood on the foot of that ship's ramp (the crossing takes you aboard)
//   {"do":"visitorView","owner":NAME,"dist":D,"up":U,"turn":DEG}   stood in the world off that ship's flank, facing it (shots)
//   {"do":"visitorHelm","owner":NAME}               sat in that ship's captain's seat (its owner flies it from there)
//   {"do":"travelExpect", ...}                      any of: "trip": bool (a traveller's trip open), "visitors": N (ships
//                                                   here), "owner"+"visitorMode": "landed"|"air", "aboard": NAME (in that
//                                                   ship's rooms), "homeItem"+"homeCount" (the home world on disk holds
//                                                   that many, ship and all), "away": bool (the home marked away)
#include "client/app.h"
#include "client/session.h"
#include "net/client.h"
#include "sim/traveller.h"
#include "sim/visitor_ships.h"
#include "sim/ship_hold.h"
#include "sim/ship_fly.h"
#include "sim/level.h"
#include "sim/player.h"
#include "gen/ship_realm.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"

namespace dq {

bool localSitOn(GameSession& s, int x, int y, int z);   // client/play.cpp

namespace {
std::string ownerOf(App& a, const json& st) { return st.value("owner", a.settings.playerName); }
}  // namespace

bool travellerTestStep(App& a, const json& st, const std::string& op, void (*result)(bool, const std::string&)) {
  GameSession* s = a.session.get();
  Player* p = s ? s->player : nullptr;
  if (op == "travelExpect" && (!s || !p)) {   // (after leaving: only the home on disk)
    std::string what; bool ok = true;
    const fs::path home = travellerHomeFor(a.settings.playerName);
    if (st.contains("homeItem")) {
      const json t = home.empty() ? json() : travellerFromHome(home, a.settings.playerName);
      const int n = travellerCount(t, st["homeItem"].get<std::string>());
      ok = ok && n == st.value("homeCount", -1); what += "home holds " + std::to_string(n) + " " + st["homeItem"].get<std::string>();
    }
    if (st.contains("away")) { const bool aw = !home.empty() && travellerAway(home, a.settings.playerName); ok = ok && aw == st["away"].get<bool>(); what += std::string(", home ") + (aw ? "away" : "not away"); }
    result(ok, what);
    return true;
  }
  if (!s || !p) return false;
  Level& lv = *s->level;
  const int base = dimBase(DIM_OVERWORLD);
  if (op == "holdPut") {
    const ItemStack left = shipHoldPut(lv, ItemStack(st.value("item", std::string("diamond")), st.value("n", 1)));
    result(left.empty(), "put in the hold: " + st.value("item", std::string()));
    return true;
  }
  if (op == "visitorLand") {
    const std::string o = ownerOf(a, st);
    result(visitorLandNow(lv, o), o + "'s ship set down");
    return true;
  }
  if (op == "visitorBoard" || op == "visitorView") {
    const std::string o = ownerOf(a, st);
    ShipXform X;
    if (!visitorXform(lv, o, X)) { result(false, o + "'s ship isn't standing in a world"); return true; }
    const ShipLayout& L = visitorLayout(lv, o);
    const ShipFootprint fp = visitorFootprint(lv, o);
    int xmin = 1 << 30, xmax = -(1 << 30), zmin = 1 << 30, zmax = -(1 << 30);
    for (const ivec3& c : L.doorways) { xmin = std::min(xmin, c.x); xmax = std::max(xmax, c.x); zmin = std::min(zmin, c.z); zmax = std::max(zmax, c.z); }
    if (L.doorways.empty()) { xmin = xmax = (int)fp.anchor.x + 4; zmin = zmax = (int)fp.anchor.z; }
    const int side = (xmin + xmax + 1) * 0.5 < fp.anchor.x ? -1 : 1;
    const double xOut = side < 0 ? xmin : xmax + 1.0, sill = base + SHIP_DECK_Y, drop = std::max(0.5, sill - fp.anchor.y);
    if (op == "visitorBoard") {
      const glm::dvec3 q(xOut + side * 1.6, sill - drop * 0.45, (zmin + zmax + 1) * 0.5);
      const glm::dvec3 o3 = X.toOuter(q);
      p->realm = X.realm; p->pos = vec3(o3); p->prevPos = p->pos; p->vel = vec3(0);
      lv.world(X.realm);
      visitorCrossing(lv, *p, 1.f / 60);
      const bool in = p->realm == visitorRealmOf(lv, o);
      if (in) { p->pos = L.stand() + vec3(0, (float)base, 0); p->prevPos = p->pos; p->vel = vec3(0); }   // (and on in, to the deck by its pad)
      result(in, "up " + o + "'s ramp and aboard");
      return true;
    }
    const float dist = st.value("dist", 18.f), up = st.value("up", 3.f);
    if (st.value("both", false)) {   // the world's own ship and this one in one view: back off square to the line between them
      const ShipPose hs = shipPoseOf(lv);
      if (hs.realm == X.realm && (hs.mode == FlyMode::Landed || hs.mode == FlyMode::Air)) {
        const glm::dvec3 a = hs.p, b = X.p, mid = (a + b) * 0.5, d = b - a;
        glm::dvec3 perp = glm::normalize(glm::dvec3(-d.z, 0, d.x));
        const double back = glm::length(d) * 0.9 + dist;
        const glm::dvec3 eye = mid + perp * back + glm::dvec3(0, up, 0), look = mid + glm::dvec3(0, 3, 0);
        p->realm = X.realm; p->pos = vec3(eye); p->prevPos = p->pos; p->vel = vec3(0); p->flying = true;
        const glm::dvec3 v = look - eye - glm::dvec3(0, 1.6, 0);
        p->yaw = (float)std::atan2(-v.x, -v.z); p->pitch = (float)std::atan2(v.y, std::hypot(v.x, v.z));
        result(true, "stood off both ships");
        return true;
      }
    }
    const double turn = st.value("turn", 0.0) * PI / 180.0;
    glm::dvec3 off(side * std::cos(turn) * dist, 0, std::sin(turn) * dist);
    const glm::dvec3 mid((L.lo.x + L.hi.x + 1) * 0.5, fp.anchor.y, (L.lo.z + L.hi.z + 1) * 0.5);
    const glm::dvec3 eye = X.toOuter(mid + off), look = X.toOuter(mid + glm::dvec3(0, 2, 0));
    p->realm = X.realm; p->pos = vec3(eye) + vec3(0, up, 0); p->prevPos = p->pos; p->vel = vec3(0); p->flying = true;
    const glm::dvec3 d = look - glm::dvec3(p->pos) - glm::dvec3(0, 1.6, 0);
    p->yaw = (float)std::atan2(-d.x, -d.z); p->pitch = (float)std::atan2(d.y, std::hypot(d.x, d.z));
    lv.world(X.realm);
    result(true, "stood off " + o + "'s ship");
    return true;
  }
  if (op == "visitorHelm") {
    const std::string o = ownerOf(a, st);
    const int r = visitorRealmOf(lv, o);
    if (r < 0 || p->realm != r) { result(false, "aboard " + o + "'s ship to take its helm"); return true; }
    const ShipLayout& L = visitorLayout(lv, o);
    World& w = lv.world(r);
    for (int y = L.lo.y; y <= L.hi.y; y++) for (int z = L.lo.z; z <= L.hi.z; z++) for (int x = L.lo.x; x <= L.hi.x; x++)
      if (reg().block(w.getBlock(x, base + y, z)).has("helm")) { const bool ok = localSitOn(*s, x, base + y, z); result(ok, "sat at " + o + "'s helm"); return true; }
    result(false, "no helm found in " + o + "'s ship");
    return true;
  }
  if (op == "travelExpect") {
    std::string what; bool ok = true;
    auto need = [&](bool c, const std::string& w) { ok = ok && c; what += (what.empty() ? "" : ", ") + w + (c ? "" : " (not so)"); };
    if (st.contains("trip")) {
      auto* nc = lv.net ? dynamic_cast<net::NetClient*>(lv.net.get()) : nullptr;
      need((nc && nc->onTrip()) == st["trip"].get<bool>(), std::string("a traveller's trip ") + (st["trip"].get<bool>() ? "open" : "not open"));
    }
    if (st.contains("visitors")) need((int)visitorOwners(lv).size() == st["visitors"].get<int>(), std::to_string((int)visitorOwners(lv).size()) + " visiting ships");
    if (st.contains("visitorMode")) {
      const std::string o = ownerOf(a, st), want = st["visitorMode"].get<std::string>();
      need(flyModeName(visitorPose(lv, o).mode) == want, o + "'s ship " + flyModeName(visitorPose(lv, o).mode));
    }
    if (st.contains("aboard")) need(p->realm == visitorRealmOf(lv, st["aboard"].get<std::string>()) && p->realm >= 0, "aboard " + st["aboard"].get<std::string>() + "'s ship");
    if (st.contains("homeItem")) {
      const fs::path home = travellerHomeFor(a.settings.playerName);
      const json t = home.empty() ? json() : travellerFromHome(home, a.settings.playerName);
      const int n = travellerCount(t, st["homeItem"].get<std::string>());
      need(n == st.value("homeCount", -1), "home holds " + std::to_string(n) + " " + st["homeItem"].get<std::string>());
    }
    if (st.contains("away")) {
      const fs::path home = travellerHomeFor(a.settings.playerName);
      need(!home.empty() && travellerAway(home, a.settings.playerName) == st["away"].get<bool>(), std::string("home ") + (st["away"].get<bool>() ? "away" : "not away"));
    }
    result(ok, what);
    return true;
  }
  return false;
}

} // namespace dq
