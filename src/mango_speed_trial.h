#pragma once
#include <cmath>
#include <cstdint>

namespace mango_speed {
// A trial is scoped to one driver and one vehicle. Only a continuous
// underspeed interval *after* launch can ever produce a failure.
struct Trial {
    enum Result { Waiting, Racing, Warning, Won, Failed, Cancelled };
    static constexpr uint32_t launchMs=15000, graceMs=5000;
    uint32_t launch=0, elapsed=0, slow=0, last=0;
    bool started=false, sampled=false;
    Result state=Waiting;
    void pause(){sampled=false;}
    Result advance(uint32_t now, float kmh, int minimum, int seconds) {
        if(state>=Won)return state;
        if(!std::isfinite(kmh)||kmh<0||minimum<30||minimum>150||seconds<30||seconds>300)
            return state=Cancelled;
        const uint32_t delta=sampled ? now-last : 0;
        last=now; sampled=true;
        // A reset or loading hitch must never trigger the penalty.
        if(delta>1000)return state=Cancelled;
        if(!started){
            launch+=delta;
            if(kmh>=minimum){started=true;return state=Racing;}
            return state=launch>=launchMs ? Cancelled : Waiting;
        }
        elapsed+=delta;
        if(kmh>=minimum){
            slow=0;
            return state=elapsed>=1000u*seconds ? Won : Racing;
        }
        // Starting the grace period at the first *observed* low sample
        // leaves a full five seconds to recover, even after a pause.
        if(state==Warning)slow+=delta;
        return state=slow>=graceMs ? Failed : Warning;
    }
};
}
