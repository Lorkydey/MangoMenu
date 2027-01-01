// Driver and pedestrian rounds. One bounded impulse per pulse, with no
// persistent handling/character changes or references retained across rounds.
#pragma once
#ifndef MANGO_CHAOS_RIDER_TEST
#include "kerosene.h"
#endif
#include <algorithm>
#include <cmath>

namespace chaosrider {
enum Round { Nitro, Bounce, Slalom, Donut, TrafficLights, Crab, Hops, Skates, Moonwalk, Wind, Count };
inline constexpr const char* names[]={
    "Nitro Fever", "Bouncy Suspension", "Sidewinder", "Donut King",
    "Red Light, Green Light", "Crab Steering", "Bunny Hops", "Rocket Skates", "Moonwalk", "Gale Force"
};
static_assert(sizeof names/sizeof names[0]==Count);

namespace detail {
inline bool roadCar(Vehicle car) {
    if(!game::exists(car) || !game::driverSeat() || ENTITY::IS_ENTITY_DEAD(car) ||
       ENTITY::IS_ENTITY_ATTACHED(car) || ENTITY::IS_ENTITY_IN_WATER(car)) return false;
    if(game::nativeOk(0x9FEA8FB799F9C643ull) &&
       AITRANSPORT::IS_PED_EXITING_TRANSPORT(game::me(),car)) return false;
    const auto key=game::modelOf(car);
    const auto* model=key?models::find(models::VEHICLES,key):nullptr;
    // A mixed category can include an aircraft. Avoid stunts on unrecognised
    // models, emergency helicopters, bikes, rail vehicles and watercraft.
    if(!model || game::modelIsBoat(key)) return false;
    const auto& group=model->category;
    if(group=="Motorcycles & Bicycles" || group=="Helicopters" || group=="Boats" ||
       group=="Planes" || group=="Trailers & Trains") return false;
    for(auto name:{"buzzard","cargobob","crake","lazer","maverick","polmav","valkyrie","coastguard"})
        if(model->name==name) return false;
    return game::nativeOk(0xAE9F3C41A9C67419ull) && ENTITY::GET_ENTITY_UPRIGHT_VALUE(car)>.6f;
}
inline Entity target(int index) {
    if(index<0 || index>=Count || teleport::busy() || freecam::active() || noclip::active() ||
       spooner::active() || wardrobe::fittingCamera() || player::state().freeze ||
       STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || !CAM::IS_GAMEPLAY_CAM_RENDERING() ||
       CAM::IS_SCREEN_FADED_OUT() || CAM::IS_SCREEN_FADING_OUT()) return {};
    if(!game::nativeOk(0x95BE623A0D24F67Eull) || !game::nativeOk(0x91692E90E3664484ull) ||
       !game::nativeOk(0xA44F6468DBED263Full) ||
       (index==Donut && !game::nativeOk(0x6C024422F1CAC1EAull)) ||
       (game::nativeOk(0x93551A734004CA67ull) && !PLAYER::IS_PLAYER_PLAYING(game::player()))) return {};
    const auto p=game::me();
    if(!game::exists(p) || ENTITY::IS_ENTITY_DEAD(p)) return {};
    const auto car=game::vehicle();
    if(index<Hops) {
        if(!roadCar(car) || PED::IS_PED_ON_ANY_BIKE(p)) return {};
    } else if(car.valid() || !PED::IS_PED_ON_FOOT(p) || PED::IS_PED_SWIMMING(p) ||
              PED::IS_PED_CLIMBING(p) || PED::IS_PED_DIVING(p) || PED::IS_PED_VAULTING(p) ||
              PED::IS_PED_RAGDOLL(p) || TASK::IS_PED_GETTING_UP(p) || ENTITY::IS_ENTITY_IN_WATER(p)) return {};
    const auto who=index<Hops?car:p;
    if(game::nativeOk(0xA848BFF0F7C2B682ull) && ENTITY::_IS_ENTITY_FROZEN(who)) return {};
    return who;
}
} // namespace detail

inline bool eligible(int index) {return detail::target(index).valid();}

inline bool pulse(int index,double elapsed) {
    if(!std::isfinite(elapsed) || elapsed<0) return false;
    const auto who=detail::target(index);
    // Airborne does not disqualify a round, but never stack impulses mid-jump.
    if(!who.valid() || ENTITY::IS_ENTITY_IN_AIR(who)) return false;
    if(index>=Hops && (PED::IS_PED_FALLING(who) || PED::IS_PED_JUMPING(who))) return false;
    const auto v=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,who,FALSE);
    const auto fw=ENTITY::GET_ENTITY_FORWARD_VECTOR(who);
    const float h=std::hypot(fw.x,fw.y);
    if(!(h>.45f && h<1.1f && std::abs(v.z)<3.f &&
         std::hypot(v.x,v.y)<(index<Hops?65.f:20.f))) return false;
    const float x=fw.x/h,y=fw.y/h;
    const float f=v.x*x+v.y*y,s=v.x*y-v.y*x;
    // Only the intended local axes change. Preserve motion on slopes.
    auto set=[&](float forward,float side,float up) {
        ENTITY::SET_ENTITY_VELOCITY(who,game::vec(x*forward+y*side,y*forward-x*side,up));
        return true;
    };
    auto phase=[&](double period){return float(std::fmod(elapsed,period)/period);};
    constexpr float tau=6.283185307f;
    switch(index) {
    case Nitro: {
        if(phase(3.6)>.46f || f>54.f || f< -5.f) return false;
        return set(std::min(54.f,f+13.f),s*.35f,v.z);
    }
    case Bounce: {
        if(phase(2.4)>.24f || std::abs(v.z)>1.8f) return false;
        if(!game::nativeOk(0xACCB24C8CE258313ull)) return set(f,s,7.f);
        ENTITY::APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS(who,1,game::vec(0,0,7.f-v.z),FALSE,FALSE,TRUE,FALSE);
        return true;
    }
    case Slalom:
        return set(std::clamp(f,9.f,25.f),9.f*std::sin(tau*phase(2.8)+.75f),v.z);
    case Donut: {
        const float turn=phase(8.4)<.5f?1.f:-1.f;
        ENTITY::SET_ENTITY_ANGULAR_VELOCITY(who,game::vec(0,0,turn*3.2f));
        return set(8.f,turn*3.5f,v.z);
    }
    case TrafficLights:
        return phase(5.6)<.52f ? set(std::clamp(f+9.f,8.f,33.f),s*.4f,v.z)
                                : set(f*.14f,s*.14f,v.z);
    case Crab:
        return set(std::clamp(f*.1f,-2.f,2.f),phase(5.6)<.5f?10.f:-10.f,v.z);
    case Hops:
        if(phase(1.95)>.24f || std::abs(v.z)>1.f) return false;
        if(game::nativeOk(0xFB1F984EF51BF79Eull)) TASK::TASK_JUMP(who,TRUE);
        return set(f,s,5.5f);
    case Skates:
        if(phase(2.8)>.64f) return false;
        return set(std::min(15.f,std::max(0.f,f)+8.f),s*.25f,std::max(v.z,.7f));
    case Moonwalk:
        return set(-6.5f,s*.25f,v.z);
    case Wind: {
        // This gust has a world direction, independent of where the player faces.
        const float gust=tau*phase(11.2);
        ENTITY::SET_ENTITY_VELOCITY(who,game::vec(v.x*.25f+std::cos(gust)*7.5f,
                                                v.y*.25f+std::sin(gust)*7.5f,std::max(v.z,1.15f)));
        return true;
    }
    default:return false;
    }
}
} // namespace chaosrider
