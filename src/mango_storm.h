#pragma once
#include "kerosene.h"
#include <algorithm>
#include <cmath>

namespace storm {
void build(int page);
void tick(double now);
void reset();
int activeCount();
bool canDrift(Vehicle car,Vehicle mine,Ped player);

namespace motion {
inline float unit(float x){return std::clamp(x,0.f,1.f);}
inline float smooth(float x){x=unit(x);return x*x*(3.f-2.f*x);}
inline Vector3 add(Vector3 a,Vector3 b,float scale=1.f){return {a.x+scale*b.x,a.y+scale*b.y,a.z+scale*b.z};}
inline float length(Vector3 v){return std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);}
inline float distance(Vector3 a,Vector3 b){return length(add(a,b,-1));}
inline bool sane(Vector3 a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
inline Vector3 blend(Vector3 a,Vector3 b,float k){return add(a,add(b,a,-1),unit(k));}
inline float energy(float age){return smooth(age/5.f)*smooth((48.f-age)/9.f);}
// Both effects use the same live driver/occupant checks. Only the funnel
// can pick up an empty ambient vehicle, and never a reserved traffic stop.
enum class Effect {traffic,funnel};
template<class Road>
bool eligibleCar(Road& road,Vehicle car,Vehicle mine,Ped player,Effect effect){
    if(!car.valid()||car==mine||road.reserved(car))return false;
    const auto p=road.driverSeat(car);
    if(!p.valid())return effect==Effect::funnel&&road.emptyAmbient(car);
    if(p==player)return false;
    if(effect==Effect::traffic&&(road.parked(car)||!road.grounded(car)))return false;
    return road.allowed(car,p);
}

// Deliberately independent of current velocity, even at a red light.
template<class Road>
bool forceTraffic(Road& road,Vehicle car,Vehicle mine,Ped player,int kmh){
    if(!eligibleCar(road,car,mine,player,Effect::traffic))return false;
    const auto f=road.forward(car);
    const auto norm=length(f);
    if(!std::isfinite(norm)||norm<.001f)return false;
    const auto speed=std::clamp(kmh,100,500)/3.6f;
    road.apply(car,speed,add({},f,speed/norm));
    return true;
}

} // namespace motion
} // namespace storm
