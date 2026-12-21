// Kerosene - no trackers on spawned vehicles (0.9.2).
//
// Why spawned cars came with trackers: in GTA VI a tracker is a vehicle part like a rim or a lightbar. It sits in a
// factory preset's part list (vehicleinfo.zmt), so a car built from that preset comes out tracked. 584 of the game's
// 3,344 presets fit one (integrated_tracker 344, advanced_tracker 179, military_tracker 61): every police preset,
// most of the expensive cars (Banshee, Carbonizzare, Cavalcade...), the military ones. A spawn gets one of its
// model's presets at random, and Police & Service rows apply a police preset, so many spawns were tracked.
// research/vehicles/tracker_presets.py lists them (tracker_presets.inc).
//
// All menu spawns queue a check. Only a confirmed, persistent tracker on a plain spawn
// can trigger a preset change. Saved, service and manually selected kits keep their look.
// Work runs on the UI fiber with a bounded number of reads per frame.
#include "kerosene.h"

#include <algorithm>
#include <iterator>

namespace vtrackers {
namespace {
#include "tracker_presets.inc"

constexpr uint64_t kRemovePart = 0xBAF45734DD937C4Eull;   // (vehicle, item): the game scripts take trackers off with it
constexpr uint32_t kSlot = 0x8C570222u;                    // joaat("tracker"): the slot, and a name the scripts pass too
// basic_tracker, integrated_tracker, advanced_tracker, military_tracker, and the fifth VISE lists (name unknown)
constexpr uint32_t kItems[] = {0x8BC8BE8Du, 0x3A402C7Eu, 0xBCD8A25Fu, 0x6CFDDD3Eu, 0x2147F71Cu};

bool isTrackerItem(uint32_t h) { return std::find(std::begin(kItems), std::end(kItems), h) != std::end(kItems); }
bool inSorted(const uint32_t* b, const uint32_t* e, uint32_t h) { return std::binary_search(b, e, h); }
bool trackerPreset(uint32_t p) { return inSorted(std::begin(kTrackerPresets), std::end(kTrackerPresets), p); }
bool cleanPreset(uint32_t p) { return inSorted(std::begin(kCleanPresets), std::end(kCleanPresets), p); }

struct Job {
    Vehicle v;
    bool fixed = false;     // preserve a selected kit or an already clean spawn
    bool loud = false;      // say how it went (Vehicle Modifications > Remove Tracker)
    std::string label;
    double at = 0;
    int removes = 0, swaps = 0, late = 0, unreadable = 0;
    uint32_t lastConfirmed = 0;
    bool told = false;
};
std::vector<Job> g_jobs;
bool g_on = true;
// Stop polling the same refused tracker for removal while the player stays in
// this car. An explicit request, another kit or a confirmed clean read rearms it.
struct Refusal { Vehicle ride{}; uint32_t item = 0; };
Refusal g_refused;

std::string nameOf(const Vehicle& v) {  // the model name (joaat'd for kModelClean)
    const models::Model* m = models::find(models::VEHICLES, game::modelOf(v));
    return m ? m->name : util::fmt("0x%016llX", (unsigned long long)game::modelOf(v));
}
std::string prettyOf(const Vehicle& v) {
    const models::Model* m = models::find(models::VEHICLES, game::modelOf(v));
    return m ? models::vehicleName(*m) : i18n::tr("this vehicle");
}

void removeAll(const Vehicle& v) {
    if (!game::exists(v) || !game::nativeOk(kRemovePart)) return;
    for (uint32_t item : kItems) vh::invoke<void>(kRemovePart, v, uint64_t(item));
    vh::invoke<void>(kRemovePart, v, uint64_t(kSlot));
}

// A tracker-free preset for this car: one of its own kit's (keeps its look closest), else any of its model's. Never
// one the game draws without a body (vpresets::bodyless) for a plain car.
uint32_t cleanFor(const Vehicle& v, uint32_t salt) {
    std::vector<uint32_t> c;
    for (uint32_t p : vpresets::possible(v)) if (cleanPreset(p) && !vpresets::bodyless(p)) c.push_back(p);
    if (c.empty()) {
        const uint32_t m = util::joaat(nameOf(v).c_str());
        for (const ModelPreset& mp : kModelClean) if (mp.model == m && !vpresets::bodyless(mp.preset)) c.push_back(mp.preset);
    }
    return c.empty() ? 0 : c[salt % c.size()];
}

bool kitMayTrack(const Vehicle& v) {
    for (uint32_t p : vpresets::possible(v)) if (trackerPreset(p)) return true;
    return false;
}

void finish(const Job& j, const char* how) {
    util::log("trackers: %s (%s): %s", j.label.c_str(), nameOf(j.v).c_str(), how);
}
}  // namespace

bool isTrackerPart(uint32_t slot, uint32_t item) {
    return slot == kSlot || item == kSlot || isTrackerItem(item);
}

Look look(const Vehicle& v) {
    if (!game::exists(v)) return {};
    // Empty and unavailable are different. The game may also return the slot
    // itself or UINT32_MAX while the vehicle is streaming in.
    const int64_t item = vshop::readSlot(v, kSlot);
    if (item > 0 && isTrackerItem(uint32_t(item))) return {true, false, uint32_t(item)};
    for (uint32_t h : vpresets::items(v))
        if (isTrackerItem(h)) return {true, true, h};
    // Some fitted parts are visible only through the mod component.
    vmods::Info info;
    std::vector<vmods::Part> fitted;
    if (vmods::inspect(v, &info) && vmods::parts(info, &fitted))
        for (const auto& p : fitted)
            if (isTrackerItem(p.hash)) return {true, true, p.hash};
    return {item == 0, false, 0};
}

void watch(const Vehicle& v, bool fixedVersion, const std::string& label, bool loud) {
    if ((!loud && (!g_on || !game::spawnedByKerosene(v))) || !game::exists(v)) return;
    if (v == g_refused.ride) g_refused = {};
    auto old = std::find_if(g_jobs.begin(), g_jobs.end(), [&](const Job& j) { return j.v == v; });
    Job j;
    j.v = v;
    j.fixed = fixedVersion;
    j.loud = loud;
    j.label = label.empty() ? prettyOf(v) : label;
    j.at = util::now() + (loud ? 0.0 : 0.1);
    if (old == g_jobs.end()) g_jobs.push_back(j);
    else *old = j;
}

bool& enabled() { return g_on; }

namespace {
// Return true when this job can retire. A failed read never confirms a removal.
bool check(Job& j, double now) {
    const Look l = look(j.v);
    if (!l.known) {
        j.lastConfirmed = 0;
        constexpr double retry[] = {0.25, 0.75, 1.5, 3.0, 6.0};
        // Give the kit time to load. On builds with no working reader, only
        // try tracker IDs, never a preset swap or an arbitrary part ID.
        if (j.unreadable == 2 && !j.removes && (j.loud || kitMayTrack(j.v))) {
            removeAll(j.v);
            ++j.removes;
        }
        if (j.unreadable < int(std::size(retry))) {
            j.at = now + retry[j.unreadable++];
            return false;
        }
        if (j.loud && !j.told) util::notify("Could not verify the tracker on %s", j.label.c_str());
        return true;
    }
    j.unreadable = 0;
    if (!l.item) {
        j.fixed = true;  // late checks may restart, but preset fallback stays disabled
        j.lastConfirmed = 0;
        if (j.loud && !j.told)
            util::notify(j.removes ? "Tracker removed from %s" : "%s has no tracker", j.label.c_str());
        j.told = true;
        constexpr double late[] = {1.5, 3.5, 7.0};
        if (j.late >= int(std::size(late))) return true;
        j.at = now + late[j.late++];
        return false;
    }
    if (j.removes >= 4) {
        if (g_on && game::vehicle() == j.v) g_refused = {j.v, l.item};
        finish(j, "tracker still fitted after four attempts");
        if (j.loud) util::notify("Couldn't remove the tracker from %s (the game refused)", j.label.c_str());
        return true;
    }
    // Only fall back when a confirmed tracker survived consecutive reads,
    // never on re-fit after a clean check or when the player chose a kit.
    if (!j.fixed && !j.swaps && j.lastConfirmed == l.item) {
        const uint32_t p = cleanFor(j.v, uint32_t(j.v.a ^ (j.v.a >> 32)));
        ++j.swaps;
        if (p && vpresets::apply(j.v, p)) finish(j, "applied a tracker-free preset");
    }
    j.lastConfirmed = l.item;
    removeAll(j.v);
    ++j.removes;
    j.late = 0;
    j.at = now + (j.removes == 1 ? 0.25 : 0.5);
    return false;
}
}  // namespace

void tick(double now) {
    // Re-check the player's Mango car on entry or if streaming re-fits a tracker.
    // Avoid repeatedly scanning the whole fleet or queuing duplicate checks.
    static double nextRide = 0;
    if (!g_on) g_refused = {};
    if (g_on && now >= nextRide) {
        nextRide = now + 2.0;
        const Vehicle v = game::vehicle();
        if (v != g_refused.ride) g_refused = {};
        if (v.valid() && game::spawnedByKerosene(v) &&
            std::none_of(g_jobs.begin(), g_jobs.end(), [&](const Job& j) { return j.v == v; })) {
            const Look l = look(v);
            if (l.known && !l.item) g_refused = {};
            if (l.item && l.item != g_refused.item) watch(v, true);
        }
    }
    int budget = 2;
    for (size_t i = 0; i < g_jobs.size();) {
        Job& j = g_jobs[i];
        bool done = !g_on && !j.loud;
        if (!done && now >= j.at && budget > 0) {
            --budget;
            done = !game::exists(j.v) || (!j.loud && !game::spawnedByKerosene(j.v)) || check(j, now);
        }
        if (done) g_jobs.erase(g_jobs.begin() + long(i));
        else ++i;
    }
}

std::string status(const Vehicle& v) {
    if (!game::exists(v)) return std::string();
    const Look l = look(v);
    if (!l.known) return "?";
    return l.item ? "Fitted" : "None";
}

bool presetHasTracker(uint32_t preset) { return trackerPreset(preset); }

}  // namespace vtrackers
