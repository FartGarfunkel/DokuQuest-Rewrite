// gen/register.cpp — world types known to the game. The full port of the original world generator
// registers "default" here (see gen/worldgen.h); "debug" (simple noise) lives in generator.cpp.
#include "core/init.h"
#include "gen/generator.h"
#include "gen/dimgens.h"
#include "gen/structures_api.h"

namespace dq {
// (declared out here: MSVC gives a function declared inside a block the global namespace, so these never linked on Windows)
void registerSkyblockWorldGen();
void registerFlatWorldGen();   // gen/world_types.cpp
void registerDriftWorldGen();  // gen/drift.cpp
void registerShipWorldGen();   // gen/ship_realm.cpp
void registerPlanetWorldGen();   // gen/planet_gen.cpp
void registerSphereWorldGen();   // gen/sphere_gen.cpp
void registerStationWorldGen();   // gen/station_realm.cpp
void registerDerelictWorldGen();   // gen/derelict_realm.cpp
void registerWorldTypes() {
  registerStructures();        // every structure type (gen/structures_register.cpp), before any generator exists
  registerDefaultWorldGen();   // "default", "pocket", "realm" (gen/realms.cpp)
  registerSkyblockWorldGen();   // "skyblock" (gen/skyblock.cpp)
  registerFlatWorldGen();       // "flat" (gen/world_types.cpp); amplified, islands, winter, hell, floating: OverworldGen
  registerDriftWorldGen();      // "drift": the Drift, the side realm REALM_DRIFT (gen/drift.cpp)
  registerShipWorldGen();       // "ship": your ship in orbit, the side realm REALM_SHIP (gen/ship_realm.cpp)
  registerSphereWorldGen();     // "round": a round planet (gen/sphere_gen.cpp, world/cube_sphere.h)
  registerPlanetWorldGen();     // "planet": the home system's other worlds, a realm each (gen/planet_gen.cpp, data/space/bodies.json)
  registerStationWorldGen();    // "station": the waystation in home orbit (gen/station_realm.cpp)
  registerDerelictWorldGen();   // "derelict": a derelict freighter's rooms (gen/derelict_realm.cpp)
}
} // namespace dq
