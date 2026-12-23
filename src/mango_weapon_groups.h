#pragma once
#include "core.h"
#include <iterator>

namespace weapons::groups {
enum Family : uint8_t {
    Pistols, Revolvers, Smgs, AssaultRifles, Rifles, MachineGuns, Shotguns, Snipers,
    Launchers, SpecialGuns, Throwables, Melee, Sports, Tools, Count
};
inline constexpr const char* names[] = {
    "Pistols", "Revolvers", "SMGs", "Assault Rifles", "Rifles", "Machine Guns", "Shotguns", "Sniper Rifles",
    "Heavy & Launchers", "Special Guns", "Throwables", "Melee", "Sports & Toys", "Tools & Other"
};
static_assert(std::size(names) == Count);

// Keep the original native fallback for loadout slots. A golf club still takes
// the melee slot and a flare gun still takes a handgun slot.
inline Family baseFamily(uint32_t group) {
    static const struct { uint32_t hash; Family family; } rules[] = {
        {util::joaat("GROUP_PISTOL"), Pistols}, {util::joaat("GROUP_REVOLVER"), Revolvers},
        {util::joaat("GROUP_SMG"), Smgs}, {util::joaat("GROUP_RIFLE"), AssaultRifles},
        {util::joaat("GROUP_REPEATER"), Rifles}, {util::joaat("GROUP_MG"), MachineGuns},
        {util::joaat("GROUP_SHOTGUN"), Shotguns}, {util::joaat("GROUP_SNIPER"), Snipers},
        {util::joaat("GROUP_HEAVY"), Launchers}, {util::joaat("GROUP_THROWN"), Throwables},
        {util::joaat("GROUP_MELEE"), Melee}
    };
    for (auto rule : rules) if (group == rule.hash) return rule.family;
    return Tools;
}

// 1.0.2.1 item catalog (catalog_sp.zmt), cross-checked against the weapon specs.
// The gameplay groups merge rifle families and put both LMGs in GROUP_HEAVY.
inline Family display(uint32_t hash, uint32_t group) {
    switch (hash) {
    case 0xD1882243u: case 0xF2FB85F4u: // AdB M350, Goodwin LMG 6
        return MachineGuns;
    case 0x7115D13Au: case 0x9A605B86u: // GLR40, Boomer
    case 0x1FEF3CBDu: case 0x5DDF8E20u: // H-AT and its story variant
        return Launchers;
    case 0xE685E32Fu: case 0xACBF3E81u: case 0xCF339C0Du: // Mediator, M306, M306 TMR
    case 0x77080F3Eu: case 0x5694B416u: // W-14, W-22
        return Rifles;
    case 0x9C7767FEu: case 0xCECD88ABu: case 0xF591E1D5u: // Speargun, flare gun, stun gun
        return SpecialGuns;
    case 0x0208AC5Fu: case 0x2B14D923u: case 0x74FBF8D2u: // Golf clubs and tennis racket
    case 0x1D1EABBBu: case 0x6D3C24F6u: case 0x7B806ACEu:
        return Sports;
    }
    if (group == util::joaat("GROUP_LAUNCHER")) return Launchers;
    if (group == util::joaat("GROUP_STUNGUN")) return SpecialGuns;
    if (group == util::joaat("GROUP_SPORTS")) return Sports;
    return baseFamily(group);
}
} // namespace weapons::groups
