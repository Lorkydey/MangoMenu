// Kerosene - No Key Needed: vehicles start without the Key Cloner (0.10.1, Gamen0ut, pull request #54).
//
// In GTA VI a modern car you didn't buy asks for "Clone Key" and its engine won't start until you clone it, and the
// Key Cloner only comes with the story (chapter 3). Spawned cars are such cars. What stops them is the car itself:
// its lock state and two immobilizer bits in its powertrain flags (component 18 +0x10, bits 12 and 13), not an item
// you carry (owning the car, forcing the engine on or giving the cloner item changed nothing; research/vehicles).
//
// The fix, as oakboat/gta6master (MIT, src/vehicle_spawn.cpp) and VISE (MIT, unlock_and_clear_hotwire) do it:
//   SET_VEHICLE_DOORS_LOCKED(vehicle, 1)   lock state 1 = unlocked
//   0xE0EF4FFB6A7C23C7(vehicle, FALSE)     clears immobilizer bit 13 (0x2000)
//   0xEF7185CF3B34C7C6(vehicle, FALSE)     clears bit 12 (0x1000)
// Checked in game on 1.0.2.1 (larp, before chapter 3, Gamen0ut): an Invetero Coquette D10 lost "Clone Key" and started.
//
// Mango shares one persistent automatic switch. No story flags or inventory
// are written. Manual unlock stays available as an explicit one-shot action.
#include "kerosene.h"

#include <algorithm>

namespace vnokey {
namespace {
constexpr uint64_t kSetLockState = 0xF8A2AA2669087595ull;  // SET_VEHICLE_DOORS_LOCKED (vehicle, state)
constexpr uint64_t kImmobilizerA = 0xE0EF4FFB6A7C23C7ull;  // (vehicle, BOOL): FALSE clears bit 13
constexpr uint64_t kImmobilizerB = 0xEF7185CF3B34C7C6ull;  // (vehicle, BOOL): FALSE clears bit 12
constexpr int kUnlocked = 1;
constexpr double kAgain[] = {0.0, 1.0, 4.0};                // seconds after the spawn
constexpr size_t kMaxJobs = 64;

struct Job {
    Vehicle v;
    double born = 0;
    int next = 0;  // index into kAgain
    bool driverOnly = false;
};
std::vector<Job> g_jobs;
bool g_on = false;
Vehicle g_entering, g_driver;
double g_nextCheck = 0;
constexpr uint64_t kEntering = 0x27C85A0306D96E51ull;
constexpr uint64_t kGettingIn = 0xA8DDB87144F9D4D4ull;
}  // namespace

bool supported() {
    return game::nativeOk(kSetLockState) && game::nativeOk(kImmobilizerA) && game::nativeOk(kImmobilizerB);
}

bool unlock(const Vehicle& v) {
    if (!game::exists(v) || !supported()) return false;
    vh::invoke<void>(kSetLockState, v, kUnlocked);
    vh::invoke<void>(kImmobilizerA, v, FALSE);
    vh::invoke<void>(kImmobilizerB, v, FALSE);
    return true;
}

void setEnabled(bool value) {
    g_on = value;
    g_jobs.clear();
    g_entering = g_driver = Vehicle{};
    g_nextCheck = 0;
}

void changed() {
    setEnabled(g_on);
    if (g_on && !supported()) {
        setEnabled(false);
        util::notify("Car Hack unavailable on this build.");
    }
    settingsm::save();
}

void stop() {
    const bool wasOn = g_on;
    setEnabled(false);
    if (wasOn) settingsm::save();
}

namespace {
void enqueue(const Vehicle& v, double now, bool driverOnly) {
    g_jobs.erase(std::remove_if(g_jobs.begin(), g_jobs.end(), [&](const Job& j) { return j.v == v; }), g_jobs.end());
    if (g_jobs.size() >= kMaxJobs) g_jobs.erase(g_jobs.begin());
    g_jobs.push_back({v, now, 0, driverOnly});
}

void followPlayer(double now) {
    if (now < g_nextCheck) return;
    g_nextCheck = now + .12;
    const Ped p = game::me();
    if (!game::exists(p)) {
        g_jobs.clear();
        g_driver = g_entering = Vehicle{};
        return;
    }
    Vehicle entering, driver;
    // Use only the player's actual entry target. Never guess from nearby cars.
    if (game::nativeOk(kGettingIn) && game::nativeOk(kEntering) && PED::IS_PED_GETTING_INTO_A_VEHICLE(p)) {
        entering = PED::GET_VEHICLE_PED_IS_ENTERING(p,FALSE);
        if (!game::exists(entering)) entering = Vehicle{};
        if (entering.valid() && entering != g_entering) unlock(entering);
    }
    g_entering = entering;
    const Vehicle current = PED::GET_VEHICLE_PED_IS_USING(p,FALSE);
    if (game::exists(current) && VEHICLE::GET_PED_IN_VEHICLE_SEAT(current,-1)==p) driver = current;
    if (driver != g_driver) {
        g_jobs.erase(std::remove_if(g_jobs.begin(),g_jobs.end(),
            [](const Job& j){return j.driverOnly;}),g_jobs.end());
        g_driver = driver;
        // Restart the short retry window when seated. The game can reset
        // access during the animation or after a fresh vehicle appears.
        if (driver.valid()) enqueue(driver,now,true);
    }
}
}  // namespace

void watch(const Vehicle& v) {
    if (g_on && game::exists(v)) enqueue(v,util::now(),false);
}

void tick(double now) {
    if (!g_on) return;
    if (!supported()) {
        stop();
        util::notify("Car Hack unavailable on this build.");
        return;
    }
    followPlayer(now);
    for (size_t i = 0; i < g_jobs.size();) {
        Job& j = g_jobs[i];
        if (now < j.born + kAgain[j.next]) { ++i; continue; }
        const bool ok = unlock(j.v);
        if (!ok || ++j.next >= int(sizeof kAgain / sizeof kAgain[0]))
            g_jobs.erase(g_jobs.begin() + long(i));
        else ++i;
    }
}

bool& enabled() { return g_on; }
}  // namespace vnokey
