#pragma once
// Shared only by the offline test bridge and its client.
struct TestRock {
    uint64_t key=0;
    Vector3 pos{};
    bool visible=false, frozen=false, burning=false, solid=true;
};
struct RockScene {
    TestRock items[32]{};
    int made=0, live=0, removed=0, moves=0, turns=0, ignited=0, doused=0, sweeps=0;
    int refuse=0;
    bool missing=false;
    float roof=0;
    Vector3 from{},to{},blast{};
};
