// gen/sphere_gen.h — a round planet's land (world type "round"): see sphere_gen.cpp.
#pragma once
#include "world/cube_sphere.h"

namespace dq {
// the round planet of a world seed: its radius from the seed, its datum the Overworld's sea level
CubeSphere roundPlanetLayout(u32 seed);
void registerSphereWorldGen();
// another world of the system made round: its radius from its key (a moon smaller: gen/space_bodies.h)
struct BodyCard;
CubeSphere roundBodyLayout(const BodyCard& body);
}  // namespace dq
