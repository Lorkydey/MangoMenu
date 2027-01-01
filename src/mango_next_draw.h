#pragma once
#include "types.h"
#include <string>

namespace nextbots::visual {
// Call on profile activation or explicit reload. A failed load clears the active image.
bool load(const std::wstring& absolutePath);
void reset();
void draw(const Ped* bots, int count, float height, double now);
float pan(const Ped& p); // -1 at the camera's left, +1 at its right
}
