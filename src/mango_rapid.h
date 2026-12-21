#pragma once
#include "kerosene.h"
#include <algorithm>

namespace weapons {
// FUN borrows the ammo service without toggling or saving the player's switches.
void rapidAmmo(Ped owner = {}, uint32_t weapon = 0);
}

namespace fun {
struct Burst {
    uint32_t gun = 0;
    bool vehicle = false;
    double previous = 0, credit = 0;

    // Keep fractional rounds between frames. Discard elapsed time over the
    // per-frame budget so a stall never leaves a queue of future shots.
    int rounds(uint32_t weapon, bool seated, bool trigger, bool fired, bool heavy, double now) {
        if (!trigger || gun != weapon || vehicle != seated || now < previous) *this = {};
        if (!trigger || !weapon) return 0;
        if (!gun) {
            if (!fired) return 0;
            gun = weapon;
            vehicle = seated;
            previous = now;
            return 1;
        }
        // Cap new work only. Clamping the combined credit loses partial
        // rounds at 20–29 fps, especially for single-projectile frames.
        credit += (std::min)(heavy ? 1.0 : 4.0, (now - previous) * (heavy ? 15.0 : 90.0));
        previous = now;
        const int count = int(credit + 1e-8);
        credit -= count;
        return count;
    }
};
}
