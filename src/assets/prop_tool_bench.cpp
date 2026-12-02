// assets/prop_tool_bench.cpp — the upgrade bench (sim/tool_bench.h): a low workbench of the ship kit's dark plate on four
// legs with a shelf under, a rubber mat on its top where the multitool is laid (render/prop_layer.cpp draws what lies on
// it), a vice at the mat's back, five sockets lit along its front edge, a pegboard riser at its back with a small lit
// screen and a lamp on an arm leaning out over the mat. Painted in the Base pack's hand as the multitool is.
#include "assets/prop_parts.h"

namespace dq { void buildToolBenchPainted(lpi::Kit& K); }

namespace dq::prop {

using namespace lpi;

void toolBenchP(Kit& K) { buildToolBenchPainted(K); }   // (painted as the multitool is: assets/item_lowpoly_multitool.cpp)

} // namespace dq::prop
