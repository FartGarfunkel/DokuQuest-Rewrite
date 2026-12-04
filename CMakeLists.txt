cmake_minimum_required(VERSION 3.20)
project(DokuQuest VERSION 1.0.0 LANGUAGES C CXX)
# DokuQuest C++ — game client, launcher (with dedicated server + Mod Studio) and headless server.
set(DQ_VERSION "1.0.0-alpha.42" CACHE STRING "Full game version shown in game and launcher")
# the launcher's own version: always the game's. The launcher holds the dedicated server (all the game's world and network
# code), so every release changes it; an update installs the whole package and the new launcher takes over at its next
# start (launcher/updater.cpp, launcher_main.cpp handOff). (It was set apart once and never raised: updates fetched only
# the game, and the launcher and its server stayed as they were.)
set(DQ_LAUNCHER_VERSION "${DQ_VERSION}")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
option(DQ_WERROR "Treat warnings as errors" OFF)
option(DQ_PORTABLE "Release packages: link libstdc++/libgcc statically on Linux (runs on older and newer distros)" OFF)

find_package(Threads REQUIRED)
add_subdirectory(third_party)

if(MSVC)
  add_compile_options(/utf-8 /MP)
  # windows.h's min/max macros break std::min/std::max; M_PI needs _USE_MATH_DEFINES
  add_compile_definitions(NOMINMAX _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
else()
  set(DQ_WARN -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-sign-compare)
endif()

file(GLOB_RECURSE DQ_CORE_SRC CONFIGURE_DEPENDS
  src/common/*.cpp src/core/*.cpp src/world/*.cpp src/gen/*.cpp src/sim/*.cpp src/net/*.cpp src/mod/*.cpp src/server/*.cpp)
add_library(dqcore STATIC ${DQ_CORE_SRC})
target_include_directories(dqcore PUBLIC src)
target_compile_definitions(dqcore PUBLIC DQ_VERSION="${DQ_VERSION}" DQ_LAUNCHER_VERSION="${DQ_LAUNCHER_VERSION}")
target_compile_options(dqcore PRIVATE ${DQ_WARN})
target_link_libraries(dqcore PUBLIC dq_headers miniz enet miniupnpc quickjs Threads::Threads ${CMAKE_DL_LIBS})
find_library(DQ_CBLAS cblas)
if(DQ_CBLAS)
  target_link_libraries(dqcore PUBLIC ${DQ_CBLAS})
  target_compile_definitions(dqcore PUBLIC DQ_HAS_CBLAS=1)
endif()

file(GLOB_RECURSE DQ_CLIENT_SRC CONFIGURE_DEPENDS
  src/render/*.cpp src/audio/*.cpp src/ui/*.cpp src/input/*.cpp src/assets/*.cpp src/client/*.cpp)
list(FILTER DQ_CLIENT_SRC EXCLUDE REGEX ".*/client/main\\.cpp$")
add_library(dqclient STATIC ${DQ_CLIENT_SRC})
target_compile_options(dqclient PRIVATE ${DQ_WARN})
# glslang is compiled from the sources tools/fetch_deps.sh clones. The optimizer needs SPIRV-Tools,
# which the game does not use (vk_backend asks glslang to skip it).
set(DQ_GLSLANG "${CMAKE_SOURCE_DIR}/third_party/vulkan/glslang")
set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
set(ENABLE_SPVREMAPPER OFF CACHE BOOL "" FORCE)
set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
set(GLSLANG_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(ENABLE_PCH OFF CACHE BOOL "" FORCE)
set(BUILD_EXTERNAL OFF CACHE BOOL "" FORCE)
add_subdirectory("${DQ_GLSLANG}" "${CMAKE_BINARY_DIR}/glslang" EXCLUDE_FROM_ALL)
target_include_directories(dqclient PRIVATE
  "${CMAKE_SOURCE_DIR}/third_party/vulkan/Vulkan-Headers/include"
  "${CMAKE_SOURCE_DIR}/third_party/vulkan/volk"
  "${DQ_GLSLANG}")
# The Vulkan loader is opened at runtime (volk). A build machine does not need libvulkan installed,
# and a player without it keeps the OpenGL renderers.
target_link_libraries(dqclient PUBLIC dqcore glad imgui SDL2::SDL2-static glslang glslang-default-resource-limits)

add_executable(dokuquest src/client/main.cpp)
target_link_libraries(dokuquest PRIVATE dqclient)

file(GLOB_RECURSE DQ_LAUNCHER_SRC CONFIGURE_DEPENDS src/launcher/*.cpp)
add_executable(dokuquest-launcher ${DQ_LAUNCHER_SRC})
target_compile_options(dokuquest-launcher PRIVATE ${DQ_WARN})
target_link_libraries(dokuquest-launcher PRIVATE dqclient)

add_executable(dokuquest-server tools/server_main.cpp)
target_link_libraries(dokuquest-server PRIVATE dqcore)
if(UNIX AND NOT APPLE)   # names in crash backtraces (common.cpp installCrashHandler)
  foreach(t dokuquest dokuquest-launcher dokuquest-server)
    target_link_options(${t} PRIVATE -rdynamic)
  endforeach()
endif()

# terrain generator checks (tools/port/gen_compare.py, timing); not shipped
add_executable(dq-gentool tools/port/gentool.cpp)
target_link_libraries(dq-gentool PRIVATE dqcore)
# headless creature checks (AI, spawning, path finding): ctest or ./build/dq-creature-test
enable_testing()
add_executable(dq-creature-test tools/test/creature_test.cpp)
target_link_libraries(dq-creature-test PRIVATE dqcore)
add_test(NAME creatures COMMAND dq-creature-test)
# every creature: carried, tamed, ridden, swimming (tools/test_mobs.cpp, headless). Run: build/test_mobs [--table]
add_executable(test_mobs tools/test_mobs.cpp)
target_link_libraries(test_mobs PRIVATE dqcore)
add_test(NAME mobs COMMAND test_mobs)
# weapon families and quality (tools/test_weapons.cpp, headless). Run: build/test_weapons
add_executable(test_weapons tools/test_weapons.cpp)
target_link_libraries(test_weapons PRIVATE dqcore)
add_test(NAME weapons COMMAND test_weapons)
# weather particles, sprites, collision (tools/test/weather_test.cpp): pure parts of render/weather_*, no GL context
add_executable(test_weather tools/test/weather_test.cpp)
target_link_libraries(test_weather PRIVATE dqclient)
add_test(NAME weather COMMAND test_weather)
# player animation: blending between states, the poses (tools/test/anim_test.cpp): pure parts of render/char_*, no GL
add_executable(test_anim tools/test/anim_test.cpp)
target_link_libraries(test_anim PRIVATE dqclient)
add_test(NAME anim COMMAND test_anim)
# the low-poly character body (tools/test/lowpoly_test.cpp): parts, pivots, triangle budget, the face; no GL
add_executable(test_lowpoly tools/test/lowpoly_test.cpp)
target_link_libraries(test_lowpoly PRIVATE dqclient)
add_test(NAME lowpoly COMMAND test_lowpoly)
# the character's look record and its clothes (tools/test/look_test.cpp): the record round trip, an old outfit mapped to
# clothes, character files, the clothing items, the layers' order and what hides what, the compositor; no GL
add_executable(test_look tools/test/look_test.cpp)
target_link_libraries(test_look PRIVATE dqclient)
add_test(NAME look COMMAND test_look --userdir ${CMAKE_BINARY_DIR}/test-look-userdir)
# chiseled blocks keep their faces beside chests, barrels, beds... (tools/test/mesher_carve_test.cpp): one section meshed, no GL
add_executable(test_mesher tools/test/mesher_carve_test.cpp)
target_link_libraries(test_mesher PRIVATE dqclient)
add_test(NAME mesher COMMAND test_mesher)
# a Smooth world's land surface (tools/test/land_test.cpp): closed, seamless across sections, joined to cubes; no GL
add_executable(test_cube_sphere tools/test/cube_sphere_test.cpp)
target_link_libraries(test_cube_sphere PRIVATE dqcore)
add_test(NAME cube_sphere COMMAND test_cube_sphere)
add_executable(test_land tools/test/land_test.cpp)
target_link_libraries(test_land PRIVATE dqclient)
add_test(NAME land COMMAND test_land)
# the new shaders compile as GLSL ES 3.00 too (the phone's): tools/check_shader_es.sh (skipped without glslangValidator)
add_test(NAME land_shader_es COMMAND ${CMAKE_SOURCE_DIR}/tools/check_shader_es.sh land.glsl)

# every item used and every block placed/used/broken through the player controller; prints anything odd (tools/sweep.cpp)
add_executable(dq-sweep tools/sweep.cpp)
target_link_libraries(dq-sweep PRIVATE dqcore)

# headless gameplay checks (sim/ only, no graphics): ./build/dq-test-gameplay
add_executable(dq-test-gameplay tools/test_gameplay.cpp)
target_link_libraries(dq-test-gameplay PRIVATE dqcore)

if(WIN32)
  set_target_properties(dokuquest dokuquest-launcher PROPERTIES WIN32_EXECUTABLE ON)
  target_link_libraries(dqcore PUBLIC iphlpapi shell32)   # net/lan.cpp: the network adapters (home address, is a VPN on)
  target_link_libraries(dqclient PUBLIC SDL2::SDL2main)
  # app icon (assets/icon.ico) for the game and the launcher
  target_sources(dokuquest PRIVATE src/launcher/dokuquest.rc)
  target_sources(dokuquest-launcher PRIVATE src/launcher/dokuquest.rc)
endif()
if(DQ_PORTABLE AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  foreach(t dokuquest dokuquest-launcher dokuquest-server)
    target_link_options(${t} PRIVATE -static-libstdc++ -static-libgcc)
  endforeach()
endif()

# Runtime data next to the executables (data/, assets/), copied ONCE by one target every program waits for: a copy
# per program ran in parallel into the same folder and broke the Windows build (MSB3073 on copy_directory)
get_property(DQ_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(DQ_MULTI_CONFIG)
  set(DQ_RUNTIME_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>")
else()
  set(DQ_RUNTIME_DIR "${CMAKE_BINARY_DIR}")
endif()
add_custom_target(dq_runtime_data ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/data ${DQ_RUNTIME_DIR}/data
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets ${DQ_RUNTIME_DIR}/assets
  COMMENT "Copying data/ and assets/ next to the programs")

# Install = one folder with the three programs, data/ and assets/ (tools/package.sh packs it):
#   cmake --install build --prefix dist/DokuQuest
install(TARGETS dokuquest dokuquest-launcher dokuquest-server RUNTIME DESTINATION .)
install(DIRECTORY data assets DESTINATION .)
file(WRITE ${CMAKE_BINARY_DIR}/launcher.version "${DQ_LAUNCHER_VERSION}\n")
install(FILES ${CMAKE_BINARY_DIR}/launcher.version DESTINATION .)
# Multiplayer + mods test (headless): a dedicated server and two scripted clients. Run: build/test_net
add_library(dq_sample_plugin MODULE tools/sample_plugin.c)
target_include_directories(dq_sample_plugin PRIVATE src)
set_target_properties(dq_sample_plugin PROPERTIES PREFIX "" C_VISIBILITY_PRESET hidden)
# Magic, enchanting, brewing, skills and RPG rules (headless). Run: build/test_magic
add_executable(test_magic tools/test_magic.cpp)
target_link_libraries(test_magic PRIVATE dqcore)

add_executable(test_net tools/test_net.cpp)
target_link_libraries(test_net PRIVATE dqcore)
target_compile_definitions(test_net PRIVATE DQ_SAMPLE_PLUGIN="$<TARGET_FILE:dq_sample_plugin>")
add_dependencies(test_net dq_sample_plugin)
# Everyone anywhere at once: wide realm ids over the network, guests in different realms kept apart. Run: build/test_net_realms
add_executable(test_net_realms tools/test_net_realms.cpp)
target_link_libraries(test_net_realms PRIVATE dqcore)
# dq-sfx: offline sound renderer for checking the audio (tools/sfx_render.cpp)
add_executable(dq-sfx tools/sfx_render.cpp)
target_link_libraries(dq-sfx PRIVATE dqclient)
# The ship's and the off-world places' sound (headless): every sound made and in bounds, measured against the references'
# character; the warnings' cadence and ducking; the beds by place; the ship's events raising their sounds. build/test_ship_sounds
add_executable(test_ship_sounds tools/test_ship_sounds.cpp)
target_link_libraries(test_ship_sounds PRIVATE dqclient)
add_dependencies(test_ship_sounds dq_runtime_data)
# The recorded music pieces and effects (tools/port/sound_import.py): loading, streaming, the title's music. build/test_music_pieces
add_executable(test_music_pieces tools/test_music_pieces.cpp)
target_link_libraries(test_music_pieces PRIVATE dqclient)
add_dependencies(test_music_pieces dq_runtime_data)
# The Music Studio's song core (headless): build/test_song <recording.wav>
add_executable(test_song tools/test_song.cpp)
target_link_libraries(test_song PRIVATE dqclient)
# Content features test (headless): maps, fishing, camping, travel, elytra, the stable, places, farming. Run: build/test_content
add_executable(test_content tools/test_content.cpp)
target_link_libraries(test_content PRIVATE dqcore)
target_compile_definitions(test_content PRIVATE DQ_SRC_DIR="${CMAKE_SOURCE_DIR}/src")   # (the dead-end item check reads the sim code)
# Ingot and log piles (headless, sim/piles.h). Run: build/test_piles
add_executable(test_piles tools/test_piles.cpp)
target_link_libraries(test_piles PRIVATE dqcore)
# Moving structures: glue, hinges, sliders, moving bodies (headless, sim/moving.h). Run: build/test_moving
add_executable(test_moving tools/test_moving.cpp)
target_link_libraries(test_moving PRIVATE dqcore)
add_test(NAME piles COMMAND test_piles)
# The immersive progression (headless: the rule, trees, leaves, ground items, knapping, recipes). Run: build/test_immersive
add_executable(test_immersive tools/test_immersive.cpp)
target_link_libraries(test_immersive PRIVATE dqcore)
add_test(NAME immersive COMMAND test_immersive)
# Fire and clay (headless: heat, firepit, firestarter, straw, pottery, pit kiln, charcoal pit). Run: build/test_fire
add_executable(test_fire tools/test_fire.cpp)
target_link_libraries(test_fire PRIVATE dqcore)
add_test(NAME fire COMMAND test_fire)
# Metallurgy (headless: metals, alloys, part tools of any makeup, ores, casting, forge, anvil, bloomery). Run: build/test_metal
add_executable(test_metal tools/test_metal.cpp)
target_link_libraries(test_metal PRIVATE dqcore)
add_test(NAME metal COMMAND test_metal)
# Crafting and materials (headless: saw and lumber, quern, barrel and leather, panning). Run: build/test_materials
add_executable(test_materials tools/test_materials.cpp)
target_link_libraries(test_materials PRIVATE dqcore)
add_test(NAME materials COMMAND test_materials)
# The world (headless: rock layers and ores, cave-ins, crops and plants). Run: build/test_world
add_executable(test_world tools/test_world.cpp)
target_link_libraries(test_world PRIVATE dqcore)
add_test(NAME world COMMAND test_world)
# The built places of terrain 28 (headless: the Labyrinth, the Nether fortress, mineshafts, dungeons: the same from a seed,
# walkable, whole across chunks, buried or seated, real loot; older worlds keep theirs). Run: build/test_structures
add_executable(test_structures tools/test_structures.cpp)
target_link_libraries(test_structures PRIVATE dqcore)
add_test(NAME structures COMMAND test_structures)
# Smooth land worlds (headless: the option, the land's cell data, saving and sending it, generating it in every band,
# walking on it, aiming at it, digging and placing it). Run: build/test_smooth
add_executable(test_smooth tools/test_smooth.cpp)
target_link_libraries(test_smooth PRIVATE dqcore)
add_test(NAME smooth COMMAND test_smooth)
# Moving over Smooth land (headless: down steep slopes and off ledges, into hollows, standing on the land as drawn, never
# laid down on open land). Run: build/test_smooth_move
# the home system's sky from its orbits (sim/celestial.h): the year's sun, the moon's phases and eclipses, planets, stars
add_executable(test_celestial tools/test_celestial.cpp)
target_link_libraries(test_celestial PRIVATE dqcore)
add_test(NAME celestial COMMAND test_celestial)
add_dependencies(test_celestial dq_runtime_data)
# the Sky Kit's system model (sim/system_model.h): every body's look, the sun's way and phases, sizes, locked moons
add_executable(test_sky_kit tools/test_sky_kit.cpp)
target_link_libraries(test_sky_kit PRIVATE dqcore)
add_test(NAME sky_kit COMMAND test_sky_kit)
add_dependencies(test_sky_kit dq_runtime_data)
# The generation core (tools/test_procgen.cpp; docs/superpowers/specs/2026-12-01-procgen-design.md): the seed tree, part
# trees and their picker, the planet record, palettes, terrain layers, placement. Run: build/test_procgen [section...]
add_executable(test_procgen tools/test_procgen.cpp)
target_link_libraries(test_procgen PRIVATE dqcore)
add_test(NAME procgen COMMAND test_procgen)
add_dependencies(test_procgen dq_runtime_data)
# The endless galaxy (tools/test_galaxy.cpp, gen/galaxy.h): the near stars as they were, the same address the same system,
# density and colours, neighbours in a base jump, the bands toward the centre, the jump range, the realm allocator.
# The waystones' network across the universe (tools/test_waystones.cpp, sim/way_net.h): the address, one to a base, the
# list and its costs, a gate from home to the Moon walked through both ways, the station's stone, the ship's, a save.
add_executable(test_waystones tools/test_waystones.cpp)
target_link_libraries(test_waystones PRIVATE dqcore)
add_test(NAME waystones COMMAND test_waystones)
add_dependencies(test_waystones dq_runtime_data)
add_executable(test_galaxy tools/test_galaxy.cpp)
target_link_libraries(test_galaxy PRIVATE dqcore)
add_test(NAME galaxy COMMAND test_galaxy)
add_dependencies(test_galaxy dq_runtime_data)
# The places in a system's space (tools/test_space_places.cpp, gen/asteroids.h, sim/space_places.h): their keys, each
# system's fields and derelict, rocks in clusters at the reference's spacing and what they give, a rock mined on a level.
# The ship never stuck and never struck (tools/test_ship_safety.cpp): the traffic's avoidance, bumps, trips that always end,
# faults mended by hand, a stuck save recovered, pirates' warning and damage.
add_executable(test_ship_safety tools/test_ship_safety.cpp)
target_link_libraries(test_ship_safety PRIVATE dqcore)
add_test(NAME ship_safety COMMAND test_ship_safety)
add_dependencies(test_ship_safety dq_runtime_data)
add_executable(test_space_places tools/test_space_places.cpp)
target_link_libraries(test_space_places PRIVATE dqcore)
add_test(NAME space_places COMMAND test_space_places)
add_dependencies(test_space_places dq_runtime_data)
# The story's fragment trail (tools/test_fragments.cpp, gen/trail.h, sim/trail.h): one fragment system a band, the tenth at
# the Centre; every step reachable with what the steps before it give (the no-deadlock proof); old saves' fragments kept.
add_executable(test_fragments tools/test_fragments.cpp)
target_link_libraries(test_fragments PRIVATE dqcore)
add_test(NAME fragments COMMAND test_fragments)
add_dependencies(test_fragments dq_runtime_data)
add_executable(test_ship tools/test_ship.cpp)
target_link_libraries(test_ship PRIVATE dqcore)
add_test(NAME ship COMMAND test_ship)
add_dependencies(test_ship dq_runtime_data)
# The multitool and the rolled tech upgrades (tools/test_multitool.cpp, core/tech_modules.h): ids roll the same module,
# ranges, sums, a fitted module changing the tool, the class odds, the part pick.
add_executable(test_multitool tools/test_multitool.cpp)
target_link_libraries(test_multitool PRIVATE dqcore)
add_test(NAME multitool COMMAND test_multitool)
add_dependencies(test_multitool dq_runtime_data)
# Floating in no gravity (tools/test_space_move.cpp, sim/flight_model.h, sim/space_move.cpp): thrust, the dampers stopping
# you and cancelling drift, drift with them off, boost, fuel, a dry pack.
add_executable(test_space_move tools/test_space_move.cpp)
target_link_libraries(test_space_move PRIVATE dqcore)
add_test(NAME space_move COMMAND test_space_move)
add_dependencies(test_space_move dq_runtime_data)
# The ship's free flight (tools/test_ship_flight.cpp, sim/ship_flight.h, sim/ship_fly.cpp): take-off, hover, cruise, boost,
# steering, landing and its refusals, space, the pulse drive, the handovers between the land and the globe, the helm.
# Run: build/test_ship_flight
add_executable(test_ship_flight tools/test_ship_flight.cpp)
target_link_libraries(test_ship_flight PRIVATE dqcore)
add_test(NAME ship_flight COMMAND test_ship_flight)
add_dependencies(test_ship_flight dq_runtime_data)
# The bank account (tools/test_wallet.cpp, sim/wallet.h): coins cashed in and drawn out, the station dealing in the account,
# a guest's own account, an old save keeping its coins.
add_executable(test_wallet tools/test_wallet.cpp)
target_link_libraries(test_wallet PRIVATE dqcore)
add_test(NAME wallet COMMAND test_wallet)
add_dependencies(test_wallet dq_runtime_data)
# The stations (tools/test_station.cpp): each system's picked from the variants, its outside round its rooms and its mouth
# square with the tube, its place in the system real; its rooms, services, folk, market and traffic.
add_executable(test_station tools/test_station.cpp)
target_link_libraries(test_station PRIVATE dqclient)
add_test(NAME station COMMAND test_station)
add_dependencies(test_station dq_runtime_data)
# A station with people in it (tools/test_station_life.cpp): its folk, its market, its traffic, on a level.
add_executable(test_station_life tools/test_station_life.cpp)
target_link_libraries(test_station_life PRIVATE dqcore)
add_test(NAME station_life COMMAND test_station_life)
add_dependencies(test_station_life dq_runtime_data)
# The first hours (tools/test_first_hour.cpp): the debris sites within the reference's opening distances, the starting
# system's repair metals near each landing ground, the ship era's story and objective, the scanner's ping, off the trail
add_executable(test_first_hour tools/test_first_hour.cpp)
target_link_libraries(test_first_hour PRIVATE dqcore)
add_test(NAME first_hour COMMAND test_first_hour)
add_dependencies(test_first_hour dq_runtime_data)
# The fights on the fragment trail against the gear of each step (tools/test_fight_balance.cpp): the guardians, a world's
# own boss, the pirates and a derelict's hazards, both ways (a standing player's time to die, a firing player's time to kill)
add_executable(test_fight_balance tools/test_fight_balance.cpp)
target_link_libraries(test_fight_balance PRIVATE dqcore)
add_test(NAME fight_balance COMMAND test_fight_balance)
add_dependencies(test_fight_balance dq_runtime_data)
# The starting solar system (tools/test_starting_system.cpp): exactly its bodies, each reachable in the path's order, each
# repair's needs from the worlds reached by then, a suit for each world, every new creature, item and plant modelled.
add_executable(test_starting_system tools/test_starting_system.cpp)
target_link_libraries(test_starting_system PRIVATE dqclient)
add_test(NAME starting_system COMMAND test_starting_system)
add_dependencies(test_starting_system dq_runtime_data)
# Life on the other worlds (tools/test_planet_life.cpp): each world's decor, plants and creatures from their kits, at the
# references' densities, every creature its own and low-poly, every new item with its shape and a use.
# The far worlds' own land and life (tools/test_far_life.cpp; gen/far_life.h, tools/port/far_life.py): grounds without
# home Nether tiles, plants, landing grounds, rosters of creatures shaped and painted, the boss roll, storm timings.
# Settlements on the rolled worlds (tools/test_settlements.cpp; gen/settlements.h, sim/settlements.h, tools/port/settlements.py):
# where, the plans (buildings, doorways, roofs, beds, the housing rule, the rooms' fullness), the land, the folk's day,
# the quests (none that can't be done), trade, standing, the save
add_executable(test_settlements tools/test_settlements.cpp tools/test_settlements_sim.cpp)
target_link_libraries(test_settlements PRIVATE dqclient)
add_test(NAME settlements COMMAND test_settlements)
add_dependencies(test_settlements dq_runtime_data)

add_executable(test_far_life tools/test_far_life.cpp)
target_link_libraries(test_far_life PRIVATE dqclient)
add_test(NAME far_life COMMAND test_far_life)
add_dependencies(test_far_life dq_runtime_data)
add_executable(test_planet_life tools/test_planet_life.cpp)
target_link_libraries(test_planet_life PRIVATE dqclient)
add_test(NAME planet_life COMMAND test_planet_life)
add_dependencies(test_planet_life dq_runtime_data)
add_executable(test_skin tools/test_skin.cpp)
target_link_libraries(test_skin PRIVATE dqclient)
add_test(NAME skin COMMAND test_skin)
# The space era's items and economy (tools/test_items_space.cpp, tools/port/items_space.py): the basics on every world,
# the star metals, components in three recipes or more, no dead-end recipe, the refiners, the trade goods, the furniture.
add_executable(test_items_space tools/test_items_space.cpp)
target_link_libraries(test_items_space PRIVATE dqclient)
add_test(NAME items_space COMMAND test_items_space)
add_dependencies(test_items_space dq_runtime_data)
add_executable(test_lowpoly_props tools/test_lowpoly_props.cpp)
target_link_libraries(test_lowpoly_props PRIVATE dqclient)
add_test(NAME lowpoly_props COMMAND test_lowpoly_props)
add_dependencies(test_lowpoly_props dq_runtime_data)
# screens used where they stand and crates that open (ui/touch_screen.h, ui/screen_apps.h). Run: build/test_world_screens
add_executable(test_world_screens tools/test_world_screens.cpp)
target_link_libraries(test_world_screens PRIVATE dqclient)
add_test(NAME world_screens COMMAND test_world_screens)
add_dependencies(test_world_screens dq_runtime_data)
add_executable(test_ship_kit tools/test_ship_kit.cpp)
target_link_libraries(test_ship_kit PRIVATE dqclient)
add_test(NAME ship_kit COMMAND test_ship_kit)
add_dependencies(test_ship_kit dq_runtime_data)
add_executable(test_ship_hull tools/test_ship_hull.cpp)
target_link_libraries(test_ship_hull PRIVATE dqclient)
add_test(NAME ship_hull COMMAND test_ship_hull)
add_dependencies(test_ship_hull dq_runtime_data)
add_executable(test_ship_fit tools/test_ship_fit.cpp)
target_link_libraries(test_ship_fit PRIVATE dqclient)
add_test(NAME ship_fit COMMAND test_ship_fit)
add_dependencies(test_ship_fit dq_runtime_data)
add_executable(test_ship_parts tools/test_ship_parts.cpp)
target_link_libraries(test_ship_parts PRIVATE dqclient)
add_test(NAME ship_parts COMMAND test_ship_parts)
add_dependencies(test_ship_parts dq_runtime_data)
add_executable(test_shipcomp tools/test_shipcomp.cpp)
target_link_libraries(test_shipcomp PRIVATE dqcore)
add_test(NAME shipcomp COMMAND test_shipcomp)
add_executable(test_smooth_move tools/test_smooth_move.cpp)
target_link_libraries(test_smooth_move PRIVATE dqcore)
add_test(NAME smooth_move COMMAND test_smooth_move)
# The trees' grower (headless: every species whole, leafy, within reach, the same from the same seed). Run: build/test_trees
add_executable(test_trees tools/test_trees.cpp)
target_link_libraries(test_trees PRIVATE dqcore)
add_test(NAME trees COMMAND test_trees)
# The living world (headless: lightning changing creatures, the enderman carrying blocks, mushrooms and vines). Run: build/test_life
add_executable(test_life tools/test_life.cpp)
target_link_libraries(test_life PRIVATE dqcore)
add_test(NAME life COMMAND test_life)
# The deep world (headless: the layouts, the Underworld under the Overworld, its floor, light, water and bodies across
# the seams, saving; an old world keeping its four bands). Run: build/test_deep
add_executable(test_deep tools/test_deep.cpp)
target_link_libraries(test_deep PRIVATE dqcore)
add_test(NAME deep COMMAND test_deep)
# Skylight in caves and modular rooms (headless). Run: build/test_light
add_executable(test_light tools/test_light.cpp)
target_link_libraries(test_light PRIVATE dqcore)
add_test(NAME light COMMAND test_light)
# Full legitimate playthroughs, classic and immersive, from an empty inventory (headless). Run: build/test_progression
add_executable(test_progression tools/test_progression.cpp)
target_link_libraries(test_progression PRIVATE dqcore)
add_test(NAME progression COMMAND test_progression)
set_tests_properties(progression PROPERTIES RUN_SERIAL TRUE)   # (heavy: run on its own, so it doesn't slow the timing-sensitive tests beside it)
# Balance (headless): gem and gear attributes and their caps, creature levels and loot, and a time-to-kill / time-to-die
# table for gear tier x gear level vs creature level x elite (sim/balance.h). Run: build/test_balance
add_executable(test_balance tools/test_balance.cpp)
target_link_libraries(test_balance PRIVATE dqcore)
add_test(NAME balance COMMAND test_balance)
# Progression by gear (headless): the stats from gear and their sources (sim/gear_stats.h), gear levelling, armour's
# burden, active tech (sim/tech.h), and an older character's levels set aside on load. Run: build/test_gear_stats
# Air off the home world: each world's air, the tank's rates, the ship's air line, tether posts and their chains, the
# oxygenator, the tanks and air tech in the stats, the crew's warnings (headless). Run: build/test_oxygen
add_executable(test_oxygen tools/test_oxygen.cpp)
target_link_libraries(test_oxygen PRIVATE dqcore)
add_test(NAME oxygen COMMAND test_oxygen)
add_dependencies(test_oxygen dq_runtime_data)
add_executable(test_gear_stats tools/test_gear_stats.cpp)
target_link_libraries(test_gear_stats PRIVATE dqcore)
add_test(NAME gear_stats COMMAND test_gear_stats)
# The End, dragons, the Deep Dark's guardian, the watcher and the story (headless). Run: build/test_endstory
add_executable(test_endstory tools/test_endstory.cpp)
target_link_libraries(test_endstory PRIVATE dqcore)
add_test(NAME endstory COMMAND test_endstory)

# Villagers test (headless): villages, schedules, trading, quests, standing, guards, paths, skins. Run: build/test_villagers
add_executable(test_villagers tools/test_villagers.cpp)
target_link_libraries(test_villagers PRIVATE dqcore)
add_test(NAME villagers COMMAND test_villagers)
# What a village gives back (headless): the trades' requests, standing's doors, the Shrine of Renewal. Run: build/test_village_life
add_executable(test_village_life tools/test_village_life.cpp)
target_link_libraries(test_village_life PRIVATE dqcore)
add_test(NAME village_life COMMAND test_village_life)
# Hitbox audit (headless): drawn vs collision vs selection bounds of every shaped block. Run: build/test_shapes [--all]
add_executable(test_shapes tools/test_shapes.cpp)
target_link_libraries(test_shapes PRIVATE dqcore)
add_test(NAME shapes COMMAND test_shapes)
# Townsfolk way-finding audit (headless): errands about generated towns, arrival rate and time. Run: build/test_npc_paths
add_executable(test_npc_paths tools/test_npc_paths.cpp)
target_link_libraries(test_npc_paths PRIVATE dqcore)
add_test(NAME npc_paths COMMAND test_npc_paths)
# Attachments: small parts sharing a cell with its main block (headless, world/attach.h). Run: build/test_attachments
add_executable(test_attachments tools/test_attachments.cpp)
target_link_libraries(test_attachments PRIVATE dqcore)
add_test(NAME attachments COMMAND test_attachments)
# Time keeps passing where nobody is: crops, machines, hoppers and the young catch up (headless, sim/catchup.h). Run: build/test_catchup
add_executable(test_catchup tools/test_catchup.cpp)
target_link_libraries(test_catchup PRIVATE dqcore)
add_test(NAME catchup COMMAND test_catchup)
# Redstone, rails/carts, boats/ships and machines test (headless). Run: build/test_redstone
add_executable(test_redstone tools/test_redstone.cpp)
target_link_libraries(test_redstone PRIVATE dqcore)

# every program finds data/ and assets/ next to it
foreach(t dokuquest dokuquest-launcher dokuquest-server dq-gentool dq-creature-test dq-sweep dq-test-gameplay test_magic test_net test_net_realms dq-sfx test_content test_endstory test_villagers test_village_life test_redstone test_attachments test_piles test_immersive test_fire test_metal test_materials test_world test_structures test_smooth test_smooth_move test_trees test_life test_progression test_anim test_lowpoly test_mesher test_land test_weather test_balance test_gear_stats test_npc_paths test_shapes test_catchup)
  if(TARGET ${t})
    add_dependencies(${t} dq_runtime_data)
  endif()
endforeach()
# the farm animals in the low-poly look (tools/test/lowpoly_animals_test.cpp): every look builds with all its parts, within
# its triangle budget, shaped (no plain boxes), painted from its own pictures; the sheep's coat; babies; no GL
add_executable(test_lowpoly_animals tools/test/lowpoly_animals_test.cpp)
target_link_libraries(test_lowpoly_animals PRIVATE dqclient)
add_test(NAME lowpoly_animals COMMAND test_lowpoly_animals)
add_dependencies(test_lowpoly_animals dq_runtime_data)
# the birds, fish and other small animals in the low-poly look (tools/test/lowpoly_small_test.cpp): the same checks, and
# each shaped like its animal (beaks, wings, fins, flukes, bells, arms, segments, legs, shells); no GL
add_executable(test_lowpoly_small tools/test/lowpoly_small_test.cpp)
target_link_libraries(test_lowpoly_small PRIVATE dqclient)
add_test(NAME lowpoly_small COMMAND test_lowpoly_small)
add_dependencies(test_lowpoly_small dq_runtime_data)
# every creature the mobs use, as the low-poly look draws it, standing and mid-stride (tools/test/creature_integrity_test.cpp):
# no part floating loose, walkers on their feet, parts near their rig boxes, the size of the voxel model, nothing swallowed
# by a part it isn't joined to, no open edge in sight, every part painted; no GL
add_executable(test_creature_integrity tools/test/creature_integrity_test.cpp)
target_link_libraries(test_creature_integrity PRIVATE dqclient)
add_test(NAME creature_integrity COMMAND test_creature_integrity)
add_dependencies(test_creature_integrity dq_runtime_data)
# the home world's small plants on the plant kit (tools/test/home_flora_test.cpp): every one meshed alone in the low-poly
# facets of its own picture, on its ground, as tall as its kind, crops growing by stage, tinted, swaying; the flat cross
# with foliage detail Low; no GL
add_executable(test_home_flora tools/test/home_flora_test.cpp)
target_link_libraries(test_home_flora PRIVATE dqclient)
add_test(NAME home_flora COMMAND test_home_flora)
add_dependencies(test_home_flora dq_runtime_data)
# tools and weapons in the low-poly look (tools/test/lowpoly_tools_test.cpp): every kind builds low-poly within its budget,
# in planes and bevels, painted from its picture; mixed tools' sections, hafts and gems; the voxel look unchanged; no GL
add_executable(test_lowpoly_tools tools/test/lowpoly_tools_test.cpp)
target_link_libraries(test_lowpoly_tools PRIVATE dqclient)
add_test(NAME lowpoly_tools COMMAND test_lowpoly_tools)
add_dependencies(test_lowpoly_tools dq_runtime_data)
# things set down turned, moved or leaning (tools/test/placement_test.cpp): the placement matrix is the mesher's, the
# crosshair meets a turned thing's own boxes, stations' frames and the crafting table's squares follow it; no GL
add_executable(test_placement tools/test/placement_test.cpp)
target_link_libraries(test_placement PRIVATE dqcore)
add_test(NAME placement COMMAND test_placement)
add_dependencies(test_placement dq_runtime_data)
# the dragons and drakes in the low-poly look (tools/test/lowpoly_dragons_test.cpp): every model on the dragon rig builds
# within its budget, shaped like a dragon, each element its own, its eyes glowing; no GL
add_executable(test_lowpoly_dragons tools/test/lowpoly_dragons_test.cpp)
target_link_libraries(test_lowpoly_dragons PRIVATE dqclient)
add_test(NAME lowpoly_dragons COMMAND test_lowpoly_dragons)
add_dependencies(test_lowpoly_dragons dq_runtime_data)
# the monsters in the low-poly look (tools/test/lowpoly_monsters_test.cpp): fuselings, slimes, the ghast, shulker, end
# crystal, wisps, whirlwinds, the skull, zephyr, wraith, wither and the rest: every look builds within its budget, shaped
# (no plain boxes), painted from its own pictures, its glowing parts still glowing; what is still voxels; no GL
add_executable(test_lowpoly_monsters tools/test/lowpoly_monsters_test.cpp)
target_link_libraries(test_lowpoly_monsters PRIVATE dqclient)
add_test(NAME lowpoly_monsters COMMAND test_lowpoly_monsters)
add_dependencies(test_lowpoly_monsters dq_runtime_data)
# armour, shields and mount armour as items in the low-poly look (tools/test/lowpoly_armour_items_test.cpp): every piece of
# every material builds within its budget, hollow, painted as worn (dye, trims, mixed); the shield's straps; no GL
add_executable(test_lowpoly_armour_items tools/test/lowpoly_armour_items_test.cpp)
target_link_libraries(test_lowpoly_armour_items PRIVATE dqclient)
add_test(NAME lowpoly_armour_items COMMAND test_lowpoly_armour_items)
add_dependencies(test_lowpoly_armour_items dq_runtime_data)
# the foods, potions, spawn eggs, drinks and stews in the low-poly look (tools/test/lowpoly_consumables_test.cpp): every one
# builds low-poly within the item budget, painted from its own picture, shaped; potions glass and liquid; eggs spotted; no GL
# The fragment guardians' sculpted bodies (tools/test/guardian_models_test.cpp, assets/creature_lowpoly_guardians*.cpp):
# no plain boxes, their triangle budgets, their joints and the weak points their fights lay bare. Run: build/test_guardian_models
add_executable(test_guardian_models tools/test/guardian_models_test.cpp)
target_link_libraries(test_guardian_models PRIVATE dqclient)
add_test(NAME guardian_models COMMAND test_guardian_models)
add_dependencies(test_guardian_models dq_runtime_data)

add_executable(test_lowpoly_consumables tools/test/lowpoly_consumables_test.cpp)
target_link_libraries(test_lowpoly_consumables PRIVATE dqclient)
add_test(NAME lowpoly_consumables COMMAND test_lowpoly_consumables)
add_dependencies(test_lowpoly_consumables dq_runtime_data)
# the materials and goods in the low-poly look (tools/test/lowpoly_goods_test.cpp): every item that isn't a block is low-poly
# in look 1 (the exceptions listed); each goods item and music disc in planes within its budget, painted from its picture; no GL
add_executable(test_lowpoly_goods tools/test/lowpoly_goods_test.cpp)
target_link_libraries(test_lowpoly_goods PRIVATE dqclient)
add_test(NAME lowpoly_goods COMMAND test_lowpoly_goods)
add_dependencies(test_lowpoly_goods dq_runtime_data)
# Dying (headless: the player's body keeps every slot and gives it back, the death compass with two bodies, saving,
# lava and the void, a creature going limp). Run: build/test_death
# A bed anywhere (sim/beds.h): two blocks long; every realm; the night where it is; dying brings you back to it, aboard the
# ship wherever it flew; kept through a save; a guest's bed aboard the host's ship. Run: build/test_beds
add_executable(test_beds tools/test_beds.cpp)
target_link_libraries(test_beds PRIVATE dqcore)
add_test(NAME beds COMMAND test_beds)
add_dependencies(test_beds dq_runtime_data)
# The ship's assembly with a guest aboard (sim/ship_builder.h shipBuilderAct): a guest at the station's workshop fits and
# takes off a part, done on the host; the record back to them. Run: build/test_ship_net
# The ship's hold and wreck salvage by the reference's tables (sim/ship_hold.h, sim/ship_salvage.h): sizes, stow and take,
# save and reload, an old locker emptied in, a guest's change; 10,000 rolls of each table. Run: build/test_ship_hold
add_executable(test_ship_hold tools/test_ship_hold.cpp)
target_link_libraries(test_ship_hold PRIVATE dqcore)
add_test(NAME ship_hold COMMAND test_ship_hold)
add_dependencies(test_ship_hold dq_runtime_data)
# Travellers (sim/traveller.h, sim/visitor_ships.h): the file's round trip and masks, a home marked away and taken back,
# crash safety (atomic writes, a check-in cut short), the host's side (sanitized, keeps nothing), and over the network a
# guest coming with their ship: it lands beside the host's, flown by its owner alone, others kept from changing it, the
# file written ahead of what's sent, a crash and a clean leave both bringing exactly everything home. Run: build/test_traveller
add_executable(test_traveller tools/test_traveller.cpp)
target_link_libraries(test_traveller PRIVATE dqcore)
add_test(NAME traveller COMMAND test_traveller)
add_dependencies(test_traveller dq_runtime_data)
add_executable(test_ship_net tools/test_ship_net.cpp)
target_link_libraries(test_ship_net PRIVATE dqcore)
add_test(NAME ship_net COMMAND test_ship_net)
add_dependencies(test_ship_net dq_runtime_data)
add_executable(test_death tools/test_death.cpp)
target_link_libraries(test_death PRIVATE dqcore)
add_test(NAME death COMMAND test_death)
# Limp bodies (headless: creatures of every build dying on flat ground, stairs, slabs, ledges, holes, walls, water, by lava:
# no part deeper than 1/16 of a block in the blocks, no joint pulled apart, all settle). Run: build/test_ragdoll
add_executable(test_ragdoll tools/test_ragdoll.cpp)
target_link_libraries(test_ragdoll PRIVATE dqcore)
add_test(NAME ragdoll COMMAND test_ragdoll)
