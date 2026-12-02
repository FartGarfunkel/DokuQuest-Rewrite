// tools/test_ship.cpp — the ship designs (gen/ship_designs.cpp): each one built with every system where its layout says
// (the pad, the breaker, the status board, the lamps and emergency lights, a burnt-out panel for every repair), the cabin
// reachable on foot from where you come aboard (every panel, the breaker and the pad within reach of a cell you can stand
// in), the hull airtight (the air inside never finds open space), and the world's choice of design steady for its seed and
// spread over all of them. The way aboard: an airlock, or a big doorway with an air curtain across it (walked through, the
// air kept in). No GL, no world: the designs as built.
#include "gen/ship_realm.h"
#include "core/init.h"
#include "core/registry.h"
#include "sim/crafting.h"
#include <cstdio>
#include <deque>
#include <set>
#include <string>
#include <tuple>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-ship";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  auto readRepairs = [&] {
    std::vector<std::string> keys;
    if (auto rj = readJson(dataDir() / "space" / "repairs.json")) for (const json& r : (*rj)["repairs"]) keys.push_back(r.value("key", std::string()));
    return keys;
  };
  const auto repairKeys = readRepairs();
  check(repairKeys.size() == 8, "eight repairs in data/space/repairs.json");
  const int D = SHIP_DECK_Y;
  for (const std::string& k : shipDesigns()) {
    printf("[%s]\n", k.c_str());
    const ShipLayout& L = shipLayout(k);
    const ShipBuilt& B = shipBuilt(k);
    check(L.key == k && !L.name.empty() && !L.blurb.empty(), k + ": named, with a line about it");
    auto id = [&](int x, int y, int z) -> BlockId { auto it = B.cells.find({x, y, z}); return it == B.cells.end() ? 0 : it->second.id; };
    auto is = [&](ivec3 p, const char* key) { return R.block(id(p.x, p.y, p.z)).key == key; };
    auto has = [&](ivec3 p, const char* prop) { return R.block(id(p.x, p.y, p.z)).has(prop); };
    check(is(L.pad, "teleporter_pad"), k + ": the teleporter pad where its layout says");
    check(has(L.breaker, "breakerPanel"), k + ": the breaker panel where its layout says");
    check(has(L.fabricator, "fabricator"), k + ": the fabricator where its layout says");
    {   // (the computer links the nearest monitor: sim/shipcomp.cpp; one within a few blocks of it)
      bool mon = false;
      for (int dz = -3; dz <= 3; dz++) for (int dx = -3; dx <= 3; dx++) mon |= has(L.computer + ivec3(dx, 0, dz), "monitor");
      check(has(L.computer, "computer") && mon, k + ": the bridge's computer and its monitor");
    }
    check(B.entities.count({L.status.x, L.status.y, L.status.z}) && B.entities.at({L.status.x, L.status.y, L.status.z}).value("type", "") == "sign", k + ": the status board is a sign");
    check(L.lamps.size() >= 3 && L.mainLamps >= 1 && L.mainLamps < (int)L.lamps.size(), k + ": lamps for the breaker and more for the couplings");
    bool lampsOk = R.blockId(L.darkLamp) && R.block(R.blockId(L.darkLamp)).num("light") == 0; for (auto& l : L.lamps) lampsOk &= is(l, L.darkLamp.c_str());
    check(lampsOk, k + ": every lamp dark to begin with (" + L.darkLamp + ")");
    bool emOk = !L.emergency.empty() && R.blockId(L.emergencyLamp) && R.block(R.blockId(L.emergencyLamp)).num("light") > 0;
    for (auto& e : L.emergency) emOk &= is(e, L.emergencyLamp.c_str());
    check(emOk, k + ": the emergency lights on the deck, lit (" + L.emergencyLamp + ")");
    check(L.emergencyOff.empty() || (R.blockId(L.emergencyOff) && R.block(R.blockId(L.emergencyOff)).num("light") == 0), k + ": an emergency light out is dark");
    bool faultsOk = true; std::string miss;
    for (auto& rk : repairKeys) { auto it = L.faults.find(rk); if (it == L.faults.end() || !has(it->second, "shipFault")) { faultsOk = false; miss += " " + rk; } }
    check(faultsOk, k + ": a burnt-out panel for every repair" + miss);
    std::set<std::tuple<int, int, int>> spots; for (auto& [rk, p] : L.faults) spots.insert({p.x, p.y, p.z});
    check(spots.size() == L.faults.size(), k + ": no two panels in one place");
    check(R.block(R.blockId(L.litLamp)).key == L.litLamp && R.blockId(L.hullBlock), k + ": its lit lamp and hull plate are real blocks");
    // on foot from where you come aboard: cells you can stand in (two of air or passable over something solid)
    auto passable = [&](int x, int y, int z) { const BlockId b = id(x, y, z); return b == 0 || !R.tSolid[b]; };
    auto doorAt = [&](int x, int y, int z) { const BlockId b = id(x, y, z); return b && R.block(b).key.find("door") != std::string::npos; };
    // (inside the hull: the walk doesn't go out through the airlock's doors, so every panel must be reachable in the air)
    auto standable = [&](int x, int z) { return passable(x, D, z) && passable(x, D + 1, z) && id(x, D - 1, z) != 0 && !doorAt(x, D, z) && !doorAt(x, D + 1, z); };
    const vec3 st = L.stand();
    const int sx = (int)std::floor(st.x), sz = (int)std::floor(st.z);
    check(standable(sx, sz), k + ": room to stand where you come aboard");
    std::set<std::pair<int, int>> reach; std::deque<std::pair<int, int>> q; q.push_back({sx, sz}); reach.insert({sx, sz});
    while (!q.empty()) {
      auto [x, z] = q.front(); q.pop_front();
      for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
        const std::pair<int, int> n{x + dx, z + dz};
        if (reach.count(n) || !standable(n.first, n.second) || std::abs(n.first) > 40 || std::abs(n.second) > 40) continue;
        reach.insert(n); q.push_back(n);
      }
    }
    auto within = [&](ivec3 p, float r) {   // a cell you stand in from which your eyes are this near its middle, nothing solid between
      const vec3 tc = vec3(p) + vec3(0.5f);
      for (auto& [x, z] : reach) {
        const vec3 eye(x + 0.5f, D + 1.62f, z + 0.5f);
        const float dist = glm::distance(eye, tc);
        if (dist > r) continue;
        bool los = true;
        for (float k = 0.1f; k < dist - 0.6f && los; k += 0.1f) { const ivec3 c = ivec3(glm::floor(eye + (tc - eye) * (k / dist))); if (c != p && !passable(c.x, c.y, c.z)) los = false; }
        if (los) return true;
      }
      return false;
    };
    bool reachOk = true; std::string far;
    for (auto& [rk, p] : L.faults) if (!within(p, 4.5f)) { reachOk = false; far += " " + rk; }
    check(reachOk, k + ": every panel within reach on foot, in plain sight" + far);
    check(within(L.breaker, 4.5f) && within(L.pad, 3.f) && within(L.status, 4.5f) && within(L.fabricator, 4.5f), k + ": the breaker, the pad, the status board and the fabricator within reach");
    check(reach.size() >= 40, k + ": room to walk about (" + std::to_string(reach.size()) + " cells)");
    // airtight: the air from where you stand never gets out past the hull's bounds (doors: shut unless opened here)
    std::set<std::tuple<int, int, int>> opened;
    auto meta = [&](int x, int y, int z) -> int { auto it = B.cells.find({x, y, z}); return it == B.cells.end() ? 0 : it->second.meta; };
    auto isDoor = [&](int x, int y, int z) { return R.block(id(x, y, z)).has("door"); };
    auto seals = [&](int x, int y, int z) {
      const BlockId b = id(x, y, z);
      if (b == 0) return false;
      if (isDoor(x, y, z)) { const int lower = (meta(x, y, z) & 16) ? y - 1 : y; return !opened.count({x, lower, z}) && !(meta(x, lower, z) & 4); }
      if (opened.count({x, y, z})) return false;   // (a doorway's curtain taken away)
      return R.tSolid[b] || R.block(b).key.find("glass_pane") != std::string::npos || R.block(b).has("sealsAir");   // (a pane: sealed in its frame; an air curtain)
    };
    auto airFrom = [&](int sx2, int sy2, int sz2, int& cells) {   // true: sealed
      std::set<std::tuple<int, int, int>> air; std::deque<std::tuple<int, int, int>> aq; aq.push_back({sx2, sy2, sz2}); air.insert({sx2, sy2, sz2});
      while (!aq.empty()) {
        auto [x, y, z] = aq.front(); aq.pop_front();
        for (auto [dx, dy, dz] : {std::tuple{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}) {
          const int nx = x + dx, ny = y + dy, nz = z + dz;
          if (air.count({nx, ny, nz}) || seals(nx, ny, nz)) continue;
          if (nx < L.lo.x || nx > L.hi.x || ny < L.lo.y || ny > L.hi.y || nz < L.lo.z || nz > L.hi.z) { cells = (int)air.size(); return false; }
          air.insert({nx, ny, nz}); aq.push_back({nx, ny, nz});
        }
      }
      cells = (int)air.size(); return true;
    };
    int cells = 0;
    check(airFrom(sx, D + 1, sz, cells), k + ": the hull airtight, the airlocks shut (" + std::to_string(cells) + " cells of air)");
    check(!L.airlocks.empty() || !L.doorways.empty(), k + ": an airlock, or a doorway with an air curtain");
    if (!L.doorways.empty()) {   // a big doorway: curtains you walk through, the air kept in; taken away, the air goes
      bool curtains = true; std::set<int> across, up;
      for (const ivec3& c : L.doorways) {
        curtains &= R.block(id(c.x, c.y, c.z)).has("sealsAir") && passable(c.x, c.y, c.z);
        across.insert(c.x * 1000 + c.z); up.insert(c.y);
      }
      check(curtains, k + ": its doorway an air curtain you walk through");
      check(across.size() >= 3 && up.size() >= 3, k + ": the doorway big (" + std::to_string(across.size()) + " across, " + std::to_string(up.size()) + " high)");
      for (const ivec3& c : L.doorways) opened.insert({c.x, c.y, c.z});
      check(!airFrom(sx, D + 1, sz, cells), k + ": the curtains down, the cabin's air is out");
      opened.clear();
      bool walk = false; for (const ivec3& c : L.doorways) walk |= reach.count({c.x, c.z}) > 0 && c.y == D;
      check(walk, k + ": the doorway walked into from where you come aboard");
    }
    for (const ivec3& a : L.airlocks) {
      const int dir = isDoor(a.x - 2, a.y, a.z) ? -1 : 1;
      const bool doors = isDoor(a.x, a.y, a.z) && isDoor(a.x, a.y + 1, a.z) && (meta(a.x, a.y + 1, a.z) & 16) && isDoor(a.x + 2 * dir, a.y, a.z) && id(a.x + dir, a.y, a.z) == 0 && id(a.x + dir, a.y + 1, a.z) == 0;
      check(doors, k + ": the airlock's two doors, its chamber between them");
      opened = {{a.x + 2 * dir, a.y, a.z}};
      check(airFrom(sx, D + 1, sz, cells), k + ": the outer door open, the inner shut: the cabin keeps its air");
      int c2 = 0; check(!airFrom(a.x + dir, a.y, a.z, c2), k + ": ... and the chamber is open space");
      opened = {{a.x + 2 * dir, a.y, a.z}, {a.x, a.y, a.z}};
      check(!airFrom(sx, D + 1, sz, cells), k + ": both open: the cabin's air is out");
      opened.clear();
      check(within(ivec3(a.x, a.y, a.z), 4.5f), k + ": the airlock's inner door within reach on foot");
    }
    check(L.lo.x >= -16 && L.hi.x <= 15 && L.lo.z >= -16 && L.hi.z <= 15, k + ": in the four chunks round the origin");
    if (k == "scout") {   // every module its own mesh (gen/module_shape.h): under the whole ship only its invisible cells
      int drawn = 0, glassCells = 0, deck = 0;
      for (int z = -16; z <= 15; z++) for (int x = -6; x <= 6; x++) for (int y = D - 1; y <= D + 4; y++) {
        const BlockId b = id(x, y, z);
        if (!b) continue;
        const BlockDef& bd = R.block(b);
        glassCells += bd.key == "sk_glass_cell";
        deck += bd.key == "sk_hull_cell" && y == D - 1;
        if (!bd.str("skin").empty() || bd.key.rfind("sk_frame", 0) == 0 || bd.key.rfind("sk_canopy", 0) == 0) drawn++;
      }
      check(drawn == 0 && glassCells >= 10 && deck >= 120, k + ": the ship drawn by its modules alone (" + std::to_string(drawn) + " frame or skin blocks under it), cells under its glass (" +
            std::to_string(glassCells) + "), a deck to build on (" + std::to_string(deck) + " cells)");
      check(is(ivec3(0, D - 1, -9), "sk_hull_cell") && R.block(id(0, D, -9)).key == "sk_captain_seat", k + ": the captain's seat on the bridge's deck");
      bool vanilla = false; std::string which;
      for (auto& [p, c] : B.cells) { const std::string& key = R.block(c.id).key; for (const char* v : {"chest", "crafting_table", "furnace", "barrel", "white_bed", "lectern", "spruce", "concrete", "andesite", "cauldron", "blast_furnace", "iron_bars", "copper", "glass_pane", "iron_door", "sea_lantern", "redstone"}) if (key == v || (std::string(v).size() > 6 && key.find(v) != std::string::npos)) { vanilla = true; which = key; } }
      check(!vanilla, k + ": nothing of stone, wood or the old kit aboard, only ship parts" + (vanilla ? " (" + which + ")" : std::string()));
      // its lamps a trough's segments and its emergency lights the kit's beacons (lit, and dark when the power's back)
      // (its lamps cells in its modules' ceilings giving their light, never drawn: the meshes draw the light runs)
      const BlockId lampOn = R.blockId(L.litLamp), lampOff = R.blockId(L.darkLamp);
      check(L.darkLamp == "sk_lamp_cell_off" && L.litLamp == "sk_lamp_cell" && lampOn && lampOff && R.block(lampOn).render == Render::None && R.block(lampOff).render == Render::None &&
            R.block(lampOn).num("light") > 0 && R.block(lampOff).num("light") == 0, k + ": its lamps cells in its ceilings, dark and lit (the meshes draw the light runs)");
      check(L.emergencyLamp == "sk_emergency_beacon" && L.emergencyOff == "sk_emergency_beacon_off" && !R.block(R.blockId(L.emergencyLamp)).str("lowpoly").empty() && !R.block(R.blockId(L.emergencyOff)).str("lowpoly").empty(), k + ": its emergency lights low-poly beacons, lit and out");
      // no cube blocks on the bridge: every fitting a low-poly prop (the frame, the bay's glass and a burnt-out panel aside)
      std::string cubes;
      for (auto& [p, c] : B.cells) {
        auto [x, y, z] = p;
        if (std::abs(x) > 3 || z < -12 || z > -8 || y < D || y > D + 2 || !c.id) continue;
        const BlockDef& bd = R.block(c.id);
        if (!bd.str("skin").empty() || bd.has("shipFault") || !bd.str("lowpoly").empty() || bd.has("door")) continue;
        if (bd.render == Render::Cube || bd.render == Render::Cutout) cubes += " " + bd.key;
      }
      check(cubes.empty(), k + ": no cube blocks on the bridge, every fitting a prop" + cubes);
      for (const char* f : {"ship_computer", "computer_monitor", "computer_keyboard", "sk_status_screen", "sk_wall_terminal"}) {
        const BlockId b = R.blockId(f);
        check(b && !R.block(b).str("lowpoly").empty() && R.block(b).render != Render::Cube, k + ": " + f + " is a low-poly prop, not a cube");
      }
      check(R.block(R.blockId("ship_computer")).has("computer") && R.block(R.blockId("computer_monitor")).has("monitor") && R.block(R.blockId("computer_keyboard")).has("keyboard"), k + ": ... and the computer, its monitor and keyboard still what they were");
    }
  }
  printf("[the fabricator's recipes]\n");
  {
    auto recipeFor = [&](const char* out) -> const Recipe* { for (const Recipe& r : R.recipes) if (r.out == out) return &r; return nullptr; };
    const Recipe* suit = recipeFor("patchwork_suit"); const Recipe* spare = recipeFor("coupling_housing"); const Recipe* pad = recipeFor("beam_pad");
    check(suit && spare && pad, "the suit, a spare part and the beam pad have recipes");
    if (suit && spare && pad) {
      RecipeGate& G = recipeGate(); const RecipeGate keep = G;
      G = RecipeGate{}; G.shipLevel = 3; G.fabricator = false;
      check(!recipeOpen(*suit), "the suit isn't made at a plain crafting table");
      G.shipLevel = 2; G.fabricator = true;
      check(!recipeOpen(*suit), "... nor at the fabricator before the hull is mended (repair 3)");
      G.shipLevel = 3;
      check(recipeOpen(*suit), "... but is once it is");
      G.shipLevel = 0;
      check(recipeOpen(*spare) && !recipeOpen(*pad), "spare parts any time at the fabricator; beam pads once the focus is mended");
      G.shipLevel = 2;
      check(recipeOpen(*pad), "... and then they are");
      G = keep;
    }
  }
  printf("[the world's choice]\n");
  // the starting ship is the scout, the owner's example ship, in every new world (made modular and upgradable by its parts)
  bool allScout = true; for (int s = 0; s < 400; s++) allScout = allScout && chooseShipDesign("", s) == "scout" && chooseShipDesign("random", s) == "scout";
  check(allScout, "every new world starts aboard the scout, whatever its seed");
  check(chooseShipDesign("needle", 1) == "needle" && chooseShipDesign("nonsense", 7) == "scout", "the rule names one (tests, older worlds); a name not known is the scout");
  printf("%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
