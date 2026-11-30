// assets/icons.h — inventory icons for every item and block, for the UI (ImGui images).
// Each item's 3D voxel model (assets/item_models) is rendered into an icon atlas from a 3/4 view, lit;
// blocks are little voxel cubes (the classic isometric view) with their micro-voxel colours. The flat
// 32px sprites stay as the fallback (no GL FBO / shader) and raw tiles are available for GUI bits.
#pragma once
#include "common/common.h"
#include <unordered_map>
#include <memory>

namespace dq {

struct TileSet;
struct IconRedraw;

struct IconRef {
  void* tex = nullptr;      // ImTextureID (GL texture name)
  vec2 uv0{0}, uv1{1};
  bool valid() const { return tex != nullptr; }
};

class ItemIcons {
public:
  // after the tile set (and resource pack) is loaded; needs a GL context. Also resets the item models.
  void build(const TileSet& tiles);
  // the character look changed: its icons from the cache if they're there, else only the ones the looks draw differently
  // (tools, weapons, armour, shields, mount armour) drawn again over the ones that stay (no stall drawing them all)
  void switchLook(const TileSet& tiles);
  void update();   // each frame (GL thread): a look's icons being drawn again, a few at a time as their models are made
  IconRef get(const std::string& itemKey) const;
  IconRef tile(int tileLayer) const;        // a raw tile (block faces, GUI bits)
  // a model key's icon made when first asked for (mixed tools, gems set in tools: core/tool_parts.h partToolModelKey),
  // a couple a frame (GL thread); invalid until it's made
  IconRef dynamic(const std::string& modelKey);
  void release();
  int iconSize() const { return size; }     // pixels per icon in the atlas
  int builtLook() const { return look; }    // the character look the models were drawn in (-1: not built): tools and weapons differ
private:
  // out = the finished atlas (empty if it failed); only: the items to draw (null: all), the others' cells left as they are
  void render3D(const TileSet& tiles, std::vector<u8>& out, const std::vector<std::string>* only = nullptr);
  u64 cacheHash(const TileSet& tiles);       // the atlas's cache key: the tiles, the items, the shapes and models, the look
  bool loadCache(u64 h);                     // the atlas from the cache into tex (true: it was there)
  void saveCache(u64 h, std::vector<u8>&& px);
  unsigned tex = 0;                          // item icons
  int cols = 32, size = 64, atlasW = 0, atlasH = 0;
  std::unordered_map<std::string, int> slot;   // item key -> slot
  unsigned tileTex = 0;                      // raw tiles
  int tileCols = 64, tileSize = 32, tileW = 0, tileH = 0, tileCount = 0;
  int look = -1;
  std::shared_ptr<IconRedraw> redraw;      // (switchLook's, under way)
  void stopRedraw();
  unsigned dynTex = 0; int dynCols = 8; std::unordered_map<std::string, int> dynSlot; std::vector<std::string> dynKeys; int dynNext = 0; double dynFrame = -1; int dynMade = 0;
};

ItemIcons& itemIcons();

} // namespace dq
