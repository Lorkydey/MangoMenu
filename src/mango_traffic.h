#pragma once
#include "kerosene.h"

// Shared only by the two driving effects and police stops. Type 6 is
// common for live traffic in Vice Beach, but is not a general street
// population flag. Never use this exception for possession or pedestrians.
namespace streettraffic {
inline bool pairAllowed(unsigned vehicle,unsigned person){
    return (vehicle>=1 && vehicle<=5 && person>=1 && person<=5) ||
           (vehicle==6 && person==6);
}

template<class Seat,class Check>
bool passengers(int count,int capacity,Seat seat,Check allowed){
    if(!count)return true;
    if(count<0 || capacity<count || capacity>16)return false;
    int seen=0;
    for(int i=0;i<capacity;++i){
        auto p=seat(i);
        if(!p.valid())continue;
        if(!allowed(p))return false;
        ++seen;
    }
    return seen==count;
}
inline bool civilian(Ped p){
    if(!game::isPed(p)||p==game::me()||p==game::basePed()||
       PED::IS_PED_A_PLAYER(p)||game::spawnedByKerosene(p)||bodyguards::isBodyguard(p)||
       PED::IS_PED_DEAD_OR_DYING(p,TRUE)||!PED::IS_PED_HUMAN(p))return false;
    const auto id=PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(p);
    return !id.valid()||!PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(id);
}
inline bool driver(Vehicle v,Ped p){
    if(!p.valid()||!game::exists(v)||!game::exists(p)||v==game::vehicle()||
       v==PLAYER::GET_PLAYERS_LAST_VEHICLE()||game::spawnedByKerosene(v)||
       ENTITY::IS_ENTITY_DEAD(v)||ENTITY::IS_ENTITY_ATTACHED(v)||
       VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,-1)!=p)return false;
    if(!pairAllowed(ENTITY::GET_ENTITY_POPULATION_TYPE(v),ENTITY::GET_ENTITY_POPULATION_TYPE(p))||
       !civilian(p))return false;
    if(!game::nativeOk(0x8832864DA60C0E9Aull))return false;
    const int count=VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(v);
    if(!count)return true;
    if(!game::nativeOk(0xEA19D1F9563AA0E3ull))return false;
    return passengers(count,VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v),
        [v](int i){return VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,i);},
        [](Ped occupant){
            if(!civilian(occupant))return false;
            const auto group=ENTITY::GET_ENTITY_POPULATION_TYPE(occupant);
            return group>=1 && group<=6;
        });
}
} // namespace streettraffic
