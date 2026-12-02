// sim/traveller.cpp — see traveller.h
#include "sim/traveller.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/ship_builder.h"
#include "sim/ship_modules.h"
#include "core/itemstack.h"
#include "core/registry.h"
#include "world/chunk.h"
#include "world/region.h"
#include "world/dims.h"
#include <cstdio>
#include <random>
#if !defined(_WIN32)
#include <unistd.h>
#endif

namespace dq {

namespace {

// a world's records on disk
fs::path levelFile(const fs::path& home) { return home / "level.json"; }
fs::path playerFile(const fs::path& home, const std::string& name) { return home / "players" / (name + ".json"); }
fs::path shipRealmDir(const fs::path& home) { return home / ("realm" + std::to_string(REALM_SHIP)); }

// the parts of a body by the group that carries them (the names Player::save gives them)
const char* const BAG_SLOTS[] = {"main", "off", "ender"};
const char* const GEAR_SLOTS[] = {"armor", "back", "hook", "shield", "charm", "cape", "quiver", "suit", "clothes", "tech"};
const char* const GEAR_KEYS[] = {"xp", "level", "heartCrystals", "stats", "health", "maxHealth", "suitTank", "suitReserve", "packFuel", "air", "clothesSet", "fuel"};
const char* const GEAR_DATA[] = {"bank", "standing", "deeds", "jobs"};   // (the account, standing, deeds' points, jobs: kept in a player's data)
// a ship record's place: where it is, a trip under way, landing pads and sites in the world it's in
const char* const SHIP_PLACE[] = {"orbit", "travel", "arriving", "pads", "sites", "holdAt", "tractor", "target"};

// the multitools (a stack with a tool roll, "mt") travel with the gear though they're carried in the bags: on the
// receiving side its own tools go out of its bags and the sender's come in, each to its own slot when that's free, else
// the first free one in the bags, then in the ender store (always room for them at home: they came from there)
bool isToolStack(const json& s) { return s.is_object() && s.contains("mt"); }
void copyTools(json& toInv, const json& fromInv) {
  const char* const KEYS[] = {"main", "off", "ender"};
  for (const char* k : KEYS) if (toInv.contains(k) && toInv[k].is_array()) for (json& s : toInv[k]) if (isToolStack(s)) s = nullptr;
  for (const char* k : KEYS) {
    if (!fromInv.contains(k) || !fromInv[k].is_array()) continue;
    const json& fv = fromInv[k];
    for (size_t i = 0; i < fv.size(); i++) {
      if (!isToolStack(fv[i])) continue;
      json& own = toInv[k];
      if (own.is_array() && i < own.size() && own[i].is_null()) { own[i] = fv[i]; continue; }
      bool put = false;
      for (const char* f : {"main", "ender"}) {
        if (put || !toInv.contains(f) || !toInv[f].is_array()) continue;
        for (json& s : toInv[f]) if (s.is_null()) { s = fv[i]; put = true; break; }
      }
      if (!put) { if (!toInv["main"].is_array()) toInv["main"] = json::array(); toInv["main"].push_back(fv[i]); DQ_WARN("traveller: no room for a multitool: put past the bags"); }
    }
  }
}

// a whole body record's parts the mask carries, copied from `from` onto the json record `to` (Player::save's form)
void copyParts(json& to, const json& from, TravelMask m) {
  if (!to.is_object()) to = json::object();
  if (!to.contains("inv") || !to["inv"].is_object()) to["inv"] = json::object();
  const json fi = from.value("inv", json::object());
  if (travelCarriesBag(m)) {
    for (const char* k : BAG_SLOTS) if (fi.contains(k)) to["inv"][k] = fi[k];
    if (fi.contains("selected")) to["inv"]["selected"] = fi["selected"];
  }
  if (travelCarriesGear(m)) {
    for (const char* k : GEAR_SLOTS) if (fi.contains(k)) to["inv"][k] = fi[k];
    if (!travelCarriesBag(m)) copyTools(to["inv"], fi);   // (the bags stay, but the multitools in them go: gear)
    for (const char* k : GEAR_KEYS) { if (from.contains(k)) to[k] = from[k]; else to.erase(k); }
    if (!to.contains("data") || !to["data"].is_object()) to["data"] = json::object();
    const json fd = from.value("data", json::object());
    for (const char* k : GEAR_DATA) { if (fd.is_object() && fd.contains(k)) to["data"][k] = fd[k]; else to["data"].erase(k); }
  }
}

void countIn(const json& j, const std::string& item, int& n, int depth = 0) {
  if (depth > 12) return;
  if (j.is_object()) {
    if (j.contains("id") && j["id"].is_string() && j["id"].get<std::string>() == item && j.contains("n") && j["n"].is_number()) n += j["n"].get<int>();
    for (auto& [k, v] : j.items()) if (v.is_structured()) countIn(v, item, n, depth + 1);
  } else if (j.is_array()) for (const json& v : j) countIn(v, item, n, depth + 1);
}

std::string newTripId() {
  std::random_device rd;
  return strFormat("%llx-%08x", (unsigned long long)unixMillis(), (unsigned)rd());
}

// written whole and synced to the disk before it takes the old one's place (a rename is all-or-nothing): the file is
// always one whole record, the old or the new
bool writeSynced(const fs::path& p, const std::string& text, bool sync = true) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  fs::path tmp = p; tmp += ".tmp";
  FILE* f = std::fopen(tmp.string().c_str(), "wb");
  if (!f) return false;
  const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size() && std::fflush(f) == 0;
#if !defined(_WIN32)
  if (ok && sync) ::fsync(fileno(f));
#else
  (void)sync;
#endif
  std::fclose(f);
  if (!ok) { fs::remove(tmp, ec); return false; }
  fs::rename(tmp, p, ec);
  if (ec) { fs::remove(p, ec); fs::rename(tmp, p, ec); }
  return !ec;
}

json readWhole(const fs::path& p) {
  auto s = readFile(p);
  if (!s) return json();
  try { json j = json::parse(*s); return j.is_object() && j.value("v", 0) >= 1 ? j : json(); } catch (...) { return json(); }
}

}  // namespace

// ---- masks ----
TravelMask travelMaskFrom(const std::string& s0) {
  std::string s; for (char c : s0) s += (char)std::tolower((unsigned char)c);
  if (s == "looks" || s == "look") return TravelMask::Looks;
  if (s == "gear" || s == "ships" || s == "gearandships") return TravelMask::Gear;
  if (s == "all" || s == "on" || s == "true" || s == "everything" || s == "1") return TravelMask::All;
  return TravelMask::Off;
}
TravelMask travelMaskOf(const json& rules) {
  if (!rules.is_object() || !rules.contains("travellers")) return TravelMask::Off;
  const json& r = rules["travellers"];
  if (r.is_boolean()) return r.get<bool>() ? TravelMask::All : TravelMask::Off;
  if (r.is_string()) return travelMaskFrom(r.get<std::string>());
  if (r.is_number()) return r.get<int>() != 0 ? TravelMask::All : TravelMask::Off;
  return TravelMask::Off;
}
const char* travelMaskName(TravelMask m) {
  switch (m) { case TravelMask::Looks: return "looks"; case TravelMask::Gear: return "gear"; case TravelMask::All: return "all"; default: return "off"; }
}

// ---- the character ----
json travellerBodyOf(const Player& p) {
  const json s = p.save();
  json b = json::object();
  b["skin"] = s.value("skin", std::string());
  copyParts(b, s, TravelMask::All);
  return b;
}

void travellerBodyTo(Player& p, const json& body, TravelMask m) {
  if (m == TravelMask::Off || m == TravelMask::Looks || !body.is_object()) return;
  json rec = p.save();
  copyParts(rec, body, m);
  // the parts put back on through the body's own loading (its slots' sizes and the older forms as ever), keeping what it
  // stands on (its place, realm, mode) as it was
  const vec3 pos = p.pos, vel = p.vel; const int realm = p.realm; const float yaw = p.yaw, pitch = p.pitch;
  const std::string name = p.name, skin = p.skin, mode = p.mode;
  p.load(rec);
  p.pos = pos; p.prevPos = pos; p.vel = vel; p.realm = realm; p.yaw = yaw; p.pitch = pitch; p.name = name; p.skin = skin; p.mode = mode;
}

void travellerBlank(json& rec, TravelMask m) {
  static const json blank = [] { Player p; return travellerBodyOf(p); }();
  copyParts(rec, blank, m);
}

std::string travellerSig(const json& t, TravelMask m) {
  json part = json::object();
  copyParts(part, t.value("body", json::object()), m);
  if (travelCarriesShip(m) && t.contains("ship") && t["ship"].is_object()) part["ship"] = t["ship"];
  return std::to_string(std::hash<std::string>()(part.dump()));
}

int travellerCount(const json& t, const std::string& item) {
  int n = 0;
  if (!t.is_object()) return 0;
  countIn(t.value("body", json()), item, n);
  if (t.contains("ship") && t["ship"].is_object()) {
    countIn(t["ship"].value("rec", json()), item, n);
    for (const ShipChunkRec& c : shipChunksFromJson(t["ship"].value("chunks", json()))) {
      Chunk ch(c.dim, c.cx, c.cz);
      if (!decodeChunk(ch, c.rec.data(), c.rec.size())) continue;
      for (auto& [k, e] : ch.blockEntities) countIn(e, item, n);
    }
  }
  return n;
}

// ---- the ship ----
json travellerShipRecOf(const json& shipRec) {
  json r = shipRec.is_object() ? shipRec : json::object();
  for (const char* k : SHIP_PLACE) r.erase(k);
  return r;
}
void travellerShipRecInto(json& homeRec, const json& carried) {
  if (!homeRec.is_object()) homeRec = json::object();
  json keep = json::object();
  for (const char* k : SHIP_PLACE) if (homeRec.contains(k)) keep[k] = homeRec[k];
  homeRec = carried.is_object() ? carried : json::object();
  for (const char* k : SHIP_PLACE) homeRec.erase(k);
  for (auto& [k, v] : keep.items()) homeRec[k] = v;
}

json shipChunksToJson(const std::vector<ShipChunkRec>& v) {
  json a = json::array();
  for (const ShipChunkRec& c : v) a.push_back({{"d", c.dim}, {"cx", c.cx}, {"cz", c.cz}, {"r", base64Encode(c.rec.data(), c.rec.size())}});
  return a;
}
std::vector<ShipChunkRec> shipChunksFromJson(const json& j) {
  std::vector<ShipChunkRec> v;
  if (!j.is_array()) return v;
  for (const json& e : j) {
    if (!e.is_object() || !e.contains("r") || !e["r"].is_string()) continue;
    ShipChunkRec c; c.dim = e.value("d", 0); c.cx = e.value("cx", 0); c.cz = e.value("cz", 0);
    c.rec = base64Decode(e["r"].get<std::string>());
    if (!c.rec.empty()) v.push_back(std::move(c));
  }
  return v;
}
std::vector<ivec3> shipZoneChunks(const ivec3& lo, const ivec3& hi) {
  std::vector<ivec3> out;
  constexpr int MARGIN = 16;   // (the keel's build zone reaches a little past the hull)
  for (int cz = (lo.z - MARGIN) >> 4; cz <= (hi.z + MARGIN) >> 4; cz++)
    for (int cx = (lo.x - MARGIN) >> 4; cx <= (hi.x + MARGIN) >> 4; cx++) out.push_back(ivec3(DIM_OVERWORLD, cx, cz));
  return out;
}

// ---- the file ----
fs::path travellerPath(const std::string& name) {
  std::string safe;
  for (char c : name) safe += (std::isalnum((unsigned char)c) || c == '-' || c == '_' || c == ' ') ? c : '_';
  if (safe.empty()) safe = "Player";
  return userSub("travellers") / (safe + ".json");
}

bool travellerWrite(const std::string& name, json& t, bool sync) {
  if (!t.is_object()) return false;
  t["v"] = TRAVELLER_VERSION; t["name"] = name;
  t["seq"] = t.value("seq", (i64)0) + 1; t["saved"] = unixMillis();
  const fs::path p = travellerPath(name);
  std::error_code ec;
  if (fs::exists(p, ec)) { fs::path bak = p; bak += ".bak"; fs::copy_file(p, bak, fs::copy_options::overwrite_existing, ec); }
  return writeSynced(p, t.dump(), sync);
}

json travellerRead(const std::string& name) {
  const fs::path p = travellerPath(name);
  json t = readWhole(p);
  if (t.is_null()) { fs::path bak = p; bak += ".bak"; t = readWhole(bak); if (!t.is_null()) DQ_WARN("traveller: %s's file is damaged: its last copy taken", name.c_str()); }
  return t;
}

// ---- home and trips ----
fs::path travellerHomeFor(const std::string& name) {
  const fs::path saves = userSub("saves");
  std::error_code ec;
  const json t = travellerRead(name);
  if (t.is_object() && t.value("home", std::string()).size()) {
    const fs::path h = saves / t["home"].get<std::string>();
    if (fs::exists(playerFile(h, name), ec)) return h;
  }
  fs::path best; i64 bestT = -1;
  for (auto& e : fs::directory_iterator(saves, ec)) {
    if (!e.is_directory() || !fs::exists(playerFile(e.path(), name), ec)) continue;
    auto j = readJson(levelFile(e.path()));
    if (!j) continue;
    const i64 lp = j->value("lastPlayed", (i64)0);
    if (lp > bestT) { bestT = lp; best = e.path(); }
  }
  return best;
}

json travellerFromHome(const fs::path& home, const std::string& name) {
  auto pj = readJson(playerFile(home, name));
  auto lj = readJson(levelFile(home));
  if (!pj || !lj || !pj->is_object()) return json();
  Player p; p.load(*pj); p.name = name;
  json t = {{"v", TRAVELLER_VERSION}, {"name", name}, {"home", home.filename().string()}, {"away", nullptr}, {"body", travellerBodyOf(p)}, {"ship", nullptr}};
  LevelInfo info; info.fromJson(*lj);
  const bool hasShip = info.rules.is_object() && info.rules.value("shipStart", false) && info.data.is_object() && info.data.contains("ship");
  if (hasShip) {
    json ship = json::object();
    ShipAssembly A;
    const std::string design = shipDesignOfInfo(info, home);
    ship["design"] = design;
    if (shipAssemblyOfInfo(info, home, A)) ship["assembly"] = shipAssemblyToJson(A);
    ship["seed"] = info.seed;
    ship["rec"] = travellerShipRecOf(info.data["ship"]);
    // the rooms' chunks that were changed (the rest are the design's own, made again wherever it goes)
    std::vector<ShipChunkRec> chunks;
    RegionStore rs(shipRealmDir(home));
    for (const ChunkKey& k : rs.listStored(DIM_OVERWORLD)) {
      if (std::abs(k.cx) > 6 || std::abs(k.cz) > 6) continue;   // (the ship and its build zone sit about the realm's middle)
      ShipChunkRec c; c.dim = k.dim; c.cx = k.cx; c.cz = k.cz;
      if (!rs.load(k, c.rec) || c.rec.empty()) continue;
      Chunk ch(c.dim, c.cx, c.cz);   // (a stored chunk of empty space is no part of the ship)
      if (!decodeChunk(ch, c.rec.data(), c.rec.size())) continue;
      ch.compact();
      bool any = !ch.blockEntities.empty();
      for (auto& sec : ch.secs) if (sec) { any = true; break; }
      if (any) chunks.push_back(std::move(c));
      if (chunks.size() >= 96) break;
    }
    ship["chunks"] = shipChunksToJson(chunks);
    t["ship"] = ship;
  }
  return t;
}

bool travellerAway(const fs::path& home, const std::string& name) {
  auto pj = readJson(playerFile(home, name));
  return pj && pj->is_object() && pj->contains("away") && (*pj)["away"].is_object();
}

bool travellerCheckOut(json& t, const fs::path& home, TravelMask m, const std::string& to) {
  if (!t.is_object() || m == TravelMask::Off) return false;
  const std::string name = t.value("name", std::string());
  auto pj = readJson(playerFile(home, name));
  if (!pj || !pj->is_object() || (pj->contains("away") && (*pj)["away"].is_object())) return false;
  const std::string trip = newTripId();
  const json mark = {{"trip", trip}, {"mask", travelMaskName(m)}, {"to", to}, {"since", unixMillis()}};
  // the traveller's note first: a crash after it and before the home's marks leaves a trip the check-in finds nothing to
  // take back for (the home's own copy is still whole and unmarked)
  t["home"] = home.filename().string();
  t["away"] = mark;
  if (!travellerWrite(name, t)) return false;
  (*pj)["away"] = mark;
  if (!writeJson(playerFile(home, name), *pj)) return false;
  if (travelCarriesShip(m) && t.contains("ship") && t["ship"].is_object()) {
    auto lj = readJson(levelFile(home));
    if (lj && lj->is_object()) {
      (*lj)["data"]["shipAway"] = {{"trip", trip}, {"by", name}};
      writeJson(levelFile(home), *lj);
    }
  }
  DQ_LOG("traveller: %s sets off for %s (%s), trip %s", name.c_str(), to.c_str(), travelMaskName(m), trip.c_str());
  return true;
}

bool travellerCheckIn(const std::string& name, std::string* log) {
  json t = travellerRead(name);
  if (!t.is_object() || !t.contains("away") || !t["away"].is_object()) return true;
  const std::string trip = t["away"].value("trip", std::string());
  const TravelMask m = travelMaskFrom(t["away"].value("mask", std::string("all")));
  const fs::path home = userSub("saves") / t.value("home", std::string());
  std::string said;
  // the player's record: the parts that went, put back; its away mark cleared (each part guarded by its own mark, so a
  // check-in cut short by a crash finishes the rest next time and never takes any part twice)
  if (auto pj = readJson(playerFile(home, name)); pj && pj->is_object()) {
    if (pj->contains("away") && (*pj)["away"].is_object() && (*pj)["away"].value("trip", std::string()) == trip) {
      copyParts(*pj, t.value("body", json::object()), m);
      pj->erase("away");
      if (!writeJson(playerFile(home, name), *pj)) return false;
      said += "body back; ";
    }
  }
  if (auto lj = readJson(levelFile(home)); lj && lj->is_object()) {
    json& d = (*lj)["data"];
    if (d.is_object() && d.contains("shipAway") && d["shipAway"].is_object() && d["shipAway"].value("trip", std::string()) == trip) {
      if (t.contains("ship") && t["ship"].is_object()) {
        // the rooms first (their chunks back in the ship's realm), then the record that says it's home
        RegionStore rs(shipRealmDir(home));
        int n = 0;
        for (const ShipChunkRec& c : shipChunksFromJson(t["ship"].value("chunks", json()))) { rs.store({c.dim, c.cx, c.cz}, c.rec); n++; }
        rs.flush();
        json& rec = d["ship"];
        travellerShipRecInto(rec, t["ship"].value("rec", json::object()));
        said += strFormat("ship back (%d chunks); ", n);
      }
      d.erase("shipAway");
      if (!writeJson(levelFile(home), *lj)) return false;
    }
  }
  t["away"] = nullptr;
  t["lastTrip"] = trip;
  if (!travellerWrite(name, t)) return false;
  DQ_LOG("traveller: %s is home (trip %s): %s", name.c_str(), trip.c_str(), said.c_str());
  if (log) *log = said;
  return true;
}

void travellerReturnHome(const fs::path& home) {
  std::error_code ec;
  for (auto& e : fs::directory_iterator(home / "players", ec)) {
    if (e.path().extension() != ".json") continue;
    const std::string name = e.path().stem().string();
    if (!travellerAway(home, name)) continue;
    const json t = travellerRead(name);
    if (t.is_object() && t.value("home", std::string()) == home.filename().string()) travellerCheckIn(name);
    else {   // (the traveller's file is gone: the home's own copy is all there is; taken as it stands)
      auto pj = readJson(playerFile(home, name));
      if (pj && pj->is_object()) { pj->erase("away"); writeJson(playerFile(home, name), *pj); }
      if (auto lj = readJson(levelFile(home)); lj && lj->is_object() && (*lj)["data"].is_object()) { (*lj)["data"].erase("shipAway"); writeJson(levelFile(home), *lj); }
      DQ_WARN("traveller: %s's file is missing; their home's own copy is used", name.c_str());
    }
  }
}

// ---- the host's side ----
json travellerSanitize(const json& t0, TravelMask m, std::string* why) {
  auto no = [&](const char* w) { if (why) *why = w; return json(); };
  if (!t0.is_object() || !t0.contains("body") || !t0["body"].is_object()) return no("no character in it");
  if (t0.dump().size() > (size_t)8 << 20) return no("too big");
  json t = json::object();
  t["v"] = TRAVELLER_VERSION; t["name"] = t0.value("name", std::string());
  json body = json::object();
  copyParts(body, t0["body"], m);
  // each stack: its count within a stack (lenient: an item this world doesn't know is kept as it is)
  if (body.contains("inv") && body["inv"].is_object())
    for (auto& [k, v] : body["inv"].items()) {
      if (!v.is_array()) continue;
      if (v.size() > 256) v.erase(v.begin() + 256, v.end());
      for (json& s : v) {
        if (!s.is_object()) { s = nullptr; continue; }
        ItemStack st = ItemStack::fromJson(s);
        if (st.empty()) { s = nullptr; continue; }
        st.n = clampv(st.n, 1, std::max(1, st.maxStack()));
        s = st.toJson();
      }
    }
  t["body"] = body;
  t["ship"] = nullptr;
  if (travelCarriesShip(m) && t0.contains("ship") && t0["ship"].is_object()) {
    json ship = t0["ship"];
    std::vector<ShipChunkRec> keep;
    for (ShipChunkRec& c : shipChunksFromJson(ship.value("chunks", json()))) {
      if (c.dim != DIM_OVERWORLD || std::abs(c.cx) > 16 || std::abs(c.cz) > 16 || keep.size() >= 96) continue;   // (the ship's realm: its rooms about the middle)
      Chunk ch(c.dim, c.cx, c.cz);
      if (decodeChunk(ch, c.rec.data(), c.rec.size())) keep.push_back(std::move(c));
    }
    ship["chunks"] = shipChunksToJson(keep);
    ShipAssembly A;
    if (!ship.contains("assembly") || !shipAssemblyFromJson(ship["assembly"], A)) ship.erase("assembly");
    t["ship"] = ship;
  }
  return t;
}

} // namespace dq
