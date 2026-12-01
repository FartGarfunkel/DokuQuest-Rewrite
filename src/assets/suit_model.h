// assets/suit_model.h — the space suit's hard parts in the low-poly look (docs/research/DIRECTION_NOTES.md B8), worn over
// the suit's cloth (assets/suit_armour.cpp: the painted shells over the body) and drawn on the body's own parts
// (render/char_layer.cpp drawCharacter):
//   helmet    a faceted bowl round the head with a clear visor across the front, so the face is seen inside; a ridge over
//             the crown in the suit's colour, ear pieces, a lamp at one side
//   collar    the ring the helmet seats in, round the neck
//   chest     the control unit on the chest: three small lights (azure power, amber air, red warning), a grille
//   pack      the life-support pack on the back: a chamfered case, two upright tanks at its sides, a vent, a hose to the collar
//   belt      a utility belt with a buckle
//   shoulder  a rounded plate over the shoulder (the right arm's; the left is the same mirrored)
//   elbow     a pad over the elbow, behind
//   cuff      the glove's cuff ring at the wrist (the hand below is the body's own, gloved)
//   knee      a pad over the knee, in front
//   bootcuff  the boot's top ring
// Each is painted with the game's own pictures: the hull plates in the suit's colours, its trims, glowing lights.
// Part space: model pixels from the part's pivot (the head from the neck, the torso from the waist, a limb from its joint).
#pragma once
#include "assets/item_models.h"

namespace dq {

struct TileSet;
// the suit looks there are (the painted suit materials: patchwork voidwalker pathfinder deepfarer starborn)
bool suitModelLook(const std::string& look);
// a piece for a look (GL thread; built the first time, then kept). aw: the arm's width (4 classic, 3 slim). null: none
const VoxelModel* suitPiece(const std::string& look, const std::string& piece, float aw, const TileSet& ts);
// build one without GL (tests): false if the look or the piece is unknown. asItem: as an item stands on its own (centred,
// turned to face you, about 0.7 of a block across): the suit's helmet as an item is its worn helmet
bool buildSuitPiece(const std::string& look, const std::string& piece, float aw, const TileSet& ts, VoxelModel& out, bool asItem = false);
void suitModelsReset();   // after a pack change (the pictures change)

} // namespace dq
