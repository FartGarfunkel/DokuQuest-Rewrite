// net/server_host.cpp — the host side of net.js (Net.host / hostMsg / welcome / peerLeft) and the parts of
// game/server.js that aren't screens: the player limit, the welcome message, kick, plus ban and op lists.
#include "sim/ship_fly.h"
#include "sim/ship.h"
#include "sim/traveller.h"
#include "sim/visitor_ships.h"
#include <chrono>
#include <cmath>
#include <mutex>
#include <unordered_map>
#include "net/server_host.h"
#include "sim/portals.h"
#include "sim/world_spawn.h"
#include "net/lan.h"
#include "sim/creature.h"
#include "sim/mount_gear.h"
#include "sim/controller.h"
#include "sim/vehicles.h"
#include "net/net_internal.h"
#include "sim/commands.h"
#include "sim/villagers.h"
#include "sim/wallet.h"
#include "gen/generator.h"
#include <enet/enet.h>
#ifdef _WIN32
#undef near   // windows.h (through enet) defines near and far as nothing
#undef far
#endif

namespace dq::net {

// The console says when someone out there reaches the server at all: the first packet from each new address (again
// after a quiet minute). "Heard from X" with no "A connection from X" after it: their packets arrive but our answers
// don't get back (their side, or the router's way back); nothing heard at all: they never reach this computer (the
// router's UDP forward, the firewall, or the provider).
namespace {
std::mutex g_knockMx;
std::unordered_map<const ENetHost*, ServerHost*> g_knockHosts;
std::unordered_map<std::string, double> g_knocks;
int ENET_CALLBACK knockIntercept(ENetHost* h, ENetEvent*) {
  ServerHost* sh = nullptr;
  { std::lock_guard<std::mutex> lk(g_knockMx); auto it = g_knockHosts.find(h); if (it != g_knockHosts.end()) sh = it->second; }
  if (!sh) return 0;
  for (size_t i = 0; i < h->peerCount; i++) {   // one of ours already: nothing to say
    const ENetPeer& pe = h->peers[i];
    if (pe.state != ENET_PEER_STATE_DISCONNECTED && pe.address.host == h->receivedAddress.host && pe.address.port == h->receivedAddress.port) return 0;
  }
  char ip[64] = "?"; enet_address_get_host_ip(&h->receivedAddress, ip, sizeof ip);
  if (std::string(ip) == "127.0.0.1" && !sh->tcpRealAddress(h->receivedAddress.port).empty()) return 0;   // (a TCP player's relay: it said so itself)
  const std::string who = std::string(ip) + ":" + std::to_string(h->receivedAddress.port);
  const double now = nowSeconds();
  bool say = false;
  {
    std::lock_guard<std::mutex> lk(g_knockMx);
    auto it = g_knocks.find(who);   // (a new address says so at once, even in the server's first minute)
    if (it == g_knocks.end() || now - it->second > 60) { g_knocks[who] = now; say = true; }
  }
  if (say) sh->serverLog("Heard from " + who + " (someone trying to join)", "");
  return 0;
}
} // namespace



static std::string lowerName(const std::string& s) { return toLower(s); }
static bool validPlayerName(const std::string& n) {
  if (n.empty() || n.size() > 24 || n[0] == ' ' || n.back() == ' ') return false;
  for (char c : n) if (!isalnum((unsigned char)c) && c != '_' && c != '-' && c != ' ') return false;
  return true;
}

ServerHost::ServerHost(Level& lv, HostOptions o) : opts(std::move(o)), level(lv) {
  for (auto& b : reg().blocks) palette.push_back(b.key);
  loadLists();
  netSkinAliases().clear();
  for (auto& [local, payload] : opts.localSkins) if (payload.is_object() && !payload.empty()) {
    const std::string ref = netSkinRef(payload);
    skins[ref] = payload; netSkinAliases()[local] = ref;
  }
}
void ServerHost::addLocalSkin(const std::string& local, const json& payload) {
  if (!payload.is_object() || payload.empty()) return;
  const std::string ref = netSkinRef(payload);
  skins[ref] = payload; netSkinAliases()[local] = ref;
  json one = json::object(); one[ref] = payload;
  toAll(SKINS, {{"s", one}});
}
ServerHost::~ServerHost() {
  // the level may already be gone: stop() (while it's open) saves everyone and says goodbye; this only closes the port
  if (!host) return;
  for (auto& [id, p] : peers) if (p.enet) enet_peer_disconnect_now(p.enet, BYE_CLOSED);
  { std::lock_guard<std::mutex> lk(g_knockMx); g_knockHosts.erase(host); }
  enet_host_destroy(host); host = nullptr;
  lanAnn.stop();
  enetDone();
}

bool ServerHost::start(std::string* err) {
  if (host) return true;
  if (!enetInit()) { if (err) *err = "The network could not start"; return false; }
  for (int p = opts.port; p < opts.port + 10 && !host; p++) {
    ENetAddress a; a.host = ENET_HOST_ANY; a.port = (enet_uint16)p;
    host = enet_host_create(&a, (size_t)std::max(1, opts.maxPlayers) + 4, CHANNELS, 0, 0);
    if (host) boundPort = p;
  }
  if (!host) {
    enetDone();
    if (err) *err = strFormat("No free port between %d and %d", opts.port, opts.port + 9);
    return false;
  }
  { std::lock_guard<std::mutex> lk(g_knockMx); g_knockHosts[host] = this; }
  host->intercept = knockIntercept;
  host->mtu = 1200;   // as the client asks (net/client.cpp)
  if (boundPort != opts.port) serverLog(strFormat("Port %d was taken: listening on %d (friends must use :%d, and the router must forward %d)", opts.port, boundPort, boundPort, boundPort), "warn");
  else serverLog(strFormat("Listening on UDP port %d", boundPort), "");
  // and TCP on the same number: a friend whose game hears nothing over UDP carries on over TCP (some home connections
  // let TCP in from outside but drop UDP). The router must forward this port as TCP too.
  if (tcpRelay.start((u16)boundPort, (u16)boundPort)) serverLog(strFormat("Listening on TCP port %d too, %s (friends can join with only TCP forwarded)", boundPort, tcpRelay.dual ? "IPv4 and IPv6" : "IPv4"), "");
  else serverLog(strFormat("TCP port %d is taken: friends can join over UDP only", boundPort), "warn");
  if (opts.upnp) portMap.start((u16)boundPort);   // (the router asked to let friends in: the answer comes into the log)
  else serverLog("Not asking the router to let friends in from the internet (switched off)", "");
  if (std::string six = internetAddress6(); !six.empty()) serverLog("This computer's IPv6 address: friends can join [" + six + "]:" + std::to_string(boundPort), "");
  if (std::string v = vpnAdvice(boundPort); !v.empty()) serverLog(v, "warn");
  // sounds, puffs and messages of this world reach the players they're near
  visitorWipeLeftovers(level);   // (a visiting ship left on the disk by a crash was never this world's: sim/visitor_ships.h)
  innerFx = level.fx;
  fx = new NetFx(*this, innerFx);
  level.fx = fx;
  ensureWatchers();
  // a screen the world opens for a guest (talking to a villager, a stable...) opens on their game
  if (level.events) for (const char* ev : {"screenOpen", "villagerScreen", "contentScreen"}) {
    const std::string name = ev;
    uiHandles.push_back(level.events->on(name, [this, name](const json& a) {
      if (!a.is_array() || a.empty() || !a[0].is_string()) return true;
      Peer* p = peerByName(a[0].get<std::string>());
      if (!p || !p->ready || !p->enet) return true;   // the host's own player: its own screens open here
      json args = a;   // a container on an entity (saddle bags, a cart's or boat's chest): what's in it goes along
      if (name == "screenOpen" && args.size() > 2 && args[2].is_object() && args[2].contains("entity")) {
        if (json* it = entityContainer(level.entity(args[2].value("entity", 0u)))) args[2]["items"] = *it;
        if (args[2].value("mount", false))   // a mount's gear screen: its saddle and armour slots too (sim/mount_gear.h)
          if (auto* c = dynamic_cast<Creature*>(level.entity(args[2].value("entity", 0u)))) {
            json g = json::array(); for (auto& s : mountGear(*c)) g.push_back(s.toJson());
            args[2]["gear"] = g;
          }
      }
      send(p->enet, UIEV, {{"e", name}, {"a", args}});
      return false;
    }, 50));
  }
  // something the host's world sends every guest (netBroadcast [event, args]): their game hears the same event (moving pieces)
  if (level.events) uiHandles.push_back(level.events->on("netBroadcast", [this](const json& a) {
    if (!a.is_array() || a.size() < 2 || !a[0].is_string()) return true;
    toAll(UIEV, {{"e", a[0]}, {"a", a[1]}});
    return false;
  }, 50));
  if (opts.lan) lanAnn.start();
  serverLog(strFormat("\"%s\" is open on port %d (%s)", opts.name.c_str(), boundPort, level.info.name.c_str()), "good");
  return true;
}

void ServerHost::stop(const std::string& why) {
  if (!host) return;
  tcpRelay.stop();
  portMap.stop();
  if (level.events) for (int h : uiHandles) level.events->off(h);
  uiHandles.clear();
  flushSaves();
  saveAll();
  for (auto& [id, p] : peers) if (p.enet) {
    send(p.enet, KICK, {{"why", why}, {"closed", true}});
    enet_peer_disconnect_later(p.enet, BYE_CLOSED);
  }
  // give the goodbyes a moment to go out
  double t0 = nowSeconds();
  ENetEvent ev;
  while (nowSeconds() - t0 < 0.5 && enet_host_service(host, &ev, 20) >= 0) {
    if (ev.type == ENET_EVENT_TYPE_RECEIVE) enet_packet_destroy(ev.packet);
    bool any = false; for (auto& [id, p] : peers) if (p.enet && p.enet->state != ENET_PEER_STATE_DISCONNECTED) any = true;
    if (!any) break;
  }
  for (auto& [id, p] : peers) { if (p.pl) p.pl->removed = true; if (p.enet) enet_peer_reset(p.enet); }
  peers.clear();
  enet_host_destroy(host); host = nullptr;
  lanAnn.stop();
  if (level.fx == fx) level.fx = innerFx;
  delete fx; fx = nullptr;
  for (auto& [r, w] : level.allRealms()) {
    auto& s = w->systems;
    s.erase(std::remove_if(s.begin(), s.end(), [&](auto& x) { return x.get() == watch.get(); }), s.end());
  }
  watched.clear();
  enetDone();
  serverLog("Server stopped", "");
}

void ServerHost::serverLog(const std::string& text, const std::string& kind) {
  DQ_LOG("[server] %s", text.c_str());
  if (onLog) onLog(text, kind);
  if (logging || !level.events) return;
  logging = true;
  level.events->emit("log", json::array({text, kind}));
  logging = false;
}

json ServerHost::lanInfo() const {
  int n = 0; for (auto& [id, p] : peers) if (p.ready) n++;
  if (!opts.dedicated) n++;
  return {{"world", opts.name}, {"host", opts.hostName}, {"players", n}, {"max", opts.maxPlayers}, {"port", boundPort},
          {"motd", opts.motd}, {"password", !opts.password.empty()}};
}

// ---- lists ----
void ServerHost::loadLists() {
  bans = readJson(level.folder / "bans.json").value_or(json::object());
  if (!bans.is_object()) bans = json::object();
  if (!bans.contains("names")) bans["names"] = json::array();
  if (!bans.contains("ips")) bans["ips"] = json::array();
  ops = readJson(level.folder / "ops.json").value_or(json::array());
  if (!ops.is_array()) ops = json::array();
}
void ServerHost::saveLists() { writeJson(level.folder / "bans.json", bans); writeJson(level.folder / "ops.json", ops); }
static bool inList(const json& a, const std::string& s) { for (auto& v : a) if (v.is_string() && toLower(v.get<std::string>()) == toLower(s)) return true; return false; }
static void removeFrom(json& a, const std::string& s) { json o = json::array(); for (auto& v : a) if (!(v.is_string() && toLower(v.get<std::string>()) == toLower(s))) o.push_back(v); a = o; }

bool ServerHost::isOp(const std::string& name) const { return inList(ops, name); }
void ServerHost::setOp(const std::string& name, bool on) {
  removeFrom(ops, name);
  if (on) ops.push_back(name);
  saveLists();
  tell(name, on ? "You are now an operator: commands are yours to use." : "You are no longer an operator.", "good");
  serverLog((on ? "Made " : "Took operator from ") + name, "");
}
bool ServerHost::ban(const std::string& name, const std::string& why) {
  if (!inList(bans["names"], name)) bans["names"].push_back(name);
  if (Peer* p = peerByName(name)) if (!inList(bans["ips"], p->addr) && p->addr != "127.0.0.1") bans["ips"].push_back(p->addr);
  saveLists();
  kick(name, why.empty() ? "You are banned from this server." : why);
  serverLog("Banned " + name, "warn");
  return true;
}
bool ServerHost::banIp(const std::string& ip) { if (!inList(bans["ips"], ip)) bans["ips"].push_back(ip); saveLists(); for (auto& [id, p] : peers) if (p.addr == ip) kick(p.name, "You are banned from this server."); return true; }
bool ServerHost::pardon(const std::string& s) {
  bool had = inList(bans["names"], s) || inList(bans["ips"], s);
  removeFrom(bans["names"], s); removeFrom(bans["ips"], s);
  saveLists();
  return had;
}

// ---- peers ----
ServerHost::Peer* ServerHost::peerOf(ENetPeer* e) {
  if (!e || !e->data) return nullptr;
  auto it = peers.find((u32)(uintptr_t)e->data);
  return it == peers.end() ? nullptr : &it->second;
}
ServerHost::Peer* ServerHost::peerByName(const std::string& name) {
  for (auto& [id, p] : peers) if (p.hello && !p.left && lowerName(p.name) == lowerName(name)) return &p;
  return nullptr;
}
ServerHost::Peer* ServerHost::peerByEntity(u32 eid) {
  if (!eid) return nullptr;
  for (auto& [id, p] : peers) if (p.eid == eid && !p.left) return &p;
  return nullptr;
}
Player* ServerHost::player(const std::string& name) const {
  for (auto& e : level.entities()) if (!e->removed && e->isPlayer()) { auto* p = static_cast<Player*>(e.get()); if (lowerName(p->name) == lowerName(name)) return p; }
  return nullptr;
}
std::vector<ServerHost::PlayerInfo> ServerHost::players() const {
  std::vector<PlayerInfo> out;
  for (auto& [id, p] : peers) if (p.ready && p.pl && !p.left) {
    PlayerInfo i; i.name = p.name; i.address = p.addr; i.entity = p.eid; i.realm = p.pl->realm; i.pos = p.pl->pos; i.hp = p.pl->hp;
    i.op = isOp(p.name); i.rttMs = p.enet ? p.enet->roundTripTime : 0;
    out.push_back(i);
  }
  return out;
}
std::vector<std::string> ServerHost::playerNames() const {
  std::vector<std::string> v;
  for (auto& e : level.entities()) if (!e->removed && e->isPlayer()) v.push_back(static_cast<Player*>(e.get())->name);
  return v;
}
void ServerHost::toAll(Msg t, const json& m, u32 except, int channel) {
  for (auto& [id, p] : peers) if (p.hello && !p.left && p.enet && id != except) send(p.enet, t, m, channel);
}
void ServerHost::toRealm(Msg t, const json& m, int realm, int channel) {
  for (auto& [id, p] : peers) if (p.hello && !p.left && p.enet && !p.lite && p.pl && (p.pl->realm == realm || (p.realmsOf == p.pl->realm && p.realms.count(realm)))) send(p.enet, t, m, channel);
}

bool ServerHost::kick(const std::string& name, const std::string& why) {
  Peer* p = peerByName(name);
  if (!p) return false;
  std::string w = why.empty() ? "The host removed you from the world." : why;
  if (p->enet) { send(p->enet, KICK, {{"why", w}}); enet_peer_disconnect_later(p->enet, BYE_KICKED); }
  serverLog("Kicked " + p->name + (why.empty() ? "" : " (" + why + ")"), "warn");
  peerLeft(*p);
  return true;
}
void ServerHost::say(const std::string& text, const std::string& from) {
  level.fx->message(0, "[" + from + "] " + text.substr(0, 200), "chat");
}
bool ServerHost::tell(const std::string& name, const std::string& text, const std::string& kind) {
  Player* pl = player(name);
  if (!pl) return false;
  level.fx->message(pl->id, text, kind);
  return true;
}
bool ServerHost::teleport(const std::string& name, vec3 pos, int realm) {
  Player* pl = player(name);
  if (!pl) return false;
  pl->pos = pos; pl->vel = vec3(0); pl->fallDist = 0;
  if (realm >= 0) pl->realm = realm;
  if (!pl->ghost) pl->netPos = pos;
  return true;
}

// under the sea where the land's plan has water over it (the Overworld)
bool ServerHost::underSea(vec3 p) const {
  if (dimOfY(ifloor(p.y)) != DIM_OVERWORLD || !level.gen) return false;
  DimGenerator* g = level.gen->forDim(DIM_OVERWORLD);
  if (!g) return false;
  ColumnSample s; g->sample(ifloor(p.x), ifloor(p.z), s);
  return s.water >= 0 && p.y < dimBase(DIM_OVERWORLD) + s.water;
}
vec3 ServerHost::spawnFor(const std::string& name) {
  if (!opts.dedicated)   // next to the host, like the original
    for (auto& e : level.entities()) if (!e->removed && e->isPlayer() && !e->ghost) return e->pos + vec3(1.2f, 0.2f, 0.6f);
  // a start an older server chose at the middle of the world, often on the sea floor (newcomers saw only black): chosen again
  if (level.info.spawn.y >= 0 && underSea(level.info.spawn)) level.info.spawn.y = -1;
  vec3 sp = chooseWorldSpawn(level);   // (a village's edge or dry land, as a single-player world starts: sim/world_spawn.h)
  int top = level.world().surfaceY(ifloor(sp.x), ifloor(sp.z), dimOfY((int)sp.y));
  if (top > 0) sp.y = (float)top + 1.1f;
  return sp;
}

void ServerHost::refuse(Peer& p, const std::string& why) {
  send(p.enet, REFUSE, {{"why", why}});
  enet_peer_disconnect_later(p.enet, BYE_REFUSED);
  serverLog("Turned away " + (p.name.empty() ? p.addr : p.name) + ": " + why, "warn");
  p.left = true;
}

void ServerHost::welcome(Peer& p, const json& m) {
  std::string name = m.value("name", "");
  p.name = name;
  if (m.value("proto", 0) != PROTO) {
    refuse(p, "The host is playing version " + std::string(DQ_VERSION) + " and you have " + m.value("version", std::string("?")) +
              ". Update so you both have the same one.");
    return;
  }
  if (!validPlayerName(name)) { refuse(p, "Pick a name of letters, numbers, spaces, - or _ (24 at most) in Players & Skins."); return; }
  if (inList(bans["names"], name) || inList(bans["ips"], p.addr)) { refuse(p, "You are banned from this server."); return; }
  if (!opts.password.empty() && m.value("password", "") != opts.password) { refuse(p, m.value("password", "").empty() ? "This server needs a password." : "That password isn't right."); return; }
  int playing = 0; for (auto& [id, q] : peers) if (q.hello && !q.left) playing++;
  if (playing >= opts.maxPlayers) { refuse(p, strFormat("The server is full (%d players). Try again in a while.", opts.maxPlayers)); return; }
  // a name already playing here: the same person back from the same computer takes over; anyone else picks another
  if (Peer* other = peerByName(name)) {
    if (other->addr == p.addr) { if (other->enet) enet_peer_disconnect_now(other->enet, BYE_KICKED); peerLeft(*other, true); }
    else { refuse(p, "Someone called " + other->name + " is already playing here. Pick another name in Players & Skins."); return; }
  }
  for (auto& e : level.entities()) if (!e->removed && e->isPlayer() && !e->ghost && lowerName(static_cast<Player*>(e.get())->name) == lowerName(name)) {
    refuse(p, "The host is called " + name + " too. Pick another name in Players & Skins."); return;
  }
  p.hello = true; p.skin = m.value("skin", ""); p.R = clampv(m.value("R", 6), 2, 32); p.lite = m.value("sub", false);
  // their skin itself: named for the network, drawn here too, and passed to everyone (below, after the welcome)
  json skinNew;
  if (m.contains("skinData") && m["skinData"].is_object() && !m["skinData"].empty() && m["skinData"].dump().size() < 400000) {
    p.skin = netSkinRef(m["skinData"]);
    if (!skins.contains(p.skin)) { skins[p.skin] = m["skinData"]; skinNew[p.skin] = m["skinData"]; }
    // drawn here under its network name, always: the same skin as the host's own was "known" (the host's, under its own
    // local name) and never registered for drawing, so the host saw their friend as the default skin
    if (netSkinHook()) netSkinHook()(p.skin, m["skinData"]);
  }
  p.joinedAt = nowSeconds(); p.lastMeAt = p.joinedAt; p.allowJumpUntil = p.joinedAt + 5;
  // a traveller (sim/traveller.h): their own character and ship, when this world's rule takes travellers (never a couch
  // player: they're the guest's own, in the guest's world)
  const TravelMask mask = travelMaskOf(level.info.rules);
  json trv; std::string tvWhy = mask == TravelMask::Off ? "this world keeps its own characters" : "";
  if (mask != TravelMask::Off && !p.lite && m.contains("tr") && m["tr"].is_object()) trv = travellerSanitize(m["tr"], mask, &tvWhy);
  p.traveller = trv.is_object(); p.tvMask = p.traveller ? mask : TravelMask::Off;
  // their body here: as they left it, or new at spawn
  auto pl = std::make_unique<Player>();
  pl->name = name; pl->skin = p.skin;
  json saved = level.loadPlayer(name);
  p.kept = json();
  if (saved.is_object() && saved.contains("kept")) {   // (the world's own character of theirs, set aside while they came as a traveller)
    p.kept = saved["kept"];
    if (!p.traveller) { json k = p.kept; saved = k; p.kept = json(); }   // (coming the old way again: the world's own back)
  }
  if (p.traveller && saved.is_object() && !saved.contains("traveller") && !saved.contains("kept")) p.kept = saved;   // (first time as a traveller: kept aside)
  bool known = saved.is_object();
  if (known) {
    pl->load(saved); pl->name = name; pl->skin = p.skin.empty() ? pl->skin : p.skin;
    if (pl->realm == REALM_MAIN && underSea(pl->pos)) { pl->pos = spawnFor(name); pl->vel = vec3(0); }   // (left on the sea floor by an older server's start)
  }
  else {
    pl->mode = level.info.mode; pl->pos = spawnFor(name);
    // a world begun aboard the ship: a newcomer starts aboard it (sim/ship.h). Put there now, in the welcome: moved later
    // by the ship's own newcomer step, their game's first word (from the world's spawn) put them back on the home world,
    // under its ground
    int r = 0; vec3 at;
    const bool ownShip = p.traveller && travelCarriesShip(mask) && trv.contains("ship") && trv["ship"].is_object();   // (a traveller comes aboard their own)
    if (!ownShip && shipNewcomerSpot(level, r, at)) { pl->realm = r; pl->pos = at; }
  }
  if (p.traveller) {
    if (known && !saved.contains("traveller")) { json place = pl->save(); travellerBlank(place, mask); pl->load(place); pl->name = name; }   // (nothing of the world's own copy comes along)
    travellerBodyTo(*pl, trv["body"], mask);
    // not a newcomer to this world's ship (sim/ship.cpp would put them aboard it with a beacon and a new multitool): they
    // came in their own
    if (!pl->data.is_object()) pl->data = json::object();
    if (!pl->data.contains("ship") || !pl->data["ship"].is_object()) pl->data["ship"] = json::object();
    // their ship comes with them: it comes down beside ours (or on the land under it), with them aboard
    if (travelCarriesShip(mask) && trv.contains("ship") && trv["ship"].is_object()) {
      int r = -1; vec3 at;
      if (visitorArrive(level, name, trv["ship"], &r, &at) >= 0) { pl->realm = r; pl->pos = at; pl->vel = vec3(0); pl->riding = 0; }
    }
    serverLog(name + " comes as a traveller (" + travelMaskName(mask) + ")", "");
  }
  pl->ghost = true; pl->netPos = pl->pos; pl->netYaw = pl->yaw; pl->id = 0;
  p.pl = static_cast<Player*>(level.spawn(std::move(pl)));
  p.eid = p.pl->id;
  p.aPos = p.pl->pos; p.aVel = p.pl->vel; p.aHp = p.pl->hp; p.aInv = playerInvSig(*p.pl); p.aMode = p.pl->mode; p.aXp = p.pl->xp;
  p.aLevel = p.pl->level; p.aRealm = p.pl->realm; p.aFly = p.pl->flying; p.aDead = p.pl->dead;
  p.meRealm = p.realmsOf = p.pl->realm; p.realms = {p.pl->realm};
  json info = level.info.toJson();
  info.erase("format");
  json w = {{"proto", PROTO}, {"id", p.id}, {"eid", p.eid}, {"info", info}, {"pal", palette}, {"pl", p.pl->save()},
            {"name", opts.name}, {"host", opts.hostName}, {"vd", std::min(p.R, opts.viewDistance)}, {"op", isOp(name)},
            {"dedicated", opts.dedicated}, {"version", DQ_VERSION}};
  if (level.info.data.is_object() && level.info.data.contains("visitors")) w["info"]["data"]["visitors"] = level.info.data["visitors"];   // (travellers' ships: their rooms' makers know them from the start)
  if (p.traveller) w["tv"] = travelMaskName(mask);
  else if (m.contains("tr") && m["tr"].is_object()) w["tvWhy"] = tvWhy;
  send(p.enet, WELCOME, w);
  send(p.enet, SKINS, {{"s", skins}});                              // everyone's skins (theirs too)
  if (!skinNew.empty()) toAll(SKINS, {{"s", skinNew}}, p.id);      // and theirs to everyone else
  // the changed chunks round where they'll start come straight away
  size_t n = 0;
  if (!p.lite) { updateRange(p, true); n = p.ckQ.size(); flushChunks(p, 1 << 30); }
  send(p.enet, CKDONE, {{"n", (int)n}});
  serverLog(name + " is joining from " + p.addr + (p.lite ? " (a couch player)" : ""), "");
}

// what the world keeps of a player: all of them (the old way), or of a traveller only where they stood (the parts they
// brought blanked: they took them home), the world's own character of theirs kept aside
json ServerHost::recordToKeep(Peer& p) {
  json rec = p.pl->save();
  if (!p.traveller) return rec;
  travellerBlank(rec, p.tvMask);
  rec["traveller"] = travelMaskName(p.tvMask);
  if (isVisitorRealm(p.pl->realm)) {   // (aboard their own ship: where it stood, its realm goes with it)
    ShipXform X;
    if (visitorXform(level, p.name, X)) { const glm::dvec3 o = X.toOuter(glm::dvec3(p.pl->pos)); rec["realm"] = X.realm; rec["x"] = o.x; rec["y"] = o.y + 1; rec["z"] = o.z; rec["pos"] = {o.x, o.y + 1, o.z}; }
    else { rec["realm"] = REALM_MAIN; const vec3 sp = spawnFor(p.name); rec["x"] = sp.x; rec["y"] = sp.y; rec["z"] = sp.z; rec["pos"] = {sp.x, sp.y, sp.z}; }
  }
  if (p.kept.is_object()) rec["kept"] = p.kept;
  return rec;
}

void ServerHost::peerLeft(Peer& p, bool quiet) {
  if (p.left && !p.pl) return;
  p.left = true;
  if (p.pl) {
    level.savePlayer(p.name, recordToKeep(p));
    p.pl->removed = true;
    p.pl = nullptr;
    if (p.traveller) {   // a traveller goes with all they brought: their ship too, and the world saved as it is now (what they
                         // took home and what they left here agree, whatever happens to this world after)
      visitorLeave(level, p.name);
      level.save(false);
      serverLog(p.name + " goes home with all they brought", "");
    }
  }
  if (p.ready && !quiet) {
    toAll(PEER, {{"n", p.name}, {"j", 0}}, p.id);
    if (innerFx && !opts.dedicated) innerFx->message(0, p.name + " left the game", "");
    serverLog(p.name + " left", "");
    if (level.events) level.events->emit("leave", json::array({p.name}));
  }
  p.ready = false;
}

void ServerHost::flushSaves() {
  std::vector<u32> want;
  for (auto& [id, p] : peers) if (p.ready && p.enet) { send(p.enet, FLUSH, json::object()); want.push_back(id); p.savedAt = 0; }
  if (want.empty() || !host) return;
  double t0 = nowSeconds();
  ENetEvent ev;
  while (nowSeconds() - t0 < 1.5) {
    if (enet_host_service(host, &ev, 20) > 0) {
      if (ev.type == ENET_EVENT_TYPE_RECEIVE) {
        Peer* p = peerOf(ev.peer); u8 t; json m;
        if (p && parsePacket(ev.packet, t, m) && (t == SAVE || t == BYE)) receive(*p, t, m);
        enet_packet_destroy(ev.packet);
      } else if (ev.type == ENET_EVENT_TYPE_DISCONNECT) { if (Peer* p = peerOf(ev.peer)) { p->enet = nullptr; peerLeft(*p); } }
    }
    bool all = true; for (u32 id : want) { auto it = peers.find(id); if (it != peers.end() && !it->second.left && it->second.savedAt < t0) all = false; }
    if (all) break;
  }
}
void ServerHost::saveAll() { for (auto& [id, p] : peers) if (p.pl && !p.left) level.savePlayer(p.name, recordToKeep(p)); }

// ---- the loop ----
void ServerHost::update(Level& lv, double dt) {
  if (!host) return;
  t += dt;
  for (auto& l : tcpRelay.takeLog()) serverLog(l, "");
  for (auto& l : portMap.takeLog()) serverLog(l, "");
  ensureWatchers();
  diffMirrors();   // first: what the server did to anyone since last time, before their own news overwrites it
  ENetEvent ev;
  int guard = 0;
  while (host && guard++ < 4096 && enet_host_service(host, &ev, 0) > 0) {
    switch (ev.type) {
      case ENET_EVENT_TYPE_CONNECT: {
        Peer p; p.id = nextPeerId++; p.enet = ev.peer; p.addr = peerAddress(ev.peer); p.joinedAt = nowSeconds();
        if (p.addr == "127.0.0.1") if (std::string r = tcpRelay.realAddress(ev.peer->address.port); !r.empty()) p.addr = r;   // (over TCP: who it really is)
        ev.peer->data = (void*)(uintptr_t)p.id;
        enet_peer_timeout(ev.peer, 0, 10000, 30000);   // half a minute without a word: they've gone (NET_SILENT)
        steadyPeer(ev.peer);
        peers[p.id] = p;
        serverLog("A connection from " + p.addr, "");
        break;
      }
      case ENET_EVENT_TYPE_RECEIVE: {
        Peer* p = peerOf(ev.peer); u8 ty = 0; json m;
        if (p && !p->left && parsePacket(ev.packet, ty, m)) {
          try { receive(*p, ty, m); } catch (const std::exception& e) { DQ_WARN("net: message %s from %s: %s", msgName(ty), p->name.c_str(), e.what()); }
        }
        enet_packet_destroy(ev.packet);
        break;
      }
      case ENET_EVENT_TYPE_DISCONNECT: {
        if (Peer* p = peerOf(ev.peer)) {   // (why, for the log: a connection that stopped answering, or one their game shut)
          if (!p->left) serverLog(strFormat("%s's connection ended without a goodbye (%s, %.0f s after connecting; code %u)", p->name.empty() ? p->addr.c_str() : p->name.c_str(),
                              ev.data == 0 ? "their game stopped answering or the line dropped" : "their game shut it", nowSeconds() - p->joinedAt, ev.data), "");
          p->enet = nullptr; peerLeft(*p);
        }
        ev.peer->data = nullptr;
        break;
      }
      default: break;
    }
  }
  for (auto it = peers.begin(); it != peers.end();) {   // gone for good
    if (it->second.left && (!it->second.enet || it->second.enet->state == ENET_PEER_STATE_DISCONNECTED || it->second.enet->state == ENET_PEER_STATE_ZOMBIE)) {
      if (it->second.enet) it->second.enet->data = nullptr;
      it = peers.erase(it);
    } else ++it;
  }
  // changes to chunks that were still loading here when a player made them
  for (size_t i = 0; i < pendingBlocks.size();) {
    auto& b = pendingBlocks[i];
    World* w = level.worldIfOpen(b.realm);
    if (w && w->isLoaded(b.x, b.y, b.z)) { w->setBlock(b.x, b.y, b.z, b.id, b.meta, SetFlags::FromNet | SetFlags::Urgent); }
    else if (t < b.until) { i++; continue; }
    pendingBlocks[i] = pendingBlocks.back(); pendingBlocks.pop_back();
  }
  // the welcome message, a moment after arriving
  for (auto& [id, p] : peers) if (p.ready && p.motdAt > 0 && t >= p.motdAt) {
    p.motdAt = -1;
    if (!opts.motd.empty() && p.enet) send(p.enet, MSG, {{"text", "[Server] " + opts.motd}, {"k", "chat"}});
  }
  flushBlocks();
  for (auto& [k, e] : beQ) {
    auto& [r, x, y, z] = k;
    json a = json::object();
    if (auto it = beAck.find(k); it != beAck.end()) for (auto& [pid, q] : it->second) a[std::to_string(pid)] = q;
    toRealm(BE, {{"rl", r}, {"x", x}, {"y", y}, {"z", z}, {"e", e}, {"a", a}}, r);
  }
  beQ.clear();
  flushEffects();
  if ((tChunks += dt) >= SEND_CHUNKS) {
    tChunks = 0;
    for (int r : liveRealms()) level.world(r);   // (a realm a player just went to: open here, so its chunks can go to them)
    ensureWatchers();
    for (auto& [id, p] : peers) if (p.ready && p.pl && p.enet && !p.lite) { updateRange(p, false); flushChunks(p, 10); }
  }
  if ((tEnts += dt) >= SEND_ENTS) {
    tEnts = std::min(tEnts - SEND_ENTS, SEND_ENTS);   // (kept in step, not drifting by a frame each time)
    const bool all = (++entRound & 1) == 0;   // players every round (20 a second), everything else every other
    std::unordered_map<u32, Snap> snaps;
    bool any = false; for (auto& [id, p] : peers) if (p.ready) any = true;
    if (any) {
      for (auto& e : level.entities()) if (!e->removed && !e->netLocal && (all || e->isPlayer())) {
        Snap sn; sn.s = entitySnapshot(*e); sn.player = e->isPlayer();
        { json h = sn.s; h.erase("ts"); sn.hash = std::hash<std::string>()(h.dump()); }   // (its time alone isn't news)
        if (e->data.is_null() || e->data.empty()) sn.dataHash = 0;
        else if (!sn.player) sn.dataHash = std::hash<std::string>()(e->data.dump());
        else {   // a player's: its running clocks aren't news (the stamina's idle time alone changed it every tick, and every
                 // update of every player went the reliable way with all its data, held up behind any packet lost)
          json d = e->data;
          if (d.is_object()) {
            for (const char* k : {"stamIdle", "sleepT", "spikeT", "singeT", "dreadT", "frozenT", "rubyT", "darkT", "burnT", "lvlScan", "ubAt"}) d.erase(k);
            if (d.contains("fx") && d["fx"].is_object()) for (auto& [k, v] : d["fx"].items()) v = true;   // (which effects, not how long)
          }
          sn.dataHash = std::hash<std::string>()(d.dump());
        }
        snaps.emplace(e->id, std::move(sn));
      }
      for (auto& [id, p] : peers) if (p.ready && p.pl && p.enet && !p.lite) sendEntities(p, snaps, all);
      // the ship's pose while it flies (sim/ship_fly.h), 20 times a second to every guest: aboard, the world outside moves
      // past the glass; watching, the hull moves (now and then while it's parked)
      if (json fl = shipFlightNetState(level); !fl.is_null())
        for (auto& [id, p] : peers) if (p.ready && p.pl && p.enet && !p.lite) send(p.enet, ES, {{"rl", p.pl->realm}, {"l", json::array()}, {"u", 1}, {"fl", fl}}, CH_MOVE, false);
      // travellers' own ships (sim/visitor_ships.h), the same way
      if (json vf = visitorPosesNet(level); !vf.is_null())
        for (auto& [id, p] : peers) if (p.ready && p.pl && p.enet && !p.lite) send(p.enet, ES, {{"rl", p.pl->realm}, {"l", json::array()}, {"u", 1}, {"vf", vf}}, CH_MOVE, false);
    }
  }
  if ((tEnv += dt) >= SEND_ENV) { tEnv = 0; sendEnv(); }
  if (!opts.dedicated) {   // open to LAN: the game streams its own player's land, with our players' places in it (streamAnchors);
                           // every other land a player is in is kept loaded here, round them, however many there are
    std::map<int, std::vector<StreamAnchor>> away;
    liveAnchors(away);
    std::set<int> ours;   // (until the game first asks: its own players' realms are taken to be the ones it streams)
    if (gameStreamed.empty()) for (auto& e : level.entities()) if (!e->removed && e->isPlayer() && !e->ghost) ours.insert(e->realm);
    for (auto& [r, v] : away) {
      auto g = gameStreamed.find(r);
      if (gameStreamed.empty() ? ours.count(r) > 0 : g != gameStreamed.end() && t - g->second < 0.5) continue;   // (the game streams that one)
      level.world(r).stream(v, 2);
    }
  }
  if ((tSave += dt) >= 30) { tSave = 0; saveAll(); }
  lanAnn.update(dt, lanInfo());
  enet_host_flush(host);
}

void ServerHost::streamAnchors(int realm, std::vector<StreamAnchor>& out) {
  gameStreamed[realm] = t;
  for (auto& [id, p] : peers) if (p.hello && !p.left && p.pl && p.pl->realm == realm)
    out.push_back({p.pl->pos, std::min(p.R, opts.viewDistance) + 1, true});
}

std::set<int> ServerHost::liveRealms() const {
  std::set<int> r;
  for (auto& [id, p] : peers) if (p.hello && !p.left && p.pl) r.insert(p.pl->realm);
  return r;
}
void ServerHost::liveAnchors(std::map<int, std::vector<StreamAnchor>>& out) {
  for (int r : liveRealms()) {
    level.world(r);   // (opened here: someone went where nobody had been since the world was opened)
    auto& v = out[r];
    for (auto& [id, p] : peers) if (p.hello && !p.left && p.pl && p.pl->realm == r) v.push_back({p.pl->pos, std::min(p.R, opts.viewDistance) + 1, true});
  }
  // a guest aboard the ship while it flies in a world or stands on it (sim/ship_fly.h): that world round the ship, kept
  // loaded here (its ground under the legs, the land their game draws outside)
  ShipXform X;
  if (liveRealms().count(REALM_SHIP) && shipOuterXform(level, X)) {
    level.world(X.realm);
    out[X.realm].push_back({vec3(X.p), std::min(opts.viewDistance, 8) + 1, true});
  }
  // travellers' own ships (sim/visitor_ships.h): the land under each kept loaded (its legs, coming down, the walk out), and
  // its rooms round it while anyone is near
  for (const std::string& o : visitorOwners(level)) {
    ShipXform V;
    if (!visitorXform(level, o, V)) continue;
    level.world(V.realm);
    out[V.realm].push_back({vec3(V.p), 3, true});
    const int r = visitorRealmOf(level, o);
    if (r >= 0) { level.world(r); out[r].push_back({vec3(V.anchor), 2, false}); }
  }
  // the far ends of portal windows near them (a waystone's gate into another world: its land kept loaded here, sent to them)
  if (PortalSystem* ps = portalSystem(level)) {
    std::map<int, std::vector<StreamAnchor>> far;
    for (auto& [id, p] : peers) if (p.hello && !p.left && p.pl) ps->farAnchors(p.pl->realm, p.pl->pos, std::min(p.R, opts.viewDistance), far);
    for (auto& [r, v] : far) { level.world(r); auto& o = out[r]; o.insert(o.end(), v.begin(), v.end()); }
  }
}

void ServerHost::receive(Peer& p, u8 ty, json& m) {
  if (ty == HELLO) { if (!p.hello) welcome(p, m); return; }
  if (!p.hello || !p.pl) return;
  switch (ty) {
    case ME: applyMe(p, m); break;
    case SAVE: applySave(p, m); break;
    case BLK: applyBlocks(p, m); break;
    case BE: applyBlockEntity(p, m); break;
    case CHAT: hostChat(p, m.value("text", "")); break;
    case HIT: {
      Entity* e = level.entity(m.value("id", 0u));
      float a = m.value("a", 0.f);
      if (!e || e->removed || e == p.pl || a <= 0 || e->realm != p.pl->realm || glm::distance(e->pos, p.pl->pos) > 12 || e->type == "corpse") break;   // (a body can't be hurt)
      if (e->isPlayer() && !opts.pvp) break;
      json src = m.value("s", json::object()); src["attacker"] = p.eid; src["attackerName"] = p.name;
      // gameplay code takes it (returns false = handled); otherwise a plain hit
      if (level.events && !level.events->emit("netHit", json::array({p.name, e->id, a, src}))) break;
      e->hp -= a; e->hurtTime = 0.5f;
      if (e->hp <= 0 && !e->isPlayer()) {
        e->removed = true;
        if (level.events) level.events->emit("mobDeath", json::array({json{{"type", e->type}, {"x", e->pos.x}, {"y", e->pos.y}, {"z", e->pos.z}, {"id", e->id}}, p.name}));
      }
      break;
    }
    case ACT:
      // a guest used a creature (fed, tamed, sheared, saddled, rode, talked to it): the host's game does it with their
      // mirror, as it would for the host's own player; what changes comes back in snapshots and their bags
      // (sim/controller.cpp useOnHost / runGuestUse: creatures, a summoning wand, jars, filters... the same hooks)
      if ((m.value("n", "") == "use" || m.value("n", "") == "useEnt") && p.pl && m.contains("a") && m["a"].is_object()) {
        json a = m["a"]; if (m.value("n", "") == "useEnt") a["k"] = "ent";
        runGuestUse(level, *p.pl, a);
        break;
      }
      if (m.value("n", "") == "entGear" && p.pl && m.contains("a") && m["a"].is_object()) {   // a guest changed their mount's gear
        const json& a = m["a"];
        auto* c = dynamic_cast<Creature*>(level.entity(a.value("id", 0u)));
        if (c && c->alive() && c->owner == p.pl->name && c->realm == p.pl->realm && glm::distance(c->pos, p.pl->pos) < 8 && a.contains("gear") && a["gear"].is_array()) {
          std::vector<ItemStack> g; for (auto& x : a["gear"]) g.push_back(ItemStack::fromJson(x));
          setMountGear(level, *c, g);
        }
        break;
      }
      if (m.value("n", "") == "bookEdit" && p.pl && m.contains("a") && m["a"].is_object()) {   // a guest wrote in a book and quill (ui/held_book.cpp)
        // the host's copy takes the pages (its push of their bag then carries them, so nothing it sends brings old pages back);
        // signed, it becomes a written book by the name the host knows them by
        const json& a = m["a"];
        const int slot = a.contains("slot") && a["slot"].is_number_integer() ? a["slot"].get<int>() : -1;
        if (slot < 0 || slot >= (int)p.pl->inv.size() || p.pl->inv[slot].id != "writable_book" || !a.contains("pages") || !a["pages"].is_array()) break;
        json pg = json::array();
        for (auto& x : a["pages"]) { if (pg.size() >= 100) break; pg.push_back(x.is_string() ? x.get<std::string>().substr(0, 1024) : std::string()); }
        ItemStack& s = p.pl->inv[slot];
        if (a.contains("sign") && a["sign"].is_string() && !a["sign"].get<std::string>().empty()) {
          ItemStack w("written_book", 1); w.tag = json{{"title", a["sign"].get<std::string>().substr(0, 32)}, {"author", p.pl->name}, {"pages", pg}};
          s = w;
        } else { if (!s.tag.is_object()) s.tag = json::object(); s.tag["pages"] = pg; }
        break;
      }
      if (m.value("n", "") == "entInv" && p.pl && m.contains("a") && m["a"].is_object()) {   // a guest changed a container on an entity
        const json& a = m["a"]; Entity* e = level.entity(a.value("id", 0u));
        json* it = entityContainer(e);
        if (it && e->realm == p.pl->realm && glm::distance(e->pos, p.pl->pos) < 8 && a.contains("items") && a["items"].is_array() && a["items"].size() == it->size()) *it = a["items"];
        break;
      }
      if (level.events) level.events->emit("netAction", json::array({p.name, m.value("n", ""), m.value("a", json())}));
      break;
    case SPAWN: {
      json e = m.value("e", json::object());
      std::string type = e.value("type", "");
      if (type.empty() || type == "player") break;
      auto ent = createEntity(type);
      ent->load(e); ent->id = 0; ent->realm = p.pl->realm;
      if (glm::distance(ent->pos, p.pl->pos) > 24) break;
      // a guest's body (sim/corpse.h): theirs, in their skin as everyone knows it (its net name; "me.png" means nothing here)
      if (type == "corpse") { ent->data["of"] = p.name; if (!p.skin.empty()) ent->data["skin"] = p.skin; }
      level.spawn(std::move(ent));
      break;
    }
    case PORTAL: {
      vec3 to = v3(m["to"], p.pl->pos);
      int realm = m.value("rl", p.pl->realm);
      p.allowJumpUntil = t + 5;
      portal(*p.pl, realm, to);
      break;
    }
    case NEED: {
      RCKey k{m.value("rl", 0), m.value("d", 0), m.value("cx", 0), m.value("cz", 0)};
      bool have = false; for (auto& q : p.ckQ) if (q.k == k) { q.force = true; have = true; }
      if (!have) p.ckQ.push_back({k, true, 0});
      break;
    }
    case BYE:
      serverLog(p.name + " is leaving: their game said goodbye (" + m.value("why", std::string("they left the world")) + ")", "");
      if (m.contains("pl")) applySave(p, {{"pl", m["pl"]}, {"base", p.invSeq}});
      if (p.enet) enet_peer_disconnect_later(p.enet, BYE_NORMAL);
      peerLeft(p);
      break;
    default: break;   // newer clients may send more
  }
}

void ServerHost::applyMe(Peer& p, const json& m) {
  Player& pl = *p.pl;
  vec3 np(m.value("x", pl.pos.x), m.value("y", pl.pos.y), m.value("z", pl.pos.z));
  int realm = m.value("rl", pl.realm);
  bool dead = m.value("dead", 0) != 0;
  // its time on their game's clock (put on ours: when they were there); one older than the newest taken in (a ME that
  // came the reliable way with a book's pages, overtaken) gives only its pages
  const double ct = m.value("ct", -1.0);
  if (ct >= 0) {
    p.clock.heard(ct, nowSeconds());
    if (ct <= p.lastCt) {
      if (m.contains("bp") && m["bp"].is_string() && m["bp"].get_ref<const std::string&>().size() < 200000 && m["bp"].get_ref<const std::string&>() != pl.bookPic) { pl.bookPic = m["bp"]; pl.bookPicV++; pl.bookLay = m.value("bl", std::string()).substr(0, 2000); pl.bookPicAt = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
      if (!pl.riding && std::isfinite(np.x) && std::isfinite(np.y) && std::isfinite(np.z) && glm::distance(np, pl.pos) < 16)   // (overtaken on the way: still a place they were, for drawing)
        pl.netSample(ct, nowSeconds(), p.clock.off, np, m.value("r", pl.yaw), m.value("p", pl.pitch), m.value("b", pl.yaw));
      return;
    }
    p.lastCt = ct;
  }
  double now = t, since = std::max(0.05, now - p.lastMeAt);
  p.lastMeAt = now;
  if (!std::isfinite(np.x) || !std::isfinite(np.y) || !std::isfinite(np.z)) return;
  // light checks: no flying across the map (a respawn, a portal or a /tp the server sent are fine)
  float moved = glm::distance(np, pl.pos);
  auto flat = [](vec3 a, vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); };   // a respawn lands near spawn or the bed
  bool jumpOk = now < p.allowJumpUntil || p.aDead || realm != pl.realm || flat(np, level.info.spawn) < 8 ||
                (pl.spawnPoint.y >= 0 && flat(np, pl.spawnPoint) < 8);
  if (moved > 4 + 90 * since && !jumpOk) {
    send(p.enet, SELF, {{"tp", v3(pl.pos)}, {"rl", pl.realm}});
    p.allowJumpUntil = now + 2;
    serverLog(p.name + " moved too quickly!", "warn");
    return;
  }
  if (!pl.riding) pl.pos = pl.netPos = np;
  pl.realm = realm; p.meRealm = realm;
  pl.vel = vec3(m.value("vx", 0.f), m.value("vy", 0.f), m.value("vz", 0.f));
  pl.yaw = pl.netYaw = m.value("r", pl.yaw); pl.pitch = m.value("p", pl.pitch); pl.bodyYaw = m.value("b", pl.yaw);
  // drawn here between the places their game said, at the times it said them (client/session.cpp), and passed on with
  // that time (server_sync.cpp entitySnapshot "ts")
  if (ct >= 0) pl.netSample(ct, nowSeconds(), p.clock.off, pl.pos, pl.yaw, pl.pitch, pl.bodyYaw);   // (their clock's times)
  applyPlayerPose(pl, m, true);   // their swings, digging, bow, glide, ledge, ladder, what's in their arms
  if (m.contains("hd")) {   // what's in their hands and on them now (drawn and passed on; the rules use their saved bags)
    pl.netHands = true;
    pl.netHeld = m.value("hd", std::string()); pl.netHeldModel = m.value("hm", std::string());
    pl.netOffItem = m.value("of", std::string()); pl.netOffItemModel = m.value("om", std::string());
    pl.netArmor = m.contains("ar") && m["ar"].is_array() && m["ar"].size() <= 8 ? m["ar"] : json();
    pl.netSuit = m.contains("su") && m["su"].is_array() && m["su"].size() <= 3 ? m["su"] : json();
    if (m.contains("cl") && m["cl"].is_array() && m["cl"].size() <= 10) pl.netClothes = m["cl"];   // (their clothes: sent when they change)
    // (their dyes and trims, small: a colour and a trim's two names each)
    auto look = [](const json& t) { return t.is_object() && t.dump().size() < 200 ? t : json(); };
    pl.netHeldTag = m.contains("hdt") ? look(m["hdt"]) : json(); pl.netOffTag = m.contains("oft") ? look(m["oft"]) : json();
    pl.netArmorTags = json();
    if (m.contains("art") && m["art"].is_array() && m["art"].size() <= 8) { pl.netArmorTags = json::array(); for (auto& t : m["art"]) pl.netArmorTags.push_back(look(t)); }
  }
  int f = m.value("f", 0);
  pl.onGround = f & 1; pl.inWater = f & 2; pl.sneaking = f & 4; pl.sprinting = f & 8; pl.flying = f & 16; pl.swimming = f & 32; pl.crawling = f & 64;
  pl.packFiring = f & 128; pl.packFlame = pl.packFiring ? clampv(m.value("pl", 1.f), 0.f, 1.6f) : 0.f;   // (their pack's flames: render/pack_flames.h)
  {   // their multitool's beam or a bolt (render/multitool_beam_layer.cpp): drawn only
    const json mb = m.value("mb", json());
    const int mbf = m.value("mbf", 0);
    pl.mtBeam = mbf == 1 && mb.is_array() && mb.size() == 3;
    pl.mtFlash = mbf == 2 ? 0.12f : 0.f;   // (each update says; gone when it says nothing)
    if (mb.is_array() && mb.size() == 3) pl.mtEnd = vec3(mb[0].get<float>(), mb[1].get<float>(), mb[2].get<float>());
  }
  pl.hp = m.value("hp", pl.hp); pl.dead = dead;
  // their roll and shield (sim/combat_rpg.h): what our hits are checked against
  pl.dodgeT = m.value("dg", 0.f); if (pl.dodgeT > 0) pl.dodgeYaw = m.value("dy", pl.dodgeYaw);
  pl.blockT = m.value("bk", 0.f);
  netAttack(pl, m);   // their swing, for drawing (the hits are the host's: sim/combat.cpp)
  if (m.contains("st")) { pl.stamina = p.aStam = m["st"].get<float>(); }
  if (m.contains("ox") && m["ox"].is_array() && m["ox"].size() == 2 && m["ox"][0].is_number() && m["ox"][1].is_number()) { pl.airPct = (u8)std::clamp(m["ox"][0].get<int>(), 0, 100); pl.airFlags = (u8)(m["ox"][1].get<int>() & 63); }
  else { pl.airPct = 100; pl.airFlags = 0; }   // (their air: sim/air_lines.h)
  pl.activity = (u8)(m.value("ac", 0) & 7); pl.typeRate = clampv(m.value("tr", 0.f), 0.f, 40.f);
  // (the guest sends its picture again now and then, in case one was lost: only a new one is news)
  if (m.contains("bp") && m["bp"].is_string() && m["bp"].get_ref<const std::string&>().size() < 200000 && m["bp"].get_ref<const std::string&>() != pl.bookPic) { pl.bookPic = m["bp"]; pl.bookPicV++; pl.bookLay = m.value("bl", std::string()).substr(0, 2000); pl.bookPicAt = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
  pl.stationKind = (i8)m.value("wk", -1);
  if (m.contains("ws") && m["ws"].is_array() && m["ws"].size() == 3) { pl.screenApp = (u8)m["ws"][0].get<int>(); pl.screenSel = (u8)m["ws"][1].get<int>(); pl.screenScroll = (u8)m["ws"][2].get<int>(); } else pl.screenApp = 0;   // at a screen (ui/world_screens.h)
  if (m.contains("wa") && m["wa"].is_array() && m["wa"].size() == 3) pl.workAt = vec3(m["wa"][0].get<float>(), m["wa"][1].get<float>(), m["wa"][2].get<float>());
  pl.workTap = (u8)m.value("wt", (int)pl.workTap);
  pl.bookFlip = (u8)m.value("bf", (int)pl.bookFlip); pl.bookDir = (i8)(m.value("bd", 1) < 0 ? -1 : 1);
  pl.eatAnim = clampv(m.value("ea", 0.f), 0.f, EAT_ANIM); pl.eatT = pl.eatAnim / EAT_ANIM; pl.eatId = pl.eatAnim > 0 ? m.value("ei", std::string()) : std::string();   // (their bite, for the bodies drawn here and the others)
  pl.selected = clampv(m.value("sel", pl.selected), 0, 8);
  // riding: the server put them on a mount (SELF rd) until their game says so it keeps it; after that their game decides
  // (getting off is theirs); what they steer goes to the mount ("ri": forward, strafe, jump, sprint, descend)
  const u32 rd = m.value("rd", 0u);
  if (pl.riding != p.aRide) {   // the host's game changed it since (seated by a use, thrown off): tell them, and wait for it
    p.aRide = pl.riding; p.rideSeen = false;
    send(p.enet, SELF, {{"rd", pl.riding}});
  }
  if (!p.rideSeen) { if (rd == p.aRide) p.rideSeen = true; }
  else { pl.riding = rd; p.aRide = rd; }
  if (pl.riding && m.contains("ri") && m["ri"].is_array() && m["ri"].size() >= 5)
    if (auto* c = dynamic_cast<Creature*>(level.entity(pl.riding)); c && c->riddenBy == pl.id) {
      const json& r = m["ri"];
      c->rideIn = {r[0].get<float>(), r[1].get<float>(), r[2].get<int>() != 0, r[3].get<int>() != 0, r[4].get<int>() != 0};
    }
  // hosting a game we play in: what they're doing, for our screen at the moment their smoothed body gets there (a copy of
  // them drawn in their place: client/session.cpp showReplicas)
  if (!opts.dedicated && ct >= 0) {
    if (!pl.netView) { pl.netView = std::make_shared<Player>(pl); pl.netView->netView.reset(); pl.netView->netViewQ.clear(); }
    pl.netViewQ.push_back({ct, entitySnapshot(pl)});   // (their clock's time, as their body's samples)
    if (pl.netViewQ.size() > 64) pl.netViewQ.pop_front();
  }
  p.aPos = pl.pos; p.aVel = pl.vel; p.aHp = pl.hp; p.aRealm = pl.realm; p.aFly = pl.flying; p.aDead = dead;
  if (!p.ready) {
    p.ready = true; p.motdAt = t + 1.5;
    toAll(PEER, {{"n", p.name}, {"j", 1}}, p.id);
    if (innerFx && !opts.dedicated) innerFx->message(0, p.name + " joined the game", "good");
    serverLog(p.name + " joined the game", "good");
    if (level.events) level.events->emit("join", json::array({p.name}));
  }
}

void ServerHost::applySave(Peer& p, const json& m) {
  p.savedAt = nowSeconds();
  if (!p.pl || !m.contains("pl")) return;
  if (m.value("base", 0) < p.invSeq) return;   // made before our latest change to their bags reached them
  const json& j = m["pl"];
  applyPlayerInv(*p.pl, j);
  Player& pl = *p.pl;
  pl.air = j.value("air", pl.air);
  if (j.contains("stats") && j["stats"].is_object()) pl.stats = j["stats"];
  if (j.contains("spawnPoint")) pl.spawnPoint = v3(j["spawnPoint"], pl.spawnPoint);
  pl.spawnRealm = j.value("spawnRealm", pl.spawnRealm);
  p.aInv = playerInvSig(pl); p.aXp = pl.xp; p.aLevel = pl.level;
}

void ServerHost::hostChat(Peer& p, const std::string& text0) {
  std::string text = text0.substr(0, 200);
  while (!text.empty() && isspace((unsigned char)text.back())) text.pop_back();
  if (text.empty()) return;
  if (text[0] == '/') {
    CommandSource src; src.level = &level; src.player = p.pl; src.name = p.name; src.op = isOp(p.name);
    serverLog(p.name + " used " + text, "");
    std::string out = runCommand(level, src, text);
    if (!out.empty() && p.enet) send(p.enet, MSG, {{"text", out}, {"k", "cmd"}});
    return;
  }
  if (level.events && !level.events->emit("chat", json::array({p.name, text}))) return;
  level.fx->message(0, "<" + p.name + "> " + text, "chat");
  if (p.pl) npcHearChat(level, *p.pl, text);
}

// What the server's own systems did to a remote player's body since their game last told us about it.
void ServerHost::diffMirrors() {
  for (auto& [id, p] : peers) {
    if (!p.ready || !p.pl || p.left || !p.enet) continue;
    Player& pl = *p.pl;
    json s = json::object();
    if (pl.riding != p.aRide) { s["rd"] = pl.riding; p.aRide = pl.riding; p.rideSeen = false; }   // on or off a mount (a guest's use, a death)
    if (pl.riding) p.aPos = pl.pos;   // a mount carries them: their game follows it by itself
    if (glm::distance(pl.pos, p.aPos) > 0.75f || pl.realm != p.aRealm) {
      s["tp"] = v3(pl.pos); s["rl"] = pl.realm; p.allowJumpUntil = t + 3;
      p.aPos = pl.pos; p.aRealm = pl.realm; pl.netPos = pl.pos;
    }
    vec3 dv = pl.vel - p.aVel;
    if (std::hypot(dv.x, dv.z) > 1.0f) { s["kb"] = v3(dv); p.aVel = pl.vel; }
    if (pl.stamina < p.aStam - 0.5f) s["sp"] = std::round((p.aStam - pl.stamina) * 10) / 10;   // a parry here cost them stamina
    p.aStam = pl.stamina;
    if (pl.parryFlash > p.aParry + 0.01f) s["pf"] = pl.parryFlash;
    p.aParry = pl.parryFlash;
    if (pl.guardFlash > p.aGuard + 0.01f) s["gfl"] = pl.guardFlash;   // a blow on their shield (their guard is knocked in)
    p.aGuard = pl.guardFlash;
    if (pl.hp < p.aHp - 0.01f) s["hurt"] = p.aHp - pl.hp;
    else if (pl.hp > p.aHp + 0.01f) s["hp"] = pl.hp;
    p.aHp = pl.hp;
    std::string sig = playerInvSig(pl);
    if (sig != p.aInv) { s["inv"] = playerInvJson(pl); s["inv"]["ca"] = pl.carrying; s["seq"] = ++p.invSeq; p.aInv = sig; p.aXp = pl.xp; p.aLevel = pl.level; }   // (ca: what the host lifted into their arms)
    if (pl.mode != p.aMode) { s["md"] = pl.mode; p.aMode = pl.mode; }
    if (pl.xp != p.aXp || pl.level != p.aLevel) { s["xp"] = pl.xp; s["lv"] = pl.level; p.aXp = pl.xp; p.aLevel = pl.level; }
    if (pl.flying != p.aFly) { s["fl"] = pl.flying; p.aFly = pl.flying; }
    {   // the story's touch on them (the darkness closing in, the dread while he stares): their game draws it
      json sd = json::object();
      for (const char* k : {"darkT", "dreadT", "dreadAll"}) if (pl.data.contains(k) && pl.data[k].is_number()) sd[k] = std::round(pl.data[k].get<float>() * 10) / 10;
      const std::string sig = sd.dump();
      if (sig != p.aStory) { s["sd"] = sd; p.aStory = sig; }
    }
    {   // their deeds' points, kept here (sim/deeds.h): their skill book counts them
      const json dd = pl.data.is_object() && pl.data.contains("deeds") ? pl.data["deeds"] : json();
      const std::string sig = dd.dump();
      if (sig != p.aDeeds) { if (!dd.is_null() || !p.aDeeds.empty()) s["dd"] = dd; p.aDeeds = sig; }
    }
    {   // their jobs from the waystation's board (sim/station_jobs.cpp): their board shows them
      json jb = pl.data.is_object() && pl.data.contains("jobs") ? pl.data["jobs"] : json();
      if (pl.data.is_object() && pl.data.contains("standing")) { if (!jb.is_object()) jb = json::object(); jb["_standing"] = pl.data["standing"]; }   // (their standing rides along)
      const std::string sig = jb.dump();
      if (sig != p.aJobs) { if (!jb.is_null() || !p.aJobs.empty()) s["jb"] = jb; p.aJobs = sig; }
    }
    {   // their settlements' standing, jobs and rented bed (sim/settlements.h): kept here, shown on the folk's sheets
      const json sl = pl.data.is_object() && pl.data.contains("settle") ? pl.data["settle"] : json();
      const std::string sig = sl.dump();
      if (sig != p.aSettle) { if (!sl.is_null() || !p.aSettle.empty()) s["sl"] = sl; p.aSettle = sig; }
    }
    {   // their bank account (sim/wallet.h): kept here, shown on their tablet
      const json bk = walletSync(pl);
      const std::string sig = bk.dump();
      if (sig != p.aBank) { if (!bk.is_null() || !p.aBank.empty()) s["bk"] = bk; p.aBank = sig; }
    }
    if (!s.empty()) send(p.enet, SELF, s);
  }
}

void ServerHost::portal(Player& who, int realm, vec3 to) {
  if (level.events) level.events->emit("portalEnter", json::array({who.name, realm, to.x, to.y, to.z}));
  bool everyone = !level.info.rules.is_object() || level.info.rules.value("portalsTakeEveryone", true);
  if (!everyone) return;
  // everyone in the same land goes too, a little apart (the original's followDim)
  int band = dimOfY((int)who.pos.y), i = 0;
  for (auto& e : level.entities()) {
    if (e->removed || !e->isPlayer() || e.get() == &who || e->realm != who.realm || dimOfY((int)e->pos.y) != band) continue;
    Player& o = *static_cast<Player*>(e.get());
    i++;
    o.pos = to + vec3(1.0f + i * 0.6f, 0, 0.5f); o.realm = realm; o.vel = vec3(0); o.fallDist = 0;
    if (!o.ghost) o.netPos = o.pos;
    if (Peer* p = peerByEntity(o.id)) p->allowJumpUntil = t + 5;
  }
}

} // namespace dq::net
