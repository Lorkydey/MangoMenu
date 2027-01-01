#pragma once

#include <string>

namespace nextbots::audio {
// Call from the script fiber. Loading replaces the clip, even on failure.
// Up to 16 MiB per local file, first 12 seconds only.
bool load(const std::wstring& absolutePath);
bool ready();
bool playing();
// Last decoder/output stage and HRESULT, for script-thread diagnostics.
const char* status();
long result();
// One voice. Gain 0..1, pan -1 (left) to +1 (right), 0 natural or 1..5 pitch curves.
bool play(float gain, float pan, int variation);
void position(float gain, float pan);
void stop();  // Keep the decoded clip.
void reset(); // Also discard the clip and release the output device.
} // namespace nextbots::audio
