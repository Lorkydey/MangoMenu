// Standalone deterministic street simulation. No script host or game required.
#include "../third_party/menu-sdk/types.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

namespace {
constexpr Entity samplePlayer{1},car{2},sampleDriver{3},ped{4};
struct Node {
    bool valid=true,dead=false,wet=false,frozen=false,spawned=false,inAir=false;
    bool reserved=false,eligible=true,street=true,attached=false,seated=false;
    Vector3 pos{12,0,0},speed{3,5,0},spin{},kick{},forward{0,1,0};
    int writes=0;
};
Node scene[64];
std::vector<Entity> cars,peds;
uint64_t disabled=0;
Node& at(Entity e){assert(e.a<64);return scene[e.a];}
void reset(){
    for(auto& n:scene)n=Node{};
    cars={car};peds={ped};disabled=0;
    at(samplePlayer).pos={};
}
bool near(float a,float b){return std::abs(a-b)<.001f;}
}
namespace vh {
template<class T>T invoke(uint64_t id,Entity e,int arg){
    assert(id==0x95BE623A0D24F67Eull && !arg);
    return at(e).speed;
}
}
namespace game {
bool nativeOk(uint64_t hash){return hash!=disabled;}
Entity me(){return samplePlayer;}
bool exists(Entity e){return e.valid()&&at(e).valid;}
bool spawnedByKerosene(Entity e){return at(e).spawned;}
bool streetEntity(Entity e){return at(e).street;}
Vector3 coords(Entity e){return at(e).pos;}
std::vector<Entity> nearbyVehicles(float r,int n){assert(r<=80 && n<=24);return cars;}
std::vector<Entity> nearbyPeds(float r,int n){assert(r<=45 && n<=20);return peds;}
}
namespace ENTITY {
bool IS_ENTITY_A_VEHICLE(Entity e){return e==car||e.a>=5;}
bool IS_ENTITY_ATTACHED(Entity e){return at(e).attached;}
bool IS_ENTITY_IN_AIR(Entity e){return at(e).inAir;}
bool _IS_ENTITY_FROZEN(Entity e){return at(e).frozen;}
bool IS_ENTITY_IN_WATER(Entity e){return at(e).wet;}
bool IS_ENTITY_DEAD(Entity e){return at(e).dead;}
Vector3 GET_ENTITY_FORWARD_VECTOR(Entity e){return at(e).forward;}
void SET_ENTITY_VELOCITY(Entity e,Vector3 v){++at(e).writes;at(e).speed=v;}
void SET_ENTITY_ANGULAR_VELOCITY(Entity e,Vector3 v){++at(e).writes;at(e).spin=v;}
void APPLY_FORCE_TO_ENTITY(Entity e,int type,Vector3 v,Vector3,int,int,int,int,int,int){
    assert(type==1);
    ++at(e).writes;
    at(e).kick=v;
}
}
namespace VEHICLE {
Entity GET_PED_IN_VEHICLE_SEAT(Entity,int seat){assert(seat==-1);return sampleDriver;}
}
namespace PED {
bool IS_PED_IN_ANY_VEHICLE(Entity e,int,int,int){return at(e).seated;}
}
namespace castmode {
bool trafficTarget(Entity e){return at(e).reserved;}
}
// The shared streettraffic seat, passenger and population gates are covered
// by playground.inc. Simulate both outcomes at the boundary here.
namespace streettraffic {
std::vector<Entity> nearby(float r,int n){return game::nearbyVehicles(r,n);}
bool civilian(Ped e){return e==ped&&at(e).eligible;}
bool driver(Vehicle v,Ped p){return p==::sampleDriver && at(v).eligible;}
}

#define MANGO_CHAOS_STREET_TEST
#include "../src/mango_chaos_street.h"
int main(){
    using namespace chaosstreet;
    constexpr int n=int(std::size(names));
    static_assert(n==10);
    const auto nan=std::numeric_limits<float>::quiet_NaN();
    for(int id=0;id<n;++id){
        reset();
        auto target=id<7?car:ped;
        auto& e=at(target);
        assert(eligible(id) && e.writes==0);
        assert(!pulse(id,nan) && !pulse(id,-.1) && e.writes==0);
        assert(pulse(id,0.) && e.writes>0);
        assert(at(samplePlayer).writes==0 && !at(id<7?ped:car).writes);
        switch(id){
            case 0:assert(near(e.speed.z,11.4f)&&!pulse(id,1.)&&pulse(id,2.81));break;
            case 1:assert(e.speed.x>0&&near(e.speed.y,16));break;
            case 2:assert(e.speed.z>4&&e.speed.z<14);break;
            case 3:assert(near(std::abs(e.spin.z),6.4f)&&e.speed.z>0);break;
            case 4:assert(near(std::hypot(e.speed.x,e.speed.y),24)&&e.speed.x>=0);break;
            case 5:assert(near(e.speed.x,0)&&near(e.speed.y,-17));break;
            case 6:{auto before=e.speed.x;assert(near(std::abs(before),15)&&pulse(id,1.8)&&near(e.speed.x,-before));break;}
            case 7:assert(e.kick.x>0&&near(e.kick.y,0)&&e.kick.z>0);break;
            case 8:assert(e.kick.y<0&&e.kick.z>0);break;
            case 9:assert(e.kick.z>5&&e.kick.z<11);break;
        }
        // Every pulse must revalidate targets, including in the middle of a round.
        int writes=e.writes;
        auto reject=[&](bool& flag){
            flag=!flag;assert(!eligible(id)&&!pulse(id,0.)&&e.writes==writes);flag=!flag;
        };
        reject(at(samplePlayer).dead);reject(e.valid);reject(e.eligible);
        reject(e.wet);reject(e.frozen);reject(e.spawned);
        if(id>=7){reject(e.attached);reject(e.seated);reject(e.street);}
        else reject(e.reserved);
        e.pos={nan,0,0};assert(!eligible(id));
        e.pos={1,0,0};assert(!eligible(id));
        e.pos={12,0,42};assert(!eligible(id));
        e.pos={12,0,0};disabled=id<7?detail::writeSpeed:detail::force;
        assert(!pulse(id,0)&&e.writes==writes);
        reset();
        for(int i=1;i<=107;++i){
            pulse(id,.28*i);
            assert(detail::sane(e.kick)&&detail::sane(e.speed)&&detail::sane(e.spin));
        }
    }
    reset();
    assert(!eligible(-1)&&!eligible(n)&&!pulse(n,0.));
    disabled=detail::angular;
    assert(pulse(3,0.)&&near(at(car).spin.z,0)&&near(std::hypot(at(car).speed.x,at(car).speed.y),10));
    at(car).speed.z=nan;assert(!pulse(5,0.));
    reset();
    cars={samplePlayer};peds={samplePlayer};
    assert(!eligible(0)&&!eligible(7)&&!pulse(0,0.)&&!pulse(7,0.)&&at(samplePlayer).writes==0);
    for(unsigned i=5;i<29;++i)cars.push_back(Entity{i});
    assert(pulse(5,.01));
    int touched=0;
    for(auto& e:scene)touched+=e.writes!=0;
    assert(touched==10);
    std::puts("PASS 10 Chaos Roulette street effects, bounded pulses, target guards and fallback");
}
