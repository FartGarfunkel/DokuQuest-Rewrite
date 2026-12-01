// assets/look_parts.h — a made character's chosen parts (the creator's, docs/research/CHARACTER_CREATOR_NOTES.md 5.4): the
// hair, the beard, the ears and a people's own parts (a beak, a muzzle, fins, fronds, an antenna, a tail), and the belt
// its clothes put on, each a low-poly piece of its own built here and drawn on the body's parts. Nothing is found in the
// skin's pixels: the base body stays the plain body (a rounded head, bare feet), and only what was chosen is added, once.
//
// The record travels in the skin's spare corner (x 56..63, y 20..23: a magic, the fields, a checksum), beside the 3D look
// (assets/gear3d.h, y 16..17), so the skin alone still rebuilds the character on another computer.
//
// Part space: model pixels from the part's pivot (the head from the neck: its box x -4..4, y 0..8, z -4..4, the face at
// -z; the torso from the waist: x -4..4, y 0..12, z -2..2). Every piece is painted from a small picture made for it in the
// game's own hand (hair in strands with a lighter crown and darker ends, skin, horn and beak, leaf, fin, worn leather, a
// metal buckle), texel for texel at the body's density.
#pragma once
#include "assets/char_model.h"

namespace dq {

struct LookParts {
  u8 people = 0;                 // lookPeoples()
  u8 hair = 0;                   // lookHairStyles() (0: bald)
  u8 beard = 0;                  // lookBeards() (0: none)
  u8 ears = 0;                   // lookEars() (0: the head's own, round)
  u8 muzzle = 0;                 // lookMuzzles() (0: none): beaks and muzzles
  u8 tail = 0;                   // lookTails() (0: none)
  u8 belt = 0;                   // 0 none, 1 belt, 2 belt and pouch, 3 sash, 4 rope (the waist's garment)
  u8 boots = 255;                // the feet's garment as boot rows from the sole (0: bare feet; 255: unknown, an older skin)
  bool tips = false;             // the hair's ends in another colour
  vec3 hairCol{70, 44, 24}, tipCol{200, 160, 90}, beardCol{70, 44, 24}, skin{220, 180, 140}, extraCol{200, 150, 60};
  vec3 beltCol{74, 52, 36}, buckleCol{184, 144, 46};
  bool operator==(const LookParts& o) const;
  u64 hash() const;
};
void lookPartsWrite(u8* rgba64x64, const LookParts& P);
std::optional<LookParts> lookPartsRead(const u8* rgba64x64);

// the lists the creator offers (key, name); a part's place in its list is what's stored
struct PartChoice { const char* key; const char* name; int length = 0; };   // (hair: 0 short, 1 medium, 2 long, 3 tall)
const std::vector<PartChoice>& lookHairStyles();
const std::vector<PartChoice>& lookBeards();
const std::vector<PartChoice>& lookEars();
const std::vector<PartChoice>& lookMuzzles();
const std::vector<PartChoice>& lookTails();
int partIndex(const std::vector<PartChoice>& list, const std::string& key);   // 0 if unknown

// the peoples the creator offers: each the base body with its own skin tones and its usual parts
struct People {
  const char* key; const char* name; const char* about;
  std::vector<std::string> skins;            // its skin tones
  const char* hair; const char* ears; const char* muzzle; const char* tail;   // its usual parts
  float height, build;                       // its usual proportions (1 = a human's)
  const char* eyes;                          // its usual eyes
};
const std::vector<People>& lookPeoples();
const People* lookPeople(const std::string& key);

// the pieces for a record, by the body part they go on ("head", "body"). fit: how the head is covered: PF_FREE nothing
// over it; PF_HAT a hat, a hood or a helmet of armour (the hair pressed close under it, what stands up off the head and
// ears on top of it left out, long hair still down the back); PF_SUIT the space suit's helmet (all of it inside the
// visor's bowl: the hair close, nothing below the neck seal or out of the bowl, a long beard trimmed to a full one, big
// ears folded, a muzzle or beak shortened). GL thread; built the first time, then kept
enum PartFit { PF_FREE = 0, PF_HAT = 1, PF_SUIT = 2 };
struct LookPartMeshes { std::map<std::string, std::vector<const CharMesh*>> byPart; size_t tris = 0; };
const LookPartMeshes& lookPartMeshes(const LookParts& P, float aw, int fit);
// the same built without GL (tests): each part's vertices in its part space
struct LookPartGeometry { std::map<std::string, std::vector<vec3>> points; size_t tris = 0; bool textured = true; };
LookPartGeometry lookPartGeometry(const LookParts& P, float aw, int fit);
void lookPartsReset();

} // namespace dq
