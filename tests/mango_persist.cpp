// C++17. Offline only. No hooks, game or real save directory needed.
#include "../src/mango_persist_store.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace mango_persist;

int main(){
    Snapshot s;
    s.lead=1;s.stamp=1798514088;s.session="01A00009000B-231";
    s.player={-123.1875f,1234.125f,84.296638f,6.238738f};
    s.outfit="player_jason|0000000012345678:00000000";
    auto data=serialize(s);
    Snapshot out;
    assert(!data.empty() && parse(data,1,out) && out.outfit==s.outfit && out.car.empty());
    assert(out.player.x==s.player.x && out.player.z==s.player.z && out.player.heading==s.player.heading);
    assert(!parse(data,0,out) && !parse(data,-1,out));
    for(size_t n=0;n<data.size();++n){
        auto bad=data;
        bad[n]^=1;
        assert(!parse(bad,1,out));
        assert(!parse(data.substr(0,n),1,out));
    }
    assert(!parse(data+"ignored\n",1,out) && !parse(std::string(maxBytes+1,'X'),1,out));
    assert(out.outfit==s.outfit); // failed read did not replace previous data
    assert(!rollPrevious(out,s));
    s.session="BA90D-221";
    assert(rollPrevious(out,s));
    s.seat=-1;
    assert(!s.valid());
    s.car="Build|example|0000000000001234|00000001|00000002|-1.00|5:9,7:0|9,B";
    s.parked={-123.9f,1234.f,84.f,3.141f};
    for(int seat:{onFoot,-1,0,1,2,6,maxSeat}){
        s.seat=seat;
        assert(parse(serialize(s),1,out) && out.seat==seat && out.parked.heading==s.parked.heading);
        assert(out.car==s.car && out.outfit==s.outfit && out.parked.x==s.parked.x);
    }
    s.seat=maxSeat+1;
    assert(!s.valid());
    s.seat=0;
    s.parked.x=9999;
    assert(!s.valid()); // a seated player cannot be kilometres away
    s.seat=onFoot;
    assert(s.valid());  // last parked car when back on foot
    s.outfit.clear();s.donor=0x78900000000ABCDFull;s.look=127;
    assert(parse(serialize(s),1,out) && out.donor==s.donor && out.look==127);
    s.look=128;assert(!s.valid());
    s.look=1;
    s.outfit="other";assert(!s.valid());
    s.outfit.clear();
    s.parked.y=std::numeric_limits<float>::quiet_NaN();assert(!s.valid());
    s.parked.y=99;s.player.z=std::numeric_limits<float>::infinity();assert(!s.valid());
    s.player.z=100;s.player.heading=1000;assert(!s.valid());
    s.player.heading=.5f;s.lead=0;
    assert(!rollPrevious(out,s) && parse(serialize(s),0,out) && out.lead==0);
    s.car+="\n";assert(!s.valid());
    s.car.assign(65537,'Z');assert(!s.valid());
    s.lead=2;assert(!s.valid());
    assert(storyBody(-1)==0 && storyBody(1)!=storyBody(0));
    AutoClock timer;
    for(int i=0;i<8;i++)assert(!timer.due(i,true));
    assert(timer.due(8,true));
    for(int i=9;i<23;i++)assert(!timer.due(i,true));
    assert(timer.due(23,true));
    assert(!timer.due(24,false));
    assert(!timer.due(75,true)); // a long load cannot count as settled play
    for(int i=76;i<83;i++)assert(!timer.due(i,true));
    assert(timer.due(83,true));
    assert(!timer.due(90,true));
    std::puts("PASS character isolation, last vehicle, seats, donor model, pose, corruption, prior session and autosave guard");
}
