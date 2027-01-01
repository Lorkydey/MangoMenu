// Body slots and facial hair adapted from ACDevkit 0.14.5 (see NOTICE.md).
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace wearparts {

// "altarmorleg", "proxyarmorleg" -> "armorleg": the game's alt and proxy versions of a slot are the same part.
inline std::string base(const std::string& slot) {
    if (slot.rfind("proxy", 0) == 0) return slot.substr(5);
    if (slot.rfind("alt", 0) == 0) return slot.substr(3);
    return slot;
}

// Is slot (where the other piece is) on a part of the body the new piece went into (into: its slots)?
inline bool samePart(const std::string& slot, const std::vector<std::string>& into) {
    for (const std::string& s : into)
        if (base(s) == base(slot)) return true;
    return false;
}

// ---- Facial hair (0.14.5): a style is a set of pieces (beard, mustache, chin, chops, stubble), told by all of them ------
template <class V> std::vector<uint32_t> items(const V& worn) {
    std::vector<uint32_t> out;
    for (const auto& x : worn) out.push_back(x.item);
    return out;
}
// The same pieces, in any order. Two styles can share a beard and differ in the rest (Boxed Beard, Circle Beard & Goatee).
inline bool sameItems(std::vector<uint32_t> a, std::vector<uint32_t> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}
// From the facial hair on now to a style: what's new (off again if the rest of it won't load), and what comes off.
struct Swap { std::vector<uint32_t> on, off; };
inline Swap swap(const std::vector<uint32_t>& now, const std::vector<uint32_t>& style) {
    auto has = [](const std::vector<uint32_t>& v, uint32_t x) { return std::find(v.begin(), v.end(), x) != v.end(); };
    Swap s;
    for (uint32_t x : style) if (!has(now, x)) s.on.push_back(x);
    for (uint32_t x : now) if (!has(style, x)) s.off.push_back(x);
    return s;
}


// Store names separately from the encoded piece list. Only migrate labels from the
// old Mango studio when the corresponding model slot is occupied.
template <class Ini> void legacyNames(Ini& data, const Ini& old) {
    for (const auto& pair : old.kv) {
        const auto& key = pair.first;
        if (key.rfind("slot.", 0) != 0 || key.size() <= 5 || key.find_first_not_of("0123456789", 5) != std::string::npos) continue;
        if (!data.get(key).empty() && data.get(key + ".name").empty() && !pair.second.empty())
            data.set(key + ".name", pair.second);
    }
}
template <class Ini> void putSlot(Ini& ini, const std::string& key, const std::string& value) {
    if (value.empty() || ini.get(key).empty()) ini.set(key + ".name", "");
    ini.set(key, value);
}
template <class Ini> bool eraseSlot(Ini& ini, const std::string& key, const std::string& raw, const std::string& oldName) {
    if (raw.empty() || ini.get(key) != raw || ini.get(key + ".name") != oldName) return false;
    putSlot(ini, key, "");
    return true;
}
template <class Ini> bool rename(Ini& ini, const std::string& key, const std::string& raw,
                                  const std::string& oldName, const std::string& name) {
    if (raw.empty() || ini.get(key) != raw || ini.get(key + ".name") != oldName ||
        name.size() > 40 || name.find_first_of("\r\n") != std::string::npos) return false;
    ini.set(key + ".name", name);
    return true;
}

}  // namespace wearparts
