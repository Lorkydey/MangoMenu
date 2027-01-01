#pragma once
#include <cstdint>
#include <map>
#include <string>

namespace bodyshape {
// Script thread. Jason = 0, Lucia = 1. Only edits the active protagonist.
bool studioEdit(int who, const std::map<std::string,int>& edits);
int studioBody();
int studioFace();
enum class StudioView { Off, Full, Head, Jaw, Side, Chest, Waist, Legs, Arms, Back };
StudioView studioView(int page);
}
namespace wardrobe {
// One live salon service per request. True means accepted for streaming.
bool studioWear(int who, uint32_t item);
int studioTattoos(int who);
int studioHair(int who);
}
