// gen/sphere_seam.h — a round planet's faces meeting (world/cube_sphere.h): each face's land is its own stretch of the
// world's land (the generator reads a face's lane as ever), so where two faces meet their ground stood at different
// heights. Within a margin of a seam each column is raised or lowered toward the height both sides share there (the
// mean of the two faces' ground at the seam), so the land runs on unbroken; its blocks, its smooth land and its seas.
#pragma once
namespace dq {
class DimGenerator; class Chunk; struct CubeSphere;
void sphereSeamBlend(const DimGenerator& g, const CubeSphere& S, Chunk& c);
// the vertical shift a column gets (blocks), for the far land to agree
double sphereSeamShift(const DimGenerator& g, const CubeSphere& S, int x, int z);
}
