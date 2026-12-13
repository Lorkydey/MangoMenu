#pragma once

namespace mango {
inline constexpr char byline[] = "Made by Lorkydey";
struct Contact { const char* label; const char* address; };
inline constexpr Contact contacts[] = {
    {"Website", "heythomas.dev"},
    {"GitHub", "github.com/lorkydey"},
    {"X", "@lorkydey"}
};
}
