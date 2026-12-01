// tools/test_lowpoly_props.cpp — the low-poly props (assets/prop_lowpoly.h): every one builds, within its triangle budget,
// and fills its own cell (one block across, its foot on the floor); every block that names a prop names a real one; the
// kit's fittings name theirs. No GL: the models as built.
#include "core/init.h"
#include "core/registry.h"
#include "assets/tileset.h"
#include "assets/item_models.h"
#include "assets/prop_lowpoly.h"
#include <cstdio>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-props";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  TileSet ts;
  check(loadBuiltinTiles(ts), "the built-in tiles load");

  std::set<std::string> names(propNames().begin(), propNames().end());
  for (const std::string& n : propNames()) {
    VoxelModel m;
    const bool ok = buildProp(n, ts, m);
    check(ok && !m.data.verts.empty(), n + ": builds");
    if (!ok || m.data.verts.empty()) continue;
    const size_t tris = m.data.quads() * 2;
    check(tris <= propBudget(n), n + ": " + std::to_string(tris) + " triangles, within " + std::to_string(propBudget(n)));
    vec3 lo(1e9f), hi(-1e9f);
    for (auto& v : m.data.verts) { const vec3 p = m.frame.toModel(vec3(v.x, v.y, v.z)); lo = glm::min(lo, p); hi = glm::max(hi, p); }
    const float e = 0.02f;
    check(lo.x >= -0.5f - e && lo.z >= -0.5f - e && hi.x <= 0.5f + e && hi.z <= 0.5f + e && hi.y <= 0.5f + e,
          n + ": within its cell (" + std::to_string(lo.x) + ".." + std::to_string(hi.x) + ", " + std::to_string(lo.z) + ".." + std::to_string(hi.z) + ", top " + std::to_string(hi.y) + ")");
    check(std::fabs(lo.y + 0.5f) <= e, n + ": stands on the floor (foot " + std::to_string(lo.y) + ")");
    check(propKey("prop:" + n), n + ": its item model key");
  }
  int named = 0;
  for (size_t i = 1; i < R.blocks.size(); i++) {
    const std::string p = R.blocks[i].str("lowpoly");
    if (p.empty()) continue;
    named++;
    check(names.count(p) > 0, R.blocks[i].key + ": its prop " + p + " is one");
  }
  for (auto [k, p] : std::vector<std::pair<const char*, const char*>>{{"sk_captain_seat", "captain_seat"}, {"sk_crew_seat", "crew_seat"}, {"sk_helm_console", "helm_console"}, {"sk_cargo_crate", "cargo_crate"}, {"sk_bunk", "bunk_foot"}, {"sk_bunk_top", "bunk_top_foot"}, {"sk_kit_locker", "kit_locker"}})
    check(R.blockId(k) && R.block(R.blockId(k)).str("lowpoly") == p, std::string(k) + ": drawn as the prop " + p);
  for (auto [k, p] : std::vector<std::pair<const char*, const char*>>{{"sk_bunk", "bunk_head"}, {"sk_bunk_top", "bunk_top_head"}})   // (a bed's head half)
    check(R.blockId(k) && R.block(R.blockId(k)).str("lowpolyHead") == p && names.count(p), std::string(k) + ": its head half drawn as the prop " + p);
  check(named >= 6, "blocks are drawn as props (" + std::to_string(named) + ")");
  printf("%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
