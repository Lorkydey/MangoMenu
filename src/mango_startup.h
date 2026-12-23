#pragma once

namespace mango_startup {
constexpr double settled=1.56, retract=3.48, duration=4.18;
// The script submits the cue first. The overlay supplies its actual start
// after decoding the artwork and presenting the initial transparent frame.
constexpr double maxStartDelay=1.25;
inline bool expired(double now,double request,double presented){
    const double origin=presented>=request && presented<=request+maxStartDelay ? presented : request;
    return now-origin>=duration;
}
}
