// net/client.cpp — the guest side of net.js: join (hello / welcome / ckdone), guestMsg, guestTick, applyEntities,
// chunkLoaded (checksums and stale chunks), plus what netsync.js does on a guest (block changes reported, things
// made here handed to the server).
#include "sim/ship_fly.h"
#include "gen/trail.h"
#include "gen/galaxy.h"
#include "world/attach.h"
#include <cstdio>
#include "net/client.h"
#include "core/tool_parts.h"
#include "sim/weather.h"
#include "sim/clothing.h"
#include "sim/creature.h"
#include "net/server_host.h"
#include "world/region.h"
#include "sim/wallet.h"
#include "sim/traveller.h"
#include "sim/visitor_ships.h"
#include "gen/ship_realm.h"
#include <enet/enet.h>
#ifdef _WIN32
#undef near   // windows.h (through enet) defines near and far as nothing
#undef far
#endif
#include <thread>

namespace dq::net {

// Block changes made by this game (the player, its own systems) go to the server; chunks arriving are checked.
class ClientWatch : public WorldSystem {
public:
  explicit ClientWatch(NetClient& c) : cl(c) {}
  const char* name() const override { return "net-client"; }
  void onBlockChanged(World& w, int x, int y, int z, BlockId, BlockId newId) override {
    if (w.realm == cl.tripRealm) cl.tripShipDirty = true;   // (our own ship's rooms changed: the traveller's copy is due)
    if (cl.applying || (w.changeFlags & (SetFlags::NoModify | SetFlags::FromNet))) return;
    std::string r = std::to_string(w.realm);
    json b = json::array({x, y, z, cl.toServer(newId), w.getMeta(x, y, z)});
    if (w.smooth) b.push_back((int)w.getDens(x, y, z));   // a Smooth world's: the cell's land too (an older host ignores it)
    cl.blkOut[r].push_back(std::move(b));
    cl.stats.blocksOut++;
  }
  void onPlaceChanged(World& w, int x, int y, int z) override {   // where a thing sits in its cell (world/placement.h): [x,y,z,"p",rec]
    if (cl.applying || (w.changeFlags & (SetFlags::NoModify | SetFlags::FromNet))) return;
    cl.blkOut[std::to_string(w.realm)].push_back(json::array({x, y, z, "p", placeRecToJson(w.placeRec(x, y, z))}));
    cl.stats.blocksOut++;
  }
  void onLandChanged(World& w, int x, int y, int z) override {   // the land alone (a cube set down, land put back): [x,y,z,"d",dens]
    if (cl.applying || (w.changeFlags & (SetFlags::NoModify | SetFlags::FromNet))) return;
    cl.blkOut[std::to_string(w.realm)].push_back(json::array({x, y, z, "d", (int)w.getDens(x, y, z)}));
    cl.stats.blocksOut++;
  }
  void onAttachmentsChanged(World& w, int x, int y, int z) override {   // (in the blocks' stream, in order with them)
    if (cl.applying || (w.changeFlags & (SetFlags::NoModify | SetFlags::FromNet))) return;
    cl.blkOut[std::to_string(w.realm)].push_back(json::array({x, y, z, "a", attachmentsToJson(w.attachments(x, y, z))}));
    cl.stats.blocksOut++;
  }
  void onBlockEntityChanged(World& w, int x, int y, int z) override {
    if (w.realm == cl.tripRealm) cl.tripShipDirty = true;
    if (cl.applyingBE) return;
    // the blocks changed this frame go first: a station built and filled at once (a forge, a kiln, a pile) would reach the
    // host as contents for a block it hasn't got yet, and the block landing after them would wipe them
    if (const std::string r = std::to_string(w.realm); cl.blkOut.contains(r)) { cl.sendTo(BLK, {{"rl", w.realm}, {"l", cl.blkOut[r]}}); cl.blkOut.erase(r); }
    json* e = w.blockEntity(x, y, z);
    int q = ++cl.beSeq;   // numbered: until the server's copy includes this change, its older news of it is ignored
    cl.bePend[strFormat("%d,%d,%d,%d", w.realm, x, y, z)] = q;
    cl.sendTo(BE, {{"rl", w.realm}, {"x", x}, {"y", y}, {"z", z}, {"e", e ? *e : json()}, {"q", q}});
  }
  void onChunkLoaded(World& w, Chunk& c) override {
    if (cl.applying) return;
    const RCKey k = packChunkKey(w.realm, c.dim, c.cx, c.cz);
    if (cl.stale.erase(k)) { cl.sendTo(NEED, {{"rl", w.realm}, {"d", c.dim}, {"cx", c.cx}, {"cz", c.cz}}); cl.stats.needs++; return; }
    if (cl.fresh.erase(k)) cl.replaceQ.push_back(k);
  }
  NetClient& cl;
};

NetClient::NetClient() {}
NetClient::~NetClient() {
  // the level (and our player) may already be gone: only the connection is closed here (close() says goodbye properly)
  dropTcpTry();
  if (host) {
    if (peer) { if (st == State::Ready) send(peer, BYE, lastSave.is_null() ? json::object() : json{{"pl", lastSave}}); enet_host_flush(host); enet_peer_disconnect_now(peer, BYE_NORMAL); }
    enet_host_destroy(host); host = nullptr; peer = nullptr;
    tcp.reset();   // (before the network is shut: its thread still uses it)
    enetDone();
  }
  tcp.reset();
}

void NetClient::sendTo(Msg ty, const json& m, int channel, bool reliable) {
  if (!peer || (st != State::Ready && st != State::Joining)) return;
  send(peer, ty, m, channel, reliable);
  stats.msgsOut++;
}

// Joining by the host's internet address from the same house: many routers turn the packets round to the host
// without rewriting the sender, so the host's answer comes straight back over the home network, from its home address
// (192.168.x.x:port) instead of the internet one we called. ENet drops any packet from an address other than the
// peer's, so the join hung with "No answer". While the connection is being made, an answer from the same port at
// another address is taken as the host's: the peer moves to that address and carries on from there.
static int ENET_CALLBACK hairpinIntercept(ENetHost* h, ENetEvent*) {
  if (!h || h->peerCount < 1) return 0;
  ENetPeer* pe = &h->peers[0];
  const bool making = pe->state == ENET_PEER_STATE_CONNECTING || pe->state == ENET_PEER_STATE_ACKNOWLEDGING_CONNECT ||
                      pe->state == ENET_PEER_STATE_CONNECTION_PENDING || pe->state == ENET_PEER_STATE_CONNECTION_SUCCEEDED;
  // the home address on the same port (the router turned it round), or the same address on another port (the host's
  // router gave its answer a port of its own: a host with two connections, wired and Wi-Fi, answers out of the other one).
  // ENet still checks the connection's id in the answer, so only the host we called can be let in this way.
  const bool otherHost = h->receivedAddress.port == pe->address.port && h->receivedAddress.host != pe->address.host;
  const bool otherPort = h->receivedAddress.host == pe->address.host && h->receivedAddress.port != pe->address.port;
  if (making && (otherHost || otherPort)) {
    char was[64] = "?", now[64] = "?";
    enet_address_get_host_ip(&pe->address, was, sizeof was); enet_address_get_host_ip(&h->receivedAddress, now, sizeof now);
    DQ_LOG("net: the host answered from %s:%u instead of %s:%u: going on with that", now, (unsigned)h->receivedAddress.port, was, (unsigned)pe->address.port);
    pe->address = h->receivedAddress;
  }
  return 0;   // ENet goes on with it as usual
}

bool NetClient::begin(const JoinOptions& o) {
  opts = o;
  std::string h; int port;
  if (!parseAddress(o.address, h, port)) { err = "That address doesn't look right"; st = State::Failed; return false; }
  if (!enetInit()) { err = "The network could not start"; st = State::Failed; return false; }
  host = enet_host_create(nullptr, 1, CHANNELS, 0, 0);
  if (!host) { enetDone(); err = "The network could not start"; st = State::Failed; return false; }
  host->intercept = hairpinIntercept;
  host->mtu = 1200;   // fits inside VPN tunnels and PPPoE links without being cut in pieces on the way (ENet: 1392)
  ENetAddress a;
  // an IPv6 address (or a name with only IPv6 addresses): ENet's UDP can't reach it, the TCP connection can (net/tcp_relay.cpp)
  if (enet_address_set_host(&a, h.c_str()) != 0) { opts.tcpOnly = true; udpNowhere = true; DQ_LOG("net: %s has no IPv4 address (IPv6, or a name not found yet): trying TCP", h.c_str()); }
  a.port = (enet_uint16)port;
  if (o.testUdpLost || opts.tcpOnly) { enet_address_set_host_ip(&a, "127.0.0.1"); a.port = 9; }   // (UDP goes nowhere: the discard port)
  peer = enet_host_connect(host, &a, CHANNELS, 0);
  if (!peer) { err = "Could not connect to that address"; st = State::Failed; return false; }
  enet_peer_timeout(peer, 0, 10000, 30000);
  st = State::Connecting; startedAt = nowSeconds();
  DQ_LOG("net: connecting to %s:%d (the address typed or picked: %s)", h.c_str(), port, o.address.c_str());
  return true;
}

float NetClient::progress() const {
  switch (st) {
    case State::Connecting: return 0.05f;
    case State::Joining: return expectRecords < 0 ? 0.15f : 0.2f + 0.8f * (expectRecords ? std::min(1.f, (float)gotRecords / expectRecords) : 1.f);
    case State::Ready: return 1;
    default: return 0;
  }
}

void NetClient::dropTcpTry() {
  if (host2) { if (peer2) enet_peer_disconnect_now(peer2, BYE_NORMAL); enet_host_destroy(host2); host2 = nullptr; peer2 = nullptr; tcp.reset(); }
}

NetClient::State NetClient::poll() {
  if (!host || st == State::Ready || st == State::Failed || st == State::Closed) return st;
  ENetEvent ev;
  // the TCP attempt, while the UDP one goes on: the first to get through is kept, the other let go (UDP when both are:
  // it's the better way; the UDP side is looked at first, below, every time)
  auto serviceTcpTry = [&] {
    if (!host2) return;
    bool won = false;
    while (host2 && enet_host_service(host2, &ev, 0) > 0) {
      if (ev.type == ENET_EVENT_TYPE_CONNECT) { won = true; break; }
      if (ev.type == ENET_EVENT_TYPE_RECEIVE) enet_packet_destroy(ev.packet);
      if (ev.type == ENET_EVENT_TYPE_DISCONNECT) { DQ_LOG("net: the TCP attempt was turned away"); dropTcpTry(); return; }
    }
    if (won && st == State::Connecting) {
      if (peer) enet_peer_disconnect_now(peer, BYE_NORMAL);   // (tells the host at once if the UDP side got half way)
      enet_host_destroy(host);
      host = host2; peer = peer2; host2 = nullptr; peer2 = nullptr;
      DQ_LOG("net: the host answered over TCP: going on that way");
      heardAt = nowSeconds();
      st = State::Joining; steadyPeer(peer);
      send(peer, HELLO, {{"proto", PROTO}, {"version", DQ_VERSION}, {"name", opts.name}, {"skin", opts.skin}, {"skinData", opts.skinData}, {"password", opts.password}, {"R", opts.viewDistance}, {"sub", subMode}, {"tr", subMode ? json() : opts.traveller}});
    } else if (won) dropTcpTry();
    else if (tcp && tcp->failed() && host2) { DQ_LOG("net: TCP got no answer either"); dropTcpTry(); }
  };
  while (host && enet_host_service(host, &ev, 0) > 0) {
    heardAt = nowSeconds();   // anything at all from the host: it's there, and the world is still coming
    if (ev.type == ENET_EVENT_TYPE_CONNECT) {
      if (host2) { DQ_LOG("net: the host answered over UDP after all"); dropTcpTry(); }
      st = State::Joining; steadyPeer(peer);
      send(peer, HELLO, {{"proto", PROTO}, {"version", DQ_VERSION}, {"name", opts.name}, {"skin", opts.skin}, {"skinData", opts.skinData}, {"password", opts.password}, {"R", opts.viewDistance}, {"sub", subMode}, {"tr", subMode ? json() : opts.traveller}});
    } else if (ev.type == ENET_EVENT_TYPE_RECEIVE) {
      u8 ty; json m;
      bool ok = parsePacket(ev.packet, ty, m);
      enet_packet_destroy(ev.packet);
      if (!ok) continue;
      stats.msgsIn++;
      if (ty == REFUSE) { err = m.value("why", "The host said no"); st = State::Failed; break; }
      if (ty == WELCOME) onWelcome(m);
      else if (subMode && (ty == CK || ty == CS)) {}   // (a couch player's link: the world comes over the main one)
      else if (ty == CK) { if (m.contains("r") && m["r"].is_binary()) { auto& b = m["r"].get_binary(); storeRecord(m.value("rl", 0), m.value("d", 0), m.value("cx", 0), m.value("cz", 0), std::vector<u8>(b.begin(), b.end()), true); gotRecords++; } }
      else if (ty == CS) { sums[packChunkKey(m.value("rl", 0), m.value("d", 0), m.value("cx", 0), m.value("cz", 0))] = m.value("h", 0u); stats.sumsIn++; }
      else if (ty == SKINS) { if (m.contains("s") && m["s"].is_object() && netSkinHook()) for (auto& [ref, pl] : m["s"].items()) netSkinHook()(ref, pl); }
      else if (ty == CKDONE) { expectRecords = m.value("n", 0); if (!welcomeMsg.is_null()) { st = State::Ready; break; } }
      // anything else before we're in (block changes, entities) is caught up with by the regular updates
    } else if (ev.type == ENET_EVENT_TYPE_DISCONNECT) {
      if (err.empty()) err = st == State::Connecting ? "No answer from that address" : "The host closed the connection";
      st = State::Failed; peer = nullptr; break;
    }
  }
  if (st == State::Connecting) serviceTcpTry();
  const double now = nowSeconds();
  // no answer over UDP: some home connections let TCP in from outside but drop UDP. Try TCP alongside (the UDP attempt
  // goes on too: a host slow to answer over UDP still gets through that way); whichever answers first is kept.
  if (st == State::Connecting && !triedTcp && (opts.tcpAfter >= 0 || opts.tcpOnly) && (opts.tcpOnly || now - startedAt > opts.tcpAfter)) {
    triedTcp = true;
    std::string h; int pt = 0;
    if (parseAddress(opts.address, h, pt)) {
      auto r = std::make_unique<TcpRelayClient>();
      lookupFailed = !r->start(h, (u16)pt);
      if (!lookupFailed) {
        host2 = enet_host_create(nullptr, 1, CHANNELS, 0, 0);
        if (host2) {
          host2->mtu = 1200;
          ENetAddress a; enet_address_set_host_ip(&a, "127.0.0.1"); a.port = r->localPort();
          peer2 = enet_host_connect(host2, &a, CHANNELS, 0);
          if (peer2) { enet_peer_timeout(peer2, 0, 10000, 30000); tcp = std::move(r); startedAt = now; DQ_LOG("net: no answer over UDP yet: trying %s:%d over TCP as well", h.c_str(), pt); }
          else { enet_host_destroy(host2); host2 = nullptr; }
        }
      }
    }
  }
  if (st == State::Connecting && udpNowhere && triedTcp && lookupFailed) { std::string hh; int pp; parseAddress(opts.address, hh, pp); err = "Could not find " + hh; st = State::Failed; }
  if (st == State::Connecting && now - startedAt > opts.timeout) {
    std::string h; int pt = 0; parseAddress(opts.address, h, pt);
    // a home-network address (192.168.x.x, 10.x.x.x, 172.16-31.x.x) only reaches a computer in that same home: from
    // anywhere else (mobile data, another house) the packets go nowhere
    auto privateAddr = [](const std::string& a) {
      int b0 = 0, b1 = 0; if (std::sscanf(a.c_str(), "%d.%d", &b0, &b1) < 2) return false;
      return b0 == 10 || (b0 == 192 && b1 == 168) || (b0 == 172 && b1 >= 16 && b1 <= 31);
    };
    err = privateAddr(h)
      ? "No answer from " + h + ". That's an address inside the host's home: it only works on the host's own Wi-Fi. From mobile data or another house, join by the host's internet address (the host can find it by searching \"what is my IP\")"
      : triedTcp ? "No answer from that address over TCP or UDP. On the internet: the host's router must forward that port (TCP, or TCP and UDP) to the host's computer, and its firewall must let it in"
                 : "No answer from that address. On the internet: the host's router must forward that port (TCP, or TCP and UDP) to the host's computer, and its firewall must let it in";
    st = State::Failed;
  } else if (st == State::Joining && (now - heardAt > opts.quiet || now - startedAt > opts.joinCap)) {
    err = "The host stopped answering while sending the world";
    st = State::Failed;
  }
  if (st == State::Failed) { dropTcpTry(); if (peer) enet_peer_reset(peer); peer = nullptr; DQ_WARN("net: join failed: %s", err.c_str()); }
  if (st == State::Ready) DQ_LOG("net: joined '%s' (%d changed chunks)", serverName.c_str(), gotRecords);
  return st;
}

bool NetClient::connect(const JoinOptions& o) {
  if (!begin(o)) return false;
  while (st == State::Connecting || st == State::Joining) {
    poll();
    if (st == State::Connecting || st == State::Joining) enet_host_service(host, nullptr, 0), std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return st == State::Ready;
}

void NetClient::onWelcome(json& m) {
  welcomeMsg = m;
  myId = m.value("id", 0); myEid = m.value("eid", 0u);
  serverName = m.value("name", "a world"); hostName = m.value("host", "someone");
  op = m.value("op", false); dedicated = m.value("dedicated", true); viewDistance = m.value("vd", opts.viewDistance);
  // block ids: the server's palette, matched to ours by key
  auto& R = reg();
  std::vector<std::string> missing;
  s2l.clear(); l2s.assign(R.blocks.size(), 0);
  if (m.contains("pal")) for (auto& k : m["pal"]) {
    std::string key = k.is_string() ? k.get<std::string>() : "";
    BlockId lid = key.empty() ? AIR : R.blockId(key);
    if (!lid && key != "air" && !key.empty() && missing.size() < 8) missing.push_back(key);
    if (lid && lid < l2s.size() && !l2s[lid]) l2s[lid] = (BlockId)s2l.size();
    s2l.push_back(lid);
  }
  if (!missing.empty()) DQ_WARN("net: the server has blocks this game doesn't (%s...) — they show as air", missing[0].c_str());
  // a traveller taken in (sim/traveller.h): the parts the world's rule lets through are ours to keep while we're here
  tvMask = travelMaskFrom(m.value("tv", std::string("off")));
  if (tvMask == TravelMask::Off && opts.traveller.is_object() && m.contains("tvWhy")) DQ_LOG("net: the host didn't take our traveller: %s", m.value("tvWhy", std::string()).c_str());
  if (expectRecords >= 0) st = State::Ready;
}

// ---- the traveller kept while we're here ----
void NetClient::startTrip(const json& t) {
  if (tvMask == TravelMask::Off || !t.is_object()) return;
  trip = t; tripOn = true; tripSig.clear(); tripAt = -1e9;
  tripCarried = t.contains("ship") && t["ship"].is_object() ? t["ship"].value("chunks", json::array()) : json::array();
  tripRealm = -1; tripShipDirty = true;
}
std::string NetClient::tripChunkKey(int dim, int cx, int cz) { return strFormat("%d,%d,%d", dim, cx, cz); }
// a chunk of our ship's own rooms and the build zone round them (the rest of its realm is empty space: not carried)
bool NetClient::tripInZone(int cx, int cz) {
  if (!lv) return false;
  const ShipLayout& L = visitorLayout(*lv, opts.name);
  for (const ivec3& k : shipZoneChunks(L.lo, L.hi)) if (k.y == cx && k.z == cz) return true;
  return false;
}
// the ship's rooms as this game has them: what it brought, with every chunk the host has sent us since (and our own
// changes to them) in their place
json NetClient::tripChunksNow() {
  std::map<std::string, json> by;
  for (const json& c : tripCarried) if (c.is_object()) by[tripChunkKey(c.value("d", 0), c.value("cx", 0), c.value("cz", 0))] = c;
  World* w = tripRealm >= 0 && lv ? lv->worldIfOpen(tripRealm) : nullptr;
  if (w) for (const std::string& k : tripConfirmed) {
    int d = 0, cx = 0, cz = 0;
    if (std::sscanf(k.c_str(), "%d,%d,%d", &d, &cx, &cz) != 3) continue;
    std::vector<u8> rec;
    if (Chunk* c = w->chunk(d, cx, cz)) rec = encodeChunk(*c);
    else if (w->regionStore()) w->regionStore()->load({d, cx, cz}, rec);
    if (!rec.empty()) by[k] = {{"d", d}, {"cx", cx}, {"cz", cz}, {"r", base64Encode(rec.data(), rec.size())}};
  }
  json a = json::array();
  for (auto& [k, c] : by) a.push_back(c);
  return a;
}
// written whenever what we carry changes, before anything of ours can leave this computer (update() calls it ahead of the
// network's sending); now and then anyway (health, air); force: leaving, or the line lost
void NetClient::keepTraveller(bool force) {
  if (!tripOn || subMode || !me || !lv) return;
  if (tripRealm < 0) tripRealm = visitorRealmOf(*lv, opts.name);
  const bool ship = travelCarriesShip(tvMask) && trip.contains("ship") && trip["ship"].is_object();
  const json rec = ship ? visitorShipRec(*lv, opts.name) : json();
  const std::string sig = playerInvSig(*me) + "|" + walletSync(*me).dump() + "|" + (rec.is_null() ? std::string() : rec.dump()) + (tripShipDirty ? "*" : "");
  const double now = nowSeconds();
  if (!force && sig == tripSig && now - tripAt < 15) return;
  json t = trip;
  t["body"] = travellerBodyOf(*me);
  if (ship) {
    if (rec.is_object()) t["ship"]["rec"] = rec;
    if (tripShipDirty || force || !trip["ship"].contains("chunksNow")) { trip["ship"]["chunksNow"] = tripChunksNow(); tripShipDirty = false; }
    t["ship"]["chunks"] = trip["ship"]["chunksNow"];
    t["ship"].erase("chunksNow");
  }
  const double w0 = nowSeconds();
  if (travellerWrite(opts.name, t, force)) { trip["seq"] = t["seq"]; stats.travellerWrites++; }
  else DQ_WARN("net: the traveller couldn't be written");
  if (nowSeconds() - w0 > 0.05) DQ_WARN("net: writing the traveller took %.0f ms", (nowSeconds() - w0) * 1000);
  tripSig = playerInvSig(*me) + "|" + walletSync(*me).dump() + "|" + (rec.is_null() ? std::string() : rec.dump());
  tripAt = now;
}

LevelInfo NetClient::levelInfo() const {
  LevelInfo li;
  if (welcomeMsg.contains("info")) li.fromJson(welcomeMsg["info"]);
  li.name = welcomeMsg.value("name", li.name);
  li.remote = true;
  return li;
}

void NetClient::storeRecord(int realm, int dim, int cx, int cz, std::vector<u8>&& rec, bool isEarly) {
  stats.records++;
  if (tripOn && isVisitorRealm(realm) && lv && realm == visitorRealmOf(*lv, opts.name) && tripInZone(cx, cz)) { tripConfirmed.insert(tripChunkKey(dim, cx, cz)); tripShipDirty = true; }
  if (!lv) { early.push_back({realm, dim, cx, cz, std::move(rec)}); return; }
  World& w = lv->world(realm);
  const RCKey k = packChunkKey(realm, dim, cx, cz);
  stale.erase(k);
  if (Chunk* c = w.chunk(dim, cx, cz)) {
    applying = true; replaceChunk(w, *c, rec); applying = false;
    if (w.regionStore()) w.regionStore()->store({dim, cx, cz}, std::move(rec));
    return;
  }
  if (w.regionStore()) w.regionStore()->store({dim, cx, cz}, std::move(rec));
  if (!isEarly && w.pendingGeneration() > 0) fresh.insert(k);   // it may be generating right now: put it right when it arrives
}

void NetClient::attach(Level& level) {
  lv = &level;
  // the local player and anything made here get ids the server never uses
  auto marker = std::make_unique<Entity>();
  marker->type = "net_marker"; marker->id = LOCAL_ID_BASE; marker->removed = true; marker->netLocal = true;
  level.spawn(std::move(marker));
  watch = std::make_shared<ClientWatch>(*this);
  for (auto& e : early) storeRecord(e.realm, e.dim, e.cx, e.cz, std::move(e.rec), true);
  early.clear();
  for (auto& [r, w] : level.allRealms()) if (!watched.count(r)) { w->addSystem(watch); watched.insert(r); }
}

void NetClient::findMe() {
  if (subMode) { me = subMe && !subMe->removed ? subMe : nullptr; return; }
  if (me && !me->removed) return;
  me = nullptr;
  for (auto& e : lv->entities()) if (!e->removed && !e->ghost && e->isPlayer() && e->id >= LOCAL_ID_BASE) { me = dynamic_cast<Player*>(e.get()); if (me) break; }
}

void NetClient::update(Level& level, double dt) {
  if (subMode) { updateSub(level, dt); return; }
  if (!lv) attach(level);
  if (!host || st != State::Ready) return;
  t += dt;
  findMe();
  for (auto& [r, w] : level.allRealms()) if (!watched.count(r)) { w->addSystem(watch); watched.insert(r); }
  keepTraveller(false);   // (before anything this frame queued for the host goes out: sim/traveller.h)
  ENetEvent ev;
  int guard = 0;
  while (host && guard++ < 8192 && enet_host_service(host, &ev, 0) > 0) {
    if (ev.type == ENET_EVENT_TYPE_RECEIVE) {
      u8 ty; json m;
      bool ok = parsePacket(ev.packet, ty, m);
      enet_packet_destroy(ev.packet);
      if (!ok) continue;
      stats.msgsIn++;
      try { handle(ty, m); } catch (const std::exception& e) { DQ_WARN("net: message %s: %s", msgName(ty), e.what()); }
    } else if (ev.type == ENET_EVENT_TYPE_DISCONNECT) { disconnected(ev.data); return; }
  }
  if (st != State::Ready) return;
  // records that came while their chunk was being generated here
  for (const RCKey& k : replaceQ) {
    int r, d, cx, cz; unpackChunkKey(k, r, d, cx, cz);
    World* w = level.worldIfOpen(r); Chunk* c = w ? w->chunk(d, cx, cz) : nullptr;
    std::vector<u8> rec;
    if (c && w->regionStore() && w->regionStore()->load({d, cx, cz}, rec)) { applying = true; replaceChunk(*w, *c, rec); applying = false; }
  }
  replaceQ.clear();
  // the server's checksums for untouched chunks: compare once ours has settled
  if ((tSums += dt) >= 0.5 && !sums.empty()) {
    tSums = 0;
    for (auto it = sums.begin(); it != sums.end();) {
      int r, d, cx, cz; unpackChunkKey(it->first, r, d, cx, cz);
      World* w = level.worldIfOpen(r); Chunk* c = w ? w->chunk(d, cx, cz) : nullptr;
      if (c && chunkSettled(*w, *c)) {
        if (!c->modified && chunkHash(*c, &l2s) != it->second) { sendTo(NEED, {{"rl", r}, {"d", d}, {"cx", cx}, {"cz", cz}}); stats.needs++; stats.mismatches++; }
        else if (tripOn && r == tripRealm && tripInZone(cx, cz)) { tripConfirmed.insert(tripChunkKey(d, cx, cz)); tripShipDirty = true; }
        stats.sums++;
        it = sums.erase(it);
      } else ++it;
    }
    if (sums.size() > 20000) sums.clear();
  }
  applyPendingState();   // (the others' state, at the moment their bodies are drawn)
  if (me) {
    // a new land: the old one's ghosts are gone (the server sends this land's)
    if (me->realm != lastRealm) {
      for (auto& e : level.entities()) if (e->ghost && e->realm != me->realm) e->removed = true;
      lastRealm = me->realm;
    }
    // things made here (arrows, dropped items, boats...): the server makes the real ones
    for (auto& e : level.entities()) {
      if (e->removed || e->ghost || e->netLocal || e.get() == me || e->isPlayer() || e->id <= LOCAL_ID_BASE) continue;
      json s = e->save(); s["type"] = e->type;
      sendTo(SPAWN, {{"e", s}});
      e->removed = true;
    }
    if ((tMe += dt) >= SEND_ME) { tMe = std::min(tMe - SEND_ME, SEND_ME); sendMe(); }
    if ((tInv += dt) >= 0.5) {
      tInv = 0;
      std::string sig = playerInvSig(*me);
      if (!invSig.empty() && sig != invSig && saveDue == 0) saveDue = t + 0.7;   // what you carry changed: soon, not in 8 s
      invSig = sig;
    }
    if ((tSave += dt) >= SEND_SAVE || (saveDue > 0 && t >= saveDue)) sendSave();
  }
  if (!blkOut.empty()) {
    for (auto& [r, l] : blkOut.items()) sendTo(BLK, {{"rl", std::stoi(r)}, {"l", l}});
    blkOut = json::object();
  }
  keepTraveller(false);   // (what this frame's news changed, written before it's sent)
  if (host) enet_host_flush(host);
  // the couch players' links; their bodies on the host are drawn here as they are, not as ghosts
  for (size_t i = 0; i < subs.size();) {
    NetClient& c = *subs[i];
    c.update(level, dt);
    if (c.st == State::Ready && c.myEid && hideEids.insert(c.myEid).second)
      if (Entity* e = level.entity(c.myEid)) if (e->ghost) e->removed = true;
    if (c.st == State::Failed || c.st == State::Closed) {
      const std::string who = c.subMe ? c.subMe->name : std::string("A player");
      if (lv && lv->fx) lv->fx->message(0, who + " couldn't stay in the game: " + (c.err.empty() ? c.lostReason : c.err), "bad");
      hideEids.erase(c.myEid); c.close(); subs.erase(subs.begin() + i); continue;
    }
    i++;
  }
}

// ---- couch players ----
bool NetClient::addCouch(Player& p, const json& skinData) {
  if (subMode || st != State::Ready || subFor(p)) return false;
  auto c = std::make_unique<NetClient>();
  c->subMode = true; c->subMe = &p; c->lv = lv;
  JoinOptions o = opts; o.name = p.name; o.skin = p.skin; o.skinData = skinData; o.viewDistance = 2;
  o.tcpOnly = overTcp();   // (our way in was TCP: theirs goes that way at once)
  if (!c->begin(o)) return false;
  DQ_LOG("net: %s joins on a link of their own", p.name.c_str());
  subs.push_back(std::move(c));
  return true;
}
void NetClient::removeCouch(Player& p) {
  for (size_t i = 0; i < subs.size(); i++) if (subs[i]->subMe == &p) {
    hideEids.erase(subs[i]->myEid);
    subs[i]->close(); subs.erase(subs.begin() + i);
    return;
  }
}
NetClient* NetClient::subFor(const Player& p) const {
  for (auto& s : subs) if (s->subMe == &p) return s.get();
  return nullptr;
}
void NetClient::updateSub(Level& level, double dt) {
  lv = &level; findMe();
  if (!host) return;
  if (st == State::Connecting || st == State::Joining) {
    if (poll() != State::Ready || !me) return;
    // their bags and level, as the host kept them for this name (where they stand stays: beside the first player)
    json rec = playerRecord();
    if (rec.is_object()) {
      Player tmp; tmp.load(rec);
      // all of their gear (the backpack, quiver, charm, cape, hook and shield slots too: with only the bags, armour and off hand
      // copied, the next save sent those slots empty and the host emptied its copy of them)
      applyPlayerInv(*me, playerInvJson(tmp));
      me->xp = tmp.xp; me->level = tmp.level; me->mode = tmp.mode;
    }
    invSig = playerInvSig(*me);
    return;
  }
  if (st != State::Ready) return;
  t += dt;
  ENetEvent ev; int guard = 0;
  while (host && guard++ < 4096 && enet_host_service(host, &ev, 0) > 0) {
    if (ev.type == ENET_EVENT_TYPE_RECEIVE) {
      u8 ty; json m;
      bool ok = parsePacket(ev.packet, ty, m);
      enet_packet_destroy(ev.packet);
      if (!ok) continue;
      stats.msgsIn++;
      try {
        if (ty == SELF) applySelf(m);
        else if (ty == FLUSH) sendSave();
        else if (ty == UIEV) { if (level.events && m.contains("e") && m["e"].is_string() && m.contains("a")) level.events->emit(m["e"].get<std::string>(), m["a"]); }
        else if (ty == KICK) { lostReason = m.value("why", "The host removed them from the world."); if (peer) { enet_peer_disconnect_now(peer, BYE_NORMAL); peer = nullptr; } st = State::Closed; }
        // the rest (the world, creatures, weather) comes over the main link
      } catch (const std::exception& e) { DQ_WARN("net: couch link %s: %s", msgName(ty), e.what()); }
    } else if (ev.type == ENET_EVENT_TYPE_DISCONNECT) { disconnected(ev.data); return; }
  }
  if (me) {
    if ((tMe += dt) >= SEND_ME) { tMe = std::min(tMe - SEND_ME, SEND_ME); sendMe(); }
    if ((tInv += dt) >= 0.5) {
      tInv = 0;
      std::string sig = playerInvSig(*me);
      if (!invSig.empty() && sig != invSig && saveDue == 0) saveDue = t + 0.7;
      invSig = sig;
    }
    if ((tSave += dt) >= SEND_SAVE || (saveDue > 0 && t >= saveDue)) sendSave();
  }
  if (host) enet_host_flush(host);
}

void NetClient::sendMe() {
  Player& p = *me;
  int f = (p.onGround ? 1 : 0) | (p.inWater ? 2 : 0) | (p.sneaking ? 4 : 0) | (p.sprinting ? 8 : 0) | (p.flying ? 16 : 0) | (p.swimming ? 32 : 0) | (p.crawling ? 64 : 0) |
          (p.packFiring ? 128 : 0);   // (128: our pack burning, its flame "pl": render/pack_flames.h)
  json m = {{"x", r3(p.pos.x)}, {"y", r3(p.pos.y)}, {"z", r3(p.pos.z)}, {"vx", r3(p.vel.x)}, {"vy", r3(p.vel.y)}, {"vz", r3(p.vel.z)},
            {"r", r3(p.yaw)}, {"p", r3(p.pitch)}, {"b", r3(p.bodyYaw)}, {"rl", p.realm}, {"f", f}, {"hp", std::round(p.hp * 10) / 10},
            {"dead", p.dead ? 1 : 0}, {"sel", p.selected}, {"ct", nowSeconds()}};   // ct: when we were here (our clock: the host draws us by it)
  playerPoseInto(p, m);   // swings, digging, the bow, gliding, a ledge, a ladder, what's in our arms
  if (p.packFiring) m["pl"] = r3(p.packFlame);
  if (p.mtBeam || p.mtFlash > 0) { m["mb"] = json::array({r3(p.mtEnd.x), r3(p.mtEnd.y), r3(p.mtEnd.z)}); m["mbf"] = p.mtBeam ? 1 : 2; }   // (our multitool's beam or a bolt, and where it went: render/multitool_beam_layer.cpp)
  {   // what's in our hands and on us, at once (the host's copy of our bags only changes when we save them)
    const ItemStack& h = p.inv[clampv(p.selected, 0, INV_MAIN - 1)];
    m["hd"] = h.empty() ? std::string() : h.id; if (!h.empty()) if (std::string k = partToolModelKey(h); !k.empty()) m["hm"] = k;
    const bool off = !p.offhand.empty() && !p.offhand[0].empty();
    m["of"] = off ? p.offhand[0].id : std::string(); if (off) if (std::string k = partToolModelKey(p.offhand[0]); !k.empty()) m["om"] = k;
    json ar = json::array(); for (auto& a : p.armor) ar.push_back(a.empty() ? json() : json(a.id)); m["ar"] = ar;
    json su = json::array(); for (auto& a : p.suit) su.push_back(a.empty() ? json() : json(a.id)); m["su"] = su;   // (the space suit: sim/suit.h)
    {   // our clothes (sim/clothing.h): when they change (for half a second: a lost packet), and every two seconds besides
      const json cl = clothesNetJson(p.clothes);
      static size_t lastH = 0; static double changedAt = -1e9, sentAt = -1e9;
      const size_t h = std::hash<std::string>()(cl.dump());
      const double now = nowSeconds();
      if (h != lastH) { lastH = h; changedAt = now; }
      if (now - changedAt < 0.5 || now - sentAt > 2) { m["cl"] = cl; sentAt = now; }
    }
    // (their dyes and trims: the others draw them so)
    if (json t = stackLookTag(h); !t.is_null()) m["hdt"] = std::move(t);
    if (off) if (json t = stackLookTag(p.offhand[0]); !t.is_null()) m["oft"] = std::move(t);
    if (json t = lookTagsOf(p.armor); !t.is_null()) m["art"] = std::move(t);
  }
  // the combat batch (sim/combat_rpg.h): our game rolls and raises the shield, the host's decides the hits, so it has to know
  m["st"] = std::round(p.stamina * 10) / 10;
  if (p.airFlags || p.airPct < 100) m["ox"] = json::array({p.airPct, p.airFlags});   // our air (sim/air_lines.h): the crew's warnings, the cord to our belt
  if (p.dodgeT > 0) { m["dg"] = r3(p.dodgeT); m["dy"] = r3(p.dodgeYaw); }
  if (p.blockT > 0) m["bk"] = r3(p.blockT);
  if (p.atkMove) { m["am"] = p.atkMove; m["at"] = r3(p.atkT); m["ay"] = r3(p.atkYaw); m["ap"] = r3(p.atkPitch); if (p.atkOff) m["ao"] = 1; }   // a swing (sim/attack_moves.h): drawn on the others' screens
  if (p.riding) {
    m["rd"] = p.riding;
    // what we steer it with goes to the host, whose game moves the mount (and us on it)
    if (auto* c = dynamic_cast<Creature*>(lv->entity(p.riding))) { const auto& r = c->rideIn; m["ri"] = json::array({r3(r.fwd), r3(r.strafe), r.jump ? 1 : 0, r.sprint ? 1 : 0, r.descend ? 1 : 0}); }
  }
  if (p.eatAnim > 0) { m["ea"] = r3(p.eatAnim); if (!p.eatId.empty()) m["ei"] = p.eatId; }   // a bite: the others see the food bitten down
  if (p.activity) { m["ac"] = p.activity; if (p.typeRate > 0) m["tr"] = r3(p.typeRate); m["bf"] = p.bookFlip; m["bd"] = p.bookDir; }
  if (p.stationKind >= 0) { m["wk"] = p.stationKind; m["wa"] = json::array({r3(p.workAt.x), r3(p.workAt.y), r3(p.workAt.z)}); m["wt"] = p.workTap; }   // at a station
  if (p.stationKind == 20) m["ws"] = json::array({p.screenApp, p.screenSel, p.screenScroll});   // at a screen: its app, choice, scroll (ui/world_screens.h)
  if (p.bookPicV != sentBookV || (!p.bookPic.empty() && t - sentBookAt > 2.0)) { sentBookV = p.bookPicV; sentBookAt = t; m["bp"] = p.bookPic; m["bl"] = p.bookLay; }   // (their open book's pages, when they change)   // typing, in a menu, dozing (render/activity_layer.cpp)
  // on the movement channel, unreliable (one lost is made good by the next); with a book's pages it's too big for one
  // datagram, so that one goes the reliable way (the host takes only its pages if a newer place came first)
  if (m.contains("bp")) sendTo(ME, m, 1, true);
  else sendTo(ME, m, CH_MOVE, false);
}

void NetClient::sendSave() {
  if (!me) return;
  tSave = 0; saveDue = 0;
  json pl = playerInvJson(*me);
  pl["air"] = me->air; pl["stats"] = me->stats; pl["spawnPoint"] = v3(me->spawnPoint); pl["spawnRealm"] = me->spawnRealm;
  lastSave = pl;
  invSig = playerInvSig(*me);
  sendTo(SAVE, {{"base", invSeq}, {"pl", pl}});
}

void NetClient::handle(u8 ty, json& m) {
  Level& L = *lv;
  switch (ty) {
    case CK:
      if (m.contains("r") && m["r"].is_binary()) { auto& b = m["r"].get_binary(); storeRecord(m.value("rl", 0), m.value("d", 0), m.value("cx", 0), m.value("cz", 0), std::vector<u8>(b.begin(), b.end()), false); }
      break;
    case CS: {
      int r = m.value("rl", 0), d = m.value("d", 0), cx = m.value("cx", 0), cz = m.value("cz", 0);
      sums[packChunkKey(r, d, cx, cz)] = m.value("h", 0u);
      stats.sumsIn++;
      break;
    }
    case BLK: {
      int r = m.value("rl", 0);
      World* w = L.worldIfOpen(r);
      for (auto& b : m["l"]) {
        if (!b.is_array() || b.size() < 5) continue;
        int x = b[0], y = b[1], z = b[2];
        stats.blocksIn++;
        if (b[3].is_string()) {   // the cell's attachments (world/attach.h), or "d": a Smooth world's land alone
          const bool land = b[3] == "d";
          if (w && w->isLoaded(x, y, z)) {
            applying = true;
            if (land) { if (b[4].is_number()) w->setDens(x, y, z, (i8)std::clamp(b[4].get<int>(), -128, 127), SetFlags::FromNet | SetFlags::Urgent); }
            else if (b[3] == "p") w->setPlaceRec(x, y, z, placeRecFromJson(b[4]), SetFlags::FromNet | SetFlags::Urgent);
            else w->setAttachments(x, y, z, attachmentsFromJson(b[4]), SetFlags::FromNet | SetFlags::Urgent);
            applying = false;
          }
          else if (inWorldY(y)) stale.insert(packChunkKey(r, dimOfY(y), x >> 4, z >> 4));
          continue;
        }
        if (w && w->isLoaded(x, y, z)) {
          applying = true;
          w->setBlock(x, y, z, toLocal(b[3].get<u32>()), (u8)b[4].get<int>(), SetFlags::FromNet | SetFlags::Urgent);
          if (b.size() >= 6 && b[5].is_number() && w->smooth) w->setDens(x, y, z, (i8)std::clamp(b[5].get<int>(), -128, 127), SetFlags::FromNet | SetFlags::Urgent);
          applying = false;
        }
        else if (inWorldY(y)) stale.insert(packChunkKey(r, dimOfY(y), x >> 4, z >> 4));   // fetched fresh when it loads
      }
      break;
    }
    case BE: {
      int r = m.value("rl", 0), x = m.value("x", 0), y = m.value("y", 0), z = m.value("z", 0);
      World* w = L.worldIfOpen(r);
      if (!w || !w->isLoaded(x, y, z)) { if (inWorldY(y)) stale.insert(packChunkKey(r, dimOfY(y), x >> 4, z >> 4)); break; }
      std::string k = strFormat("%d,%d,%d,%d", r, x, y, z);
      if (auto it = bePend.find(k); it != bePend.end()) {   // a change of ours the server hasn't taken in yet
        int got = m.contains("a") && m["a"].is_object() ? m["a"].value(std::to_string(myId), 0) : 0;
        if (got < it->second) break;
        bePend.erase(it);
      }
      applyingBE = true; w->setBlockEntity(x, y, z, m.value("e", json())); applyingBE = false;
      break;
    }
    case ES: applyEntities(m); break;
    case SELF: applySelf(m); break;
    case ENV: applyEnv(m); break;
    case FX: applyFx(m); break;
    case MSG: L.fx->message(0, m.value("text", ""), m.value("k", "")); break;
    case SKINS:   // everyone's skins (see netSkinHook)
      if (m.contains("s") && m["s"].is_object() && netSkinHook()) for (auto& [ref, pl] : m["s"].items()) netSkinHook()(ref, pl);
      break;
    case PEER: {
      std::string n = m.value("n", "Someone");
      L.fx->message(0, n + (m.value("j", 0) ? " joined the game" : " left the game"), m.value("j", 0) ? "good" : "");
      break;
    }
    case FLUSH: sendSave(); break;
    case UIEV:   // a screen the host's game opened for us: our UI opens it (the same event as in a game of our own)
      if (L.events && m.contains("e") && m["e"].is_string() && m.contains("a")) L.events->emit(m["e"].get<std::string>(), m["a"]);
      break;
    case KICK:   // let go: don't wait for the connection to wind down
      lostReason = m.value("why", "The host removed you from the world.");
      if (peer) { enet_peer_disconnect_now(peer, BYE_NORMAL); peer = nullptr; }
      st = State::Closed;
      DQ_LOG("net: %s", lostReason.c_str());
      break;
    default: break;   // newer servers may send more
  }
}

void NetClient::applyEntities(const json& m) {
  Level& L = *lv;
  if (m.contains("fl")) shipFlightFromNet(L, m["fl"]);   // (the ship's pose while it flies: sim/ship_fly.h)
  if (m.contains("vf")) visitorPosesFromNet(L, m["vf"]);   // (travellers' ships' poses: sim/visitor_ships.h)
  int realm = m.value("rl", 0);
  if (me && realm != me->realm) return;   // on the way through a portal: that land's news isn't for here
  // the host's clock against ours (net/protocol.h NetClock): what it sends is put on ours by it
  const double st = m.value("st", -1.0), now = nowSeconds();
  if (st >= 0) clock.heard(st, now);
  const bool moveOnly = m.value("u", 0) != 0;   // the movement channel's: news only of things we already have
  if (moveOnly) stats.movesIn++;
  if (m.contains("g")) for (auto& id : m["g"]) if (id.is_number()) goneAt[id.get<u32>()] = st;
  if (goneAt.size() > 4096) goneAt.clear();
  for (auto& s : m["l"]) {
    u32 id = s.value("i", 0u);
    if (!id || id >= LOCAL_ID_BASE || hideEids.count(id)) continue;
    Entity* e = L.entity(id);
    if (e && !e->ghost) continue;
    if (moveOnly) {   // a thing we don't have (yet, or any more): its arrival comes the reliable way, with its data
      if (!e || e->removed) continue;
      if (auto g = goneAt.find(id); g != goneAt.end() && st <= g->second) continue;   // (sent before it went)
    } else goneAt.erase(id);
    vec3 pos(s.value("x", 0.f), s.value("y", 0.f), s.value("z", 0.f));
    float yaw = s.value("r", 0.f), pitch = s.value("p", 0.f), body = s.value("b", yaw);
    std::string type = s.value("t", "");
    bool fresh = false;   // (new here, or back: its state at once)
    if (e && e->removed) { e->removed = false; e->pos = e->netPos = e->prevPos = pos; e->netReset(); fresh = true; pendingState.erase(id); }   // gone and back (out of range and in again)
    if (!e) {
      std::unique_ptr<Entity> ne = type == "player" ? std::make_unique<Player>() : createEntity(type);
      ne->id = id; ne->type = type; ne->ghost = true; ne->realm = realm;
      ne->pos = ne->netPos = ne->prevPos = pos; ne->yaw = ne->netYaw = ne->prevYaw = yaw;
      e = L.spawn(std::move(ne)); fresh = true;
    } else { e->netPos = pos; e->netYaw = yaw; }
    // when it was there: a player's own time ("ts", a guest's ME time as the host has it), else when the host sent it
    const double ts = s.value("ts", st);
    if (st >= 0 && clock.known) e->netSample(ts, now, clock.off, pos, yaw, pitch, body);
    // the rest is its state as it was then. It waits, in time order, until its body is drawn at that moment
    // (sim/net_interp.cpp), so what they do and where they are stay together, as on a split screen. Something new here
    // takes its state at once; news older than the state already shown (overtaken on the way: the movement channel is
    // unsequenced, and the reliable one can lag it) is let go — only its data, which comes no other way, is taken.
    const bool timed = st >= 0 && clock.known;
    const double tl = timed ? ts : now + clock.off;   // (the host's clock, as its samples are)
    if (fresh || !timed) { applyState(e, s); e->netShownT = tl; lastState[id] = s; }
    else if (!e->isPlayer() && tl > e->netShownT) { applyState(e, s); e->netShownT = tl; lastState[id] = s; }   // (a creature's at once: a mount's rider must be its rider here the moment the host says so)
    else if (tl <= e->netShownT) {
      if (s.contains("d")) {
        e->data = s["d"];
        if (auto ls = lastState.find(id); ls != lastState.end()) { json k = ls->second; k.erase("d"); applyState(e, k); }   // (what the state sets in its data, back)
      }
    } else {
      auto& q = pendingState[id];
      auto at = q.end(); while (at != q.begin() && std::prev(at)->first > tl) --at;
      q.insert(at, {tl, s});
    }
  }
  if (m.contains("g")) for (auto& id : m["g"]) if (id.is_number()) { lastState.erase(id.get<u32>()); pendingState.erase(id.get<u32>()); if (Entity* e = L.entity(id.get<u32>())) if (e->ghost) e->removed = true; }
}

// One snapshot entry's state (not its place: sim/net_interp.cpp has that) put on a replica.
void NetClient::applyState(Entity* e, const json& s) {
  applyReplicaState(e, s, myEid, me);

}

// The state that waited for its moment (applyEntities): put on when the replica's body is drawn at that time.
void NetClient::applyPendingState() {
  const double now = nowSeconds();
  for (auto it = pendingState.begin(); it != pendingState.end();) {
    Entity* e = lv ? lv->entity(it->first) : nullptr;
    if (!e || e->removed || !e->ghost) { lastState.erase(it->first); it = pendingState.erase(it); continue; }
    auto& q = it->second;
    const double rt = now + e->netOff - e->netDelay;   // (the host's clock: where its body is drawn)
    while (!q.empty() && (q.front().first <= rt || q.size() > 40)) { applyState(e, q.front().second); e->netShownT = q.front().first; lastState[it->first] = std::move(q.front().second); q.pop_front(); }
    if (q.empty()) it = pendingState.erase(it); else ++it;
  }
}

void NetClient::applySelf(const json& m) {
  findMe();
  if (!me) return;
  Player& p = *me;
  if (m.contains("tp")) { p.pos = p.prevPos = v3(m["tp"], p.pos); p.vel = vec3(0); p.fallDist = 0; p.realm = m.value("rl", p.realm); }
  if (m.contains("kb")) p.vel += v3(m["kb"]);
  if (m.contains("sd") && m["sd"].is_object()) for (const char* k : {"darkT", "dreadT", "dreadAll"}) { if (m["sd"].contains(k)) p.data[k] = m["sd"][k]; else p.data.erase(k); }
  if (m.contains("hurt")) {
    float a = m["hurt"].get<float>();
    p.hp -= a; p.hurtTime = 0.5f;
    if (lv->events) lv->events->emit("netHurt", json::array({a}));
  }
  if (m.contains("hp")) p.hp = m["hp"].get<float>();
  if (m.contains("sp")) p.stamina = std::max(0.f, p.stamina - m["sp"].get<float>());   // a parry the host saw us make (sim/combat_rpg.cpp)
  if (m.contains("pf")) { p.parryFlash = m["pf"].get<float>(); p.blockT = std::max(p.blockT, 0.18f); }   // (past PARRY_WINDOW: one parry per raise)
  if (m.contains("gfl")) p.guardFlash = m["gfl"].get<float>();   // a blow the host saw land on our shield
  if (m.contains("inv")) { applyPlayerInv(p, m["inv"]); invSeq = m.value("seq", invSeq); invSig = playerInvSig(p); }
  if (m.contains("md")) p.mode = m["md"].get<std::string>();
  if (m.contains("fl")) p.flying = m["fl"].get<bool>();
  if (m.contains("rd")) { p.riding = m["rd"].get<u32>(); p.vel = vec3(0); }   // the host put us on a mount (or took us off)
  if (m.contains("xp")) { p.xp = m.value("xp", p.xp); p.level = m.value("lv", p.level); }
  if (m.contains("dd")) { if (!p.data.is_object()) p.data = json::object(); if (m["dd"].is_object()) p.data["deeds"] = m["dd"]; else p.data.erase("deeds"); }   // the host's count of our deeds' points (sim/deeds.h)
  if (m.contains("jb")) {
    if (!p.data.is_object()) p.data = json::object();
    if (m["jb"].is_object()) { json jb = m["jb"]; if (jb.contains("_standing")) { p.data["standing"] = jb["_standing"]; jb.erase("_standing"); } if (!jb.empty()) p.data["jobs"] = jb; }
    else p.data.erase("jobs");
  }   // the host's record of our jobs at the waystation
  if (m.contains("bk")) walletApply(p, m["bk"]);   // the host's record of our bank account (sim/wallet.h)
  if (m.contains("sl")) { if (!p.data.is_object()) p.data = json::object(); if (m["sl"].is_object()) p.data["settle"] = m["sl"]; else p.data.erase("settle"); }   // the host's record of our settlements (sim/settlements.h)
}

void NetClient::applyEnv(const json& m) {
  LevelInfo& I = lv->info;
  // our clock runs on between updates; only a real jump (a night slept through) snaps it
  double time = m.value("time", I.time), d = std::abs(time - I.time);
  if (d > 40 && d < DAY_LEN - 40) I.time = time;
  else I.time += (std::fmod(time - I.time + DAY_LEN * 1.5, DAY_LEN) - DAY_LEN / 2) * 0.5;
  if (I.time < 0) I.time += DAY_LEN;
  if (I.time >= DAY_LEN) I.time -= DAY_LEN;
  I.day = m.value("day", I.day);
  if (m.contains("w") && m["w"].is_object()) {
    if (!I.data.is_object()) I.data = json::object();
    I.data["weather"] = m["w"];
    if (WeatherSystem* W = weatherOf(*lv)) W->applyNet(m["w"]);   // follow the host's weather (it used to be read once, at joining)
  }
  if (m.contains("rules") && m["rules"].is_object()) I.rules = m["rules"];
  if (m.contains("sc") && m["sc"].is_number()) { if (!I.data.is_object()) I.data = json::object(); I.data["stationClock"] = m["sc"]; }   // (the stations' traffic, as the host has it)
  if (m.contains("st") && m["st"].is_object()) {   // the story's state, as the host has it (server_sync.cpp sendEnv)
    if (!I.data.is_object()) I.data = json::object();
    for (const char* k : {"rift", "eggs", "end", "portalDye", "dungeons", "structs", "ship", "galaxy", "spaceplaces", "derelicts", "trail", "farSiteMarks", "visitors", "wayNet", "wayGates", "wayGone"}) { if (m["st"].contains(k)) I.data[k] = m["st"][k]; else I.data.erase(k); }
    if (m["st"].contains("galaxy")) setGalaxyRealms(m["st"]["galaxy"]);   // (the open stars' realms as the host handed them out)
    if (m["st"].contains("trail") && m["st"]["trail"].is_object() && m["st"]["trail"].contains("plan") && !trailPlanPinned((i32)I.seed)) setTrailPlan(m["st"]["trail"]["plan"]);   // (the host's fragment trail: gen/trail.h)
  }
}

void NetClient::applyFx(const json& m) {
  LevelFx& fx = *lv->fx;
  auto P = [](const json& a, int i) { return vec3(a[i].get<float>(), a[i + 1].get<float>(), a[i + 2].get<float>()); };
  if (m.contains("s")) for (auto& s : m["s"]) fx.sound(s[0], P(s, 1), s[4], s.size() > 5 ? s[5].get<float>() : 1.f, s.size() > 6 ? s[6].get<float>() : 1.f);
  if (m.contains("m")) for (auto& s : m["m"]) fx.material(s[0], s[1], P(s, 2));
  if (m.contains("v")) for (auto& s : m["v"]) fx.voice(s[0], s[1], P(s, 2), s.size() > 5 ? s[5].get<float>() : 1.f);
  if (m.contains("p")) for (auto& s : m["p"]) fx.particles(s[0], P(s, 1), s[4], s.size() > 5 ? s[5] : json());
  u32 myEnt = me ? me->id : 0;
  if (m.contains("u")) for (auto& s : m["u"]) fx.soundUi(myEnt, s);
  if (m.contains("k")) for (auto& s : m["k"]) fx.shake(myEnt, s);
}

bool NetClient::chat(Player& by, const std::string& text) {
  if (NetClient* s = subFor(by)) return s->chat(by, text);   // a couch player: on their own link
  sendTo(CHAT, {{"text", text.substr(0, 200)}}); return true;
}
void NetClient::hitEntity(Player& by, u32 id, float amount, const json& src) {
  if (NetClient* s = subFor(by)) { s->hitEntity(by, id, amount, src); return; }
  sendTo(HIT, {{"id", id}, {"a", amount}, {"s", src}});
}
void NetClient::action(Player& by, const std::string& name, const json& args) {
  if (NetClient* s = subFor(by)) { s->action(by, name, args); return; }
  if (name == "useEnt" || name == "use") sendSave();   // our bags as they are now first: the host feeds, tames or saddles with what we hold
  sendTo(ACT, {{"n", name}, {"a", args}});
}
void NetClient::portal(Player& who, int realm, vec3 to) {
  if (NetClient* s = subFor(who)) { s->portal(who, realm, to); return; }
  sendTo(PORTAL, {{"rl", realm}, {"to", v3(to)}});
}
std::vector<std::string> NetClient::playerNames() const {
  std::vector<std::string> v;
  if (lv) for (auto& e : lv->entities()) if (!e->removed && e->isPlayer()) if (auto* p = dynamic_cast<Player*>(e.get())) v.push_back(p->name);
  return v;
}

void NetClient::testCrash() {
  if (host) { if (peer) enet_peer_reset(peer); enet_host_destroy(host); host = nullptr; peer = nullptr; dropTcpTry(); tcp.reset(); enetDone(); }
  tripOn = false; st = State::Closed;
}

void NetClient::disconnected(u32 code) {
  try { keepTraveller(true); } catch (...) {}   // (the line lost: what we have now is the traveller's)
  peer = nullptr;
  if (lostReason.empty())
    lostReason = code == BYE_KICKED ? "The host removed you from the world." : code == BYE_CLOSED ? "The host closed the world." : "Lost the connection to the host.";
  st = State::Closed;
  DQ_LOG("net: %s", lostReason.c_str());
}

void NetClient::close(const std::string& why) {
  for (auto& c : subs) c->close();   // couch players leave with us
  subs.clear(); hideEids.clear();
  if (st == State::Ready) { try { keepTraveller(true); } catch (...) {} }   // (written before our goodbye goes)
  if (host) {
    if (peer && st == State::Ready) {
      if (me && lv) { try { sendSave(); } catch (...) {} }
      send(peer, BYE, lastSave.is_null() ? json::object() : json{{"pl", lastSave}});
      enet_host_flush(host);
      enet_peer_disconnect_later(peer, BYE_NORMAL);
      double t0 = nowSeconds(); ENetEvent ev;
      while (nowSeconds() - t0 < 0.3 && enet_host_service(host, &ev, 20) >= 0) {
        if (ev.type == ENET_EVENT_TYPE_RECEIVE) enet_packet_destroy(ev.packet);
        if (ev.type == ENET_EVENT_TYPE_DISCONNECT) break;
      }
    }
    if (peer) enet_peer_reset(peer);
    enet_host_destroy(host);
    host = nullptr; peer = nullptr;
    dropTcpTry();
    tcp.reset();   // (the TCP connection, if it went that way; before the network is shut: its thread still uses it)
    enetDone();
  }
  if (lv && watch) for (auto& [r, w] : lv->allRealms()) {
    auto& s = w->systems;
    s.erase(std::remove_if(s.begin(), s.end(), [&](auto& x) { return x.get() == watch.get(); }), s.end());
  }
  if (st != State::Failed) st = State::Closed;
  if (!why.empty() && lostReason.empty()) lostReason = why;
}

} // namespace dq::net
