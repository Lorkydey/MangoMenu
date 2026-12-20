#pragma once

namespace mango {
inline constexpr char byline[] = "Made by Lorkydey";
struct Contact {
    const char* label;
    const char* address;
    const wchar_t* url = nullptr;
};
inline constexpr Contact contacts[] = {
    {"Website", "heythomas.dev"},
    {"GitHub", "github.com/lorkydey"},
    {"X", "@lorkydey"},
    {"Donate", "Tipeee", L"https://tipeee.com/mangomenu"},
    {"Join Discord", "MangoMenu", L"https://discord.gg/SY2AdKmb6F"}
};
}
