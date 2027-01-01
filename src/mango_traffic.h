#pragma once
#include "kerosene.h"

// Shared by the street effects and police stops. Type 6 is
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
inline bool streamed(std::vector<Vehicle>& out,Vector3 center,float radius){
    static const bool supported=
        game::nativeOk(0xCCDFF9A55E50E9F7ull) && game::nativeOk(0xEFAB646D8ED43960ull) &&
        game::nativeOk(0xAC10A3892CF89A2Eull) && game::nativeOk(0xF9ACE1E1A64A83B4ull) &&
        game::nativeOk(0x539FE756AA0D1C8Aull) && game::nativeOk(0xF05489EDD8A5D1D3ull) &&
        game::nativeOk(0xE8C8E64C1A873751ull);
    if(!supported)return false;
    const int set=ITEMSET::CREATE_ITEMSET(TRUE);
    if(!set||!ITEMSET::IS_ITEMSET_VALID(set))return false;
    struct Release {
        int set;
        ~Release(){ITEMSET::DESTROY_ITEMSET(set);}
    } release{set};
    constexpr int vehicleType=2;
    const int found=ENTITY::_GET_ENTITIES_NEAR_POINT(center,radius,set,vehicleType);
    const int count=ITEMSET::GET_ITEMSET_SIZE(set);
    // Reject malformed counts instead of reading indices outside the collection.
    if(found<0||count<=0||count>16384)return false;
    const auto before=out.size();
    out.reserve(before+size_t(count));
    for(int i=0;i<count;++i){
        const int item=ITEMSET::GET_INDEXED_ITEM_IN_ITEMSET(i,set);
        const auto v=MISC::_GET_VEHICLE_FROM_INDEXED_ITEM(item);
        if(v.valid())out.push_back(v);
    }
    return out.size()>before;
}

// The player AI list can consist entirely of parked cars. Include streamed
// vehicles around this block, then deduplicate before applying an impulse.
inline std::vector<Vehicle> nearby(float radius,int limit) {
    auto list=game::nearbyVehicles(radius,limit);
    const auto me=game::me();
    if(!game::exists(me))return {};
    const auto origin=game::coords(me);
    if(!streamed(list,origin,radius)){
        auto observers=game::nearbyPeds(radius,16);
        for(auto p:observers){
            const auto v=PED::GET_VEHICLE_PED_IS_USING(p,FALSE);
            if(v.valid())list.push_back(v);
        }
    }
    std::sort(list.begin(),list.end(),[](Entity a,Entity b){
        return a.a<b.a||(a.a==b.a&&a.b<b.b);
    });
    list.erase(std::unique(list.begin(),list.end()),list.end());
    std::vector<Vehicle> out,empty;
    for(auto car:list){
        if(!game::exists(car)||!ENTITY::IS_ENTITY_A_VEHICLE(car))continue;
        if(!(game::dist(game::coords(car),origin)<=radius))continue;
        // A row of parked vehicles must not hide a single live driver.
        if(VEHICLE::GET_PED_IN_VEHICLE_SEAT(car,-1).valid())out.push_back(car);
        else empty.push_back(car);
        if(int(out.size())>=limit)break;
    }
    for(auto car:empty){
        if(int(out.size())>=limit)break;
        out.push_back(car);
    }
    return out;
}
} // namespace streettraffic
