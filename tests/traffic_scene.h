#pragma once
// Offline fixture. The player knows only vehicle 0. Scene vehicles are
// scattered across multiple intersections, independently of that short list.
struct TrafficScene {
    bool active=false,lateDriver=false,empty=false,badCount=false,paused=false;
    int count=96,owned=1,made=0,destroyed=0,queries=0,time=100;
    uint64_t road=0,air=0;
    int writes[128]{},wheels[128]{};
    float speed[128]{};
};
