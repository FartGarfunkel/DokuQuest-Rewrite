// sim/shipcomp.cpp — see shipcomp.h
#include "sim/shipcomp.h"
#include "sim/redstone.h"
#include "sim/shipcomp_cpu.h"
#include "sim/shipcomp_font.h"
#include "sim/ship_damage.h"
#include "sim/ship.h"
#include "sim/rooms.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/gameplay.h"
#include "sim/blockfx.h"
#include "gen/ship_realm.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include <map>
#include <set>

namespace dq {

const char* SHIPCOMP_HELLO =
  "; A ship computer. Edit this and press Run.\n"
  "; Device 0 is the monitor, 1 the keyboard, 2 the clock, 3 the ship bus.\n"
  "        SET A, 0              ; the monitor: show the screen at 0x8000\n"
  "        SET B, 0x8000\n"
  "        HWI 0\n"
  "        SET I, hello          ; write the greeting\n"
  "        SET J, 0x8000\n"
  ":write  IFE [I], 0\n"
  "        SET PC, fuel\n"
  "        SET A, [I]\n"
  "        BOR A, 0xa000         ; light green letters\n"
  "        SET [J], A\n"
  "        ADD I, 1\n"
  "        ADD J, 1\n"
  "        SET PC, write\n"
  ":fuel   SET A, 1              ; the ship bus: read channel 3, the fuel\n"
  "        SET B, 3\n"
  "        HWI 3\n"
  "        SET X, C              ; show it as two digits on the second line\n"
  "        DIV X, 10\n"
  "        ADD X, 0x30\n"
  "        BOR X, 0xe000\n"
  "        SET [0x8020], X\n"
  "        MOD C, 10\n"
  "        ADD C, 0x30\n"
  "        BOR C, 0xe000\n"
  "        SET [0x8021], C\n"
  "        SET PC, fuel          ; and keep it up to date\n"
  ":hello  DAT \"Hello, crew. Fuel cells:\", 0\n";

namespace {

// the defaults: our own font, and sixteen colours
const u16 PALETTE[16] = {0x000, 0x00a, 0x0a0, 0x0aa, 0xa00, 0xa0a, 0xa50, 0xaaa, 0x555, 0x55f, 0x5f5, 0x5ff, 0xf55, 0xf5f, 0xff5, 0xfff};
constexpr u32 MAKER = 0x444f4b55;   // ("DOKU")

struct Machine;
struct MonitorDev : ShipDevice {
  u16 screen = 0, font = 0, pal = 0, border = 0;
  MonitorDev() { id = 0x53435231; version = 1; maker = MAKER; }
  int interrupt(ShipCpu& c) override {
    const u16 B = c.r[ShipCpu::B];
    switch (c.r[ShipCpu::A]) {
      case 0: screen = B; return 0;
      case 1: font = B; return 0;
      case 2: pal = B; return 0;
      case 3: border = B & 15; return 0;
      case 4: for (int i = 0; i < 256; i++) c.mem[(u16)(B + i)] = SHIPCOMP_FONT[i]; return 256;
      case 5: for (int i = 0; i < 16; i++) c.mem[(u16)(B + i)] = PALETTE[i]; return 16;
    }
    return 0;
  }
};
struct KeyboardDev : ShipDevice {
  std::deque<u16> buf; std::set<u16> held; u16 msg = 0;
  KeyboardDev() { id = 0x4b425231; version = 1; maker = MAKER; }
  int interrupt(ShipCpu& c) override {
    switch (c.r[ShipCpu::A]) {
      case 0: buf.clear(); break;
      case 1: c.r[ShipCpu::C] = buf.empty() ? 0 : buf.front(); if (!buf.empty()) buf.pop_front(); break;
      case 2: c.r[ShipCpu::C] = held.count(c.r[ShipCpu::B]) ? 1 : 0; break;
      case 3: msg = c.r[ShipCpu::B]; break;
    }
    return 0;
  }
  void key(ShipCpu& c, u16 k, bool down) {
    if (down) { held.insert(k); if (buf.size() < 16) buf.push_back(k); } else held.erase(k);
    if (msg) c.interrupt(msg);
  }
};
struct ClockDev : ShipDevice {
  u16 rate = 0, msg = 0, ticks = 0; double acc = 0;
  ClockDev() { id = 0x434c4b31; version = 1; maker = MAKER; }
  int interrupt(ShipCpu& c) override {
    switch (c.r[ShipCpu::A]) {
      case 0: rate = c.r[ShipCpu::B]; ticks = 0; acc = 0; break;
      case 1: c.r[ShipCpu::C] = ticks; break;
      case 2: msg = c.r[ShipCpu::B]; break;
    }
    return 0;
  }
  void tick(ShipCpu& c, double dt) override {
    if (!rate) return;
    acc += dt;
    const double every = rate / 60.0;
    while (acc >= every) { acc -= every; ticks++; if (msg) c.interrupt(msg); }
  }
};
struct BusDev : ShipDevice {
  Level* lv = nullptr; int realm = 0; ivec3 pos{0};
  BusDev() { id = 0x53484950; version = 1; maker = MAKER; }
  int interrupt(ShipCpu& c) override {
    switch (c.r[ShipCpu::A]) {
      case 0: c.r[ShipCpu::C] = 34; break;
      case 1: c.r[ShipCpu::C] = read(c.r[ShipCpu::B]); break;
      case 2: write(c.r[ShipCpu::B], c.r[ShipCpu::C]); break;
    }
    return 2;
  }
  json& rec() { return lv->info.data["ship"]; }
  const ShipLayout& lay() { return shipLayout(shipDesignOf(*lv)); }
  bool doorOpen(ivec3 d) { World& w = lv->world(REALM_SHIP); const int b = dimBase(DIM_OVERWORLD); return (w.getMeta(d.x, b + d.y, d.z) & 4) != 0; }
  ivec3 door(int k, bool outer) {
    const auto& A = lay().airlocks;
    if (k < 0 || k >= (int)A.size()) return ivec3(0, -1000, 0);
    ivec3 a = A[k];
    if (outer) { World& w = lv->world(REALM_SHIP); const int b = dimBase(DIM_OVERWORLD); const int dir = reg().block(w.getBlock(a.x - 2, b + a.y, a.z)).has("door") ? -1 : 1; a.x += 2 * dir; }
    return a;
  }
  u16 read(u16 ch) {
    if (!lv) return 0;
    const json& r = rec().is_object() ? rec() : json::object();
    switch (ch) {
      case 0: return r.value("power", false) ? 1 : 0;
      case 1: return (u16)r.value("level", 0);
      case 2: return inSealedRoom(lv->world(realm), pos + ivec3(0, 1, 0)) ? 1 : 0;
      case 3: return (u16)shipFuel(*lv);
      case 4: { const std::string o = shipOrbitKey(*lv); if (o == "home") return 0; u16 i = 1; for (auto& b : bodyCards()) { if (b.key == o) return i; i++; }
                if (const BodyCard* f = bodyCard(o); f && f->realm >= REALM_FAR0) return (u16)(64 + f->realm - REALM_FAR0); return 0; }   // (a far world: 64 on)
      case 5: return shipInTransit(*lv) ? 1 : 0;
      case 6: return (u16)((int)(lv->info.time / DAY_LEN * 24 + 6) % 24);
      case 7: { u16 n = 0; for (auto& e : lv->entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP) n++; return n; }
      case 8: { if (shipTechDamaged(*lv, "shield")) return 1; if (shipTechDamaged(*lv, "pulse")) return 2; return shipDamagedTech(*lv).empty() ? 0 : 3; }   // (a damaged part, sim/ship_damage.h: 1 the shields, 2 the pulse drive, 3 another)   // (a fault in flight)
      case 9: return (u16)shipKeel(*lv);
      case 32: return r.value("lampsOff", false) ? 0 : 1;
    }
    if (ch >= 16 && ch < 32 && realm == REALM_SHIP) { const ivec3 d = door((ch - 16) / 2, (ch - 16) % 2); return d.y > -1000 && doorOpen(d) ? 1 : 0; }
    return 0;
  }
  void write(u16 ch, u16 v) {
    if (!lv || realm != REALM_SHIP) return;   // (the ship's own systems answer only aboard)
    World& w = lv->world(REALM_SHIP); const int b = dimBase(DIM_OVERWORLD);
    if (ch >= 16 && ch < 32) {
      const ivec3 d = door((ch - 16) / 2, (ch - 16) % 2);
      if (d.y > -1000 && doorOpen(d) != (v != 0)) { setDoorOpen(w, d.x, b + d.y, d.z, v != 0); sfxAt(*lv, rs::doorSound(reg().block(w.getBlock(d.x, b + d.y, d.z)), v != 0), vec3(d.x + 0.5f, b + d.y + 1.f, d.z + 0.5f)); }
    } else if (ch == 32) {
      if (!rec().value("power", false)) return;
      const bool on = v != 0;
      if (rec().value("lampsOff", false) == !on) return;
      rec()["lampsOff"] = !on;
      const ShipLayout& L = lay();
      const BlockId lit = reg().blockId(L.litLamp) ? reg().blockId(L.litLamp) : reg().blockId("sea_lantern");
      const BlockId dark = reg().blockId(L.darkLamp) ? reg().blockId(L.darkLamp) : reg().blockId("redstone_lamp");
      const int nLit = rec().value("level", 0) >= 1 ? (int)L.lamps.size() : L.mainLamps;
      for (int i = 0; i < nLit && i < (int)L.lamps.size(); i++) w.setBlock(L.lamps[i].x, b + L.lamps[i].y, L.lamps[i].z, on ? lit : dark);
    } else if (ch == 33 && v) {
      for (auto& e : lv->entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP) { sfxAt(*lv, "alarm", e->pos, 20); }
    }
  }
};

// the redstone port (device 4): a Redstone Port block touching the computer, the bridge to everything redstone. A=0: C the
// signal coming into the port (0-15); A=1: the port gives out B (0-15) on every side; A=2: C what it gives out; A=3: C 1
// if a port touches the computer
struct RedstoneDev : ShipDevice {
  Level* lv = nullptr; int realm = 0; ivec3 pos{0};
  RedstoneDev() { id = 0x52454453; version = 1; maker = MAKER; }
  bool port(ivec3& at) {
    if (!lv) return false;
    static const ivec3 N[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    World& w = lv->world(realm);
    for (const ivec3& n : N) { const ivec3 c = pos + n; if (reg().block(w.getBlock(c.x, c.y, c.z)).has("redstonePort")) { at = c; return true; } }
    return false;
  }
  int interrupt(ShipCpu& c) override {
    ivec3 at; const bool has = port(at);
    switch (c.r[ShipCpu::A]) {
      case 0: { u16 v = 0; if (has) if (Redstone* rs = redstoneOf(*lv, realm)) v = (u16)std::clamp(rs->powerAt(at.x, at.y, at.z), 0, 15); c.r[ShipCpu::C] = v; break; }
      case 1: if (has) {
                World& w = lv->world(realm);
                const u8 want = (u8)std::min<u16>(15, c.r[ShipCpu::B]);
                if ((w.getMeta(at.x, at.y, at.z) & 15) != want) w.setBlock(at.x, at.y, at.z, w.getBlock(at.x, at.y, at.z), want);
              }
              break;
      case 2: c.r[ShipCpu::C] = has ? (u16)(lv->world(realm).getMeta(at.x, at.y, at.z) & 15) : 0; break;
      case 3: c.r[ShipCpu::C] = has ? 1 : 0; break;
    }
    return 2;
  }
};

struct Machine {
  int realm = 0; ivec3 pos{0};
  ShipCpu cpu;
  MonitorDev* mon = nullptr; KeyboardDev* kb = nullptr; ClockDev* clk = nullptr; BusDev* bus = nullptr; RedstoneDev* rs = nullptr;
  bool running = false;
  std::vector<ShipAsmError> errors;
  double syncT = 0, linkT = 0;
  bool hasMonitor = false; ivec3 monitorPos{0};
  std::string lastScreen;
  Machine() {
    mon = new MonitorDev; kb = new KeyboardDev; clk = new ClockDev; bus = new BusDev; rs = new RedstoneDev;
    cpu.devices.emplace_back(mon); cpu.devices.emplace_back(kb); cpu.devices.emplace_back(clk); cpu.devices.emplace_back(bus); cpu.devices.emplace_back(rs);
  }
};
using Key = std::tuple<int, int, int, int>;
using Machines = std::map<Key, std::unique_ptr<Machine>>;
Machines& machines(Level& lv) { return levelSlot<Machines>(lv, "shipComputers"); }
Key keyOf(int realm, ivec3 p) { return {realm, p.x, p.y, p.z}; }

bool isComputer(Level& lv, int realm, ivec3 p) { return reg().block(lv.world(realm).getBlock(p.x, p.y, p.z)).has("computer"); }

Machine* machineAt(Level& lv, int realm, ivec3 p, bool make) {
  auto& M = machines(lv);
  auto it = M.find(keyOf(realm, p));
  if (it != M.end()) return it->second.get();
  if (!make || !isComputer(lv, realm, p)) return nullptr;
  auto m = std::make_unique<Machine>(); m->realm = realm; m->pos = p;
  m->bus->lv = &lv; m->bus->realm = realm; m->bus->pos = p;
  m->rs->lv = &lv; m->rs->realm = realm; m->rs->pos = p;
  Machine* raw = m.get();
  M[keyOf(realm, p)] = std::move(m);
  return raw;
}

bool boot(Level& lv, Machine& m, const std::string& src) {
  const ShipAsm a = shipAssemble(src);
  m.errors = a.errors;
  if (!a.ok()) return false;
  m.cpu.reset();
  std::fill(m.cpu.mem.begin(), m.cpu.mem.end(), 0);
  for (size_t i = 0; i < a.words.size() && i < m.cpu.mem.size(); i++) m.cpu.mem[i] = a.words[i];
  m.mon->screen = m.mon->font = m.mon->pal = m.mon->border = 0;
  m.kb->buf.clear(); m.kb->held.clear(); m.kb->msg = 0;
  m.clk->rate = m.clk->msg = m.clk->ticks = 0;
  m.running = true; m.lastScreen.clear(); m.linkT = 0;
  (void)lv;
  return true;
}

// the monitor's picture into its block (the render layer and the other players read it there)
void syncMonitor(Level& lv, Machine& m) {
  World& w = lv.world(m.realm);
  if (!m.hasMonitor) return;
  const ivec3 mp = m.monitorPos;
  if (!reg().block(w.getBlock(mp.x, mp.y, mp.z)).has("monitor")) { m.hasMonitor = false; return; }
  json e = {{"type", "monitor"}, {"on", m.running && !m.cpu.onFire && m.mon->screen != 0}, {"border", m.mon->border}};
  if (m.running && m.mon->screen) {
    json scr = json::array(); for (int i = 0; i < 384; i++) scr.push_back(m.cpu.mem[(u16)(m.mon->screen + i)]);
    e["scr"] = std::move(scr);
    if (m.mon->font) { json f = json::array(); for (int i = 0; i < 256; i++) f.push_back(m.cpu.mem[(u16)(m.mon->font + i)]); e["font"] = std::move(f); }
    if (m.mon->pal) { json pl = json::array(); for (int i = 0; i < 16; i++) pl.push_back(m.cpu.mem[(u16)(m.mon->pal + i)]); e["pal"] = std::move(pl); }
  }
  if (m.cpu.onFire) e["burnt"] = true;
  std::string d = e.dump();
  if (d == m.lastScreen) return;
  m.lastScreen = std::move(d);
  w.setBlockEntity(mp.x, mp.y, mp.z, e);
}

// the nearest block with this property within 8 of p (a cube; the nearest first)
bool nearestWith(World& w, ivec3 p, const char* prop, ivec3& out) {
  float best = 1e9f; bool found = false;
  for (int dy = -8; dy <= 8; dy++) for (int dz = -8; dz <= 8; dz++) for (int dx = -8; dx <= 8; dx++) {
    const ivec3 q = p + ivec3(dx, dy, dz);
    if (!reg().block(w.getBlock(q.x, q.y, q.z)).has(prop)) continue;
    const float d = (float)(dx * dx + dy * dy + dz * dz);
    if (d < best) { best = d; out = q; found = true; }
  }
  return found;
}

struct ShipComputers : LevelSystem {
  const char* name() const override { return "shipComputers"; }
  double scanT = 0;
  void tick(Level& lv, double dt) override {
    if (lv.isRemote()) return;
    auto& M = machines(lv);
    // computers left running in the saved world: switched on again as their land comes in
    if ((scanT -= dt) <= 0) {
      scanT = 2;
      for (auto& [r, wp] : lv.allRealms()) for (auto& [k, c] : wp->chunks()) for (auto& [i, e] : c->blockEntities) {
        if (!e.is_object() || e.value("type", "") != "computer" || !e.value("run", false)) continue;
        const ivec3 p(k.cx * 16 + (i & 15), c->baseY() + (i >> 8), k.cz * 16 + ((i >> 4) & 15));
        if (M.count(keyOf(r, p))) continue;
        if (Machine* m = machineAt(lv, r, p, true)) boot(lv, *m, e.value("src", std::string()));
      }
    }
    for (auto it = M.begin(); it != M.end();) {
      Machine& m = *it->second;
      if (!isComputer(lv, m.realm, m.pos)) { if (m.hasMonitor) { m.running = false; syncMonitor(lv, m); } it = M.erase(it); continue; }
      if ((m.linkT -= dt) <= 0) { m.linkT = 2; m.hasMonitor = nearestWith(lv.world(m.realm), m.pos, "monitor", m.monitorPos); }
      if (m.running && !m.cpu.onFire) {
        const int budget = std::min(20000, (int)(100000 * dt));
        for (auto& d : m.cpu.devices) d->tick(m.cpu, dt);
        m.cpu.run(budget);
      }
      if ((m.syncT -= dt) <= 0) { m.syncT = 0.1; syncMonitor(lv, m); }
      ++it;
    }
  }
};

}  // namespace

CompState compState(Level& lv, int realm, ivec3 pos) {
  CompState s;
  const json* e = lv.world(realm).blockEntity(pos.x, pos.y, pos.z);
  if (!isComputer(lv, realm, pos)) return s;
  s.found = true;
  s.src = e && e->is_object() && e->contains("src") ? (*e)["src"].get<std::string>() : std::string(SHIPCOMP_HELLO);
  if (Machine* m = machineAt(lv, realm, pos, false)) {
    s.running = m->running; s.burnt = m->cpu.onFire; s.errors = m->errors;
    for (int i = 0; i < 8; i++) s.regs[i] = m->cpu.r[i];
    s.pc = m->cpu.pc; s.sp = m->cpu.sp; s.ex = m->cpu.ex; s.cycles = m->cpu.cycles;
  }
  return s;
}

void compSave(Level& lv, int realm, ivec3 pos, const std::string& src) {
  if (!isComputer(lv, realm, pos)) return;
  World& w = lv.world(realm);
  json* e = w.blockEntity(pos.x, pos.y, pos.z, true);
  if (!e) return;
  if (!e->is_object()) *e = json::object();
  (*e)["type"] = "computer"; (*e)["src"] = src;
  w.blockEntityChanged(pos.x, pos.y, pos.z);   // (saved, and sent to guests)
}

bool compRun(Level& lv, int realm, ivec3 pos, const std::string& src, std::vector<ShipAsmError>& errors) {
  compSave(lv, realm, pos, src);
  Machine* m = machineAt(lv, realm, pos, true);
  if (!m) return false;
  const bool ok = boot(lv, *m, src);
  errors = m->errors;
  if (ok) if (json* e = lv.world(realm).blockEntity(pos.x, pos.y, pos.z, true); e && e->is_object()) { (*e)["run"] = true; lv.world(realm).blockEntityChanged(pos.x, pos.y, pos.z); }
  return ok;
}

void compStop(Level& lv, int realm, ivec3 pos) {
  if (Machine* m = machineAt(lv, realm, pos, false)) { m->running = false; syncMonitor(lv, *m); }
  if (json* e = lv.world(realm).blockEntity(pos.x, pos.y, pos.z); e && e->is_object()) { (*e)["run"] = false; lv.world(realm).blockEntityChanged(pos.x, pos.y, pos.z); }
}

void contentAction(Level& lv, Player& p, const std::string& kind, const json& args);   // sim/content.h (it and gameplay.h don't mix)

// ---- a player's hand on a computer: done here on the host, or sent to it from a guest's game (sim/content.cpp "comp") ----
void compAct(Level& lv, Player& p, const json& a) {
  if (!a.is_object() || !a.contains("x") || !a.contains("y") || !a.contains("z") || !a["x"].is_number_integer() || !a["y"].is_number_integer() || !a["z"].is_number_integer()) return;
  const ivec3 pos(a["x"].get<int>(), a["y"].get<int>(), a["z"].get<int>());
  const std::string op = a.value("op", std::string());
  if (!isComputer(lv, p.realm, pos) || glm::distance(vec3(pos) + vec3(0.5f), p.pos) > 12) return;   // (at a computer, near it)
  if (op == "save" || op == "run") {
    if (!a.contains("src") || !a["src"].is_string() || a["src"].get<std::string>().size() > 65536) return;
    const std::string src = a["src"].get<std::string>();
    if (op == "save") { compSave(lv, p.realm, pos, src); return; }
    std::vector<ShipAsmError> errs;
    if (!compRun(lv, p.realm, pos, src, errs) && lv.fx)
      lv.fx->message(p.id, errs.empty() ? std::string("It wouldn't start") : "It wouldn't assemble: line " + std::to_string(errs[0].line) + ": " + errs[0].what, "warn");
  } else if (op == "stop") compStop(lv, p.realm, pos);
  else if (op == "key" && a.contains("key") && a["key"].is_number_integer()) {
    const u16 k = (u16)std::clamp(a["key"].get<int>(), 0, 0xffff);
    compKey(lv, p.realm, pos, k, true); compKey(lv, p.realm, pos, k, false);
  }
}
void compActOrSend(Level& lv, Player& p, const json& a) {
  if (lv.isRemote()) contentAction(lv, p, "comp", a);
  else compAct(lv, p, a);
}

void compKey(Level& lv, int realm, ivec3 pos, u16 key, bool down) {
  if (Machine* m = machineAt(lv, realm, pos, false); m && m->running) m->kb->key(m->cpu, key, down);
}

bool compNear(Level& lv, int realm, ivec3 pos, ivec3& computer) { return nearestWith(lv.world(realm), pos, "computer", computer); }

void registerShipComputers() {
  registerLevelSystem([](Level&) -> std::shared_ptr<LevelSystem> { return std::make_shared<ShipComputers>(); });
}

} // namespace dq
