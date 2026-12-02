#include "core/init.h"
#include "core/registry.h"
#include "world/carve_forms.h"
#include "sim/boss_kit.h"
#include "sim/way_net.h"

namespace dq {

bool initCore(const CoreOptions& o) {
  if (!o.userDirOverride.empty()) setUserDirOverride(o.userDirOverride);
  logSetFile((userDir() / (o.server ? "server.log" : "latest.log")).string());
  DQ_LOG("DokuQuest %s — data %s, user %s", DQ_VERSION, dataDir().string().c_str(), userDir().string().c_str());
  if (!reg().loadBase(dataDir())) return false;
  registerChiselForms();   // slabs and stairs are chiseled blocks now (world/carve_forms.cpp)
  registerWorldTypes();
  registerCommands();
  registerCreatures();
  registerModApi();
  registerWeatherSystem();
  registerShipDebug();   // /ship: the ship for testing (sim/ship_debug.cpp)
  registerTrail();       // the fragment trail: guardians in their arenas, /trail (sim/trail.cpp)
  registerShipSalvage();   // wrecks on the other worlds give up ship parts now and then (sim/ship_salvage.cpp)
  registerSpacePlaces();   // asteroid fields mined by hand, derelicts, traffic and pirates (sim/space_places.h)
  registerSpaceBasics();   // the four basics from every world off home (sim/space_basics.cpp)
  registerShipBuilder();   // the station workshop's builder (sim/ship_builder.h)
  registerHandBuilder();   // ... and by hand at the build pad (sim/ship_build_hands.h)
  registerPortals();
  registerWayNet();       // the waystones' network across the universe: gates with live windows (sim/way_net.h)
  registerMagic();
  registerContent();
  registerGlue();   // moving structures: glue between faces (sim/glue.h)
  registerMovingBodies();   // moving structures: hinges and sliders move their pieces (sim/moving.h)
  registerEndStory();
  registerVillagers();
  registerRedstone();
  registerBossKits();   // imported bosses fight by their own attack tables (sim/boss_kit.cpp)
  registerBossBrains();   // the great foes that had no fight of their own (sim/boss_brains.cpp)
  registerGuardianFights();   // the fragment guardians' comings, phases, great moves and arena devices, over their styles (sim/guardian_fight.cpp)
  registerVillageTheft();   // stealing in villages (sim/village_theft.cpp)
  registerTreasureMaps();   // a treasure map's X and the chest buried there (sim/treasure_maps.cpp)
  registerStrung();         // chains and ropes strung between blocks (sim/strung.cpp)
  registerAttachments();    // parts sharing a cell with its main block (sim/attach_play.h)
  registerItemUses();       // the War Horn, the dragons' armour sets, the capes (sim/item_uses.h)
  registerGuidance();       // the first-time hints and What next (sim/guidance.h)
  registerFallen();         // the fallen adventurers: their bones are their hitboxes (sim/fallen.h)
  return true;
}
void shutdownCore() {}

} // namespace dq
