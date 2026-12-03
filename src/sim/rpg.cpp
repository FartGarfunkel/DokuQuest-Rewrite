// sim/rpg.cpp — game/rpg.js: discoveries (new lands, other worlds, the ground covered), Realm Fragments, the journal.
#include "sim/endstory.h"
#include "sim/rpg.h"
#include "sim/trail.h"
#include "sim/ship.h"
#include "gen/space_bodies.h"
#include "sim/creature.h"
#include "sim/magic.h"
#include "sim/magic_data.h"
#include "sim/magic_fx.h"
#include "world/world.h"
#include "sim/physics.h"
#include "sim/gameplay.h"
#include "sim/player.h"
#include <unordered_map>

namespace dq {

static double rnd() { return mrand(); }
static int keysOf(const json& j, const char* k) { return j.contains(k) && j[k].is_object() ? (int)j[k].size() : 0; }
static const json& sub(const json& j, const char* k) { static const json E = json::object(); return j.is_object() && j.contains(k) && j[k].is_object() ? j[k] : E; }


// the original's dimension numbers (DIM_LABEL keys): 0 overworld, 1 depths, 2 skylands, 3 pocket, 4 his realm, 5 the End
static int jsDimOf(const Player& p) { return p.realm == REALM_POCKET ? 3 : p.realm == REALM_HIS ? 4 : jsFromDim(dimOfY(ifloor(p.pos.y))); }

static std::function<std::string(Level&, int, int)> g_biomeNamer;
void setBiomeNamer(std::function<std::string(Level&, int, int)> f) { g_biomeNamer = std::move(f); }

// ---- discoveries (exploreTick: the original's Exploring, its news kept, no experience) -------------------------------------------------------------------------------
static void exploreTick(Level& lv, Player& p, MagicState& m, double dt) {
  if (p.creative() || p.dead) return;
  if ((m.exT -= (float)dt) > 0) return;
  m.exT = 2;
  json& st = p.stats;
  json& E = st["explore"];
  if (!E.is_object()) E = json{{"v", 0}, {"d", 0}, {"s", 0}, {"dims", json::object()}, {"biomes", json::object()}, {"walked", 0}, {"at", nullptr}};
  double xp = 0;
  int nv = keysOf(st, "vseen"), nd = keysOf(st, "dseen"), ns = keysOf(st, "sseen");
  xp += std::max(0, nv - E.value("v", 0)) * 150 + std::max(0, nd - E.value("d", 0)) * 120 + std::max(0, ns - E.value("s", 0)) * 100;
  E["v"] = nv; E["d"] = nd; E["s"] = ns;
  int dim = jsDimOf(p);
  std::string ds = std::to_string(dim);
  if (!E["dims"].is_object()) E["dims"] = json::object();
  if (!E["dims"].contains(ds)) {
    E["dims"][ds] = 1;
    if (dim != 0) { xp += 400; lv.fx->message(p.id, "A new world: " + magicData().dimLabel.value(ds, std::string("somewhere else")), "good"); }
  }
  if (dim == 0 && g_biomeNamer) {
    std::string bn = g_biomeNamer(lv, ifloor(p.pos.x), ifloor(p.pos.z));
    if (!bn.empty() && !E["biomes"].contains(bn)) { E["biomes"][bn] = 1; if (E["biomes"].size() > 1) { xp += 60; lv.fx->message(p.id, "New land: " + bn, ""); } }
  }
  const json& at = E["at"];
  if (at.is_array() && at.size() == 4 && at[3].get<int>() == dim) { double d = std::hypot(p.pos.x - at[0].get<double>(), p.pos.z - at[2].get<double>()); if (d < 60) E["walked"] = E.value("walked", 0.0) + d; }
  E["at"] = {p.pos.x, p.pos.y, p.pos.z, dim};
  int steps = (int)std::floor(E.value("walked", 0.0) / 64);
  if (steps > 0) { E["walked"] = E.value("walked", 0.0) - steps * 64; xp += steps * 4; st["walkedKm"] = st.value("walkedKm", 0.0) + steps * 0.064; }
  (void)xp;   // (what it was worth to the old Exploring skill: discoveries are their own reward now)
}

// ---- the journal's "Iron and Fire" ----------------------------------------------------------------------------
static void storyTick(Level& lv, Player& p, MagicState& m, double dt) {
  if ((m.stT -= (float)dt) > 0) return;
  m.stT = 3;
  json& S = p.stats["story"];
  if (!S.is_object()) S = json::object();
  if (S.value("iron", 0)) return;
  bool pick = false, arm = false;
  auto look = [&](const ItemStack& s) {
    const ItemDef* d = s.def(); if (!d) return;
    if (d->hasTool && d->tool.type == "pickaxe" && d->tool.tier >= 3) pick = true;
    if (d->has("armor") && !startsWith(s.id, "leather")) arm = true;
  };
  for (auto& s : p.inv) look(s);
  for (auto& s : p.armor) look(s);
  look(p.offhand[0]);
  if (pick && arm) { S["iron"] = 1; lv.fx->message(p.id, "Journal: Iron and Fire \xE2\x80\x94 done", "good"); }
}

void dexNote(Player& p, const std::string& type, bool killed) {
  if (type.empty()) return;
  json& d = p.stats["dex"];
  if (!d.is_object()) d = json::object();
  json& e = d[type];
  if (!e.is_object()) e = json{{"s", 1}, {"k", 0}};
  if (killed) e["k"] = e.value("k", 0) + 1;
}
int dexKills(const Player& p, const std::string& type) {
  const json& d = sub(p.stats, "dex");
  return d.contains(type) && d[type].is_object() ? d[type].value("k", 0) : -1;
}
// creatures you've had a good look at: near (16 blocks), in front of you and in clear view
static void dexTick(Level& lv, Player& p, double dt) {
  static std::unordered_map<u32, double> next;
  double& t = next[p.id];
  if ((t -= dt) > 0) return;
  t = 0.5;
  const vec3 eye = p.pos + vec3(0, p.eye, 0), fwd(-std::sin(p.yaw) * std::cos(p.pitch), std::sin(p.pitch), -std::cos(p.yaw) * std::cos(p.pitch));
  const json& D = sub(p.stats, "dex");
  for (auto& e : lv.entities()) {
    if (!e || e->removed || e->realm != p.realm || e.get() == &p || !isMob(*e) || D.contains(e->type)) continue;
    const vec3 to = e->pos + vec3(0, 0.5f, 0) - eye; const float d = glm::length(to);
    if (d > 16 || d < 0.01f || glm::dot(to / d, fwd) < 0.55f) continue;
    if (raycastBlocks(lv.world(p.realm), glm::dvec3(eye), to / d, d - 0.5f).hit) continue;   // (a wall between)
    dexNote(p, e->type, false);
  }
}
// the things you've had (the crafting guide shows the recipes that use what you've had: stats.known[item])
static void knownTick(Player& p, double dt) {
  static std::unordered_map<u32, double> next;
  double& t = next[p.id];
  if ((t -= dt) > 0) return;
  t = 1.0;
  json& K = p.stats["known"];
  if (!K.is_object()) K = json::object();
  for (auto* v : {&p.inv, &p.offhand, &p.armor, &p.shield, &p.hook, &p.back})
    for (auto& s : *v) if (!s.empty() && !K.contains(s.id)) K[s.id] = 1;
}
bool knowsItem(const Player& p, const std::string& id) { const json& K = sub(p.stats, "known"); return K.contains(id); }
void rpgTick(Level& lv, Player& p, double dt) {
  dexTick(lv, p, dt);
  knownTick(p, dt);
  MagicState& m = magicState(lv, p);
  exploreTick(lv, p, m, dt);
  storyTick(lv, p, m, dt);
}

// "sealed" may be saved as true or as a number (a time): either counts (a number used to crash the journal)
static bool sealedOf(const json& R) { auto it = R.find("sealed"); return it != R.end() && (it->is_boolean() ? it->get<bool>() : it->is_number() ? it->get<double>() != 0 : false); }


// ---- the great foes' rewards (the Realm Fragments are out among the stars now: sim/trail.h) ---------------------------
void onGreatFoeDied(Level& lv, Entity& mob) {
  const json& F = magicData().fragFoes;
  auto flag = [&](const char* k) { auto it = mob.data.find(k); return it != mob.data.end() && !it->is_null() && *it != false && *it != ""; };   // ids or true
  bool lair = flag("lair") && endsWith(mob.type, "_dragon");
  // every boss of the home world, the first time its kind is beaten in this world (a dungeon's keeper: rift.cpp; the
  // bosses out among the stars give their own)
  const CreatureType* ct = creatureType(mob.type);
  const bool boss = ct && ct->boss && mob.type != "herobrine";
  if (lv.isRemote() || flag("dungeon") || flag("trailStep") || mob.realm != REALM_MAIN || !(F.contains(mob.type) || lair || boss)) return;
  json& flags = lv.info.data["flags"];
  if (!flags.is_object()) flags = json::object();
  json& got = flags["fragFoes"];
  if (!got.is_object()) got = json::object();
  if (got.contains(mob.type)) return;
  const bool firstEver = got.empty();
  got[mob.type] = 1;
  // the first great foe a world beats carries a star chart (the way to the first fragment); each, the first time its kind
  // falls, rift crystals and a rolled tech module of class A, on top of its own loot
  trailGreatFoeReward(lv, mob.realm, mob.pos, firstEver);
}
std::vector<std::string> greatFoesBeaten(Level& lv) {
  std::vector<std::string> out;
  const json& F = magicData().fragFoes;
  for (auto& [k, v] : sub(sub(lv.info.data, "flags"), "fragFoes").items()) {
    std::string n = F.value(k, std::string());
    if (n.empty()) { const json& T = reg().mobs.is_object() && reg().mobs.contains(k) ? reg().mobs[k] : json(); n = T.is_object() ? T.value("label", k) : k; }
    if (!n.empty()) n[0] = (char)std::toupper((unsigned char)n[0]);
    out.push_back(n);
  }
  return out;
}

// ---- the story, as chapters ---------------------------------------------------------------------------------------
Story storyOf(Level& lv, Player& p) {
  const json& st = p.stats;
  const json& R = sub(lv.info.data, "rift");
  const json& E = sub(lv.info.data, "end");
  const json& S = sub(st, "story");
  const json& dims = sub(sub(st, "explore"), "dims");
  const int NEED = RIFT_NEED;
  int frags = std::min(NEED, R.value("frags", 0)), stage = R.value("stage", 0);
  bool sealed = sealedOf(R);
  int lairs = 0;
  for (auto& [k, l] : sub(lv.info.data, "dragons").items()) if (l.is_object() && jflag(l, "slain")) lairs++;
  bool ancient = false;
  for (auto& [k, v] : sub(st, "sseen").items()) if (v.is_array() && v.size() > 2 && v[2].is_string() && toLower(v[2].get<std::string>()).find("ancient city") != std::string::npos) ancient = true;
  Story s;
  auto seenMob = [&](std::initializer_list<const char*> keys) { const json& D = sub(st, "dex"); for (const char* k : keys) for (auto& [mk, v] : D.items()) if (mk.find(k) != std::string::npos) return true; return false; };
  // ch(id, parent, branch, title, goal, plain hint, clue, note once done, done, lead (found before its parent is done), ...)
  auto ch = [&](const char* id, const char* parent, int branch, const char* t, std::string goal, const char* hint, const char* clue, const char* note,
                bool done, bool lead = false, bool side = false, bool epi = false, float prog = -1) {
    StoryChapter c; c.id = id; c.parent = parent; c.branch = branch; c.t = t; c.goal = goal; c.hint = hint; c.clue = clue; c.note = note;
    c.done = done; c.side = side; c.epi = epi; c.prog = prog; c.shown = lead;
    s.ch.push_back(c);
  };
  const int stage1 = stage;
  // a world begun aboard the ship (the rule shipStart): its story is the ship's first. The trunk: the breaker, the eight
  // repairs, the first jump, then the fragment trail to the Centre and the gateway; the home world's village, iron and tear
  // are branches off it, shown once you come to them (the first hours never say "find a village": the first-hour pass)
  const bool SE = lv.info.rules.is_object() && lv.info.rules.value("shipStart", false);
  if (SE) {
    const int fixed = shipRepairsDone(lv);
    std::string nx;
    for (const RepairLine& r : shipRepairs(lv, &p)) if (r.next) nx = " Next: " + r.name + (r.needs.empty() ? ": you carry all it needs, fit it at its panel." : ", which still needs " + r.needs + ".");
    ch("ship_power", "", 0, "Adrift", "Reboot the ship's mind at the wall terminal beside the pad.",
       "Your ship came down hard and lies dark in orbit over the home world. Her mind, rebooted, brings back her lights, her screens and the fabricator; then the debris scanner finds where her lost parts fell.",
       "Dark and cold, and the stars outside not moving. Beside the pad one terminal still blinks, asking to be rebooted.", "The lights came back. She's alive, if badly hurt.", shipPowered(lv));
    ch("ship_mend", "ship_power", 0, "The Broken Ship", "Mend the ship (" + std::to_string(fixed) + " of 8)." + nx,
       "Eight of her systems burnt out or were torn away in the crash. Each burnt-out panel aboard names what it needs: a part from one of her wrecks on the home world (the debris scanner puts each one a short walk from where you first came down) and materials from your bags. The first four are mended with the home world's own; the drive, the tank and the navigation core with the Moon's and Rust's metals; the jump coil with Thane's and Brimstone's. Each world shows its metal near where you land, and your multitool's scanner points the way to the next wreck or seam.",
       "She's still a ship. Eight wounds, and every one of them can be closed.", "Eight repairs. She holds air, fuel and a course again.", fixed >= 8, false, false, false, fixed / 8.f);
    ch("ship_jump", "ship_mend", 0, "Past the Rim", "Jump to another star: open STARS at the star table, choose a star in the drive's reach, and set off.",
       "The jump coil takes her to any star in its reach (the galaxy map shows the ring of it). The first fragment's star is a few jumps in toward the core along the guide stars; the Rift Compass, the Moon's warden's, points the way.",
       "The home sun is one star of thousands. Something waits among the others.", "The first jump. Home is a point of light now.", shipHasJumped(lv));
  }
  ch("village", SE ? "ship_power" : "", SE ? -1 : 0, "A Village at the Edge", SE ? "Find a village on the home world and walk into its square." : "Find a village and walk into its square.",
     SE ? "The home world has villages: talk to the villagers, trade with them, and look at the board by the well." : "Your journey starts beside one. Talk to the villagers, trade with them, and look at the board by the well.",
     SE ? "Smoke rises somewhere on the home world. Where there are people, there are answers." : "Smoke rises somewhere close. Where there are people, there are answers.", "I found the village, and the board by the well with its odd jobs.", keysOf(st, "vseen") > 0, SE ? keysOf(st, "vseen") > 0 : true, SE);
  ch("iron", SE ? "ship_power" : "village", SE ? 1 : 0, "Iron and Fire", "Make yourself an iron pickaxe or better, and some armour.", "Iron ore is common below about y 60. Smelt it in a furnace. Copper and tin make bronze on the way.",
     "Stone breaks, wood splinters. What sleeps in the rock below would hold.", "Iron in hand at last. The deep places don't frighten me as they did.", S.value("iron", 0) != 0, SE && S.value("iron", 0) != 0, SE);
  ch("tear", SE ? "ship_mend" : "iron", SE ? -1 : 0, "The Tear in the Square", "A while after you arrive, something tears open in the village square. Speak to the elder.", "Keep playing: it opens on its own a quarter of an hour in.",
     "The villagers whisper that the air in the square feels thin. Stay a while.", "Something tore open in the square. The elder knew more than she said.", stage1 >= 1, stage1 >= 1, SE);
  ch("keepers", SE ? "ship_jump" : "tear", SE ? 1 : 0, "The Fragments", "Feed ten Realm Fragments to the rift (" + std::to_string(frags) + " of " + std::to_string(NEED) + ").",
     "They are not on this world. They lie out among the stars, one in a system of each band on the way to the centre of the galaxy, each kept by a guardian in a circle of rift stone, and the tenth at the Centre itself. The Moon's warden carries a Rift Compass that points the way. Use a fragment while you carry the compass to set it in its socket, or hold it up to the tear in the square: either way the rift drinks it. A fragment in your pack does not count.",
     "The tear hungers. What it wants fell far from here, scattered toward the heart of the stars.", "Ten pieces of a broken world, given back to it.", frags >= NEED || stage >= 3, frags > 0 || (SE && stage >= 1), SE, false, frags / (float)NEED);
  {   // the trail out among the stars (sim/trail.h): its guardians one by one, then the Centre
    const TrailPlan& TP = trailPlanOf(lv);
    int down = 0; for (int k = 1; k <= TRAIL_SYSTEMS; k++) down += trailFallen(lv, k) ? 1 : 0;
    const int nk = trailNext(lv);
    std::string next;
    if (TP.ok() && nk <= TRAIL_SYSTEMS) {
      const StarSystem* SS = starSystem(TP.step(nk)->star);
      next = " Next: " + trailGuardianName(nk) + ", at the " + TP.step(nk)->cls + " star " + (SS ? SS->name : std::string("past the rim")) + ", band " + std::to_string(nk) + " in.";
      std::string back; double bl = 0;
      if (trailWayBack(lv, back, bl)) next += " You are off the guide stars: " + trailStarName(back) + ", " + std::to_string((int)std::lround(bl)) + " light-years, is back on the way.";
    }
    const bool compass = knowsItem(p, "rift_compass");
    const bool echo = st.contains("trail") && st["trail"].is_object() && st["trail"].contains("echo") && !st["trail"]["echo"].empty();
    ch("trail", SE ? "ship_jump" : "keepers", SE ? 0 : 1, "The Way In", "Beat the nine guardians on the way to the centre of the galaxy (" + std::to_string(down) + " of 9)." + next,
       "The Rift Compass's needle points to the next fragment; held, it says how far. Each fragment is one band in toward the core, kept in a circle of rift stone on one world of its star (the teleporter can set you down by it). Each guardian, beaten, leaves its fragment, tunes a rift well in its system that throws the ship to the next band's edge, and some teach the ship's fabricator a drive: the Ember Drive opens the red stars, the Verdant the green, the Azure the blue, the Violet the violet; each is made from the metal of the stars before it.",
       "The compass's needle never rests. Something waits at the end of where it points.", "Nine guardians, nine circles of rift stone, the way in walked to its end.", down >= TRAIL_SYSTEMS, compass || echo || down > 0, false, false, down / (float)TRAIL_SYSTEMS);
    ch("centre", "trail", 0, "The Centre", "Reach the Centre of the galaxy and take the tenth fragment from the Rift-Crowned.",
       "The ninth guardian teaches the Heart Drive: fitted on the drive core it jumps to the Centre from anywhere in the last band. He waits there, crowned with the rift. Go ready.",
       "At the heart of the stars, the one who tore the world wears it as a crown.", "The Centre. He was there, and he ran.", trailFallen(lv, TRAIL_CENTRE));
  }
  ch("depths", SE ? "ship_jump" : "keepers", SE ? -1 : 1, "Fire Below", "Reach the Ember Depths.", "Beat the Cinder Golem for its core, make an Ember Igniter, and light an obsidian frame (2 wide, 3 tall inside). Or dig down far enough to break through.",
     "Something burns beneath the world. A golem of cinders keeps the way.", "I walked in the Ember Depths and came back with my eyebrows.", dims.contains("1"), dims.contains("1") || frags >= 1 || seenMob({"cinder_golem", "ember_effigy"}), true);
  if (dimInWorld(DIM_SKYLANDS))
  ch("skylands", "keepers", -1, "Above the Clouds", "Reach the Skylands.", "Light a glowstone frame with water, or fly up on a mount. Watch for the storm dragon.",
     "The clouds hold land of their own. Light caught in stone, water poured within.", "Islands in the sky, and grass that never saw the ground.", dims.contains("2"), dims.contains("2") || frags >= 3, true);
  else {   // (a world with no Skylands: the way up is the ship's, to the Moon and its observatory)
    const bool moon = p.stats.contains("worlds") && jflag(p.stats["worlds"], "moon"), chart = jflag(lv.info.data, "warden_moon");
    ch("moon", SE ? "ship_mend" : "keepers", SE ? 1 : -1, "Beyond the Sky", "Reach the Moon, and find what waits in its observatory.", "Mend your ship's drive, tank and navigation core, fill its tank and set a course at the navigation table. On the Moon, the Silent Observatory stands on the plain.",
       "Your ship was built to fly. The Moon hangs over the world, and something on it keeps a chart of the stars.", "The Moon, and the dome on its plain, and what kept it.", moon && chart, moon || chart, true);
  }
  ch("gateway", SE ? "centre" : "keepers", 0, "The Gateway", "Feed the tenth fragment to the rift.", "Set it in the Rift Compass (use it while you carry the compass), or stand by the tear with it in hand and use it (right click, or use/place on a controller). Each one opens the tear a little wider. The tenth makes it a gateway, at the tear and in the Rift-Crowned's circle at the Centre.",
     "Each piece you give, the tear grows. When it is whole, it will be a door.", "The tear is a door now.", stage >= 3);
  ch("realm", "gateway", 0, "His Realm", "Step through the gateway.", "Go together and go ready: good armour, food, potions. In co-op, everyone is drawn in.",
     "A door is for going through. Go ready.", "His halls. Whoever he is, he has been waiting.", jflag(st, "realmSeen") || sealed);
  ch("storm", "realm", 0, "The Storm", "Break the Wither Storm he raises in his last hall.", "Half beaten, he builds a T of soul sand with a command block at its heart, sets the last wither skull on it, and hides behind what wakes. While it lives he can't be touched. Ordinary blows glance off the Storm: bring enchanted weapons (Smite most of all: it's undead), an enchanted bow (plain arrows bounce off), magic, or splash potions of healing. A Formidibomb in its maw knocks it out of the sky for half a minute, when everything hurts it twice over. Struck heads let go of you for a while.",
     "He will not fight alone. What he raises does not fear plain steel.", "The Storm is broken.", jflag(R, "stormBroken") || sealed);
  ch("seal", "storm", 0, "The Seal", "Find Herobrine at the end of his halls and defeat him.", "Five halls. His bolts hurt; he steps through space; below half health his stare stops time.",
     "At the end of his halls, the one who tore the world.", "It is sealed. The square is quiet again.", sealed);
  ch("end", SE ? "trail" : "iron", 1, "The End Beneath", "Slay the Ender Dragon.", "Eyes of ender (an ender pearl and cinder powder) fly toward a stronghold. Or break through the void crust at the very bottom of the Depths.",
     "The tall ones blink away when looked at. What they carry wants to go home.", "The dragon of the End is dead.", jflag(E, "slain"), dims.contains("3") || jflag(E, "slain") || seenMob({"enderman", "ender_dragon"}), false, true);
  ch("deepdark", SE ? "trail" : "iron", -1, "The Deep Dark", "Find an Ancient City.", "Far below some lands the stone turns to slate and sculk. Tread softly.",
     "Below the slate, the stone listens.", "A city under the world, and something in it that hears.", ancient, ancient || seenMob({"warden", "sculk"}), false, true);
  const int nDragons = dimInWorld(DIM_SKYLANDS) ? 7 : 6;   // (no Skylands: no storm dragon's lair above the clouds)
  ch("dragons", SE ? "centre" : "tear", SE ? -1 : 1, "Dragonslayer", "Slay the " + std::string(nDragons == 7 ? "seven" : "six") + " dragons of the world (" + std::to_string(lairs) + " of " + std::to_string(nDragons) + ").", "Each land has its dragon: forest, frost, sand, tide, ember (the Depths), storm (the Skylands), and one more. Their eggs hatch into drakes you can ride.",
     "One dragon is a legend. Every land, they say, has its own.", nDragons == 7 ? "Seven dragons. The lands are quieter." : "Six dragons. The lands are quieter.", lairs >= nDragons, lairs > 0 || seenMob({"dragon"}), false, true, lairs / (float)nDragons);
  // found: a chapter shows once its parent's done, or something that leads to it turned up; found stays found
  json& found = p.stats["story"]["found"];
  if (!found.is_object()) found = json::object();
  auto doneOf = [&](const std::string& id) { for (auto& c : s.ch) if (c.id == id) return c.done; return false; };
  for (auto& c : s.ch) {
    if (c.parent.empty() || c.done || c.shown || (c.branch == 0 && doneOf(c.parent)) || found.contains(c.id)) c.shown = true;
    if (c.shown && !found.contains(c.id)) found[c.id] = 1;
  }
  for (int pass = 0; pass < 3 && s.cur < 0; pass++)
    for (int i = 0; i < (int)s.ch.size(); i++) {
      auto& c = s.ch[i];
      if (c.done || !c.shown) continue;
      if ((pass == 0 && !c.side && !c.epi) || (pass == 1 && c.side) || pass == 2) { s.cur = i; break; }
    }
  return s;
}

std::vector<std::pair<std::string, std::string>> journalRecords(Level& lv, Player& p) {
  const json& st = p.stats;
  const json& R = sub(lv.info.data, "rift");
  double pt = lv.info.data.value("playTime", 0.0);
  return {
    {"Villages found", std::to_string(keysOf(st, "vseen"))}, {"Dungeons found", std::to_string(keysOf(st, "dseen"))}, {"Places found", std::to_string(keysOf(st, "sseen"))},
    {"Lands seen", std::to_string(sub(sub(st, "explore"), "biomes").size())}, {"Worlds visited", std::to_string(sub(sub(st, "explore"), "dims").size())},
    {"Walked", strFormat("%.1f km", st.value("walkedKm", 0.0))}, {"Creatures beaten", std::to_string(st.value("mobsKilled", 0))}, {"Quests done", std::to_string(st.value("questsDone", 0))},
    {"Fragments given", std::to_string(std::min(RIFT_NEED, R.value("frags", 0))) + " of " + std::to_string(RIFT_NEED)},
    {"Guardians you fought", std::to_string(st.contains("trail") && st["trail"].is_object() && st["trail"].contains("echo") && st["trail"]["echo"].is_object() ? st["trail"]["echo"].size() : 0)}, {"Play time", strFormat("%dh %dm", (int)(pt / 3600), (int)std::fmod(pt / 60, 60))},
  };
}

} // namespace dq
