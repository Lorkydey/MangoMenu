#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include "types.h"
namespace castmode {
namespace rules {
inline float score(float d,float facing){
    if(!std::isfinite(d)||!std::isfinite(facing)||d<.2f||d>42||facing<.88f)return 1000.f;
    return (1.f-std::min(facing,1.f))*125.f+d*.11f;
}
inline bool street(unsigned population){return population>=1 && population<=5;}
inline bool continuingDriver(bool verifiedPair,bool sameSubject,bool onFoot,bool civilian,unsigned population){
    return verifiedPair && sameSubject && onFoot && civilian && population==6;
}
inline constexpr const char* officer(bool female,int district){
    return district==1?(female?"s_f_x_lc_policeambient_00":"s_m_x_lc_policeambient_00"):
       district==2?(female?"s_f_x_vc_policedispatch_00":"s_m_x_vc_policedispatch_00"):
                   (female?"s_f_x_vb_policeambient_00":"s_m_x_vb_policeambient_00");
}
inline bool traffic(float range,float cosine,float mph){
    return std::isfinite(range)&&std::isfinite(cosine)&&std::isfinite(mph)&&
           range>=1.f && range<=65.f && cosine>.78f && mph>=0.f && mph<155.f;
}
// A clearly aimed car takes precedence over a closer car in another lane.
// Fall back to the officer's facing direction when the camera is overhead.
inline float targetScore(float range,float facing,float aim,float mph){
    const bool pointed=aim>.94f && traffic(range,aim,mph);
    if(!pointed && !traffic(range,facing,mph))return -1.f;
    return range+(1.f-std::min(1.f,pointed?aim:facing))*65.f+(pointed?0.f:70.f);
}
enum class Stop { Braking, Held, Pursuit, Exiting };
inline Stop stopPhase(Stop prior,float speed,float range,bool fleeing,bool overdue){
    if(prior==Stop::Exiting)return prior;
    // Hysteresis for automatic transmissions creeping at idle.
    if(speed<(prior==Stop::Held?1.1f:.45f) && range<=65.f)return Stop::Held;
    if(range>75.f || (fleeing && speed>2.f) || (prior==Stop::Held && speed>3.f) ||
       (overdue && speed>2.f) || prior==Stop::Pursuit)return Stop::Pursuit;
    return Stop::Braking;
}
// Metres per second. A long frame cannot remove more than 100 ms of motion.
inline float brakeSpeed(float actual,float ceiling,double seconds){
    return std::max(0.f,std::min(actual,ceiling)-5.8f*float(std::clamp(seconds,0.,.10)));
}
inline int incident(bool shots,bool fight,bool fleeing,bool running){
    return shots?4:fight?3:fleeing?2:running?1:0;
}
inline bool canExitCar(float speed,float range){
    return speed>=0.f && speed<.65f && range>=0.f && range<=12.f;
}
inline bool stableExit(double since,double now,bool clearOfCar){
    return clearOfCar && since>0. && now-since>=.35;
}
inline bool available(bool active,bool pending,bool uniform){
    return active && !pending && uniform;
}
}
// Pure validation can run on a catalog worker. The other two functions use
// the game's scripting context and must be called on the UI fiber.
bool validForm(const std::string& model);
std::string currentForm();
bool tryForm(const std::string& model);
int activeCount();
bool trafficTarget(const Vehicle& v);
void tick(double now);
void build(int page);
void reset();
}
