// Standalone native simulation. g++ -std=c++17 tests/chaos_rider.cpp
#include "../third_party/menu-sdk/types.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

namespace {
constexpr Ped me{1,1};
constexpr Vehicle testCar{2,1};
struct State {
    bool driving=false,passenger=false,bike=false,boat=false,alive=true,water=false;
    bool air=false,tumbling=false,attached=false,frozen=false,known=true,freeze=false;
    bool playing=true,teleporting=false,hide=false,exiting=false;
    uint64_t missing=0;
    float upright=1;
    Vector3 velocity{},spin{},forward{0,1,0};
    int writes=0,jumps=0;
} sim;
Entity target(){return sim.driving?testCar:me;}
}
namespace models {
enum { VEHICLES };
struct Model { std::string name="granger",category="SUVs & Pickups"; };
Model model;
const Model* find(int,uint64_t) {return sim.known?&model:nullptr;}
}
namespace game {
bool nativeOk(uint64_t hash) {return sim.missing!=hash;}
Ped me(){return ::me;}
int player(){return 0;}
Vehicle vehicle(){return sim.driving||sim.passenger?testCar:Entity{};}
bool exists(Entity e){return e==::me||(e==vehicle()&&e.valid());}
bool driverSeat(){return sim.driving&&!sim.passenger;}
uint64_t modelOf(Entity e){assert(e==testCar);return 1234;}
bool modelIsBoat(uint64_t){return sim.boat;}
Vector3 vec(float x,float y,float z){return {x,y,z};}
}
namespace ENTITY {
bool IS_ENTITY_DEAD(Entity){return !sim.alive;}
bool IS_ENTITY_ATTACHED(Entity){return sim.attached;}
bool IS_ENTITY_IN_WATER(Entity){return sim.water;}
bool _IS_ENTITY_FROZEN(Entity){return sim.frozen;}
bool IS_ENTITY_IN_AIR(Entity){return sim.air;}
float GET_ENTITY_UPRIGHT_VALUE(Entity){return sim.upright;}
Vector3 GET_ENTITY_FORWARD_VECTOR(Entity){return sim.forward;}
void SET_ENTITY_VELOCITY(Entity e,Vector3 v){assert(e==target());++sim.writes;sim.velocity=v;}
void SET_ENTITY_ANGULAR_VELOCITY(Entity e,Vector3 v){assert(e==testCar);++sim.writes;sim.spin=v;}
void APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS(Entity e,int mode,Vector3 v,BOOL a,BOOL b,BOOL c,BOOL d){
    assert(e==testCar && mode==1 && !a && !b && c && !d);
    ++sim.writes;sim.velocity.z+=v.z;
}
}
namespace vh {
template<class T> T invoke(uint64_t h,Entity e,BOOL local){
    assert(h==0x95BE623A0D24F67Eull && e==target() && !local);return sim.velocity;
}
}
namespace PED {
bool IS_PED_ON_FOOT(Ped){return !sim.driving&&!sim.passenger;}
bool IS_PED_ON_ANY_BIKE(Ped){return sim.bike;}
bool IS_PED_RAGDOLL(Ped){return sim.tumbling;}
bool IS_PED_SWIMMING(Ped){return sim.water;}
bool IS_PED_CLIMBING(Ped){return false;}
bool IS_PED_VAULTING(Ped){return false;}
bool IS_PED_DIVING(Ped){return false;}
bool IS_PED_FALLING(Ped){return sim.air;}
bool IS_PED_JUMPING(Ped){return sim.air;}
}
namespace TASK {
void TASK_JUMP(Ped p,BOOL){assert(p==me);++sim.jumps;}
bool IS_PED_GETTING_UP(Ped){return false;}
}
namespace CAM {
bool IS_GAMEPLAY_CAM_RENDERING(){return !sim.hide;}
bool IS_SCREEN_FADED_OUT(){return false;}
bool IS_SCREEN_FADING_OUT(){return false;}
}
namespace STREAMING { bool IS_PLAYER_SWITCH_IN_PROGRESS(){return false;} }
namespace teleport { bool busy(){return sim.teleporting;} }
namespace freecam { bool active(){return false;} }
namespace noclip { bool active(){return false;} }
namespace spooner { bool active(){return false;} }
namespace wardrobe { bool fittingCamera(){return false;} }
namespace player { State& state(){return sim;} }
namespace PLAYER { bool IS_PLAYER_PLAYING(int){return sim.playing;} }
namespace AITRANSPORT { bool IS_PED_EXITING_TRANSPORT(Ped,Vehicle){return sim.exiting;} }

#define MANGO_CHAOS_RIDER_TEST
#include "../src/mango_chaos_rider.h"

int main(){
    using namespace chaosrider;
    using models::model;
    assert(!eligible(-1) && !eligible(Count) && !pulse(-1,0) && !pulse(Count,0));
    for(int i=0;i<Count;++i){
        sim={};sim.driving=i<Hops;
        assert(eligible(i));
        // Exercise an entire 30-second round with representative speed and
        // small timing variations. Every result must correspond to a real write.
        int pulses=0;
        for(double t=0;t<30;t+=.28+.013*std::sin(t)){
            const int before=sim.writes;
            sim.velocity.z=.15f;
            const bool did=pulse(i,t);
            assert(did==(before<sim.writes));
            if(did)++pulses;
            assert(std::hypot(sim.velocity.x,sim.velocity.y)<=55 && std::abs(sim.velocity.z)<=7.1f);
            assert(std::abs(sim.spin.z)<=3.21f);
        }
        assert(pulses>=10);
        std::printf("%s: %d pulses\n",names[i],pulses);
        const int n=sim.writes;
        if(sim.driving){
            sim.exiting=true;
            assert(!eligible(i)&&!pulse(i,0)&&sim.writes==n);
            sim.exiting=false;
        }
        assert(!pulse(i,-.01)&&!pulse(i,std::numeric_limits<double>::quiet_NaN()));
        sim.air=true;assert(!pulse(i,0));sim.air=false;
        sim.hide=true;assert(!pulse(i,0));sim.hide=false;
        sim.teleporting=true;assert(!pulse(i,0));sim.teleporting=false;
        sim.alive=false;assert(!pulse(i,0));sim.alive=true;
        sim.water=true;assert(!pulse(i,0));sim.water=false;
        sim.freeze=true;assert(!pulse(i,0));sim.freeze=false;
        sim.frozen=true;assert(!pulse(i,0));sim.frozen=false;
        sim.playing=false;assert(!pulse(i,0));sim.playing=true;
        sim.forward={};assert(!pulse(i,0));sim.forward={0,1,0};
        sim.missing=0x91692E90E3664484ull;assert(!pulse(i,0));sim.missing=0;
        sim.passenger=true;assert(!pulse(i,0));sim.passenger=false;
        sim.velocity.x=std::numeric_limits<float>::infinity();assert(!pulse(i,0));sim.velocity={};
        sim.driving=!sim.driving;assert(!eligible(i)&&!pulse(i,0));
        assert(sim.writes==n);
    }
    sim={};sim.driving=true;
    sim.bike=true;assert(!eligible(Bounce));sim.bike=false;
    sim.attached=true;assert(!eligible(Crab));sim.attached=false;
    sim.boat=true;assert(!eligible(TrafficLights));sim.boat=false;
    sim.upright=.4f;assert(!eligible(Donut));sim.upright=1;
    sim.known=false;assert(!eligible(Slalom));sim.known=true;
    model.name="lazer";assert(!eligible(Nitro));model.name="granger";
    model.category="Helicopters";assert(!eligible(Bounce));model.category="SUVs & Pickups";
    assert(sim.writes==0);
    sim.missing=0xACCB24C8CE258313ull;assert(pulse(Bounce,0)&&sim.velocity.z==7.f);
    sim.velocity={};sim.forward={1,0,0};sim.missing=0;
    assert(pulse(Nitro,0)&&sim.velocity.x==13&&sim.velocity.y==0);
    assert(pulse(TrafficLights,0)&&sim.velocity.x>13);
    assert(pulse(TrafficLights,4)&&sim.velocity.x<4);
    assert(pulse(Slalom,0)&&sim.velocity.y<0);
    assert(pulse(Slalom,1.4)&&sim.velocity.y>0);
    assert(pulse(Crab,0)&&sim.velocity.y<0);
    assert(pulse(Crab,3)&&sim.velocity.y>0);
    assert(pulse(Donut,0)&&sim.spin.z>0);
    assert(pulse(Donut,5)&&sim.spin.z<0);
    sim={};sim.tumbling=true;assert(!eligible(Hops));sim.tumbling=false;
    assert(pulse(Hops,0)&&sim.jumps==1&&sim.velocity.z>0);
    sim.velocity={};assert(pulse(Skates,0)&&sim.velocity.y>0);
    assert(pulse(Moonwalk,0)&&sim.velocity.y<0);
    assert(pulse(Wind,0)&&sim.velocity.x>0);
    assert(pulse(Wind,5.6)&&sim.velocity.x<0);
    std::puts("PASS rider contexts, native guards, motion and release");
}
