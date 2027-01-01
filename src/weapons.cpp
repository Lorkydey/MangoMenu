// Mango Menu - Weapons.
//
// What GTA VI 1.0.2.1 offers, and what is used here (each checked in game unless marked EXP):
//  * Names: the game's own English weapon text table (data.rpf, 8756a159d58e61f7) is keyed by the weapon
//    hash itself, so every weapon has its real name ("Klose K17", "Kozlov KZ-59", ...). The table also holds
//    manufacturers, calibers and descriptions; IS_WEAPON_VALID keeps only real weapons (checked in game:
//    true for 0x5875B5DC Klose K17, false for 0x06A216BD "Fairview Firearms").
//  * Categories: use the weapon spec group and the item catalog's exceptions for browsing.
//    Loadout slots still use the original group and the carry class.
//  * Giving: weapons are inventory items; VI_GIVE_ITEM_TO_PED_ASYNC adds them (vspawn::giveItemRaw). The game's
//    weapon collections (_GIVE_WEAPON_COLLECTION_TO_PED, cheat loadouts) don't touch a story character's inventory.
//    The give's last cell picks how it lands (the native's body, RVA 0x192DE36, research\weapons\NOTES.md):
//    0 = equip if there's room, 1 = the game's pickup behaviour (swap: the weapon already in that place is dropped),
//    2 = skip the room check and don't equip. Its high half says what to do with no room (0 refuse, 1 drop the
//    weapon in that place as a pickup, 2 remove it).
//  * What you carry: 2 long guns, 2 handguns, 1 melee and a throwable, on fixed places on the body; the wheel shows
//    only those. Raising the game's carry-limit numbers (carry.cpp, lab only) adds no places (tested 2026-12-05). A give
//    that equips into a full place plays "take the new one, throw the old one", and many in a row queue those up (the
//    melee loop of 0.8.x's Give All). So there is no Give All: Loadouts (below) choose what goes in those places and
//    swap by removing first, so nothing is thrown or dropped.
//  * Ammo: GET_PED_AMMO_TYPE_FROM_WEAPON / GET_MAX_AMMO / SET_PED_AMMO_BY_TYPE; no reload with
//    SET_PED_INFINITE_AMMO_CLIP.
//  * Impact effects: IS_PED_SHOOTING, then a synchronous line probe from the camera along its aim
//    (START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE + GET_SHAPE_TEST_RESULT, checked in game: status 2,
//    hit flag, end point, entity) and ADD_EXPLOSION / START_SCRIPT_FIRE / teleport / delete / push at the hit.
//
// Translations (0.10.0): weapon and category names in the selected language, by xuanwoa (github.com/xuanwoa, pull
// request #15).
#include "kerosene.h"
#include "mango_manager.h"
#include "mango_mounts.h"
#include "mango_rapid.h"
#include "mango_weapon_groups.h"
#include <cstring>
#include <array>

#include "weapons_default.inc"

namespace weapons {
using Setup=std::vector<uint32_t>;
static bool busyBench();
static void editSavedGun(uint32_t hash);
static void showWeapon(ui::Item&,uint32_t,const Setup&);
namespace {
struct Weapon {
    uint32_t hash;
    std::string name;
    uint32_t group;
    groups::Family family = groups::display(hash, group);
};
std::vector<Weapon> g_all;
bool g_validated = false;
int g_catMenu = -1, g_cat = 0;

// Options
bool g_infAmmo = false, g_noReload = false, g_oneHit = false;
Ped g_rapidOwner{};
uint32_t g_rapidGun = 0;
bool g_primeClip = false;
int g_impact = 0;  // 0 none, 1 explosive, 2 incendiary, 3 teleport, 4 delete, 5 push
const std::vector<std::string> kImpactNames = {"Off", "Explosive", "Incendiary", "Teleport Gun", "Delete Gun", "Force Gun"};
int g_explosionType = 0;
float g_explosionSize = 1.0f;
bool g_explosionSound = true;
double g_nextImpact = 0, g_nextAmmo = 0;

constexpr uint32_t kUnarmed = 0x5595784Fu;
constexpr uint64_t kGiveCount1 = 1ull | (0xFFFFFFFFull << 32);  // one of it
constexpr uint64_t kGiveReason = 0xE4DF46D5ull << 32;            // joaat("default")
// The give's last cell (see the notes at the top). Swap is the game's own pickup: selector 2, and with no room the
// weapon already in that place is dropped as a pickup (high half 1). SwapRemove: the same, but the weapon it replaces
// is removed instead of dropped (high half 2, RVA 0x5D193E1 -> 0x2EC0C50).
enum class Fit : uint64_t { Keep = 0, Swap = 1ull | (1ull << 32), SwapRemove = 1ull | (2ull << 32), Store = 2 };


void validate() {
    if (g_validated) return;
    g_validated = true;
    g_all.clear();
    std::vector<uint32_t> seen;
    for (const auto& w : kWeaponTable) {
        if (std::find(seen.begin(), seen.end(), w.hash) != seen.end()) continue;
        seen.push_back(w.hash);
        if (w.hash == kUnarmed) continue;
        if (!WEAPON::IS_WEAPON_VALID(w.hash)) continue;
        g_all.push_back({w.hash, w.name, WEAPON::GET_WEAPONTYPE_GROUP(w.hash)});
    }
    // Spec IDs present in the archive's weapon builds but missing from the
    // localized names. Only expose those accepted by the running game.
    for(const auto& item: {std::pair<uint32_t,const char*>{0x5DDF8E20u,"Hauners H-AT (variant)"},
                           {0xA120AF7Bu,"Binoculars"}}){
        if(std::find(seen.begin(),seen.end(),item.first)!=seen.end())continue;
        seen.push_back(item.first);
        if(WEAPON::IS_WEAPON_VALID(item.first))
            g_all.push_back({item.first,item.second,WEAPON::GET_WEAPONTYPE_GROUP(item.first)});
    }
    if(g_all.empty()){g_validated=false;return;}
    // Same display name twice (Golf Club x5, Wrench x3...): number them so each stays reachable.
    std::vector<std::string> base;
    for (const Weapon& w : g_all) base.push_back(w.name);
    for (size_t i = 0; i < g_all.size(); ++i) {
        int n = 0;
        for (size_t j = 0; j < i; ++j) n += base[j] == base[i];
        if (n) g_all[i].name += util::fmt(" #%d", n + 1);
    }
    std::sort(g_all.begin(), g_all.end(), [](const Weapon& a, const Weapon& b) { return a.name < b.name; });
    util::log("weapons: %zu of %zu table entries are weapons in this build", g_all.size(), seen.size());
}

const Weapon* find(uint32_t h) {
    for (const Weapon& w : g_all)
        if (w.hash == h) return &w;
    return nullptr;
}

void fillAmmo(const Ped& p, uint32_t w) {
    uint32_t ammo = WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(p, w);
    if (!ammo) return;
    int mx = 0;
    vh::invoke<uint64_t>(0x85DF36CC23E9EDD3ull, p, &mx, w);  // GET_MAX_AMMO(ped, int*, weapon)
    if (mx <= 0) mx = 9999;
    WEAPON::SET_PED_AMMO_BY_TYPE(p, ammo, mx, 0);
}

uint32_t currentWeapon(const Ped& p) {
    alignas(16) uint64_t out[2] = {};
    vh::invoke<uint64_t>(0x465FE2ABC5781BB4ull, p, out, 0, FALSE);  // GET_CURRENT_PED_WEAPON(ped, Hash*, int, bool)
    return uint32_t(out[0]);
}

// On your body, what the wheel shows. IS_PED_CARRYING_WEAPON looks the weapon up in the carried set (RVA 0x1AEEA60,
// the same lookup SET_CURRENT_PED_WEAPON uses).
bool carried(const Ped& p, uint32_t w) { return WEAPON::IS_PED_CARRYING_WEAPON(p, w) != FALSE; }
// Yours at all: carried, "got", or in the character's inventory.
bool has(const Ped& p, uint32_t w) {
    if (carried(p, w) || WEAPON::HAS_PED_GOT_WEAPON(p, w, 0, FALSE)) return true;
    const int inv = INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(p);
    if (inv == 0 || inv == -1) return false;
    return INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID(inv, w, FALSE) > 0;
}

// One give through the game's inventory (worker fiber: it waits for the game's answer, a few frames).
// Weapons are inventory items: VI_GIVE_ITEM_TO_PED_ASYNC adds one (checked in game 2026-12-02: Klose K17 joined
// Jason's inventory, HAS_PED_GOT_WEAPON true, SET_CURRENT_PED_WEAPON put it in his hand). The weapon-only async give
// and _GIVE_WEAPON_COLLECTION_TO_PED leave a story character's persistent inventory unchanged.
bool giveOne(const Ped& p, uint32_t w, Fit fit, std::string* why) {
    if (!vspawn::giveItemRaw(p, w, kGiveCount1, kGiveReason, uint64_t(fit), why)) return false;  // refused: no wait
    for (int i = 0; i < 30 && !has(p, w); ++i) WAIT(0);
    return has(p, w);
}

// A single weapon from the menu, into your hands. Lands without swapping anything out first; when that kind is full
// (2 long guns, 2 handguns, 1 melee) the game replaces one and removes it instead of dropping it (Fit::SwapRemove).
bool give(const Ped& p, uint32_t w, bool equip) {
    std::string why;
    if (!carried(p, w)) {
        giveOne(p, w, Fit::Keep, &why);
        for (int i = 0; i < 30 && !carried(p, w); ++i) WAIT(0);
        if (!carried(p, w)) {
            util::log("give weapon %08X: %s; replacing one of that kind", w, why.empty() ? "no room" : why.c_str());
            why.clear();
            giveOne(p, w, Fit::SwapRemove, &why);
            for (int i = 0; i < 30 && !carried(p, w); ++i) WAIT(0);
        }
        if (!carried(p, w)) {
            util::log("give weapon %08X: %s", w, why.empty() ? "not carried" : why.c_str());
            return false;
        }
    }
    fillAmmo(p, w);
    if (equip) WEAPON::SET_CURRENT_PED_WEAPON(p, w, TRUE, 0, FALSE, FALSE, 0);
    return true;
}

// ---- Loadouts --------------------------------------------------------------------------------------------------
// GTA VI carries 2 long guns, 2 handguns, 1 melee weapon and a throwable, each on a fixed place on the body; the wheel
// shows only those (tested 2026-12-05: no limit change adds places). A loadout says what goes in those places.
// Applying one, kind by kind (only the kinds the loadout names):
//  1. what you carry of that kind is removed with WEAPON::_REMOVE_PED_WEAPONS_OF_TYPE(ped, carry class): the game's
//     own remove transaction for the first carried weapon of that class (RVA 0x2EE6AD0 -> 0x2EC0D10). Removed, not
//     dropped and not stored: nothing lands on the ground and no copies pile up in your inventory. Only weapons on your
//     body are touched (the native skips weapons without a body object), and if it ever takes a weapon of another
//     kind, that one is given straight back;
//  2. the loadout's weapons are given with Fit::Keep (equip only where there's room), into the places just freed, so
//     there is no swap animation and nothing is thrown;
//  3. full ammo, and the first long gun (else handgun) goes in your hands.
// Each step waits for the game to report it (a few frames), so a whole loadout takes about a second.
enum Kind { kLong, kHand, kMelee, kThrow, kOther, kKinds };
const char* const kKindName[] = {"Long Guns", "Handguns", "Melee", "Throwable", "Other"};
const int kKindCap[] = {2, 2, 1, 1, 0};

std::vector<int> g_class;  // carry class per g_all entry (-1 unknown), filled once
std::vector<int> g_kind;   // Kind per g_all entry
bool g_kindsReady = false;
bool g_applying = false;

void classify() {
    if (g_kindsReady) return;
    validate();
    if(g_all.empty())return;
    g_kindsReady = true;
    g_class.assign(g_all.size(), -1);
    g_kind.assign(g_all.size(), kOther);
    int known = 0;
    for (size_t i = 0; i < g_all.size(); ++i) {
        const int c = carry::weaponClass(g_all[i].hash);
        const auto grp = groups::baseFamily(g_all[i].group);
        g_class[i] = c;
        known += c >= 0;
        Kind k;
        if (grp == groups::Melee) k = kMelee;
        else if (grp == groups::Throwables) k = kThrow;
        else if (c == 3) k = kLong;
        else if (c == 2) k = kHand;
        else if (c == 1) k = kMelee;  // shares the one-of-a-kind place with melee
        else if (grp == groups::Pistols || grp == groups::Revolvers) k = kHand;
        else if (grp == groups::Tools) k = kOther;
        else k = kLong;
        g_kind[i] = k;
    }
    int n[kKinds] = {};
    for (int k : g_kind) ++n[k];
    util::log("weapons: loadout kinds: %d long guns, %d handguns, %d melee, %d throwables, %d other (carry class read for %d of %zu)",
              n[kLong], n[kHand], n[kMelee], n[kThrow], n[kOther], known, g_all.size());
}
int indexOf(uint32_t h) {
    for (size_t i = 0; i < g_all.size(); ++i)
        if (g_all[i].hash == h) return int(i);
    return -1;
}
int kindOf(uint32_t h) { classify(); const int i = indexOf(h); return i < 0 ? kOther : g_kind[size_t(i)]; }
std::string nameOf(uint32_t h) { const Weapon* w = find(h); return w ? w->name : util::fmt("0x%08X", h); }
// The name the menu shows: the selected language's (nameOf is the English, for the log).
std::string shownName(uint32_t h) {
    auto fallback = nameOf(h);
    if (h == 0x5DDF8E20u && fallback == "Hauners H-AT (variant)")
        fallback = util::fmt("%s (variant)", "Hauners H-AT");
    else if (h == 0xA120AF7Bu && fallback == "Binoculars")
        fallback = i18n::tr("Binoculars");
    return i18n::nameHash("weapon", h, fallback);
}

bool onBody(const Ped& p, uint32_t w) { return carried(p, w); }

// What you carry, for the menu's rows: read at most twice a second (113 lookups), not every frame.
std::vector<uint32_t> g_bodyCache;
double g_bodyAt = -1;
std::vector<uint32_t> carriedAll(const Ped& p);
std::string carriedNames(int kind) {
    const double t = util::now();
    if (t - g_bodyAt > 0.5 || t < g_bodyAt) { g_bodyCache = carriedAll(game::me()); g_bodyAt = t; }
    std::string s;
    for (uint32_t h : g_bodyCache)
        if (kindOf(h) == kind) s += (s.empty() ? "" : ", ") + shownName(h);
    return s.empty() ? i18n::tr("none") : s;
}

std::vector<uint32_t> carriedOfKind(const Ped& p, int kind) {
    classify();
    std::vector<uint32_t> out;
    for (size_t i = 0; i < g_all.size(); ++i)
        if (g_kind[i] == kind && onBody(p, g_all[i].hash)) out.push_back(g_all[i].hash);
    return out;
}
std::vector<uint32_t> carriedAll(const Ped& p) {
    classify();
    std::vector<uint32_t> out;
    for (const Weapon& w : g_all)
        if (onBody(p, w.hash)) out.push_back(w.hash);
    return out;
}
struct Loadout {
    std::string name;
    std::vector<uint32_t> weapons;
    uint32_t drawn=0;
    std::map<uint32_t,Setup> parts;
};

// The weapons of a loadout that this build has, per kind, capped to the places the body has.
void plan(const std::vector<uint32_t>& weapons, std::vector<uint32_t> want[kKinds], std::string* extra) {
    for (uint32_t h : weapons) {
        if (!h || !find(h)) continue;
        const int k = kindOf(h);
        if (k == kOther) continue;
        if (std::find(want[k].begin(), want[k].end(), h) != want[k].end()) continue;
        if (int(want[k].size()) >= kKindCap[k]) {
            if (extra) *extra += (extra->empty() ? "" : ", ") + shownName(h);
            continue;
        }
        want[k].push_back(h);
    }
}

std::string describe(const std::vector<uint32_t>& weapons) {
    std::vector<uint32_t> want[kKinds];
    std::string extra;
    plan(weapons, want, &extra);
    std::string out;
    for (int k = 0; k < kOther; ++k) {
        if (want[k].empty()) continue;
        std::string names;
        for (uint32_t h : want[k]) names += (names.empty() ? "" : ", ") + shownName(h);
        out += util::fmt("%s%s: %s.", out.empty() ? "" : " ", i18n::tr(kKindName[k]).c_str(), names.c_str());
    }
    if (!extra.empty()) out += (out.empty() ? "" : " ") + util::fmt("Not carried (no room): %s.", extra.c_str());
    return out.empty() ? i18n::tr("None of its weapons are in this game build.") : out;
}

#include "mango_loadout_apply.inc"

Loadout current(const Ped& p, const std::string& name) {
    Loadout lo{name, {}};
    lo.drawn=currentWeapon(p);
    for (int k : {kLong, kHand, kMelee, kThrow}) {
        std::vector<uint32_t> c = carriedOfKind(p, k);
        if (int(c.size()) > kKindCap[k]) c.resize(size_t(kKindCap[k]));
        lo.weapons.insert(lo.weapons.end(), c.begin(), c.end());
    }
    return lo;
}

// Built-in loadouts (hashes from the game's weapon table; a weapon this build lacks is skipped).
const struct { const char* name; uint32_t w[6]; } kPresets[] = {
    {"Assault", {0x5DD5E66Du /*Kozlov KZ-59*/, 0x298D4E30u /*Duke 556*/, 0x5875B5DCu /*Klose K17*/,
                 0xA96D4140u /*Scorpio Akulus*/, 0x4969611Cu /*Combat Knife*/, 0xC24E18BFu /*Frag Grenade*/}},
    {"Close Quarters", {0x2E40179Cu /*Girardi AZ1200*/, 0x9B877501u /*Vom Feuer VF5*/, 0x5875B5DCu /*Klose K17*/,
                        0xED6E6008u /*Machete*/, 0x517AB3F0u /*Molotov*/, 0}},
    {"Marksman", {0xF6F083A9u /*Fairview FF-50*/, 0xACBF3E81u /*Hillinger M306*/, 0x5875B5DCu /*Klose K17*/,
                  0xA96D4140u /*Scorpio Akulus*/, 0x6B992EEEu /*Hunting Knife*/, 0x82ACE2D4u /*Flash Grenade*/}},
    {"Heavy", {0xD1882243u /*AdB M350 Combat MG*/, 0x1FEF3CBDu /*Hauners H-AT RPG*/, 0x5875B5DCu /*Klose K17*/,
               0x40C2BFB8u /*Wortham WCR1*/, 0x027DF103u /*Sledgehammer*/, 0x25EAE03Cu /*Sticky Bomb*/}},
};
Loadout preset(size_t i) {
    Loadout lo{i18n::tr(kPresets[i].name), {}};
    for (uint32_t h : kPresets[i].w) if(h)lo.weapons.push_back(h);
    return lo;
}

// See mango_loadout_files.inc for the on-disk format.
std::vector<Loadout> g_saved;
bool g_savedLoaded = false;
unsigned g_savedRevision = 0;
int g_savedSel = -1;
double g_deleteArmed = 0;
std::wstring loadoutPath() { return util::dataDir() + L"loadouts.txt"; }
std::string partCount(size_t n) { return util::fmt("%zu part%s", n, i18n::plural(n)); }
#include "mango_loadout_files.inc"

std::string cleanName(std::string s, const std::string& fallback) {
    for (char& c : s) if (c == '|' || c == '\r' || c == '\n') c = ' ';
    s = util::trim(s);
    if(!s.empty() && s.front()=='#')s.front()='_';
    return s.empty() ? fallback : s;
}

// The builder: one place per row; index 0 = Keep (leave what you carry there).
const int kSlotKind[6] = {kLong, kLong, kHand, kHand, kMelee, kThrow};
const char* const kSlotName[6] = {"Long Gun 1", "Long Gun 2", "Handgun 1", "Handgun 2", "Melee", "Throwable"};
int g_slot[6] = {};
std::vector<uint32_t> g_choices[kKinds];  // per kind, by name
void buildChoices() {
    classify();
    for (auto& c : g_choices) c.clear();
    for (size_t i = 0; i < g_all.size(); ++i) g_choices[g_kind[i]].push_back(g_all[i].hash);
}
uint32_t slotHash(int s) {
    const auto& c = g_choices[kSlotKind[s]];
    return (g_slot[s] > 0 && g_slot[s] <= int(c.size())) ? c[size_t(g_slot[s] - 1)] : 0;
}
Loadout g_builderSource;
void setSlots(const Loadout& source) {
    g_builderSource=source;
    const auto& weapons=source.weapons;
    buildChoices();
    for (int& v : g_slot) v = 0;
    std::vector<uint32_t> want[kKinds];
    plan(weapons, want, nullptr);
    int used[kKinds] = {};
    for (int s = 0; s < 6; ++s) {
        const int k = kSlotKind[s];
        if (used[k] >= int(want[k].size())) continue;
        const uint32_t h = want[k][size_t(used[k]++)];
        const auto& c = g_choices[k];
        const auto it = std::find(c.begin(), c.end(), h);
        if (it != c.end()) g_slot[s] = int(it - c.begin()) + 1;
    }
}
Loadout builderLoadout() {
    Loadout lo{i18n::tr("your loadout"), {}};
    for (int s = 0; s < 6; ++s)
        if (uint32_t h = slotHash(s); h && !includes(lo.weapons,h)) {
            lo.weapons.push_back(h);
            if(h==g_builderSource.drawn)lo.drawn=h;
            if(g_builderSource.parts.count(h))lo.parts[h]=g_builderSource.parts.at(h);
        }
    return lo;
}

int g_loadoutsMenu = -1, g_builderMenu = -1, g_savedMenu = -1;

void buildLoadoutMenus() {
    g_loadoutsMenu = ui::create("Guns", "loadouts");
    g_builderMenu = ui::create("Build a Loadout", "loadout_builder");
    ui::get(g_builderMenu).remember = false;  // its picks follow what you carry; loadouts.txt keeps saved loadouts
    g_savedMenu = ui::create("Loadout", "loadout_saved");

    ui::get(g_loadoutsMenu).rebuild = [](ui::Menu& m) {
        validate();
        classify();
        loadSaved();
        m.link("Build a Loadout",g_builderMenu,"Choose up to six weapons.",[]{setSlots(current(game::me(),""));});
        m.action("Save What I Carry...","Reads each gun and its fitted parts.",[]{
            ui::textInput("Loadout name",util::fmt("Loadout %zu",g_saved.size()+1),[](auto name){
                saveCarried(cleanName(name,util::fmt("Loadout %zu",g_saved.size()+1)));
            });
        });
        for(size_t i=0;i<g_saved.size();++i){
            auto& lo=g_saved[i];
            m.link(lo.name,g_savedMenu,"Enter to manage. Right to equip.",[i]{g_savedSel=int(i);g_deleteArmed=0;})
                .right([lo]{apply(lo,false);},"Equip")
                .val([n=lo.weapons.size()]{return util::fmt("%zu weapon%s",n,i18n::plural(n));});
            loadoutCard(m.items.back(),lo);
        }
        for(size_t i=0;i<std::size(kPresets);++i){
            auto lo=preset(i);
            m.action(lo.name,"Enter to equip. Right to edit.",[lo]{apply(lo,false);})
                .right([lo]{setSlots(lo);ui::push(g_builderMenu);},"Edit")
                .val([]{return std::string("Preset");});
            loadoutCard(m.items.back(),lo);
        }
        m.info("Last result","Verified on your weapon wheel.",[]{return report.empty()?std::string("Ready"):report;});
        for(int k:{kLong,kHand,kMelee,kThrow})m.info(i18n::tr(kKindName[k]),"On your wheel",[k]{return carriedNames(k);});
    };

    ui::get(g_builderMenu).rebuild = [](ui::Menu& m) {
        buildChoices();
        for (int s = 0; s < 6; ++s) {
            std::vector<std::string> opts{"Keep"};
            for (uint32_t h : g_choices[kSlotKind[s]]) opts.push_back(shownName(h));
            m.list(kSlotName[s], &g_slot[s], opts,
                   "Left or Right to choose. Keep leaves this slot alone.",[s]{
                       if(slotHash(s))for(int j=0;j<6;++j)if(j!=s && slotHash(j)==slotHash(s))g_slot[j]=0;
                       ui::refresh();
                   });
            if(auto h=slotHash(s))showWeapon(m.items.back(),h,g_builderSource.parts.count(h)?g_builderSource.parts.at(h):Setup{});
        }
        m.action("Equip This Loadout", "Puts these weapons on your body with full ammo. What they replace is removed, not dropped.",
                 [] { apply(builderLoadout(), true); });
        m.action("Save As Loadout...", "Save your choices and the fitted parts on guns you carry.", [] {
            auto lo=builderLoadout();
            if(lo.weapons.empty())return util::notify("Pick at least one weapon first");
            auto fallback=util::fmt("Loadout %zu",g_saved.size()+1);
            ui::textInput("Name this loadout:",fallback,[lo,fallback](const std::string& name) mutable {
                lo.name=cleanName(name,fallback);
                saveLoadout(std::move(lo));
            });
        });
        m.action("Start From What I Carry", "Fill the places with your current weapons.", [] {
            setSlots(current(game::me(), ""));
            ui::refresh();
        });
        m.action("Clear Choices", "Every place back to Keep.", [] {
            for (int& v : g_slot) v = 0;
            ui::refresh();
        });
    };

    ui::get(g_savedMenu).rebuild = [](ui::Menu& m) {
        if (g_savedSel < 0 || g_savedSel >= int(g_saved.size())) return;
        m.title = g_saved[size_t(g_savedSel)].name;
        m.action("Equip", "Put this loadout on your body with full ammo. What it replaces is removed, not dropped.",
                 [] { apply(g_saved[size_t(g_savedSel)], false); });
        m.link("Edit in Builder", g_builderMenu, "Load it into Build a Loadout.", [] { setSlots(g_saved[size_t(g_savedSel)]); });
        m.action("Overwrite With What I Carry", "Replace its weapons with your current ones.", [] {
            saveCarried(g_saved[size_t(g_savedSel)].name,g_savedSel);
        });
        m.action("Rename...", "Give it a new name.", [] {
            ui::textInput("New name:", g_saved[size_t(g_savedSel)].name, [](const std::string& s) {
                if (g_savedSel < 0 || g_savedSel >= int(g_saved.size())) return;
                if(g_applying)return util::notify("Wait for the current loadout");
                g_saved[size_t(g_savedSel)].name = cleanName(s, g_saved[size_t(g_savedSel)].name);
                saveSaved();
                ui::refresh();
            });
        });
        m.action("Delete", "Press twice to delete this loadout.", [] {
            if(g_applying)return util::notify("Wait for the current loadout");
            const double t = util::now();
            if (t > g_deleteArmed) { g_deleteArmed = t + 3.0; return util::notify("Press Delete again to confirm"); }
            g_deleteArmed = 0;
            const std::string n = g_saved[size_t(g_savedSel)].name;
            g_saved.erase(g_saved.begin() + g_savedSel);
            g_savedSel = -1;
            if(!saveSaved()){ui::pop();return;}
            util::notify("Deleted \"%s\"", n.c_str());
            ui::pop();
        });
        auto& saved=g_saved[size_t(g_savedSel)];
        for(auto& row:m.items)loadoutCard(row,saved);
        for(auto hash:saved.weapons)if(find(hash)){
            auto parts=saved.parts.count(hash)?saved.parts.at(hash):Setup{};
            m.action(shownName(hash),"Open this weapon in the workshop.",[hash]{editSavedGun(hash);})
                .val([parts,known=bool(saved.parts.count(hash))]{
                    return known?partCount(parts.size()):std::string("Keep parts");
                });
            showWeapon(m.items.back(),hash,parts);
        }
        m.info("Weapons", "", [] {
            if (g_savedSel < 0 || g_savedSel >= int(g_saved.size())) return std::string();
            std::string s;
            for (uint32_t h : g_saved[size_t(g_savedSel)].weapons) s += (s.empty() ? "" : ", ") + shownName(h);
            return s;
        });
    };
}

void refillAll() {
    Ped p = game::me();
    for (const Weapon& w : g_all) fillAmmo(p, w.hash);
    WEAPON::_REFILL_AMMO_IN_CURRENT_PED_WEAPON(p);
}

// Camera ray: where the player's shot lands (the gameplay camera's line, as the crosshair is).
bool traceAim(Vector3 from, Vector3 d, Vector3* at, Entity* hitEnt) {
    Vector3 to = game::vec(from.x + d.x * 1000.f, from.y + d.y * 1000.f, from.z + d.z * 1000.f);
    return game::traceSegment(from, to, -1, game::me(), at, hitEnt);
}
bool aimHit(Vector3* at, Entity* hitEnt) {
    return traceAim(CAM::GET_GAMEPLAY_CAM_COORD(),game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2)),at,hitEnt);
}

void onShotImpl();
void onShot() { onShotImpl(); }
void onShotImpl() {
    Vector3 at;
    Entity e;
    if (!aimHit(&at, &e)) return;
    Ped me = game::me();
    if (g_oneHit && e.valid() && ENTITY::IS_ENTITY_A_PED(e) && e != me)
        ENTITY::SET_ENTITY_HEALTH(e, 0, me, FALSE, FALSE);
    // Explosive / incendiary rounds never go off right next to you (a shot into a wall at arm's length).
    const Vector3 mc = game::coords(me);
    const float dx = at.x - mc.x, dy = at.y - mc.y, dz = at.z - mc.z;
    const bool tooClose = dx * dx + dy * dy + dz * dz < 3.0f * 3.0f * std::max(1.0f, g_explosionSize);
    if ((g_impact == 1 || g_impact == 2) && tooClose) return;
    switch (g_impact) {
    case 1: FIRE::ADD_EXPLOSION(at, g_explosionType, g_explosionSize, g_explosionSound ? TRUE : FALSE, FALSE, 1.0f); break;
    case 2: FIRE::START_SCRIPT_FIRE(at, 25.f, Any(0), 1.0f, 0); break;
    case 3:
        bookmarks::rememberSpot();
        game::teleport(game::mover(), game::vec(at.x, at.y, at.z + 1.0f));
        break;
    case 4:
        if (e.valid() && e != me && e != game::vehicle()) {
            Entity del = e;
            game::deleteEntity(del);
        }
        break;
    case 5:
        if (e.valid() && e != me) {
            Vector3 from = CAM::GET_GAMEPLAY_CAM_COORD();
            float dx = at.x - from.x, dy = at.y - from.y, dz = at.z - from.z, l = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (l > 0.01f) {
                const float f = 60.f / l;
                ENTITY::APPLY_FORCE_TO_ENTITY(e, 1, game::vec(dx * f, dy * f, dz * f + 10.f), game::vec(0, 0, 0), 0, FALSE, TRUE,
                                              TRUE, FALSE, TRUE);
            }
        }
        break;
    default: break;
    }
}

}  // namespace

bool aimPoint(Vector3* at) { return aimHit(at, nullptr); }
bool aimPoint(Vector3 origin,Vector3 direction,Vector3* at) { return traceAim(origin,direction,at,nullptr); }

void testImpact(int mode) {
    int keep = g_impact;
    g_impact = mode;
    Vector3 at{};
    Entity e;
    bool ok = aimHit(&at, &e);
    util::log("lab: aim %s at %.1f %.1f %.1f ent %s", ok ? "hit" : "miss", at.x, at.y, at.z, e.valid() ? "yes" : "no");
    onShot();
    g_impact = keep;
}

// lab: wfit HASH MODE (0 keep, 1 swap, 2 store, 3 swap removing) and carry [on|off]
std::string giveWithFit(uint32_t w, int mode) {
    Ped p = game::me();
    const bool before = has(p, w);
    std::string why;
    const Fit fit = mode == 1 ? Fit::Swap : mode == 2 ? Fit::Store : mode == 3 ? Fit::SwapRemove : Fit::Keep;
    const bool ok = giveOne(p, w, fit, &why);
    return util::fmt("%s (had it before: %s) %s", ok ? "in the inventory" : "NOT added", before ? "yes" : "no", why.c_str());
}
std::string carryState(const std::string& arg) {
    validate();
    if (arg == "on") carry::raise(game::me());
    else if (arg == "off") carry::restore(game::me());
    carry::Limits l;
    std::string why;
    const bool sup = carry::supported(&why);
    if (!carry::read(game::me(), &l)) return util::fmt("carry: no limits read (%s)", sup ? "not a character inventory" : why.c_str());
    return util::fmt("carry: inventory %08X long %d, hand %d, third %d", uint32_t(l.inventory), l.longGuns, l.handguns, l.third);
}

std::string loadoutState() {
    Ped p = game::me();
    classify();
    std::string out;
    for (size_t i = 0; i < g_all.size(); ++i)
        if (carried(p, g_all[i].hash))
            out += util::fmt("%s%s [%s, class %d]", out.empty() ? "" : "; ", g_all[i].name.c_str(), kKindName[g_kind[i]], g_class[i]);
    return "loadout: " + (out.empty() ? std::string("nothing carried") : out);
}

std::string inventory(const Ped& p) {
    validate();
    std::string out;
    int n = 0;
    for (const Weapon& w : g_all)
        if (WEAPON::HAS_PED_GOT_WEAPON(p, w.hash, 0, FALSE)) { out += w.name + ", "; ++n; }
    return util::fmt("%d: ", n) + out;
}

#include "mango_workbench.inc"
void reloadSavedLoadouts(){
    if(!g_savedLoaded)return;
    ++g_savedRevision;
    g_savedSel=workbench::editingSet=-1;
    g_deleteArmed=0;
    g_saved.clear();
    g_savedLoaded=false;
    loadSaved();
}
static bool busyBench(){return workbench::multi::batch.running;}
static void editSavedGun(uint32_t hash) {
    if(g_savedSel<0 || g_savedSel>=int(g_saved.size()))return;
    if(!includes(g_saved[g_savedSel].weapons,hash))return;
    workbench::open(hash,0,g_savedSel);
}
namespace {
// Prefer a stable hand object. If the game keeps the weapon holstered,
// read its own slots without giving it, changing ammo or equipping it.
bool snapshotParts(const Carrier& actor,uint32_t hash,Setup& out,const Setup* known){
    using namespace workbench;
    if(!actor.valid() || !carried(actor.p,hash))return false;
    bool covered=false;
    auto readHand=[&](const Entity& obj){
        if(!obj.valid())return false;
        ListState state;
        auto menu=catalog(hash,&state);
        if(state==ListState::Invalid || inventoryChoices(hash,obj,menu)==Query::Changed)return false;
        if(menu.empty())return false;
        // A newly drawn gun can publish just one mod while already wearing
        // several. Probe exact slot IDs for this gun as read-only candidates,
        // never as permission to install them or proof that a slot is empty.
        covered=!known || std::all_of(known->begin(),known->end(),[&](uint32_t id){return contains(menu,id);});
        if(std::any_of(menu.begin(),menu.end(),[&](uint32_t id){return rack::lookup(hash,id)!=nullptr;})){
            auto it=std::lower_bound(std::begin(rack::specs),std::end(rack::specs),hash,
                [](const rack::Spec& s,uint32_t h){return s.weapon<h;});
            for(;it!=std::end(rack::specs) && it->weapon==hash;++it)
                if(!contains(menu,it->mod))menu.push_back(it->mod);
        }
        auto fitted=readParts(obj,menu);
        if(known && !covered)covered=std::all_of(known->begin(),known->end(),[&](uint32_t id){
            return contains(fitted,id);
        });
        if(fitted.size()>limit || !(held(hash)==obj))return false;
        out=std::move(fitted);
        return true;
    };
    if(!held(hash).valid()){
        if(rack::snapshot(actor,hash,out))return true;
        if(!actor.draw(hash))return actor.valid() && carried(actor.p,hash) && rack::snapshot(actor,hash,out);
    }
    Setup previous;
    bool seen=false;
    Entity last{};
    for(int i=0;i<18 && actor.valid();++i){
        WAIT(0);
        if(!actor.valid() || !carried(actor.p,hash))return false;
        auto obj=held(hash);
        if(!readHand(obj)){
            seen=false;
            if(i==2 && rack::snapshot(actor,hash,out))return true;
            continue;
        }
        // The entity and its parts may become available on different frames.
        if(seen && last==obj && same(previous,out) && i>=(!out.empty()?3:7)){
            // A partial hand list may report structural parts but omit an
            // inventory optic. Compare only the configurable parts.
            const bool hadParts=!out.empty();
            rack::excludeFixed(hash,out);
            Setup inventory;
            if(rack::snapshot(actor,hash,inventory)){
                if(!std::all_of(out.begin(),out.end(),[&](uint32_t id){return includes(inventory,id);}))
                    return false;
                out=std::move(inventory);
            }else if((hadParts && out.empty()) || !covered)return false;
            return true;
        }
        last=obj;
        previous=out;
        seen=true;
    }
    return rack::snapshot(actor,hash,out);
}
bool confirmParts(const Carrier& actor,uint32_t hash,const Setup& expected){
    using namespace workbench;
    Preset p{hash,shownName(hash),expected};
    migrate(p,archiveChoices(hash));
    rack::excludeFixed(hash,p.parts);
    Setup actual;
    if((!expected.empty() && p.parts.empty()) || !snapshotParts(actor,hash,actual,&p.parts))return false;
    // The game can keep a factory part installed in an otherwise bare slot.
    for(auto id:p.parts)if(!contains(actual,id))return false;
    for(auto id:actual)if(!contains(p.parts,id)){
        auto spec=rack::lookup(hash,id);
        if(!spec || !spec->isDefault)return false;
    }
    return true;
}
bool restoreParts(const Carrier& actor,uint32_t hash,const Setup& parts,bool preferWheel){
    using namespace workbench;
    if(!actor.valid() || !supported() || !carried(actor.p,hash))return false;
    Preset p{hash,shownName(hash),parts};
    migrate(p,archiveChoices(hash));
    // Normalize legacy snapshots in memory only, before choosing hand
    // or wheel. Never turn a list of structural IDs into a clear ('-').
    rack::excludeFixed(hash,p.parts);
    if(parts.size()!=p.parts.size()){
        util::log("Loadout %08X: %zu parts, skipped %zu fixed components",hash,p.parts.size(),parts.size()-p.parts.size());
        if(p.parts.empty())return false;
    }
    rack::Session wheel{actor,hash,0};
    wheel.wheelOnly=true;
    if(preferWheel && !held(hash).valid()){
        // Commit secondary parts to the exact carried copy when available.
        // Fall back to the ordinary hand path only before a write, never
        // after a failed transaction or a character change.
        rack::Session pinned{actor,hash,rack::storyInventory(actor)};
        pinned.wheelOnly=true;
        std::vector<rack::Step> active;
        if(pinned.inv && rack::verifiedSlots(pinned,active)){
            multi::manualEdit(hash);
            auto result=rack::apply(actor,p,nullptr,&pinned,true);
            if(result!=Result::Unsupported || !actor.valid())return result==Result::Fitted;
        }
    }
    auto target=held(hash).valid()?Selection::Hand:selectWeapon(wheel);
    if(target==Selection::Unavailable || !actor.valid())return false;
    multi::manualEdit(hash);
    Setup menu;
    auto result=target==Selection::Wheel ? rack::apply(actor,p,nullptr,&wheel,true)
                                        : equipParts(actor,p,menu,nullptr,false,true);
    if(result!=Result::Fitted)util::log("Loadout %08X: could not verify %zu parts (%d)",hash,p.parts.size(),int(result));
    return result==Result::Fitted;
}
}
static void showWeapon(ui::Item& row,uint32_t h,const Setup& parts){
    workbench::art(row,{h,shownName(h),parts});
}

// No Reload and rapid fire share one native flag. Release only the ped
// we applied it to, including when a model switch changes the current ped.
static Ped clipOwner{};
static void releaseClip() {
    if (clipOwner.valid() && game::exists(clipOwner))
        WEAPON::SET_PED_INFINITE_AMMO_CLIP(clipOwner, FALSE);
    clipOwner = {};
}

int buildMenu() {
    int id = ui::create("Weapons", "weapons");
    buildLoadoutMenus();
    workbench::setup();
    int giveM = ui::create("Give Weapons", "give_weapons");
    g_catMenu = ui::create("Category", "weapon_category");
    int ammo = ui::create("Ammo", "ammo");
    int gun = ui::create("Bullets & Gun Modes", "gun_modes");

    ui::get(id)
        .link("Modify",workbench::choose,"Choose a weapon and preview accessories.")
        .link("Mod All Weapons",workbench::multi::page,"Use one setup across your weapons.",[]{
            if(!workbench::multi::batch.running)workbench::multi::resetReview(false);
        }).val([]()->std::string{
            return workbench::multi::batch.running?"Fitting":workbench::multi::future.enabled?"Auto-Fit":"";
        })
        .link("Favorite Presets",workbench::stars,"Equip a favorite or edit with Right.")
        .link("Accessory Presets",workbench::saved,"All your saved builds.")
        .link("Loadouts", g_loadoutsMenu,
              "What you carry: 2 long guns, 2 handguns, a melee weapon and a throwable. Presets, your own loadouts, and a builder. "
              "Swaps without dropping anything.")
        .link("Give Weapons", giveM, "Every weapon in the game by category, with its real name.")
        .link("Ammo", ammo, "Refill, infinite ammo, no reload.")
        .link("Bullets & Gun Modes", gun, "Explosive and incendiary rounds, teleport / delete / force guns, one-hit kills.")
        .action("Drop Current Weapon", "Drops the weapon in your hands.", [] {
            WEAPON::MAKE_PED_DROP_WEAPON(game::me(), TRUE, 0, FALSE, FALSE);
        })
        .info("Current Weapon", "What you're holding.", [] {
            uint32_t w = currentWeapon(game::me());
            validate();
            const Weapon* k = find(w);
            return k ? shownName(w) : (w == kUnarmed ? i18n::tr("Unarmed") : util::fmt("0x%08X", w));
        });

    ui::get(giveM).rebuild = [](ui::Menu& m) {
        validate();
        int counts[groups::Count]{};
        for (const Weapon& w : g_all) ++counts[w.family];
        for (int c = 0; c < groups::Count; ++c) {
            const int n = counts[c];
            if (!n) continue;
            const auto name = groups::names[c];
            m.link(name, g_catMenu, util::fmt("%d weapons.", n), [c] { g_cat = c; }).val([n] { return util::fmt("%d", n); });
            m.items.back().mangoImage = ui::galleryGroup(name);
            m.items.back().mangoFamily = name;
        }
        m.info("Weapons Found", "Names from the game's own text table; only hashes the game accepts as weapons are listed.",
               [] { return util::fmt("%zu", g_all.size()); });
    };
    ui::get(g_catMenu).rebuild = [](ui::Menu& m) {
        validate();
        if (g_cat < 0 || g_cat >= groups::Count) return;
        const std::string cat = groups::names[g_cat];
        m.title = i18n::name("category", cat, i18n::tr(cat));
        for (const Weapon& w : g_all) {
            if (w.family != g_cat) continue;
            const uint32_t h = w.hash;
            const std::string nm = shownName(h);
            m.action(nm, util::fmt("Put the %s (0x%08X) in your hands, with full ammo. If that kind is full (2 long guns, 2 handguns, 1 melee), it replaces one of them; nothing is dropped.", nm.c_str(), h), [h, nm] {
                jobs::post(util::fmt("Giving %s", nm.c_str()).c_str(), [h, nm] {
                    if (give(game::me(), h, true)) { g_bodyAt = -1; util::notify("%s", nm.c_str()); }
                    else util::notify("The game didn't take the %s (the log says why)", nm.c_str());
                });
            });
            m.right([h]{workbench::open(h);},"Modify");
            m.items.back().mangoImage = workbench::artwork(h);
            m.items.back().mangoFamily = cat;
        }
    };

    ui::get(ammo)
        .action("Refill All Ammo", "Max ammo for every weapon.", [] { validate(); refillAll(); util::notify("Ammo refilled"); })
        .toggle("Infinite Ammo", &g_infAmmo, "Keeps the weapon in your hands full.")
        .toggle("No Reload", &g_noReload, "Bottomless magazine.", [] {
            if (!g_noReload && !g_rapidOwner.valid()) releaseClip();
        })
        .action("Remove All Ammo", "Empties every weapon.", [] { WEAPON::_REMOVE_ALL_PED_AMMO(game::me()); });

    ui::get(gun)
        .list("Impact Effect", &g_impact, kImpactNames, "What happens where your shots land.")
        .integer("Explosion Type", &g_explosionType, 0, 80, 1, "%d", "The game's explosion type for Explosive rounds.")
        .real("Explosion Size", &g_explosionSize, 0.1f, 10.f, 0.1f, "%.1fx", "Explosion scale.")
        .toggle("Explosion Sound", &g_explosionSound, "Audible explosions.")
        .toggle("One-Hit Kills", &g_oneHit, "Any ped you shoot dies at once.");
    return id;
}

void rapidAmmo(Ped owner, uint32_t weapon) {
    if (g_rapidOwner == owner && g_rapidGun == weapon) return;
    if (clipOwner.valid() && clipOwner != owner && (!g_noReload || clipOwner != game::me()))
        releaseClip();
    g_rapidOwner = owner;
    g_rapidGun = weapon;
    g_nextAmmo = 0;
    g_primeClip = owner.valid() && weapon != 0;
}

void resetEffects() {
    g_noReload = g_infAmmo = g_oneHit = false;
    g_impact = 0;
    rapidAmmo();
    releaseClip();
    g_nextAmmo = g_nextImpact = 0;
    g_primeClip = false;
}

void tick(double now) {
    if(!g_applying)workbench::multi::tick(now);
    Ped p = game::me();
    if (p != g_rapidOwner && g_rapidOwner.valid()) rapidAmmo();
    if (clipOwner.valid() && (clipOwner != p || (!g_noReload && !g_rapidGun))) releaseClip();
    if (!p.valid()) return;
    if (!g_validated && models::validationDone()) validate();  // once, after the model checks
    if (g_noReload || g_rapidGun) {
        WEAPON::SET_PED_INFINITE_AMMO_CLIP(p, TRUE);
        clipOwner = p;
    }
    if ((g_infAmmo || g_rapidGun) && now >= g_nextAmmo) {
        g_nextAmmo = now + 0.25;
        uint32_t w = g_rapidGun ? g_rapidGun : currentWeapon(p);
        if (w && w != kUnarmed) fillAmmo(p, w);
        // Infinite clip prevents depletion but doesn't prime an empty magazine.
        // Refill it once *after* restoring reserve ammo, not every quarter second.
        if (g_primeClip && game::nativeOk(0x543FAA0BF5D54848ull))
            WEAPON::_REFILL_AMMO_IN_CURRENT_PED_WEAPON(p);
        g_primeClip = false;
    }
    if ((g_impact || g_oneHit) && now >= g_nextImpact && PED::IS_PED_SHOOTING(p)) {
        g_nextImpact = now + 0.08;
        onShot();
    }
}

// The ped you become (asplayer.cpp, 0.11.0): your carried weapons go with you.
std::vector<uint32_t> carriedList(const Ped& p) { return game::exists(p) ? carriedAll(p) : std::vector<uint32_t>{}; }

std::vector<uint32_t> lockerCatalog() {
    // GTA VI 1.0.2.1 item IDs from Kerosene v0.14.0-alpha weapons_catalog.inc
    // (ACDevkit and contributors, MIT). Only player weapon categories 0-12.
    // IS_WEAPON_VALID alone also accepts story variants, gadgets and props.
    static constexpr uint32_t candidates[] = {
        // Pistols and revolvers
        0x63701876u, 0x29EB8AE0u, 0x362C337Eu, 0xB46F4EFEu, 0x5875B5DCu, 0x58A6DAA2u, 0x9FCAD864u, 0xA0F6D6A7u,
        0x63900E61u, 0xB0942FB7u, 0x796A1F2Au, 0xA96D4140u, 0x40C2BFB8u,
        // SMGs, assault rifles and rifles
        0x78F78BADu, 0x5EA6E528u, 0x3B209582u, 0x42A2194Au, 0x9B877501u, 0xEDDA1BF8u, 0x241C85A2u, 0x817F229Bu,
        0xD20C3144u, 0x298D4E30u, 0x1CDD313Eu, 0x01B42DD9u, 0x5DD5E66Du, 0xB371B958u,
        0xE685E32Fu, 0xACBF3E81u, 0xCF339C0Du, 0x77080F3Eu, 0x5694B416u,
        // Shotguns, sniper rifles and machine guns
        0x73C0E6BDu, 0xF238661Cu, 0x2E40179Cu, 0xA4C51AAEu, 0x218CBD7Du, 0x8A47693Cu,
        0x62315124u, 0x6EE185ACu, 0xDD26FA33u, 0x3A7F4DE1u, 0xF6A49C8Cu,
        0xF6F083A9u, 0x2F824957u, 0x13A8DC79u, 0x3DB03763u, 0xC4E9D4EDu, 0xD1882243u, 0xF2FB85F4u,
        // Launchers, special guns and throwables
        0x7115D13Au, 0x1FEF3CBDu, 0x9A605B86u, 0x9C7767FEu, 0xCECD88ABu, 0xF591E1D5u,
        0x82ACE2D4u, 0xC24E18BFu, 0x517AB3F0u, 0x25EAE03Cu,
        // Blades, bats, clubs and melee tools
        0x8D6185FCu, 0x98E79C22u, 0xD5B28DE0u, 0x4969611Cu, 0xEC26DA4Au, 0xBB98E9A9u,
        0x1F1A340Cu, 0x6B992EEEu, 0xED6E6008u, 0xA17B7528u, 0x3DEF9F33u, 0x8A545EC9u,
        0xA856495Au, 0x29E48687u, 0x304358EDu, 0xE9578D10u, 0x3BB4EDF6u, 0x573FE73Au, 0xF59F9D17u,
        0x92B24A47u, 0xD39BACD9u, 0x72E7B75Cu, 0x2EDAFB4Bu, 0x2ADA4BA0u, 0xDC972F17u, 0x25DCBACCu,
        0xFB1F3128u, 0x027DF103u, 0x44B3E022u, 0xC64CC482u, 0x535741A4u, 0x6531E559u,
    };
    validate();
    std::vector<uint32_t> result;
    result.reserve(std::size(candidates) + 2);
    for (auto id : candidates) if (find(id)) result.push_back(id);
    // Two shovel variants lack entries in the localized weapon table.
    for (auto id : {0x57DF654Fu, 0xCD41EFD4u})
        if (WEAPON::IS_WEAPON_VALID(id) && WEAPON::GET_WEAPONTYPE_GROUP(id) == util::joaat("GROUP_MELEE"))
            result.push_back(id);
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

std::string lockerLabel(uint32_t weapon) {
    validate();
    if (weapon == 0x57DF654Fu || weapon == 0xCD41EFD4u)
        return shownName(0xFB1F3128u) + (weapon == 0x57DF654Fu ? " #2" : " #3");
    return shownName(weapon);
}
bool giveTo(const Ped& p, uint32_t w) { return game::exists(p) && give(p, w, false); }
}  // namespace weapons

namespace weapons {
bool longGun(uint32_t w) { return kindOf(w) == kLong; }
// Into p's hands, waiting until it's there: right after a give, or while a gun is being put away, the game ignores the
// first SET_CURRENT_PED_WEAPON (bodyguards, 0.14.0: the first guard of every arming, and every melee guard, stayed
// unarmed in game). Asked again every 15 frames, half a second at most. Worker fiber.
bool equip(const Ped& p, uint32_t w) {
    if (!game::exists(p) || !carried(p, w)) return false;
    for (int i = 0; i < 4; ++i) {
        WEAPON::SET_CURRENT_PED_WEAPON(p, w, TRUE, 0, FALSE, FALSE, 0);
        for (int f = 0; f < 15; ++f) {
            if (currentWeapon(p) == w) return true;
            WAIT(0);
        }
    }
    return currentWeapon(p) == w;
}
bool clearGuns(const Ped& p) {
 if(!game::exists(p)||p==game::me())return false;
 for(int k:{kLong,kHand})for(int count=0;count<6;++count){
  auto list=carriedOfKind(p,k); if(list.empty())break;
  int cls=carry::weaponClass(list.front()); if(cls<1||cls>3||!game::exists(p)||p==game::me())return false;
  vh::invoke<uint64_t>(0xEA2BB98924C11E6Cull,p,cls);
  for(int i=0;i<45&&game::exists(p)&&list==carriedOfKind(p,k);i++)WAIT(0);
  if(!game::exists(p)||list==carriedOfKind(p,k))return false;
 }
 return carriedOfKind(p,kLong).empty() && carriedOfKind(p,kHand).empty();
}
}

namespace weapons {void matching(ui::Menu& m,const std::string& f){
 validate();for(auto& w:g_all){
  auto h=w.hash;auto nm=shownName(h);if(util::lower(nm+" "+w.name).find(f)==std::string::npos)continue;
  m.action(nm,"Equip weapon. Space to modify.",[h,nm]{jobs::post("Equipping",[h,nm]{if(give(game::me(),h,true))g_bodyAt=-1;else util::notify("Cannot equip %s",nm.c_str());});}).right([h]{workbench::open(h);},"Modify");
  m.items.back().mangoImage=workbench::artwork(h);m.items.back().mangoFamily=groups::names[w.family];
 }
}}

#include "mango_share.h"

namespace weapons {
void exportRows(ui::Menu& m){
 loadSaved();for(auto& lo:g_saved){
  m.action(lo.name,"Export weapons and attachments.",[lo]{
   util::Ini f;f.set("guns",ids(lo.weapons));f.set("drawn",util::fmt("%08X",lo.drawn));
   for(auto& a:lo.parts)f.set(util::fmt("mod.%08X",a.first),a.second.empty()?"-":ids(a.second));
   mx::pack(f,"guns",lo.name);
  });loadoutCard(m.items.back(),lo);
 }
}
namespace {
// A Workshop play request is transient. Decode it independently of the
// user's saved slots, including when those slots are already full.
bool decodeSet(const util::Ini& f,Loadout& lo,bool direct){
 lo.name=f.get("title");
 if(!mx::safeName(lo.name))return false;
 validate();
 int counts[kKinds]{};
 for(auto& text:util::split(f.get("guns"),',')){
  uint32_t h=parseId(text);if(!h||!find(h)||includes(lo.weapons,h)||lo.weapons.size()>=6)return false;
  auto kind=kindOf(h);if(kind<0||kind>=kOther||++counts[kind]>kKindCap[kind])return false;
  lo.weapons.push_back(h);auto line=f.get(util::fmt("mod.%08X",h));
  if(line.empty())continue;
  auto& a=lo.parts[h];
  if(line=="-" && !direct)continue;
  if(!workbench::supported())return false;
  workbench::ListState state;
  auto choices=workbench::catalog(h,&state);
  if(state==workbench::ListState::Invalid)return false;
  // Undrawn weapons can have an incomplete live menu. Only supplement it
  // with exact matches in both the weapon archive and the slot table.
  for(auto id:workbench::archiveChoices(h))
   if(workbench::rack::lookup(h,id)&&!includes(choices,id))choices.push_back(id);
  if(choices.empty())return false;
  if(line=="-")continue;
  Setup slots;
  for(auto& word:util::split(line,',')){
   auto id=parseId(word);if(!id||includes(a,id)||a.size()>=workbench::limit||!includes(choices,id))return false;
   if(auto spec=workbench::rack::lookup(h,id)){
    if(spec->slot&&includes(slots,spec->slot))return false;
    slots.push_back(spec->slot);
   }
   a.push_back(id);
  }
  if(direct){
   auto size=a.size();workbench::rack::excludeFixed(h,a);
   if(a.empty()||a.size()!=size)return false;
  }
 }
 if(lo.weapons.empty())return false;
 auto drawn=f.get("drawn");auto hand=parseId(drawn);
 if(hand&&includes(lo.weapons,hand))lo.drawn=hand;
 else if(direct&&!drawn.empty()&&drawn!="00000000")return false;
 if(direct){
  // Never report a complete kit after silently skipping one of its rows.
  Setup seen;
  int guns=0,hands=0;
  for(const auto& kv:f.kv){
   if(kv.first=="guns"&&++guns>1)return false;
   if(kv.first=="drawn"&&++hands>1)return false;
   if(kv.first.compare(0,4,"mod.")!=0)continue;
   auto h=parseId(kv.first.substr(4));
   if(!h||kv.first!=util::fmt("mod.%08X",h)||!lo.parts.count(h)||includes(seen,h))return false;
   seen.push_back(h);
  }
 }
 return true;
}
bool readySet(const util::Ini& f,Loadout& lo){
 if(g_applying||jobs::busy()||busyBench()||f.get("type")!="guns")return false;
 auto p=game::me();
 if(!game::exists(p)||ENTITY::IS_ENTITY_DEAD(p)||!wardrobe::isStoryCharacter(p))return false;
 return decodeSet(f,lo,true);
}
}
bool packReady(const util::Ini& f){Loadout lo{};return readySet(f,lo);}
int packState(){
 if(workshopState==1&&GetTickCount64()>=workshopDeadline)workshopState=-1;
 return workshopState;
}
// Undo restores the previous carry selection and fitted parts, never
// deletes inventory or rewinds ammunition consumed since the equip.
bool beginPackUndo(){
    auto p=game::me();
    if(!game::exists(p)||!wardrobe::isStoryCharacter(p)||g_applying)return false;
    priorKit={p,game::modelOf(p),current(p,"Workshop"),false};
    return true;
}
bool undoPack(){
    const auto& saved=priorKit;
    if(packState()==1||g_applying||jobs::busy()||busyBench()||!saved.captured)return false;
    workshopDeadline=GetTickCount64()+90000;
    Carrier actor{saved.owner,saved.model,workshopDeadline};
    if(!actor.valid()||!wardrobe::isStoryCharacter(actor.p))return false;
    g_applying=jobs::post("Undo equipped pack",[actor,lo=saved.loadout]{
        ReleaseLoadout finish{true};
        for(auto h:lo.weapons)if(!actor.valid() || !actor.put(h,lo.weapons))return;
        for(auto& row:lo.parts){
            if(!actor.valid())return;
            if(!confirmParts(actor,row.first,row.second) &&
               !restoreParts(actor,row.first,row.second,row.first!=lo.drawn))return;
        }
        for(const auto& row:lo.parts)
            if(!actor.valid()||!confirmParts(actor,row.first,row.second))return;
        if(!actor.valid())return;
        if(lo.drawn && lo.drawn!=kUnarmed){
            if(!actor.draw(lo.drawn))return;
        }else{
            WEAPON::SET_CURRENT_PED_WEAPON(actor.p,kUnarmed,TRUE,0,FALSE,FALSE,0);
            for(int i=0;i<36 && actor.valid() && currentWeapon(actor.p)!=kUnarmed;++i)WAIT(0);
        }
        if(!actor.valid() || (lo.drawn && currentWeapon(actor.p)!=lo.drawn))return;
        for(auto h:lo.weapons)if(!carried(actor.p,h))return;
        if(workshopState==1)workshopState=2;
    });
    if(g_applying)workshopState=1;
    return g_applying;
}
bool applyPack(const util::Ini& f){
 if(packState()==1)return false;
 workshopState=-1;
 Loadout lo{};if(!readySet(f,lo))return false;
 workshopDeadline=GetTickCount64()+90000;
 if(!apply(std::move(lo),true,true))return false;
 workshopState=1;
 return true;
}
bool importSet(const util::Ini& f){
 loadSaved();Loadout lo{};
 if(g_saved.size()>=256||!decodeSet(f,lo,false))return false;
 g_saved.push_back(lo);
 // On write failure saveSaved already reloads the last committed loadouts.
 return saveSaved();
}
}

namespace weapons {std::string cover(uint32_t h){return workbench::artwork(h);}}
