# Round planets — milestone 1: one test planet you can walk round and dig to the core

Design: docs/superpowers/specs/2026-12-04-round-planets-design.md (approved by the owner 2026-12-04: the home world and
every planet round, sizes from the seed).

## The layout
- A planet of radius R (blocks) at its land's datum: each cube face is N x N chunk columns, N = round(R * pi/2 / 16)
  (equal-angle cube, so a face spans 90 degrees of arc and a column's cells are near square at the datum).
- Storage: face f's columns live in the ordinary chunk map at cx = f * FACE_STRIDE + i, cz = j (0 <= i, j < N);
  FACE_STRIDE = 4096 chunks. The bands keep their global y: height in a column is distance from the centre
  (r = R + (y - datumY)), so the Overworld band is the crust, the Nether the mantle, the End the core.
- A column's up is radial; its cells widen with r (a wedge, under 1% per 16 blocks near the surface).
- Seams: a block coordinate past a face's edge is the neighbour face's, turned: World's accessors remap it
  (world/cube_sphere.h faceStep). Blocks' facing metas turn with it (later).

## Steps
1. world/cube_sphere.{h,cpp}: face <-> direction (equal-angle), (face, u, v, r) <-> sphere point (double), the edge
   table (which face and turn lies past each edge), remap of an out-of-face block coordinate, radial up, a planet's
   size from its seed (range 1.5-4 km; the home world ~2.5 km). tools/test/cube_sphere_test.cpp: round trips, every
   edge walked across and back, corners, seams continuous (a point stepped over an edge lands at the same sphere point).
2. World: a `sphere` description (R, N, datum); getBlock/setBlock/... remap out-of-face coordinates; isLoaded likewise;
   streaming asks for the neighbour face's chunks near an edge.
3. Generator: a test planet generator sampling 3D noise at the column's sphere direction (seamless over the seams), the
   three layers as shells.
4. Physics: entities keep face-local positions; crossing an edge moves them to the neighbour face, turning pos, vel,
   yaw. Gravity: down the column (unchanged code).
5. Rendering: chunk/land/water shaders map face-local vertices onto the sphere relative to the camera (a uniform per
   chunk: its face and origin); the camera, sky and sun in the sphere's frame.
6. Playtest: walk round the planet in a straight line and arrive back where you started; dig to the core; seams show
   no gap; frame time steady.
