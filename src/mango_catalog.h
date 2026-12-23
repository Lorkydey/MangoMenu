#pragma once
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string_view>

namespace mango_native {
struct Block { uint64_t offset; uint32_t packed,size; };
struct Part { uint16_t first; uint8_t system,total; bool data; };
struct Listing { const wchar_t* id; bool similar; uint8_t count; uint16_t pieces[32]; };
#include "mango_catalog.inc"

inline const Listing* find(std::wstring_view id) {
    // Reuse item models for these category cards without changing cache indices.
    if (id == L"groups/specialguns") id = L"items/CECD88AB"; // Arras Flasher
    if (id == L"groups/sportstoys") id = L"items/665A20B5";  // Basketball
    auto entry=std::lower_bound(std::begin(catalog),std::end(catalog),id,
        [](auto& a,auto b){return std::wstring_view(a.id)<b;});
    return entry!=std::end(catalog) && id==entry->id ? entry : nullptr;
}
} // namespace mango_native
