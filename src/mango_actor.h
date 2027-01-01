#pragma once
#include "mango_motion.h"

// Held expressions persist in Mango preferences only. Timed expressions
// and idle scenarios are never replayed when starting the game.
namespace mango_actor {
bool apply(int idle, int mood, int seconds, char part = 'A');
int buildMenu();
void tick();
void reset();

namespace detail {
inline constexpr int kIdleCount = 6, kMoodCount = 5;
inline constexpr uint32_t scenarios[kIdleCount] = {
    0, 0x03F4C5C7u, 0xE7FE060Bu, 0x739EC644u, 0xCFC20DF1u, 0x2D4B22B4u
};
inline bool valid(int idle, int mood, int seconds) {
    return unsigned(idle) < kIdleCount &&
           unsigned(mood) < kMoodCount && unsigned(seconds) <= 300;
}

// Publish one consistent, immutable snapshot to the existing pose pass.
struct Layer {
    int mood = 0;
    float expression = 0;
};
inline std::atomic<uint32_t> frame{0};
inline void publish(Layer l) {
    const uint32_t gain = uint32_t(atlas::sat(l.expression) * 4095.f);
    frame.store(uint32_t(l.mood) | (gain << 4), std::memory_order_release);
}
inline Layer layer() {
    const auto v = frame.load(std::memory_order_acquire);
    return {int(v & 15), (v >> 4) / 4095.f};
}
}  // namespace detail
}  // namespace mango_actor
