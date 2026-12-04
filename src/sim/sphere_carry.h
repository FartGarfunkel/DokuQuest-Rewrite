// sim/sphere_carry.h — on a round planet (world/cube_sphere.h) something that walks, swims, flies or falls past a face's
// edge is moved onto the face it's really over: its place, its speed and its facing turned with the seam, so it carries
// on the same way round the planet. Every entity after its tick (sim/level.cpp), the local player after its move.
#pragma once
namespace dq {
class World; class Entity; struct CubeSphere;
bool sphereCarry(const World& w, Entity& e);   // true when it was moved onto another face
bool sphereCarry(const CubeSphere& S, Entity& e);
}
