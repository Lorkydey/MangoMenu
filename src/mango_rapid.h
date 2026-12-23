#pragma once
#include "kerosene.h"
#include <algorithm>

namespace weapons {
// FUN borrows the ammo service without toggling or saving the player's switches.
void rapidAmmo(Ped owner = {}, uint32_t weapon = 0);
}

namespace fun {
// Match the menu's RT dead zone, with separate press and release thresholds.
inline bool rapidTrigger(unsigned pressure, bool wasDown) {
    return pressure >= (wasDown ? 64u : 128u);
}

struct Burst {
    uint32_t gun = 0;
    bool vehicle = false, active = false, down = false, shooting = false;
    double previous = 0, credit = 0, pressedAt = 0, confirmedUntil = -1;

    // The host can report the real shot one frame before the control. Remember
    // its evidence briefly, never the ammunition owed for time off trigger.
    int rounds(uint32_t weapon, bool seated, bool trigger, bool fired, bool projectile,
               double now, bool readyToStart = false) {
        if (!weapon || gun != weapon || vehicle != seated || now < previous)
            *this = {};
        if (!weapon) return 0;
        gun = weapon;
        vehicle = seated;
        const double dt = now - previous;
        previous = now;
        const bool edge = fired && !shooting;
        shooting = fired;
        if (!trigger) {
            // A one-frame dropout can coincide with the very first shot.
            if (edge || active) confirmedUntil = now + .085;
            active = down = false;
            credit = 0;
            return 0;
        }
        if (!down) pressedAt = now;
        down = true;
        if (!active) {
            // A scoped or semi-auto weapon may never expose the short shot
            // pulse. Require a deliberate hold and independent readiness.
            if (!fired && now > confirmedUntil && !(readyToStart && now - pressedAt >= .045)) return 0;
            active = true;
            return 1;
        }
        // A single long frame should neither end a held semi-auto burst nor
        // discharge all the shots that would have occurred during the hitch.
        if (dt > .35) { credit = 0; return 1; }
        // Keep fractional rounds. Six per tick sustains 90/s even at 15 fps.
        // Projectiles are expensive, so never queue several on the same tick.
        credit += (std::min)(projectile ? 1.0 : 6.0, dt * (projectile ? 15.0 : 90.0));
        const int count = int(credit + 1e-8);
        credit -= count;
        return count;
    }
};
}
