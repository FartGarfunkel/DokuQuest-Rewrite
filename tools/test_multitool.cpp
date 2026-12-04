// tools/test_multitool.cpp — the multitool and the rolled tech upgrades (core/tech_modules.h; data from
// tools/port/multitools.py): a module id rolls the same module every time; every template's rolls stay in their ranges
// with the right number of stats; a multitool's numbers are its mark's times its class bonus times its modules; a module
// fitted at the bench changes them (and the wrong kind, a full tool, a second of a kind don't fit); the class odds by a
// system's wealth; the tool's tag round trip, its model key, its part pick (fixed by its seed, the finer parts only on the
// better classes). Then the suit's and the ship's sums. Run: build/test_multitool (exit code = failures)
#include "core/init.h"
#include "core/registry.h"
#include "core/tech_modules.h"
#include "core/multitool_hold.h"
#include "common/part_tree.h"
#include <cstdio>
#include <cmath>
#include <set>

using namespace dq;
static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }

int main(int argc, char** argv) {
  std::string ud = "build/scratch/dq-test-multitool";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }

  printf("[the data]\n");
  check(techTemplates("tool").size() >= 15 && techTemplates("suit").size() >= 25 && techTemplates("ship").size() >= 10,
        "templates for the multitool, the suit and the ship (" + std::to_string(techTemplates().size()) + ")");
  check(techTemplate("beam_c") && techTemplate("beam_s") && techTemplate("jet_a") && techTemplate("pulse_b"), "beam_c, beam_s, jet_a, pulse_b are there");
  check(!techTemplate("hazard_c"), "no C-class radiation shield (it starts at B, as the reference's)");
  check(reg().item("multitool") && reg().item("multitool_battery") && reg().item("tool_upgrade") && reg().item("suit_upgrade") && reg().item("ship_upgrade"),
        "the multitool, its battery and the three upgrade items are items");
  check(reg().blockId("tool_bench") != 0 && reg().block(reg().blockId("tool_bench")).has("toolBench"), "the upgrade bench is a block");
  check(multitoolModes().size() >= 4 && multitoolModes()[0].key == "laser", "the modes, the mining beam first");
  check(batteryCharge() > 0, "a battery gives charge");

  printf("[an id rolls one module]\n");
  check(techModuleId("beam_b", 4821) == "beam_b#04821", "the id: template#seed (five digits)");
  std::string t; u32 s = 0;
  check(parseTechModuleId("beam_b#04821", t, s) && t == "beam_b" && s == 4821, "and read back");
  check(!parseTechModuleId("nonsense", t, s) && !parseTechModuleId("beam_q#00001", t, s), "a bad id isn't one");
  const TechRoll a = rollTechModule("beam_b#04821"), b = rollTechModule("beam_b#04821");
  bool same = a.ok() && a.stats.size() == b.stats.size();
  for (size_t i = 0; same && i < a.stats.size(); i++) same = a.stats[i].first == b.stats[i].first && a.stats[i].second == b.stats[i].second;
  check(same && a.cls == CLS_B && a.target == "tool" && a.family == "beam", "the same id, the same module (a B-class beam upgrade)");
  {
    std::set<std::string> seen;
    for (u32 k = 0; k < 40; k++) { const TechRoll r = rollTechModule(techModuleId("beam_a", k * 977)); std::string sig; for (auto& [st, v] : r.stats) sig += st + std::to_string(v); seen.insert(sig); }
    check(seen.size() >= 30, "different seeds roll different modules (" + std::to_string(seen.size()) + " of 40)");
  }

  printf("[every template stays in its ranges]\n");
  {
    int bad = 0, badN = 0, missingAlways = 0, rolls = 0;
    for (const TechTemplate* T : techTemplates()) for (u32 k = 0; k < 150; k++) {
      const TechRoll r = rollTechModule(techModuleId(T->key, k * 613 + 7)); rolls++;
      if ((int)r.stats.size() < (int)std::lround(T->n.lo) || (int)r.stats.size() > (int)std::lround(T->n.hi)) badN++;
      for (auto& [st, v] : r.stats) for (auto& S : T->stats) if (S.stat == st && (v < std::min(S.r.lo, S.r.hi) - 1e-4f || v > std::max(S.r.lo, S.r.hi) + 1e-4f)) bad++;
      for (auto& S : T->stats) if (S.always) { bool has = false; for (auto& [st, v] : r.stats) has = has || st == S.stat; if (!has) missingAlways++; }
    }
    check(bad == 0, "every value within its stat's range (" + std::to_string(rolls) + " rolls, " + std::to_string(bad) + " out)");
    check(badN == 0, "every module rolls as many stats as its template allows (" + std::to_string(badN) + " not)");
    check(missingAlways == 0, "the stats a template always rolls are always there");
    // an S beats a C of the same family on the whole
    float c = 0, sv = 0;
    for (u32 k = 0; k < 100; k++) { c += rollTechModule(techModuleId("beam_c", k)).get("mine", 1); sv += rollTechModule(techModuleId("beam_s", k)).get("mine", 1); }
    check(sv > c, "an S-class beam upgrade mines faster than a C on the whole");
  }

  printf("[class odds by wealth]\n");
  {
    int n[3][4] = {};
    for (int w = 0; w < 3; w++) for (u64 k = 0; k < 4000; k++) n[w][rollTechClass(k * 2654435761ull + 11, w)]++;
    check(n[0][CLS_S] == 0, "a poor system never sells an S");
    check(n[0][CLS_C] > n[0][CLS_B] && n[0][CLS_B] > n[0][CLS_A], "a poor system: mostly C, then B, then A");
    check(n[2][CLS_S] > 300 && n[2][CLS_S] > n[1][CLS_S], "a rich system turns up S class (" + std::to_string(n[2][CLS_S]) + " of 4000)");
    const std::string id = rollTechModuleId(1234, "suit", 1);
    const TechRoll r = rollTechModule(id);
    check(r.ok() && r.target == "suit", "a rolled suit module is a suit module (" + id + ")");
    check(rollTechModuleId(1234, "suit", 1) == id, "and the same seed rolls the same one");
  }

  printf("[the multitool]\n");
  ItemStack mt = makeMultitool(31337, CLS_A, 2);
  check(isMultitool(mt) && !isMultitool(ItemStack("iron_pickaxe", 1)), "a multitool is one (a pickaxe isn't)");
  MultitoolSpec m = multitoolSpec(mt);
  check(m.seed == 31337 && m.cls == CLS_A && m.mk == 2 && m.mods.empty(), "its tag: seed, class, mark, no modules");
  check(multitoolSlots(CLS_C) < multitoolSlots(CLS_S) && multitoolSlots(CLS_A) == 4, "better classes have more slots (A: 4)");
  const MultitoolStats base = multitoolStats(m);
  check(base.tier == 3 && base.reach > 5 && base.heatTime > 0 && base.coolTime > 0 && base.chargeMax > 0, "a Mk2: iron's tier, a reach past the hand's, heat, cool, charge");
  check(base.bonusMine >= 0.15f - 1e-4f && base.bonusMine <= 0.3f + 1e-4f, "an A-class rolls its mining bonus in A's range");
  check(near(base.speed, 7 * (1 + base.bonusMine), 1e-3f), "its dig speed: the mark's times the class bonus");
  check(multitoolStats(m).speed == base.speed && multitoolStats(multitoolSpec(makeMultitool(31337, CLS_A, 2))).bonusDmg == base.bonusDmg, "the same seed, the same tool");
  check(multitoolStats(multitoolSpec(makeMultitool(31337, CLS_A, 4))).tier == 4, "a Mk4 digs at a diamond's tier");
  check(multitoolStats(multitoolSpec(ItemStack("multitool", 1))).mk == 1, "an untagged multitool is a C-class Mk1");
  check(multitoolModelKey(mt) == "mt:31337:A:2", "its model key: mt:<seed>:<class>:<mark>");
  { u32 sd; int c, k; check(parseMultitoolModelKey("mt:31337:A:2", sd, c, k) && sd == 31337 && c == CLS_A && k == 2, "and read back"); }

  printf("[a module fitted changes it]\n");
  // find a beam module that rolled mining speed
  std::string beam;
  for (u32 k = 0; k < 200 && beam.empty(); k++) { const std::string id = techModuleId("beam_b", k); if (rollTechModule(id).get("mine", 0) > 1) beam = id; }
  check(!beam.empty(), "a B-class beam upgrade that rolled mining speed (" + beam + ")");
  check(fitModuleProblem(mt, beam).empty(), "it fits the multitool");
  check(!fitModuleProblem(mt, rollTechModuleId(5, "suit", 1)).empty(), "a suit upgrade doesn't");
  check(!fitModuleProblem(mt, "beam_b#nonsense").empty(), "nor a bad id");
  ItemStack mt2 = mt;
  check(fitModule(mt2, beam) && multitoolSpec(mt2).mods.size() == 1, "fitted: the tool carries it");
  const MultitoolStats up = multitoolStats(multitoolSpec(mt2));
  const float mul = rollTechModule(beam).get("mine", 1);
  check(near(up.speed, base.speed * mul, 1e-3f), "its dig speed x the module's (" + std::to_string(base.speed) + " -> " + std::to_string(up.speed) + ")");
  bool listed = false; for (auto& src : up.src.at("mine")) listed = listed || src.from.find("Beam Upgrade") != std::string::npos;
  check(listed, "the stat's sources name the module");
  check(!fitModuleProblem(mt2, beam).empty(), "the same module twice doesn't fit");
  {   // fill it up
    ItemStack full = makeMultitool(9, CLS_C, 1);
    int fitted = 0;
    for (u32 k = 0; k < 20; k++) if (fitModule(full, techModuleId(k % 2 ? "lens_c" : "cell_b", k))) fitted++;
    check(fitted == multitoolSlots(CLS_C), "a C-class takes " + std::to_string(multitoolSlots(CLS_C)) + " modules and no more (" + std::to_string(fitted) + ")");
    ItemStack taken = full;
    check(takeModule(taken, 0).size() > 0 && multitoolSpec(taken).mods.size() == (size_t)multitoolSlots(CLS_C) - 1, "one taken back out");
  }
  {   // a module item
    const ItemStack item = techModuleStack(beam);
    check(item.id == "tool_upgrade" && techModuleOf(item) == beam, "a module as an item: a multitool upgrade carrying its id");
    check(techModuleStack(rollTechModuleId(3, "ship", 2)).id == "ship_upgrade", "a ship module is a ship upgrade");
    check(!techModuleLine(rollTechModule(beam)).empty() && techModuleName(rollTechModule(beam)).find("(B)") != std::string::npos, "its line and its name (class shown)");
  }
  {   // charge
    ItemStack c = makeMultitool(5, CLS_B, 1);
    check(near(multitoolCharge(c), multitoolStats(multitoolSpec(c)).chargeMax), "a new multitool comes charged");
    setMultitoolCharge(c, 12.5f);
    check(near(multitoolCharge(c), 12.5f), "its charge is kept on it");
  }

  printf("[its parts]\n");
  {
    const PartTree* T = partTree("multitool/multitool");
    check(T != nullptr, "the multitool's part tree (data/parts/multitool.json)");
    if (T) {
      check(partTreeProblem(*T).empty(), "it holds together");
      const PartPick p1 = multitoolParts(31337, CLS_A), p2 = multitoolParts(31337, CLS_A);
      check(p1.signature() == p2.signature() && p1.bySlot("barrel") && p1.bySlot("frame") && p1.bySlot("grip"), "the same seed picks the same parts (" + p1.signature() + ")");
      std::set<std::string> sigs; bool royalOnC = false, prongsOnC = false;
      for (u32 k = 0; k < 300; k++) {
        const PartPick c = multitoolParts(k, CLS_C); sigs.insert(c.signature());
        if (c.bySlot("frame") && c.bySlot("frame")->id == "frame_royal") royalOnC = true;
        if (c.bySlot("barrel") && c.bySlot("barrel")->id == "barrel_prongs") prongsOnC = true;
      }
      check(sigs.size() > 150, "many different tools (" + std::to_string(sigs.size()) + " of 300)");
      check(!royalOnC && !prongsOnC, "a C-class never gets the royal frame or the prong barrel");
      check(partCombinations(*T, PickContext{{{"cls", "S"}}, json::object()}) > partCombinations(*T, PickContext{{{"cls", "C"}}, json::object()}), "an S-class has more shapes to be than a C");
    }
  }

  printf("[held as a hand gun]\n");
  {   // for every kind of barrel and frame, looks level, up, down and round: the barrel along the look, the grip in the fist
    int worstAt = 0; float worst = 0, gripOff = 0, muzzleAhead = 1e9f; std::set<std::string> barrels;
    for (u32 sd = 0; sd < 160; sd++) for (int c = 0; c < 4; c++) {
      const PartPick pk = multitoolParts(sd * 97 + 3, c);
      if (const PartChoice* b = pk.bySlot("barrel")) barrels.insert(b->id);
      for (float yaw : {0.f, 1.3f, -2.4f}) for (float pitch : {0.f, -0.9f, 0.6f}) {
        const vec3 fist(0.3f, -0.4f, -0.5f);
        const mat4 g = multitoolHoldMatrix(fist, yaw, pitch);
        const vec3 look(-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch));
        const vec3 ax = glm::normalize(vec3(g * vec4(multitoolBarrelAxisModel(), 0)));
        const float deg = std::acos(std::clamp(glm::dot(ax, look), -1.f, 1.f)) * 57.29578f;
        if (deg > worst) { worst = deg; worstAt = (int)sd; }
        gripOff = std::max(gripOff, glm::distance(vec3(g * vec4(multitoolGripModel(), 1)), fist));
        const vec3 mz = vec3(g * vec4(multitoolMuzzleModel(sd * 97 + 3, c), 1));
        muzzleAhead = std::min(muzzleAhead, glm::dot(mz - fist, look));
      }
    }
    char b[160]; snprintf(b, sizeof b, "the barrel points along the look within a few degrees for every tool and look (worst %.1f deg, tool %d)", worst, worstAt);
    check(worst < 5.f, b);
    check(gripOff < 1e-3f, "the grip's middle sits in the fist (" + std::to_string(gripOff) + " off)");
    check(muzzleAhead > 0.25f, "the muzzle is well ahead of the fist, along the look (" + std::to_string(muzzleAhead) + " blocks at the nearest)");
    check(barrels.size() >= 5, "every kind of barrel was checked (" + std::to_string(barrels.size()) + ")");
    {   // a gun held the same way (render/char_layer.cpp): its own grip in the fist, its barrel along the look
      const vec3 fist(0.25f, -0.3f, -0.45f), grip = multitoolModelPoint(0.42f, -0.19f);
      float off = 0, dev = 0;
      for (float yaw : {0.f, 2.1f}) for (float pitch : {0.f, -1.2f, 1.2f}) {
        const mat4 g = aimHoldMatrix(fist, yaw, pitch, 0.8f, grip);
        const vec3 look(-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch));
        off = std::max(off, glm::distance(vec3(g * vec4(grip, 1)), fist));
        dev = std::max(dev, std::acos(std::clamp(glm::dot(glm::normalize(vec3(g * vec4(multitoolBarrelAxisModel(), 0))), look), -1.f, 1.f)) * 57.29578f);
      }
      check(off < 1e-3f && dev < 5.f, "a gun's grip sits in the fist and its barrel along the look, up and down too (" + std::to_string(off) + " off, " + std::to_string(dev) + " deg)");
    }
    const vec3 up = glm::normalize(vec3(multitoolHoldMatrix(vec3(0), 0.7f, 0.f) * vec4(glm::normalize(vec3(-1, 1, 0)), 0)));
    check(up.y > 0.95f, "its top is up, looking level");
    // the grip runs down from the receiver: its bottom under its top in the world, looking level
    const mat4 g0 = multitoolHoldMatrix(vec3(0), 0.f, 0.f);
    const float topY = (g0 * vec4(multitoolModelPoint(0.25f, -0.05f), 1)).y, botY = (g0 * vec4(multitoolModelPoint(0.2f, -0.37f), 1)).y;
    check(botY < topY - 0.1f, "the grip hangs down from the receiver into the palm");
  }

  printf("[the suit and the ship]\n");
  {
    std::vector<std::string> jets;
    for (u32 k = 0; k < 3; k++) jets.push_back(techModuleId("jet_b", 100 + k));
    const auto sum = techSums(jets, "suit");
    float tank = 1; for (auto& id : jets) tank *= rollTechModule(id).get("tank", 1);
    check(near(sum.count("tank") ? sum.at("tank") : 1.f, tank), "the suit's jetpack tank: the modules' multipliers multiplied");
    std::vector<std::string> sh = {techModuleId("shield_a", 1), techModuleId("shield_a", 2)};
    const auto s2 = techSums(sh, "suit");
    check(near(s2.at("def"), rollTechModule(sh[0]).get("def", 0) + rollTechModule(sh[1]).get("def", 0)), "armour adds up");
    const auto s3 = techSums({techModuleId("beam_a", 1)}, "suit");
    check(s3.empty(), "a multitool module adds nothing to the suit");
    const auto s4 = techSums({techModuleId("hold_s", 1)}, "ship");
    check(s4.count("cells") && s4.at("cells") >= 3, "a ship's fuel bay upgrade adds cells");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
