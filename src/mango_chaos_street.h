// Ambient-only roulette cards. One short impulse per candidate and pulse.
// No ownership, tasks, spawns, persistent flags, or handles carried between ticks.
#pragma once
#ifndef MANGO_CHAOS_STREET_TEST
#include "kerosene.h"
#include "mango_cast.h"
#include "mango_traffic.h"
#endif
#include <algorithm>
#include <cmath>
#include <iterator>

namespace chaosstreet {
inline constexpr const char* names[]={
    "Jumping Jacks", "Bumper Ballet", "Traffic Wave", "Spin Cycle",
    "Street Pinball", "Backwards Day", "Sideways Traffic",
    "Crowd Surf", "Moonwalkers", "Pavement Popcorn"
};
namespace detail {
constexpr int crowd=7;
constexpr auto readSpeed=0x95BE623A0D24F67Eull;
constexpr auto writeSpeed=0x91692E90E3664484ull;
constexpr auto angular=0x6C024422F1CAC1EAull;
constexpr auto force=0xCCC0F63B0EA170A2ull;

inline bool sane(Vector3 v){
    return std::abs(v.x)<50000.f && std::abs(v.y)<50000.f && std::abs(v.z)<50000.f;
}
inline bool traffic(Vehicle v){
    // Use the same type-6 exception and full passenger check as Extreme Traffic.
    if(!ENTITY::IS_ENTITY_A_VEHICLE(v) || castmode::trafficTarget(v))return false;
    auto driver=VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,-1);
    return streettraffic::driver(v,driver);
}
inline bool walker(Ped p){
    return game::streetEntity(p) && streettraffic::civilian(p) &&
           !PED::IS_PED_IN_ANY_VEHICLE(p,FALSE,FALSE,FALSE) && !ENTITY::IS_ENTITY_ATTACHED(p);
}
inline Vector3 face(Entity e,float x,float y){
    auto f=ENTITY::GET_ENTITY_FORWARD_VECTOR(e);
    float n=std::sqrt(f.x*f.x+f.y*f.y);
    return n>.01f && n<2.f?Vector3{f.x/n,f.y/n,0}:Vector3{x,y,0};
}
inline bool kick(int id,float t,Entity e,float x,float y,float radius){
    // Stable variation across ticks regardless of the nearby list order.
    auto seed=(e.a>>3)^e.a^(e.b>>6)^e.b;
    auto side=(seed&1)?1.f:-1.f;
    float phase=float(seed%251)*.025f;
    if(id>=crowd){
        if(ENTITY::IS_ENTITY_IN_AIR(e))return false;
        Vector3 impulse{};
        if(id==7){ // A wave of pedestrians rolls away from the player.
            impulse={x*7.f,y*7.f,5.5f};
        }else if(id==8){ // Backwards in low arcs, relative to each person's gaze.
            auto f=face(e,x,y);
            impulse={-6.5f*f.x,-6.5f*f.y,3.8f};
        }else{ // A different vertical beat per person, not a simultaneous shove.
            auto beat=std::sin(phase+t*2.f);
            if(t>.45f && beat<-.25f)return false;
            impulse={side*1.3f,beat*1.5f,8.f+2.6f*beat};
        }
        ENTITY::APPLY_FORCE_TO_ENTITY(e,1,impulse,{},0,FALSE,TRUE,TRUE,FALSE,TRUE);
        return true;
    }

    // GET_ENTITY_SPEED_VECTOR takes an entity, despite the SDK's Vector3 signature.
    const auto v=vh::invoke<Vector3>(readSpeed,e,FALSE);
    if(!sane(v) || std::abs(v.z)>32.f)return false;
    const bool airborne=ENTITY::IS_ENTITY_IN_AIR(e)!=0;
    Vector3 out=v;
    switch(id){
    case 0: // All wheels leave the ground on the same downbeat.
        if(airborne || std::fmod(t,2.8f)>.45f)return false;
        out.z=11.4f;
        break;
    case 1:{ // A circular parade with gentle radius correction.
        float drift=std::clamp((21.f-radius)*.65f,-9.f,9.f);
        out={x*drift-y*16.f,y*drift+x*16.f,v.z};
        break;
    }
    case 2:{ // Successive waves travel outwards through the intersection.
        if(airborne)return false;
        float crest=.5f+.5f*std::cos(.16f*radius-3.8f*t);
        if(t>.45f && crest<.57f)return false;
        out.z=4.5f+8.5f*crest;
        break;
    }
    case 3:{ // Spin about the roof axis. Older hosts make small circles instead.
        if(game::nativeOk(angular)){
            ENTITY::SET_ENTITY_ANGULAR_VELOCITY(e,{0,0,side*6.4f});
            out={.52f*v.x,.52f*v.y,airborne?v.z:2.1f};
        }else{
            float turn=t*4.5f+phase;
            out={10.f*std::cos(turn),10.f*std::sin(turn),v.z};
        }
        break;
    }
    case 4:{ // Ricochet across the street, away from the player's immediate space.
        float angle=phase+2.55f*std::floor(t*1.7f);
        float u=std::cos(angle),w=std::sin(angle);
        if(radius<13.f && u*x+w*y<0){u=-u;w=-w;}
        out={24.f*u,24.f*w,airborne?v.z:4.7f};
        break;
    }
    case 5:{
        auto f=face(e,x,y);
        out={-17.f*f.x,-17.f*f.y,v.z};
        break;
    }
    case 6:{
        auto f=face(e,x,y);
        float lateral=side*(std::fmod(t,3.2f)<1.6f?15.f:-15.f);
        out={-lateral*f.y,lateral*f.x,v.z};
        break;
    }
    default:return false;
    }
    ENTITY::SET_ENTITY_VELOCITY(e,out);
    return true;
}

inline bool scan(int id,double elapsed,bool preview){
    if(id<0 || id>=int(std::size(names)) || !(elapsed>=0. && elapsed<=3600.))return false;
    bool foot=id>=crowd;
    if(foot ? !game::nativeOk(force) : (!game::nativeOk(readSpeed)||!game::nativeOk(writeSpeed)))return false;
    auto player=game::me();
    if(!game::exists(player)||ENTITY::IS_ENTITY_DEAD(player))return false;
    auto at=game::coords(player);
    if(!sane(at))return false;
    const float range=foot?40.f:74.f;
    const auto nearby=foot?game::nearbyPeds(range,20):streettraffic::nearby(range,24);
    const bool checkFreeze=game::nativeOk(0xA848BFF0F7C2B682ull);
    int hits=0;
    for(auto e:nearby){
        if(e==player || !game::exists(e) || game::spawnedByKerosene(e) ||
           (checkFreeze && ENTITY::_IS_ENTITY_FROZEN(e)) || ENTITY::IS_ENTITY_IN_WATER(e))continue;
        auto p=game::coords(e);
        if(!sane(p)||std::abs(p.z-at.z)>9.f)continue;
        float dx=p.x-at.x,dy=p.y-at.y;
        float r=std::sqrt(dx*dx+dy*dy);
        if(r<(foot?1.8f:4.f) || r>range)continue;
        if(!(foot ? walker(e) : traffic(e)))continue;
        if(preview)return true;
        if(kick(id,float(elapsed),e,dx/r,dy/r,r) && ++hits>=10)break;
    }
    return hits>0;
}
} // namespace detail
inline bool eligible(int index){return detail::scan(index,0.,true);}
inline bool pulse(int index,double elapsed){return detail::scan(index,elapsed,false);}
} // namespace chaosstreet
