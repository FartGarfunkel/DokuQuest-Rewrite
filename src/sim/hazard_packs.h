// sim/hazard_packs.h — the space consumables used from the hand (tools/port/items_space.py "hazardPack"): a thermal pack
// clears the suit's exposure and holds out heat and cold a while ("guard" seconds), a rad flush draws radiation off
// ("dose"), a toxin filter lets poison air be breathed as thin air a while ("filter" seconds), a med patch heals ("heal").
// The air gel is an air canister (sim/suit_modules.cpp "airCanister").
#pragma once

namespace dq {
struct UseCtx;
bool hazardPackUse(UseCtx& u);   // sim/content.cpp's itemUse
} // namespace dq
