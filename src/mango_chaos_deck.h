#pragma once
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <random>

// Pure round rules, independent of the UI, the game clock and the native bridge.
namespace roulette {
enum Effect : unsigned {
    Hole=1, Zombies=2, Floating=4, Trail=8, Twister=16, Quake=32, LightCars=64,
    Freeze=128, Field=256, Invert=512, Meteors=1024, Punch=2048,
    Lift=4096, Drivers=8192, Lava=16384, Swaps=32768, Budget=65536
};
constexpr unsigned sandboxMask=4095;
struct Card { const char* name; unsigned flags; };
inline constexpr Card standard[]={
    {"Black Hole",Hole},{"Zombie Mode",Zombies},{"Gravity Gun",Floating},{"Fire Trail",Trail},
    {"Tornado",Twister},{"Earthquake",Quake},{"Low-Gravity Cars",LightCars},{"Freeze Gun",Freeze},
    {"Reverse Gravity",Lift},{"Angry Drivers",Drivers},{"Floor Is Lava",Lava},{"Random Car",Swaps},
    {"Budget Cut",Budget},{"Force Field",Field},{"Gravity Inverter",Invert},{"Meteor Shower",Meteors},
    {"Super Punch",Punch},{"Aftershocks",Quake|Meteors},{"Firestorm",Twister|Trail},
    {"Air Traffic",LightCars|Lift},{"Demolition Derby",Field|Drivers},{"Apocalypse",Twister|Quake|Meteors}
};
template<size_t N> struct Deck {
    using Set=std::bitset<N>;
    Set spent;
    int last=-1,penultimate=-1;
    Set choices(Set valid) const {
        // Keep full coverage even when getting in or out changes the eligible pool.
        if(last>=0 && valid.count()>1)valid.reset(last);
        if(penultimate>=0 && valid.count()>1)valid.reset(penultimate);
        return valid;
    }
    template<class RNG> static int pick(Set pool,RNG& gen){
        if(!pool.any())return -1;
        size_t k=std::uniform_int_distribution<size_t>(0,pool.count()-1)(gen);
        for(size_t i=0;i<N;++i)if(pool[i] && !k--)return int(i);
        return -1;
    }
    template<class RNG> std::array<int,3> ballot(Set valid,RNG& gen) const{
        std::array<int,3> out{-1,-1,-1};
        Set pool=choices(valid);
        for(auto& id:out){
            Set fresh=pool&~spent;
            id=pick(fresh.any()?fresh:pool,gen);
            if(id>=0)pool.reset(id);
        }
        return out;
    }
    template<class RNG> int draw(Set valid,RNG& gen,const std::array<int,3>& options,const int* votes){
        Set pool=choices(valid);
        if(!pool.any())return -1;
        if((pool&~spent).none())spent&=~valid;
        Set leaders;
        int maximum=0;
        if(votes)for(int i=0;i<3;++i){
            int id=options[i];
            if(id<0||id>=int(N)||!pool[id]||votes[i]<=0||votes[i]<maximum)continue;
            if(votes[i]>maximum){maximum=votes[i];leaders.reset();}
            leaders.set(id);
        }
        int id=pick(leaders.any()?leaders:pool&~spent,gen);
        if(id>=0){spent.set(id);penultimate=last;last=id;}
        return id;
    }
};
struct Clock {
    double elapsed=0,previous=-1;
    uint32_t previousMs=0;
    void pause(){previous=-1;}
    double advance(double now,uint32_t ms,bool gameClock){
        double delta=0;
        if(previous>=0 && now>=previous){
            delta=gameClock ? double(uint32_t(ms-previousMs))*.001 : now-previous;
            if(delta>now-previous+2.)delta=0; // clock reset on a save change
        }
        previous=now;previousMs=ms;elapsed+=delta;
        return delta;
    }
};
}
namespace sandbox {
bool canRoll(unsigned mask);
void setRound(unsigned mask);
}
