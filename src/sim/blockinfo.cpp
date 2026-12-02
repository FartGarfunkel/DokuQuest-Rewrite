#include "sim/blockinfo.h"
#include <atomic>
#include <memory>
#include <mutex>

namespace dq {

// The table is made the first time it's asked for, and again when blocks have been added (a mod's). The world's makers
// ask on their worker threads, several at once: each table is made once, under a lock, and published whole; one made
// before stays alive (a worker may still be reading it). Remade in place, two workers rebuilding it together freed it
// under each other (test_land, test_net: crashes in generation).
namespace {
struct Table { std::vector<BlockInfo> info; KnownBlocks kb; size_t builtFor = 0; };
std::atomic<const Table*> g_table{nullptr};
std::mutex g_tableMu;
std::vector<std::unique_ptr<Table>>& allTables() { static auto* v = new std::vector<std::unique_ptr<Table>>(); return *v; }
}

static void rebuild(Table& T) {
  const Registry& R = reg();
  std::vector<BlockInfo>& info = T.info;
  KnownBlocks& kb = T.kb;
  info.assign(R.blocks.size(), BlockInfo{});
  for (size_t i = 0; i < R.blocks.size(); i++) {
    const BlockDef& d = R.blocks[i];
    BlockInfo& b = info[i];
    auto flag = [&](const char* k, u32 f) { if (d.has(k)) b.f |= f; };
    flag("climb", BF::Climb); flag("scaffold", BF::Scaffold); flag("sticky", BF::Sticky); flag("fire", BF::Fire);
    flag("hot", BF::Hot); flag("bouncy", BF::Bouncy); flag("slippery", BF::Slippery); flag("bed", BF::Bed);
    flag("door", BF::Door); flag("trapdoor", BF::Trapdoor); flag("falls", BF::Falls); flag("needsSupport", BF::NeedsSupport);
    flag("crop", BF::Crop); flag("tree", BF::Tree); flag("isLog", BF::IsLog); flag("isLeaves", BF::IsLeaves);
    flag("container", BF::Container); flag("furnace", BF::Furnace); flag("double", BF::Double); flag("axisBlock", BF::AxisBlock);
    flag("sign", BF::Sign); flag("hangs", BF::Hangs); flag("alwaysWet", BF::AlwaysWet); flag("tnt", BF::Tnt); flag("carry", BF::Carry);
    flag("facingModel", BF::FacingModel); flag("candle", BF::Candle); flag("attached", BF::Attached); flag("stackPlant", BF::StackPlant);
    flag("hardensTo", BF::HardensTo); flag("flower", BF::Flower);
    if (d.props.contains("tex") && d.props["tex"].is_object() && d.props["tex"].contains("front")) b.f |= BF::FacingFront;
    {   // a barrel faces whoever set it down, like a chest: its top board hinges at its back (render/chest_layer.cpp)
      const std::string& k = d.key;
      if (d.has("container") && k.size() >= 6 && k.compare(k.size() - 6, 6, "barrel") == 0) b.f |= BF::FacingFront;
    }
    b.slow = (float)d.num("slow", 1);
    if (d.has("furnace")) b.furnace = d.props["furnace"].is_string() ? d.props["furnace"].get<std::string>() : "furnace";
  }
  kb = KnownBlocks{};
#define DQ_KB_SET(n) kb.n = R.blockId(#n);
  DQ_KNOWN_BLOCKS(DQ_KB_SET)
#undef DQ_KB_SET
  T.builtFor = R.blocks.size();
}

static const Table& table() {
  const size_t n = reg().blocks.size();
  const Table* t = g_table.load(std::memory_order_acquire);
  if (t && t->builtFor == n) return *t;
  std::lock_guard<std::mutex> l(g_tableMu);
  t = g_table.load(std::memory_order_acquire);
  if (t && t->builtFor == n) return *t;   // (another thread made it while this one waited)
  auto nt = std::make_unique<Table>();
  rebuild(*nt);
  t = nt.get();
  allTables().push_back(std::move(nt));
  g_table.store(t, std::memory_order_release);
  return *t;
}

const BlockInfo& binfo(BlockId id) {
  static const BlockInfo none{};
  const Table& t = table();
  return id < t.info.size() ? t.info[id] : t.info.empty() ? none : t.info[0];
}
const KnownBlocks& KB() { return table().kb; }

} // namespace dq
