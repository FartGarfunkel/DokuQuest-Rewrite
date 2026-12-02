// net/server_sync.cpp — what the server keeps each player's game in step with (net.js hostTick, flushBlocks,
// updateRange/flushChunks, sendEntities, flushEffects, env; netsync.js netSnap), plus the server's chat commands.
#include "sim/ship_fly.h"
#include "sim/visitor_ships.h"
#include "world/attach.h"
#include "sim/combat_rpg.h"
#include "core/tool_parts.h"
#include <chrono>
#include <cmath>
#include "net/net_internal.h"
#include "sim/creature.h"
#include "sim/commands.h"
#include "sim/quiver.h"
#include "sim/clothing.h"
#include "sim/weather.h"
#include "sim/portals.h"
#include "world/region.h"
#include <enet/enet.h>
#ifdef _WIN32
#undef near   // windows.h (through enet) defines near and far as nothing
#undef far
#endif

namespace dq::net {

// ---- players' bags, in short ----
static std::string stacksSig(const std::vector<ItemStack>& v) {
  std::string s;
  for (auto& it : v) {
    if (it.empty()) { s += "-,"; continue; }
    s += it.id; s += '*'; s += std::to_string(it.n);
    if (it.d) { s += 'd'; s += std::to_string(it.d); }
    if (!it.tag.is_null()) { s += '+'; s += std::to_string(std::hash<std::string>()(it.tag.dump())); }
    s += ',';
  }
  return s;
}
std::string playerInvSig(const Player& p) {
  return stacksSig(p.inv) + "|" + stacksSig(p.armor) + "|" + stacksSig(p.offhand) + "|" + stacksSig(p.back) + stacksSig(p.hook) + stacksSig(p.charm) +
         stacksSig(p.cape) + stacksSig(p.quiver) + stacksSig(p.shield) + stacksSig(p.suit) + "|" + stacksSig(p.clothes) + stacksSig(p.tech) + "|" + std::to_string(p.xp) + "|" + std::to_string(p.level) +
         (p.carrying.is_object() ? "|ca" + std::to_string(std::hash<std::string>()(p.carrying.dump())) : "");   // (an animal or a chest in the arms)
}
static json stacksJson(const std::vector<ItemStack>& v) { json a = json::array(); for (auto& s : v) a.push_back(s.toJson()); return a; }
static void stacksFrom(const json& a, std::vector<ItemStack>& v) { if (!a.is_array()) return; for (size_t i = 0; i < v.size(); i++) v[i] = i < a.size() ? ItemStack::fromJson(a[i]) : ItemStack(); }
json playerInvJson(const Player& p) {
  // (the gear slots too: a guest's body handed back by the host puts the backpack, charm, cape... back where they were)
  return {{"inv", stacksJson(p.inv)}, {"ar", stacksJson(p.armor)}, {"of", stacksJson(p.offhand)}, {"bk", stacksJson(p.back)}, {"hk", stacksJson(p.hook)},
          {"ch", stacksJson(p.charm)}, {"cp", stacksJson(p.cape)}, {"qv", stacksJson(p.quiver)}, {"sh", stacksJson(p.shield)}, {"su", stacksJson(p.suit)}, {"cl", stacksJson(p.clothes)}, {"te", stacksJson(p.tech)}, {"sel", p.selected}, {"xp", p.xp}, {"lv", p.level}};
}
void applyPlayerInv(Player& p, const json& j) {
  if (j.contains("inv")) stacksFrom(j["inv"], p.inv);
  if (j.contains("ar")) stacksFrom(j["ar"], p.armor);
  if (j.contains("su")) { if (p.suit.size() < 3) p.suit.resize(3); stacksFrom(j["su"], p.suit); }
  if (j.contains("of")) stacksFrom(j["of"], p.offhand);
  if (j.contains("bk")) stacksFrom(j["bk"], p.back);
  if (j.contains("hk")) stacksFrom(j["hk"], p.hook);
  if (j.contains("ch")) stacksFrom(j["ch"], p.charm);
  if (j.contains("cp")) stacksFrom(j["cp"], p.cape);
  if (j.contains("qv")) stacksFrom(j["qv"], p.quiver);
  if (j.contains("sh")) stacksFrom(j["sh"], p.shield);
  if (j.contains("te") && j["te"].is_array()) { if (p.tech.size() < 3) p.tech.resize(3); stacksFrom(j["te"], p.tech); }   // (the suit's tech: sim/tech.h)
  if (j.contains("cl") && j["cl"].is_array()) { if (p.clothes.size() < CL_COUNT) p.clothes.resize(CL_COUNT); stacksFrom(j["cl"], p.clothes); p.clothesSet = true; }   // (the clothing slots: sim/clothing.h)
  p.selected = clampv(j.value("sel", p.selected), 0, 8);
  p.xp = j.value("xp", p.xp); p.level = j.value("lv", p.level);
  if (j.contains("ca")) p.carrying = j["ca"].is_object() ? j["ca"] : json();   // (only the host sends it: what it lifted into a joined player's arms)
}

// ---- what a player's game sees of an entity (netsync.js netSnap) ----
std::unordered_map<std::string, std::string>& netSkinAliases() { static std::unordered_map<std::string, std::string> m; return m; }
json entitySnapshot(const Entity& e) {
  json s = {{"i", e.id}, {"t", e.type}, {"x", r3(e.pos.x)}, {"y", r3(e.pos.y)}, {"z", r3(e.pos.z)}, {"r", r3(e.yaw)}, {"p", r3(e.pitch)},
            {"b", r3(e.bodyYaw)}, {"hp", std::round(e.hp * 10) / 10}, {"mh", e.maxHp}, {"w", e.w}, {"h", e.h}};
  int f = (e.onGround ? 1 : 0) | (e.inWater ? 2 : 0) | (e.inLava ? 4 : 0) | (e.hurtTime > 0 ? 8 : 0) | (e.noGravity ? 16 : 0);
  if (f) s["f"] = f;
  if (e.riding) s["rd"] = e.riding;
  // the combat batch (sim/combat_rpg.h): posture filling, staggered, the mob's level (only when they say something)
  if (e.posture > 0 || e.staggerT > 0) { s["po"] = std::round(e.posture * 10) / 10; s["pm"] = e.maxPosture; if (e.staggerT > 0) s["sg"] = std::round(e.staggerT * 100) / 100; }
  if (e.mobLevel > 1) s["ml"] = e.mobLevel;
  if (!e.isPlayer() && mobIsElite(e.data)) s["el"] = 1;   // (an elite: its plate says so)
  if (auto* p = dynamic_cast<const Player*>(&e)) {
    s["n"] = p->name; s["md"] = p->mode;
    { auto& A = netSkinAliases(); auto a = A.find(p->skin); s["sk"] = a != A.end() ? a->second : p->skin; }   // the host's own skins by their net names
    const ItemStack& h = p->inv[clampv(p->selected, 0, INV_MAIN - 1)];
    if (p->ghost && p->netHands) { if (!p->netHeld.empty()) { s["hd"] = p->netHeld; if (!p->netHeldModel.empty()) s["hm"] = p->netHeldModel; if (p->netHeldTag.is_object()) s["hdt"] = p->netHeldTag; } }   // (a guest's hands as their game says, at once: their bags reach us only when saved)
    else if (!h.empty()) { s["hd"] = h.id; if (const std::string mk = partToolModelKey(h); !mk.empty()) s["hm"] = mk; if (json t = stackLookTag(h); !t.is_null()) s["hdt"] = std::move(t); }   // (and its dye and trim: a coloured piece of armour in their hand)   // (its look's key only: a mixed blade's colours. Its whole tag had made each update too big for one packet, and the others' movement stuttered)
    json ar = json::array(); bool anyAr = false;
    if (p->ghost && p->netHands && p->netArmor.is_array()) { for (auto& a : p->netArmor) anyAr |= a.is_string(); ar = p->netArmor; }
    else
    for (auto& a : p->armor) { ar.push_back(a.empty() ? json() : json(a.id)); anyAr |= !a.empty(); }
    if (anyAr) s["ar"] = ar;
    if (anyAr) { json t = p->ghost && p->netHands ? p->netArmorTags : lookTagsOf(p->armor); if (t.is_array()) s["art"] = std::move(t); }   // (the armour's dyes and trims)
    {   // the space suit over it (sim/suit.h): its three pieces' ids
      json su = json::array(); bool any = false;
      if (p->ghost && p->netHands && p->netSuit.is_array()) { su = p->netSuit; for (auto& a : su) any |= a.is_string(); }
      else for (auto& a : p->suit) { su.push_back(a.empty() ? json() : json(a.id)); any |= !a.empty(); }
      if (any) s["su"] = su;
    }
    {   // their clothes under it (sim/clothing.h): sent for half a second after they change, and every few seconds for anyone
        // who came in since (a short string a slot: the cut, and its colours when they aren't its own)
      const json cl = p->ghost && p->netHands && p->netClothes.is_array() ? p->netClothes : clothesNetJson(p->clothes);
      static std::unordered_map<u32, std::pair<size_t, double>> seen;   // (each player's last clothes and when they changed)
      const size_t h = std::hash<std::string>()(cl.dump());
      const double now = nowSeconds();
      auto& sn = seen[p->id];
      if (sn.first != h) { sn.first = h; sn.second = now; }
      bool any = false; for (auto& c : cl) any |= c.is_string() && !c.get<std::string>().empty();
      s["ch"] = (int)(h & 0xffff);
      if (now - sn.second < 0.5 || std::fmod(now, 3.0) < 0.15) { if (any) s["cl"] = cl; else s["cl"] = json::array(); }
    }
    if (p->ghost && p->netHands) { if (!p->netOffItem.empty()) { s["of"] = p->netOffItem; if (!p->netOffItemModel.empty()) s["om"] = p->netOffItemModel; } }
    else if (!p->offhand.empty() && !p->offhand[0].empty()) { s["of"] = p->offhand[0].id; if (const std::string mk = partToolModelKey(p->offhand[0]); !mk.empty()) s["om"] = mk; if (json t = stackLookTag(p->offhand[0]); !t.is_null()) s["oft"] = std::move(t); }
    if (p->ghost && p->netHands && !p->netOffItem.empty() && p->netOffTag.is_object()) s["oft"] = p->netOffTag;
    if (!p->shield.empty() && !p->shield[0].empty()) s["sh"] = p->shield[0].id;   // (the shield slot's: on their forearm)
    {   // the backpack and the quiver on their back (unless they hide them), so the others see them
      const json& hg = p->data.is_object() ? p->data.value("hideGear", json::array()) : json::array();
      auto hid = [&](size_t k) { return hg.is_array() && k < hg.size() && hg[k].is_number() && hg[k].get<int>() != 0; };
      if (!p->back.empty() && !p->back[0].empty() && !hid(4)) s["bk"] = p->back[0].id;
      if (!p->quiver.empty() && !p->quiver[0].empty() && !hid(6)) {
        s["qv"] = p->quiver[0].id;
        if (const int f = quiverFill(p->quiver[0])) s["qf"] = f;
      }
    }
    int pf = (p->sneaking ? 1 : 0) | (p->sprinting ? 2 : 0) | (p->flying ? 4 : 0) | (p->swimming ? 8 : 0) | (p->crawling ? 16 : 0) | (p->dead ? 32 : 0) |
             (p->packFiring ? 64 : 0);
    if (pf) s["pf"] = pf;
    // the pack on their back (the cape slot's jetpack or thruster pack) and, while it burns, its flame (render/pack_flames.h)
    if (!p->cape.empty() && !p->cape[0].empty()) if (const ItemDef* d = reg().item(p->cape[0].id); d && d->props.contains("pack")) s["pk"] = d->key;
    if (p->packFiring) s["pl"] = r3(p->packFlame);
    if (p->mtBeam || p->mtFlash > 0) { s["mb"] = json::array({r3(p->mtEnd.x), r3(p->mtEnd.y), r3(p->mtEnd.z)}); s["mbf"] = p->mtBeam ? 1 : 2; }   // (a multitool's beam or bolt)
    if (p->airFlags || p->airPct < 100) s["ox"] = json::array({p->airPct, p->airFlags});   // their air (sim/air_lines.h)
    // when this place was true (our clock): a guest's body is where their game said, when it said (their ME's time put on
    // our clock), not when we pass it on — so their friends see the steps evenly
    s["ts"] = p->ghost && !p->riding && !p->netHist.empty() ? p->netHist.back().t - p->netOffTarget : nowSeconds();   // (riding: where the mount took them, now)
    playerPoseInto(*p, s);
    if ((p->activity & Player::ACT_SCREEN) && !p->bookPic.empty()) {   // their open book's pages: when they change (and now and again for anyone who came in since)
      const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
      s["bv"] = (int)(p->bookPicV & 0xffff);
      if (now - p->bookPicAt < 0.25 || std::fmod(now, 3.0) < 0.12) { s["bp"] = p->bookPic; s["bl"] = p->bookLay; }
    }
    if (p->stationKind >= 0) { s["wk"] = p->stationKind; s["wa"] = json::array({r3(p->workAt.x), r3(p->workAt.y), r3(p->workAt.z)}); s["wt"] = p->workTap; }   // working a station   // what's on their open book's pages
    if (p->stationKind == 20) s["ws"] = json::array({p->screenApp, p->screenSel, p->screenScroll});   // at a screen (ui/world_screens.h)
    if (p->activity) { s["ac"] = p->activity; if (p->typeRate > 0) s["tr"] = r3(p->typeRate); s["bf"] = p->bookFlip; s["bd"] = p->bookDir; }   // what they're up to
    if (p->eatT > 0) { s["et"] = r3(p->eatT); if (!p->eatId.empty()) s["ei"] = p->eatId; }   // a bite in progress (the food bitten down in their hand)
    if (p->blockT > 0) s["sb"] = r3(p->blockT);   // their shield up, their roll, a parry's knock (sim/combat_rpg.h; render/char_poses.cpp)
    if (p->dodgeT > 0) { s["dg"] = r3(p->dodgeT); s["dy"] = r3(p->dodgeYaw); }
    if (p->atkMove) { s["am"] = p->atkMove; s["at"] = r3(p->atkT); s["ay"] = r3(p->atkYaw); s["ap"] = r3(p->atkPitch); if (p->atkOff) s["ao"] = 1; }   // a swing in progress (sim/attack_moves.h)
    if (p->parryFlash > 0) s["py"] = r3(p->parryFlash);   // ("bk" is their back slot, "pf" their flags)
    if (p->guardFlash > 0) s["gf"] = r3(p->guardFlash);   // a blow taken on their shield (the guard knocked in)
  }
  // a creature's look and state, in the original's own mob snapshot (netsync.js netSnap: sim/creature.cpp Creature::snap)
  // less what the entity snapshot already has: size, coat, held things, what it's doing, pets and riders, lost limbs
  if (auto* c = dynamic_cast<const Creature*>(&e)) {
    json cs = c->snap();
    for (const char* k : {"i", "k", "t", "x", "y", "z", "r", "h"}) cs.erase(k);
    s["cs"] = std::move(cs);
  }
  return s;
}

// ---- changes, wherever they come from ----
void NetWatch::onBlockChanged(World& w, int x, int y, int z, BlockId, BlockId newId) {
  if (w.changeFlags & SetFlags::NoModify) return;   // world generation: every game makes that itself
  host.blockQ.push_back({w.realm, x, y, z, newId, w.getMeta(x, y, z), json(), w.smooth ? (int)w.getDens(x, y, z) : 1000});
}
void NetWatch::onPlaceChanged(World& w, int x, int y, int z) {   // where a thing sits in its cell (world/placement.h)
  if (w.changeFlags & SetFlags::NoModify) return;
  host.blockQ.push_back({w.realm, x, y, z, 0, 0, json::array({"p", placeRecToJson(w.placeRec(x, y, z))})});
}
void NetWatch::onLandChanged(World& w, int x, int y, int z) {   // a Smooth world's land alone (a cube set down, land put back)
  if (w.changeFlags & SetFlags::NoModify) return;
  host.blockQ.push_back({w.realm, x, y, z, 0, 0, json(), (int)w.getDens(x, y, z), true});
}
void NetWatch::onAttachmentsChanged(World& w, int x, int y, int z) {
  if (w.changeFlags & SetFlags::NoModify) return;
  host.blockQ.push_back({w.realm, x, y, z, 0, 0, attachmentsToJson(w.attachments(x, y, z))});   // (in the blocks' stream: never ahead of the block it sits beside)
}
void NetWatch::onBlockEntityChanged(World& w, int x, int y, int z) {
  json* e = w.blockEntity(x, y, z);
  host.beQ[{w.realm, x, y, z}] = e ? *e : json();
}
void ServerHost::ensureWatchers() {
  if (!watch) watch = std::make_shared<NetWatch>(*this);
  for (auto& [r, w] : level.allRealms()) if (!watched.count(r)) { w->addSystem(watch); watched.insert(r); }
}

void ServerHost::applyBlocks(Peer& p, const json& m) {
  int realm = m.value("rl", p.pl->realm);
  if (!m.contains("l") || !m["l"].is_array()) return;
  World& w = level.world(realm);
  json fix = json::array();
  const auto& R = reg();
  for (auto& b : m["l"]) {
    if (!b.is_array() || b.size() < 5) continue;
    if (b[3].is_string()) {   // [x,y,z,"a",parts]: the cell's attachments (world/attach.h); [x,y,z,"d",dens]: a Smooth world's land
      if (!b[0].is_number() || !b[1].is_number() || !b[2].is_number()) continue;
      const int x = b[0], y = b[1], z = b[2];
      if (!inWorldY(y) || !w.isLoaded(x, y, z)) continue;
      const bool nearby = realm == p.pl->realm && glm::distance(vec3(x + 0.5f, y + 0.5f, z + 0.5f), p.pl->pos) <= 24;
      if (b[3] == "p") {   // where a thing sits in its cell (world/placement.h)
        if (!nearby) { fix.push_back(json::array({x, y, z, "p", placeRecToJson(w.placeRec(x, y, z))})); continue; }
        w.setPlaceRec(x, y, z, placeRecFromJson(b[4]), SetFlags::FromNet | SetFlags::Urgent);
        continue;
      }
      if (b[3] == "d") {
        if (!w.smooth || !b[4].is_number()) continue;
        if (!nearby) { fix.push_back(json::array({x, y, z, "d", (int)w.getDens(x, y, z)})); continue; }
        w.setDens(x, y, z, (i8)std::clamp(b[4].get<int>(), -128, 127), SetFlags::FromNet | SetFlags::Urgent);
        continue;
      }
      if (!nearby) { fix.push_back(json::array({x, y, z, "a", attachmentsToJson(w.attachments(x, y, z))})); continue; }
      w.setAttachments(x, y, z, attachmentsFromJson(b[4]), SetFlags::FromNet | SetFlags::Urgent);
      continue;
    }
    int x = b[0], y = b[1], z = b[2]; u32 id = b[3]; u8 meta = (u8)b[4].get<int>();
    if (id >= R.blocks.size() || !inWorldY(y)) continue;
    bool nearby = realm == p.pl->realm && glm::distance(vec3(x + 0.5f, y + 0.5f, z + 0.5f), p.pl->pos) <= 24;
    if (!w.isLoaded(x, y, z)) { if (nearby) pendingBlocks.push_back({realm, x, y, z, (BlockId)id, meta, t + 10, p.id}); continue; }
    BlockId old = w.getBlock(x, y, z);
    u8 oldMeta = w.getMeta(x, y, z);
    if (old == id && oldMeta == meta) continue;
    if (!nearby) { fix.push_back({x, y, z, old, oldMeta}); continue; }
    bool ok = true;
    if (level.events) {
      if (id == AIR && old != AIR) ok = level.events->emit("blockBreak", json::array({p.name, x, y, z, R.block(old).key}));
      else if (id != AIR && (old == AIR || R.tReplaceable[old] || R.tLiquid[old])) ok = level.events->emit("blockPlace", json::array({p.name, x, y, z, R.block((BlockId)id).key}));
    }
    if (!ok) { fix.push_back({x, y, z, old, oldMeta}); continue; }
    w.setBlock(x, y, z, (BlockId)id, meta, SetFlags::FromNet | SetFlags::Urgent);
    if (w.smooth && b.size() >= 6 && b[5].is_number()) w.setDens(x, y, z, (i8)std::clamp(b[5].get<int>(), -128, 127), SetFlags::FromNet | SetFlags::Urgent);
    // everyone else nearby hears it (their own game already played it for them)
    bool broke = id == AIR;
    std::string mat = R.block(broke ? old : (BlockId)id).sound;
    json item = json::array({mat, broke ? "dig" : "place", x + 0.5f, y + 0.5f, z + 0.5f});
    for (auto& [qid, q] : peers) if (qid != p.id && q.ready && q.pl && q.pl->realm == realm && glm::distance(q.pl->pos, vec3(x, y, z)) < 32) sendFxTo(q, "m", item);
    if (!opts.dedicated && innerFx) { FxRealmScope in(level, realm); innerFx->material(mat, broke ? "dig" : "place", vec3(x + 0.5f, y + 0.5f, z + 0.5f)); }
  }
  if (!fix.empty() && p.enet) send(p.enet, BLK, {{"rl", realm}, {"l", fix}});
}

void ServerHost::applyBlockEntity(Peer& p, const json& m) {
  int realm = m.value("rl", p.pl->realm), x = m.value("x", 0), y = m.value("y", 0), z = m.value("z", 0);
  World* w = level.worldIfOpen(realm);
  if (!w || !w->isLoaded(x, y, z) || glm::distance(vec3(x, y, z), p.pl->pos) > 16) return;
  if (int q = m.value("q", 0)) beAck[{realm, x, y, z}][p.id] = q;   // taken in
  w->setBlockEntity(x, y, z, m.contains("e") ? m["e"] : json());
}

void ServerHost::flushBlocks() {
  if (blockQ.empty()) return;
  std::map<int, json> byRealm;
  for (auto& b : blockQ) {
    const bool place = b.att.is_array() && b.att.size() == 2 && b.att[0] == "p";   // (a place record: see onPlaceChanged)
    json e = b.land ? json::array({b.x, b.y, b.z, "d", b.dens})
           : place ? json::array({b.x, b.y, b.z, "p", b.att[1]})
           : !b.att.is_null() ? json::array({b.x, b.y, b.z, "a", b.att})
           : json::array({b.x, b.y, b.z, b.id, b.meta});
    if (!b.land && b.att.is_null() && b.dens != 1000) e.push_back(b.dens);   // a Smooth world's land at the cell
    byRealm[b.realm].push_back(std::move(e));
  }
  blockQ.clear();
  for (auto& [r, l] : byRealm) toRealm(BLK, {{"rl", r}, {"l", l}}, r);   // (only to those there, or looking in: everyone anywhere at once)
}

// ---- chunks ----
void ServerHost::updateRange(Peer& p, bool first) {
  Player& pl = *p.pl;
  int R = std::min(p.R, opts.viewDistance) + 1;
  int y = clampv(ifloor(pl.pos.y), 0, WORLD_H - 1), d = dimOfY(y), ly = y - dimBase(d);
  int pcx = ifloor(pl.pos.x) >> 4, pcz = ifloor(pl.pos.z) >> 4;
  std::vector<std::pair<int, int>> bands = {{d, R}};
  if (ly > DIM_H - 64 && dimAbove(d) >= 0) bands.push_back({dimAbove(d), std::max(2, R / 2)});
  if (ly < 48 && dimBelow(d) >= 0) bands.push_back({dimBelow(d), std::max(2, R / 2)});
  std::unordered_set<RCKey, RCKeyHash> now;
  for (auto& [bd, r] : bands)
    for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++) {
      int d2 = dx * dx + dz * dz;
      if (d2 > (r + 0.5f) * (r + 0.5f)) continue;
      RCKey k{pl.realm, bd, pcx + dx, pcz + dz};
      now.insert(k);
      if (!p.inRange.count(k)) p.ckQ.push_back({k, false, d2 + (bd == d ? 0 : 64)});
    }
  // the ship in a world's air or landed on it (free flight, sim/ship_fly.h): aboard, the land round it is what their game
  // draws outside; beside it, its rooms are what shows through the doorway and the glass
  ShipXform X;
  const bool shipOut = shipOuterXform(level, X);
  if (shipOut && (pl.realm == REALM_SHIP || (pl.realm == X.realm && glm::distance(glm::dvec3(pl.pos), X.p) < R * 16.0 + 32))) {
    const int realm = pl.realm == REALM_SHIP ? X.realm : REALM_SHIP;
    const glm::dvec3 at = pl.realm == REALM_SHIP ? X.p : X.anchor;
    const int r = pl.realm == REALM_SHIP ? R : 2, cx0 = (int)std::floor(at.x) >> 4, cz0 = (int)std::floor(at.z) >> 4;
    const int bd = dimOfY(clampv((int)std::floor(at.y), 0, WORLD_H - 1));
    for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++) {
      const int d2 = dx * dx + dz * dz;
      if (d2 > (r + 0.5f) * (r + 0.5f)) continue;
      RCKey k{realm, bd, cx0 + dx, cz0 + dz};
      now.insert(k);
      if (!p.inRange.count(k)) p.ckQ.push_back({k, false, d2 + 16});
    }
  }
  // travellers' own ships (sim/visitor_ships.h), the same way: aboard one, the land round it; beside one, its rooms
  for (const std::string& o : visitorOwners(level)) {
    ShipXform V;
    const int vr = visitorRealmOf(level, o);
    if (vr < 0 || !visitorXform(level, o, V)) continue;
    const bool aboard = pl.realm == vr, beside = pl.realm == V.realm && glm::distance(glm::dvec3(pl.pos), V.p) < R * 16.0 + 32;
    if (!aboard && !beside) continue;
    const int realm = aboard ? V.realm : vr;
    glm::dvec3 at = aboard ? V.p : V.anchor;
    if (glm::dvec3 c; aboard && visitorSearching(level, o, c)) at = glm::dvec3(c.x, V.p.y, c.z);   // (looking for ground: the land round where it looks)
    const int r = aboard ? std::min(R, 4) : 2, cx0 = (int)std::floor(at.x) >> 4, cz0 = (int)std::floor(at.z) >> 4;
    const int bd = dimOfY(clampv((int)std::floor(at.y), 0, WORLD_H - 1));
    for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++) {
      const int d2 = dx * dx + dz * dz;
      if (d2 > (r + 0.5f) * (r + 0.5f)) continue;
      RCKey k{realm, bd, cx0 + dx, cz0 + dz};
      now.insert(k);
      if (!p.inRange.count(k)) p.ckQ.push_back({k, false, d2 + 16});
    }
  }
  // a portal window near them into another realm (a waystone's gate, a rift): the land round its far end is what their game
  // draws through it, and where they come out when they walk through
  if (PortalSystem* ps = portalSystem(level)) {
    const float far = std::max(48.f, R * 16.f);
    for (auto& w : ps->windows(pl.realm)) {
      if (glm::distance(vec3(w.c), pl.pos) > far) continue;
      const PortalDest d = ps->dest(w);
      if (!d.linked || d.realm == pl.realm) continue;
      const int r = glm::distance(vec3(w.c), pl.pos) < 24 ? 3 : 2, cx0 = (int)std::floor(d.c.x) >> 4, cz0 = (int)std::floor(d.c.z) >> 4;
      const int bd = dimOfY(clampv((int)std::floor(d.c.y), 0, WORLD_H - 1));
      for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++) {
        const int d2 = dx * dx + dz * dz;
        if (d2 > (r + 0.5f) * (r + 0.5f)) continue;
        RCKey k{d.realm, bd, cx0 + dx, cz0 + dz};
        now.insert(k);
        if (!p.inRange.count(k)) p.ckQ.push_back({k, false, d2 + 24});
      }
    }
  }
  p.inRange = std::move(now);
  // the realms whose block news reaches them: their own, and the far side of any portal window near them (their game draws
  // that land through it)
  p.realms = {pl.realm}; p.realmsOf = pl.realm;
  if (shipOut && pl.realm == REALM_SHIP) p.realms.insert(X.realm);
  if (shipOut && pl.realm == X.realm) p.realms.insert(REALM_SHIP);
  for (const std::string& o : visitorOwners(level)) {   // (a traveller's ship: its rooms' news to those beside it, the land's to those aboard)
    ShipXform V; const int vr = visitorRealmOf(level, o);
    if (vr < 0 || !visitorXform(level, o, V)) continue;
    if (pl.realm == vr) p.realms.insert(V.realm);
    if (pl.realm == V.realm) p.realms.insert(vr);
  }
  if (PortalSystem* ps = portalSystem(level)) {
    const float far = std::max(48.f, R * 16.f);   // (as PortalSystem::farAnchors, less the portals still waiting for a far end)
    for (auto& w : ps->windows(pl.realm)) {
      if (glm::distance(vec3(w.c), pl.pos) > far) continue;
      const PortalDest d = ps->dest(w);
      if (d.linked) p.realms.insert(d.realm);
    }
  }
  if (first) std::sort(p.ckQ.begin(), p.ckQ.end(), [](const CkQ& a, const CkQ& b) { return a.d < b.d; });
}

void ServerHost::flushChunks(Peer& p, int maxRecords) {
  bool bulk = maxRecords > 1000;
  p.chunkBytes = std::max(0.0, p.chunkBytes - SEND_CHUNKS * 1.5e6);   // ~1.5 MB/s of records per player at most
  std::vector<CkQ> keep;
  int n = 0;
  for (auto& q : p.ckQ) {
    if (!q.force && !p.inRange.count(q.k)) continue;   // gone out of range: their game makes or forgets it
    if (n >= maxRecords || (!bulk && p.chunkBytes > 1.5e6)) { keep.push_back(q); continue; }
    World* w = level.worldIfOpen(q.k.realm);
    if (!w) { keep.push_back(q); continue; }   // (a realm not open here yet: kept until it is, ServerHost::update)
    json head = {{"rl", q.k.realm}, {"d", q.k.dim}, {"cx", q.k.cx}, {"cz", q.k.cz}};
    Chunk* c = w->chunk(q.k.dim, q.k.cx, q.k.cz);
    std::vector<u8> rec;
    if (c && (c->modified || q.force)) rec = encodeChunk(*c);
    else if (!c && w->regionStore()) w->regionStore()->load({q.k.dim, q.k.cx, q.k.cz}, rec);
    if (!rec.empty()) {
      p.chunkBytes += rec.size();
      head["r"] = json::binary(std::move(rec));
      send(p.enet, CK, head);
      n++;
      continue;
    }
    if (!c) { keep.push_back(q); continue; }   // not loaded here yet (still being made on a busy host): once it is
    // untouched: their game makes it from the seed too; a checksum says whether it came out the same
    if (chunkSettled(*w, *c)) { head["h"] = chunkHash(*c); send(p.enet, CS, head); }
    else keep.push_back(q);
  }
  p.ckQ = std::move(keep);
}

// ---- entities ----
void ServerHost::sendEntities(Peer& p, const std::unordered_map<u32, Snap>& snaps, bool all) {
  Player& pl = *p.pl;
  // moved to another realm by the host (a teleport, a portal they were taken through): its things wait until their game
  // says it's there (its next ME). Sent before, they came on this channel ahead of the move itself, their game let them go
  // as another land's, and they were never sent again
  if (p.meRealm != pl.realm) return;
  const double now = nowSeconds();   // (st: our clock, the one the places' times are on: their game draws by it)
  json news = json::array(), gone = json::array();
  std::vector<std::pair<json, size_t>> moves;   // (entry, its size)
  std::unordered_set<u32> seen;
  for (auto& [id, sn] : snaps) {
    if (id == p.eid) continue;
    Entity* e = level.entity(id);
    if (!e || e->realm != pl.realm) continue;
    vec3 d = e->pos - pl.pos;
    if (std::abs(d.x) > ENT_RANGE || std::abs(d.z) > ENT_RANGE || std::abs(d.y) > 128) continue;
    seen.insert(id);
    SentEnt& was = p.sent[id];
    const bool fresh = was.at == 0, dataNew = was.dataHash != sn.dataHash, changed = fresh || dataNew || was.hash != sn.hash;
    // unchanged: sent once more (so its stop is seen as a stop: two places the same), then only now and again
    if (!changed && was.again && t - was.at < 2) continue;
    was.again = !changed;
    json s = sn.s;
    if (fresh || dataNew) {
      s["d"] = e->data;
      // a player's body (sim/corpse.h) wears its owner's skin: the host's own players' skins go by their net names
      if (e->type == "corpse") { auto& A = netSkinAliases(); auto a = A.find(e->data.value("skin", std::string())); if (a != A.end()) s["d"]["skin"] = a->second; }
    }
    was.hash = sn.hash; was.dataHash = sn.dataHash; was.at = t;
    // something new to them, or its data, comes reliably; places and poses come on the movement channel (one lost is
    // made good by the next), unless it's too big for one datagram (a book's pages)
    if (fresh || dataNew) { news.push_back(std::move(s)); continue; }
    const size_t sz = json::to_msgpack(s).size();
    if (sz > MOVE_PACKET_MAX - 64) news.push_back(std::move(s));
    else moves.push_back({std::move(s), sz});
  }
  if (all) for (auto it = p.sent.begin(); it != p.sent.end();) {
    if (!seen.count(it->first)) { gone.push_back(it->first); it = p.sent.erase(it); } else ++it;
  }
  if (!news.empty() || !gone.empty()) send(p.enet, ES, {{"rl", pl.realm}, {"l", news}, {"g", gone}, {"st", now}}, 1);
  // the movement, in packets of one datagram each (a bigger unreliable one would go as reliable pieces, holding the rest up)
  json l = json::array(); size_t bytes = 0;
  auto flush = [&] { if (!l.empty()) send(p.enet, ES, {{"rl", pl.realm}, {"l", l}, {"st", now}, {"u", 1}}, CH_MOVE, false); l = json::array(); bytes = 0; };
  for (auto& [s, sz] : moves) {
    if (bytes + sz > MOVE_PACKET_MAX - 48) flush();
    l.push_back(std::move(s)); bytes += sz;
  }
  flush();
}

// ---- time & weather ----
void ServerHost::sendEnv() {
  const json& D = level.info.data;
  // the weather as it is now (the saved copy in info.data is only refreshed at autosave)
  json w = D.is_object() && D.contains("weather") ? D["weather"] : json();
  if (WeatherSystem* W = weatherOf(level)) w = W->netState();
  json m = {{"time", level.info.time}, {"day", level.info.day}, {"w", w}, {"rules", level.info.rules}};
  if (D.is_object() && D.contains("stationClock")) m["sc"] = D["stationClock"];   // (the stations' clock: their traffic, sim/station_traffic.h)
  // the story and the world's shared happenings, for friends' games to show as the host's does: the rift (fragments,
  // stage, sealed: the quest line, the fog, the sky going wrong), the dragon eggs' countdowns, the End's state, tuned
  // portals' colours — when they change, and every ten seconds anyway
  json st = json::object();
  if (D.is_object()) for (const char* k : {"rift", "eggs", "end", "portalDye", "dungeons", "structs", "ship", "galaxy", "spaceplaces", "derelicts", "trail", "farSiteMarks", "visitors", "wayNet", "wayGates", "wayGone"}) if (D.contains(k)) st[k] = D[k];   // (ship: its orbit, fuel, trip, faults, keel: their sky, the status, the nav table; galaxy: the open stars' realms and the stars been to, gen/galaxy.h; farSiteMarks: the far sites found and located, sim/far_sites.h)
  const std::string sig = st.dump();
  if (sig != storySig || t - storyAt > 10) { m["st"] = st; storySig = sig; storyAt = t; }
  toAll(ENV, m, 0, 1);
}

// ---- sounds, puffs, messages ----
void ServerHost::queueFx(char kind, json item, int realm) {
  bool any = false; for (auto& [id, p] : peers) if (p.ready) { any = true; break; }
  if (!any) return;
  auto& q = kind == 's' ? fxS : kind == 'm' ? fxM : kind == 'v' ? fxV : fxP;
  if (q.size() < 60) q.push_back({realm, std::move(item)});
}
void ServerHost::sendFxTo(Peer& p, const char* key, json item) { if (p.fxOut.size() < 120) p.fxOut.push_back({key, std::move(item)}); }
void ServerHost::flushEffects() {
  auto nearby = [](const json& it, int at, vec3 pos, float r) { return glm::distance(vec3(it[at].get<float>(), it[at + 1].get<float>(), it[at + 2].get<float>()), pos) < r; };
  for (auto& [id, p] : peers) {
    if (!p.ready || !p.pl || !p.enet || p.lite) { p.fxOut.clear(); continue; }
    json m = json::object();
    vec3 at = p.pl->pos;
    const int rl = p.pl->realm;   // (a planet's creatures aren't heard on another one at the same place)
    auto here = [&](const FxQ& f) { return f.realm < 0 || f.realm == rl; };
    for (auto& f : fxS) if (here(f) && nearby(f.item, 1, at, f.item[4].get<float>())) m["s"].push_back(f.item);
    for (auto& f : fxM) if (here(f) && nearby(f.item, 2, at, 32)) m["m"].push_back(f.item);
    for (auto& f : fxV) if (here(f) && nearby(f.item, 2, at, 40)) m["v"].push_back(f.item);
    for (auto& f : fxP) if (here(f) && nearby(f.item, 1, at, 48)) m["p"].push_back(f.item);
    for (auto& [k, it] : p.fxOut) m[k].push_back(it);
    p.fxOut.clear();
    if (!m.empty()) send(p.enet, FX, m, 1, false);
  }
  fxS.clear(); fxM.clear(); fxV.clear(); fxP.clear();
}

void NetFx::sound(const std::string& name, vec3 pos, float range, float volume, float pitch) {
  if (inner) inner->sound(name, pos, range, volume, pitch);
  host.queueFx('s', json::array({name, r3(pos.x), r3(pos.y), r3(pos.z), range, volume, pitch}), host.level.fxRealmNow());
}
void NetFx::soundUi(u32 playerId, const std::string& name) {
  if (auto* p = host.peerByEntity(playerId)) host.sendFxTo(*p, "u", name);
  else if (inner) inner->soundUi(playerId, name);
}
void NetFx::material(const std::string& mat, const std::string& kind, vec3 pos) {
  if (inner) inner->material(mat, kind, pos);
  host.queueFx('m', json::array({mat, kind, r3(pos.x), r3(pos.y), r3(pos.z)}), host.level.fxRealmNow());
}
void NetFx::voice(const std::string& creature, const std::string& kind, vec3 pos, float pitch) {
  if (inner) inner->voice(creature, kind, pos, pitch);
  host.queueFx('v', json::array({creature, kind, r3(pos.x), r3(pos.y), r3(pos.z), pitch}), host.level.fxRealmNow());
}
void NetFx::particles(const std::string& kind, vec3 pos, int count, const json& extra) {
  if (inner) inner->particles(kind, pos, count, extra);
  host.queueFx('p', json::array({kind, r3(pos.x), r3(pos.y), r3(pos.z), count, extra}), host.level.fxRealmNow());
}
void NetFx::message(u32 playerId, const std::string& text, const std::string& kind) {
  if (playerId == 0) {
    if (inner) inner->message(0, text, kind);
    host.toAll(MSG, {{"text", text}, {"k", kind}});
    if (host.opts.dedicated) host.serverLog(text, kind);
    return;
  }
  if (auto* p = host.peerByEntity(playerId)) { if (p->enet) send(p->enet, MSG, {{"text", text}, {"k", kind}}); }
  else if (inner) inner->message(playerId, text, kind);
}
void NetFx::shake(u32 playerId, float strength) {
  if (auto* p = host.peerByEntity(playerId)) host.sendFxTo(*p, "k", strength);
  else if (inner) inner->shake(playerId, strength);
}

// ---- the server's chat commands ----
static ServerHost* hostOf(CommandSource& s) { return s.level && s.level->net ? dynamic_cast<ServerHost*>(s.level->net.get()) : nullptr; }
static std::string joinFrom(const std::vector<std::string>& a, size_t from) { std::string o; for (size_t i = from; i < a.size(); i++) o += (i > from ? " " : "") + a[i]; return o; }

void registerNetCommands() {
  registerChatCommand("list", "Who's playing", [](CommandSource& s, const std::vector<std::string>&) -> std::string {
    std::vector<std::string> names = s.level && s.level->net ? s.level->net->playerNames() : std::vector<std::string>{};
    if (names.empty() && s.player) names.push_back(s.player->name);
    std::string o; for (auto& n : names) o += (o.empty() ? "" : ", ") + n;
    return "Playing: " + (o.empty() ? std::string("nobody") : o);
  }, false);
  registerChatCommand("kick", "Remove a player from the world", [](CommandSource& s, const std::vector<std::string>& a) -> std::string {
    ServerHost* h = hostOf(s); if (!h) return "Nobody else is here";
    if (a.empty()) return "Usage: /kick <name> [reason]";
    return h->kick(a[0], joinFrom(a, 1)) ? "Kicked " + a[0] : "Nobody called " + a[0];
  }, true, "<name> [reason]");
  registerChatCommand("ban", "Keep a player out of this world", [](CommandSource& s, const std::vector<std::string>& a) -> std::string {
    ServerHost* h = hostOf(s); if (!h) return "Nobody else is here";
    if (a.empty()) return "Usage: /ban <name> [reason]";
    h->ban(a[0], joinFrom(a, 1)); return "Banned " + a[0];
  }, true, "<name> [reason]");
  registerChatCommand("banip", "Keep an address out of this world", [](CommandSource& s, const std::vector<std::string>& a) -> std::string {
    ServerHost* h = hostOf(s); if (!h) return "Nobody else is here";
    if (a.empty()) return "Usage: /banip <address>";
    h->banIp(a[0]); return "Banned " + a[0];
  }, true, "<address>");
  registerChatCommand("pardon", "Let a banned player or address back in", [](CommandSource& s, const std::vector<std::string>& a) -> std::string {
    ServerHost* h = hostOf(s); if (!h) return "Nobody else is here";
    if (a.empty()) return "Usage: /pardon <name|address>";
    return h->pardon(a[0]) ? a[0] + " may come back" : a[0] + " wasn't banned";
  }, true, "<name|address>");
  registerChatCommand("op", "Let a player use commands", [](CommandSource& s, const std::vector<std::string>& a) -> std::string {
    ServerHost* h = hostOf(s); if (!h) return "Nobody else is here";
    if (a.empty()) return "Usage: /op <name>";
    h->setOp(a[0], true); return a[0] + " is now an operator";
  }, true, "<name>");
  registerChatCommand("deop", "Stop a player using commands", [](CommandSource& s, const std::vector<std::string>& a) -> std::string {
    ServerHost* h = hostOf(s); if (!h) return "Nobody else is here";
    if (a.empty()) return "Usage: /deop <name>";
    h->setOp(a[0], false); return a[0] + " is no longer an operator";
  }, true, "<name>");
  auto tell = [](CommandSource& s, const std::vector<std::string>& a) -> std::string {
    if (a.size() < 2) return "Usage: /msg <name> <message>";
    std::string text = joinFrom(a, 1);
    Player* to = nullptr;
    if (s.level) for (auto& e : s.level->entities()) if (!e->removed && e->isPlayer() && toLower(static_cast<Player*>(e.get())->name) == toLower(a[0])) to = static_cast<Player*>(e.get());
    if (!to) return "Nobody called " + a[0];
    s.level->fx->message(to->id, "[" + s.name + " → you] " + text, "chat");
    return "[you → " + to->name + "] " + text;
  };
  registerChatCommand("msg", "Say something to one player", tell, false, "<name> <message>");
  registerChatCommand("tell", "Say something to one player", tell, false, "<name> <message>");
}

} // namespace dq::net
