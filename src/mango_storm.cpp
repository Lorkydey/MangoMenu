// Local story-mode stunts. No spawned traffic, task replacement, collision
// changes, invincibility, persistent speed limits or time-scale writes.
#include "kerosene.h"
#include "mango_storm.h"
#include "mango_cast.h"
#include "mango_traffic.h"

namespace weather {void tornadoWeather(bool start);}
namespace sandbox {
bool otherFunnel();
void stormFx(Vector3 center,float t,float power,float radius,float height);
}

namespace storm {
namespace {
using namespace motion;
struct Options {
    bool fast=false,wind=false;
    int speed=500;
    bool any()const{return fast||wind;}
} opt;
struct Guest {Entity e;uint64_t model;bool ped;double knocked=-1;};
struct State {
    Ped owner{};
    double clock=0,nextScan=0,last=0;
    uint32_t previousMs=0;
    bool timer=false;
    std::vector<Vehicle> cars;     // nearby candidates for the tornado only
    std::vector<Vehicle> traffic;  // fresh script handles for this simulation step
    size_t relay=0;
    Vector3 center{},windDir{};
    bool funnel=false;
    float age=0;
    double fxAt=0,nextGust=0;
    std::vector<Guest> guests;
} state;
Vector3 speedOf(Entity e){return vh::invoke<Vector3>(0x95BE623A0D24F67Eull,e,FALSE);}
bool ambient(Entity e){
    return game::exists(e) && !game::spawnedByKerosene(e) && game::streetEntity(e) && !ENTITY::IS_ENTITY_DEAD(e);
}
bool caught(Entity e){
    for(auto& c:state.guests)if(c.e==e)return true;
    return false;
}
void dissipate(){
    if(state.funnel){
        sandbox::stormFx({},0,0,0,0);
        weather::tornadoWeather(false);
    }
    state.funnel=false;state.guests.clear();state.age=0;state.nextGust=state.fxAt=0;
}
void clear(){
    dissipate();
    state.traffic.clear();state.relay=0;
    state.cars.clear();state.owner={};state.nextScan=state.clock=state.last=0;state.timer=false;
}
bool hasVelocity(){return game::nativeOk(0x95BE623A0D24F67Eull) && game::nativeOk(0x91692E90E3664484ull);}
struct Street {
    bool reserved(Vehicle v)const{return castmode::trafficTarget(v);}
    Ped driverSeat(Vehicle v)const{return VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,-1);}
    bool allowed(Vehicle v,Ped p)const{return streettraffic::driver(v,p);}
    bool emptyAmbient(Vehicle v)const{
        return ambient(v)&&game::nativeOk(0x8832864DA60C0E9Aull)&&VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(v)==0;
    }
    bool parked(Vehicle v)const{return ENTITY::GET_ENTITY_POPULATION_TYPE(v)==2;}
    bool grounded(Vehicle v)const{return !ENTITY::IS_ENTITY_IN_AIR(v)&&!ENTITY::IS_ENTITY_IN_WATER(v);}
    Vector3 forward(Vehicle v)const{return ENTITY::GET_ENTITY_FORWARD_VECTOR(v);}
    void apply(Vehicle v,float speed,Vector3 velocity)const{
        // Sync the wheels first, then override braking or lateral drift.
        if(game::nativeOk(0x60ED09180606D50Bull))VEHICLE::SET_VEHICLE_FORWARD_SPEED(v,speed,FALSE);
        ENTITY::SET_ENTITY_VELOCITY(v,velocity);
    }
};
bool streetCar(Vehicle v,Vehicle mine){
    Street road;
    return game::exists(v)&&ENTITY::IS_ENTITY_A_VEHICLE(v)&&eligibleCar(road,v,mine,state.owner,Effect::funnel);
}
// The player's AI list is short even if we drop its distance filter. Ask
// the scene for streamed vehicles, independent of the player's position.
// The 60 x 68 world tiles are 512 m wide and centred at (-4096,0).
// This query does not request streaming, take ownership or spawn vehicles.
bool loadedTraffic(std::vector<Vehicle>& out){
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
    const int found=ENTITY::_GET_ENTITIES_NEAR_POINT({-4096.f,0,0},24000.f,set,vehicleType);
    const int count=ITEMSET::GET_ITEMSET_SIZE(set);
    // Reject malformed counts instead of reading indices outside the collection.
    if(found<0||count<=0||count>16384)return false;
    out.reserve(size_t(count));
    for(int i=0;i<count;++i){
        const int item=ITEMSET::GET_INDEXED_ITEM_IN_ITEMSET(i,set);
        const auto v=MISC::_GET_VEHICLE_FROM_INDEXED_ITEM(item);
        if(v.valid())out.push_back(v);
    }
    return !out.empty();
}
// Older hosts can lack item sets. Use the other pedestrians' lists too,
// rotating the observers so a crowded junction cannot monopolise the scan.
void relayTraffic(std::vector<Vehicle>& out){
    const auto peds=game::pedsNear(state.owner,512);
    const auto n=std::min<size_t>(peds.size(),6);
    for(size_t i=0;i<n;++i){
        auto p=peds[state.relay++%peds.size()];
        const auto riding=PED::GET_VEHICLE_PED_IS_USING(p,FALSE);
        if(riding.valid())out.push_back(riding);
        const auto seen=game::vehiclesNear(p,512);
        out.insert(out.end(),seen.begin(),seen.end());
    }
}
bool roadModel(Vehicle car){
    const auto key=game::modelOf(car);
    if(!key)return false;
    const auto* model=models::find(models::VEHICLES,key);
    if(!model)return !game::modelIsBoat(key);
    const auto& group=model->category;
    if(group=="Boats"||group=="Helicopters"||group=="Planes"||group=="Trailers & Trains")return false;
    for(auto name:{"buzzard","cargobob","crake","lazer","maverick","polmav","valkyrie","coastguard"})
        if(model->name==name)return false;
    return true;
}
void express(Vehicle mine){
    if(!opt.fast)return;
    auto& traffic=state.traffic;
    traffic.clear();
    const bool scene=loadedTraffic(traffic);
    // Also cover a fresh local vehicle while the spatial index catches up.
    const auto nearby=game::vehiclesNear(state.owner,512);
    traffic.insert(traffic.end(),nearby.begin(),nearby.end());
    if(!scene)relayTraffic(traffic);
    std::sort(traffic.begin(),traffic.end(),[](Entity a,Entity b){
        return a.a<b.a||(a.a==b.a&&a.b<b.b);
    });
    traffic.erase(std::unique(traffic.begin(),traffic.end()),traffic.end());
    Street road;
    for(auto car:traffic){
        if(car==mine||caught(car)||!game::exists(car)||!ENTITY::IS_ENTITY_A_VEHICLE(car))continue;
        if(!roadModel(car))continue;
        // Check the live seat every time. A car can stream in a step before
        // its driver, or become the player's vehicle between two steps.
        forceTraffic(road,car,mine,state.owner,opt.speed);
    }
}

void gusts(Vehicle mine,float dt){
    if(!opt.wind){if(state.funnel)dissipate();return;}
    if(sandbox::otherFunnel()){
        opt.wind=false;dissipate();return util::notify("Sandbox tornado is active");
    }
    const auto me=game::coords(state.owner);
    if(!state.funnel){
        auto forward=game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));
        forward.z=0;
        if(!sane(forward)||length(forward)<.1f)forward=ENTITY::GET_ENTITY_FORWARD_VECTOR(state.owner);
        forward.z=0;
        forward=add({},forward,1.f/std::max(.1f,length(forward)));
        state.windDir={forward.y,-forward.x,0};
        state.center=add(add(me,forward,42.f),state.windDir,-17.f);
        state.funnel=true;
        weather::tornadoWeather(true);
    }
    auto& center=state.center;
    state.age+=dt;
    const float t=state.age;
    if(t>=48.f || !sane(center) || distance(center,me)>185.f){
        opt.wind=false;dissipate();return;
    }
    const float k=energy(t),radius=7.f+23.f*k,height=14.f+84.f*k;
    for(float strike:{3.6f,8.2f,14.4f,22.3f,31.7f,38.2f,43.6f}){
        if(t-dt<strike && t>=strike && game::nativeOk(0xAEF05F7FC9624A4Dull))
            MISC::FORCE_LIGHTNING_FLASH();
    }
    Vector3 drift=add({},state.windDir,4.7f*std::cos(.098f*t));
    drift.x+=std::sin(.67f*t)*1.7f;drift.y+=std::cos(.4f*t)*1.3f;
    center=add(center,drift,dt);
    if(state.clock>=state.nextGust){
        state.nextGust=state.clock+.18;
        float z;
        if(game::groundZ(center,&z) && std::abs(z-center.z)<23.f)center.z=z;
        auto take=[&](Entity e,bool ped){
            if(state.guests.size()>=24||e==mine||e==state.owner||caught(e)||!game::exists(e))return;
            auto p=add(game::coords(e),center,-1);
            if(!sane(p)||p.z< -4.f||p.z>height||std::hypot(p.x,p.y)>radius*1.35f)return;
            if(ped){
                if(!ambient(e)||bodyguards::isBodyguard(e)||PED::IS_PED_A_PLAYER(e)||!PED::IS_PED_ON_FOOT(e))return;
            }else if(!streetCar(e,mine))return;
            auto model=game::modelOf(e);
            if(model)state.guests.push_back({e,model,ped});
        };
        if(k>.12f){
            for(auto c:state.cars)take(c,false);
            if(state.guests.size()<24)for(auto p:game::nearbyPeds(130.f,32))take(p,true);
        }
    }
    if(state.clock>=state.fxAt){
        state.fxAt=state.clock+.032;
        sandbox::stormFx(center,t,std::max(.01f,k),radius,height);
    }
    auto& guests=state.guests;
    for(size_t i=0;i<guests.size();){
        auto& g=guests[i];auto e=g.e;
        auto release=[&]{guests[i]=guests.back();guests.pop_back();};
        // Repeat the same check in flight. A later traffic stop or driver
        // change must release the car, while a valid type-6 pair stays aloft.
        if(e==mine||e==state.owner||
           (g.ped?(!ambient(e)||bodyguards::isBodyguard(e)||PED::IS_PED_A_PLAYER(e)||
                   PED::IS_PED_IN_ANY_VEHICLE(e,FALSE,FALSE,FALSE)):!streetCar(e,mine))||
           game::modelOf(e)!=g.model){
            release();continue;
        }
        auto p=add(game::coords(e),center,-1);
        const float r=std::max(.35f,std::hypot(p.x,p.y));
        if(!sane(p)||r>radius*1.65f||p.z< -5.f||k<.06f){release();continue;}
        Vector3 radial={p.x/r,p.y/r,0};
        if(p.z>height){
            auto out=add(drift,radial,k*24.f);out.z=4;
            ENTITY::SET_ENTITY_VELOCITY(e,out);release();continue;
        }
        if(g.ped && !PED::IS_PED_RAGDOLL(e)){
            if(t-g.knocked>.65f){
                ENTITY::APPLY_FORCE_TO_ENTITY(e,1,game::vec(-radial.x*3,-radial.y*3,7),Vector3{},0,FALSE,TRUE,TRUE,FALSE,TRUE);
                g.knocked=t;
            }
            ++i;continue;
        }
        const float h=unit(p.z/height);
        const float wind=(16+26*k)*unit(2.f-r/radius);
        const float pull=std::clamp((radius*(.17f+.66f*h*h)-r)*2.8f,-26.f,15.f);
        auto goal=add(add(drift,radial,pull),{-radial.y,radial.x,0},wind);
        goal.z=(7+13*k)*unit(2.4f-r/radius);
        const auto v=speedOf(e);
        if(sane(v))ENTITY::SET_ENTITY_VELOCITY(e,blend(v,goal,1.f-std::exp(-11.f*dt)));
        ++i;
    }
}

} // namespace
bool canDrift(Vehicle car,Vehicle mine,Ped player){
    if(opt.fast || opt.wind || caught(car) || !game::exists(car) || car==mine ||
       car==PLAYER::GET_PLAYERS_LAST_VEHICLE() || game::spawnedByKerosene(car) ||
       !ENTITY::IS_ENTITY_A_VEHICLE(car) || ENTITY::IS_ENTITY_ATTACHED(car) ||
       ENTITY::IS_ENTITY_DEAD(car) || !ENTITY::IS_ENTITY_IN_WATER(car))return false;
    Street road;
    return motion::eligibleCar(road,car,mine,player,motion::Effect::funnel);
}

void reset(){opt={};clear();}
int activeCount(){return int(opt.wind)+opt.fast;}

void tick(double now){
    if(!opt.any()){if(state.owner.valid()||state.funnel)clear();return;}
    auto p=game::me();
    if(!game::exists(p)||ENTITY::IS_ENTITY_DEAD(p)||CAM::IS_SCREEN_FADED_OUT()||
       STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()||!CAM::IS_GAMEPLAY_CAM_RENDERING()||
       noclip::active()||teleport::busy()||freecam::active()||spooner::active()||
       (state.owner.valid() && p!=state.owner)){
        clear();return;
    }
    state.owner=p;
    float dt=state.last?float(now-state.last):.016f;
    state.last=now;
    if(game::nativeOk(0x582C0998B0981713ull)){
        uint32_t ms=uint32_t(MISC::GET_GAME_TIMER());
        if(state.timer)dt=float(ms-state.previousMs)*.001f;
        state.previousMs=ms;state.timer=true;
    }
    if(dt<=0)return;
    if(dt>.5f){clear();return;}
    dt=std::min(dt,.1f);
    state.clock+=dt;
    Vehicle mine=game::vehicle();
    if(opt.wind&&state.clock>=state.nextScan){
        state.cars=game::nearbyVehicles(135.f,42);
        state.nextScan=state.clock+.14;
    }
    gusts(mine,dt);
    express(mine);
}

void build(int page){
    auto validate=[](bool& flag){
        if(flag&&!hasVelocity()){flag=false;util::notify("Motion controls unavailable on this build");}
    };
    ui::get(page)
        .toggle("Extreme Traffic",&opt.fast,"Instant street traffic speed, even at red lights.",[validate]{
            state.traffic.clear();state.relay=0;
            validate(opt.fast);
            if(opt.fast&&(!game::nativeOk(0xA44F6468DBED263Full)||!game::nativeOk(0x8F49AC9944BF22DDull)||
                         !game::nativeOk(0x8832864DA60C0E9Aull))){
                opt.fast=false;util::notify("Traffic controls unavailable on this build");
            }
        }).noSave()
        .integer("Traffic Speed",&opt.speed,100,500,25,"%d km/h","Target speed for Extreme Traffic. Applies immediately.").noSave()
        .toggle("Tornado",&opt.wind,"A thunderstorm rolls in. A 98 m funnel sweeps up traffic for 48 seconds.",[validate]{
            dissipate();state.nextScan=0;validate(opt.wind);
            if(opt.wind&&(!game::nativeOk(0x98DF1D7AC33CD18Cull)||!game::nativeOk(0x36B017C42C5B56A0ull))){
                opt.wind=false;util::notify("Storm particles unavailable");
            }
        }).noSave();
}
} // namespace storm
