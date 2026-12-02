// client/session.h — an open world on this device: the level (single player) or a replica
// (multiplayer), the local player, renderers and the frame/tick loop.
#pragma once
#include "sim/level.h"
#include "sim/player.h"
#include "sim/physics.h"
#include "render/frame.h"
#include "render/world_renderer.h"
#include "input/input.h"
#include "ui/screen.h"

namespace dq {

class App;
class SkyRenderer;

// Systems that draw things in the world (entities, particles, LOD, portals, held item, clouds...)
// register with the session; each is called in the matching pass.
// first person: how far the view lags below where it is going up a step (client/play.cpp); the body drawn with it
inline float fpStepLag = 0;

class RenderLayer {
public:
  virtual ~RenderLayer() = default;
  virtual const char* name() const = 0;
  virtual int order() const { return 0; }
  virtual void update(class GameSession& s, double dt) {}
  virtual void drawOpaque(class GameSession& s, const FrameCtx& f) {}
  virtual void drawTranslucent(class GameSession& s, const FrameCtx& f) {}
  virtual void drawOverlay(class GameSession& s, const FrameCtx& f) {}   // after the world (hand, screen effects)
  virtual void drawHud(class GameSession& s) {}                          // ImGui HUD
  virtual void afterPlayerMove(class GameSession& s, double dt) {}       // right after the local player moved, before the camera
  virtual void streamAnchors(class GameSession& s, std::vector<StreamAnchor>& a) {}   // more places to keep loaded in the player's realm
  // draws the realm its frame's camera is in (f.cam.realm), not only the player's: a portal's window into another realm (a
  // waystone's gate to another world, the ship, a station) draws it too (render/portal_view.cpp)
  virtual bool anyRealm() const { return false; }
};
using RenderLayerFactory = std::function<std::shared_ptr<RenderLayer>(class GameSession&)>;
void registerRenderLayer(RenderLayerFactory f);

// ---- split screen (client/split.cpp): up to four people on one device, each with their own player, view, devices and menus.
// The session mirrors the SELECTED local's per-person fields (player, frame, target, viewMode...) so the code written for one
// player keeps working: selectLocal(i) swaps them, enterLocal(i)/leaveLocal() also route input and menus to that person.
struct LocalView { int x = 0, y = 0, w = 1, h = 1; };   // window units (App::width / height), top-left origin
struct LocalPlayer {
  int index = 0;
  Player* player = nullptr;
  FrameCtx frame;
  RayHit target; int viewMode = 0; bool hudHidden = false, debugOverlay = false;
  bool breaking = false; ivec3 breakBlock{0}; float breakProgress = 0;
  LocalView view;
  InputSource src;                                  // keyboard + mouse (the first player) and/or controllers
  std::vector<std::unique_ptr<Screen>> screens;     // this person's own menus (inventory, death...) while the screen is split
  void* ui = nullptr;                               // this viewport's ImGui context
};

class GameSession {
public:
  GameSession(App& app, std::unique_ptr<Level> lv);
  ~GameSession();
  App& app;
  std::unique_ptr<Level> level;
  Player* player = nullptr;           // the local player entity (owned by the level)
  double freshSpawnT = -1;            // a new spawn not yet checked for room to stand (lifted out of the ground once its chunk is in)
  WorldRenderer worldRenderer;
  std::unique_ptr<SkyRenderer> sky;
  FrameCtx frame;
  std::vector<std::shared_ptr<RenderLayer>> layers;
  std::unique_ptr<LevelFx> fx;        // the level's sounds/particles/messages on this device (client/client_fx.h)
  template <class T> T* layer() { for (auto& l : layers) if (auto p = dynamic_cast<T*>(l.get())) return p; return nullptr; }

  World& world() { return level->world(player ? player->realm : REALM_MAIN); }
  void update(double dt);
  void render();
  void drawHud();
  // hosting: the guests' bodies drawn where their smooth view is (on), then put back at their newest place (off)
  void showReplicas(bool on);
  std::vector<std::pair<Entity*, std::array<float, 6>>> shownAt;
  struct Gear { Player* p = nullptr; int sel = 0; ItemStack held, off; std::vector<ItemStack> armor, clothes; };
  std::vector<Gear> shownGear;
  std::vector<std::pair<Player*, std::shared_ptr<Player>>> shownViews;   // (a guest swapped with their drawing copy, Player::netView)
  void save();

  // camera / view
  int viewMode = 0;                   // 0 first person, 1 behind, 2 front (F5)
  bool hudHidden = false, debugOverlay = false;
  RayHit target;                      // block under the crosshair
  double tickAcc = 0;
  double frameMsAvg = 0;   // smoothed frame time (update: the mesh uploads' share of a frame)
  float breakProgress = 0; ivec3 breakBlock{0}; bool breaking = false;
  bool paused() const;

  // split screen
  std::vector<LocalPlayer> locals;    // locals[0] is the first player (keyboard + mouse); `player` etc. mirror locals[cur]
  int cur = 0;
  bool split() const { return locals.size() > 1; }
  void selectLocal(int i);
  void enterLocal(int i);             // select + route input and menus to that person
  void leaveLocal();                  // back to person 0, everything merged
  int addLocal(SDL_JoystickID pad);   // Start on a free controller: -1 when full or not possible
  void removeLocal(int i);
  void layoutLocals();                // viewport rectangles for 1..4 people
  void routeInput();                  // tell Input who owns which controller
  int renderDist() const;             // the user's render distance, capped with more people (game.js renderDist)
  void checkJoin();                   // a free controller pressed Start
  void splitUi();                     // each person's HUD and menus in their own viewport (own ImGui context)
  int userRenderDist = -1;            // settings.renderDist while the capped value is lent to the layers
  bool entered = false;               // enterLocal() swapped that person's menus into App::screens (the shared ones wait in locals[cur].screens)
  bool uiWantsText = false;           // a split-screen viewport has a text box focused (keys must not act in the world)
  u64 joinedFrame = ~0ull;            // the frame a controller joined on (its Start press must not also pause)
  void drawSplitView();               // one person's view in split screen (client/session.cpp)
  void lendRenderDist(bool on);       // with 2+ people: settings.renderDist is the capped value while the world updates / draws
  void freeLocalUi(LocalPlayer& lp);
  void drawNameTags();                // the other people's names over their heads, in the current ImGui context

private:
  void updateLocals(double dt);
  void splitRender();
  void tickLocalPlayer(double dt);
  void spawnPlayer();
};

} // namespace dq
