// Standalone native simulation: cl /std:c++17 /EHsc /Ithird_party/menu-sdk tests/next_chase.cpp
#include "../third_party/menu-sdk/types.h"
#include "../src/engine.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <functional>
#include <cstdio>
#include <limits>

namespace {
constexpr Ped playerPed{1,1}, original{2,1};
constexpr Vehicle vehicleRef{3,1}, secondCar{4,1};
Vehicle currentCar=vehicleRef;
constexpr uint64_t key=0x100000abcULL;
constexpr uint64_t panelKey=0x100000defULL;
constexpr uint64_t boatKey=0x100000fedULL;
struct Fake {
    bool alive=true, owned=false, hidden=false, immune=false, ragdoll=true, events=true, air=false;
    bool object=false, frozen=false, gravity=true, collision=false, unbreakable=false, fragProtected=false;
    bool damageable=true;
    bool water=false;
    float altitude=0;
    Entity ignored{};
    Vector3 rotation{};
    uint64_t model=key;
    int tasks=0, pushes=0;
    Entity target{};
    Vector3 pos{}, velocity{0,7,0};
    engine::Vec3 force{};
};
Fake state[80];
Fake& get(Entity e) { assert(e.a && e.a<80 && e.b==1); return state[e.a]; }
int next=5, loads=0, releases=0, deaths=0, teleports=0, removals=0, refused=0;
double clockTime=1.;
bool touching=false, inCar=false, loadOK=true, createOK=true, groundOK=true, refuseDelete=false;
bool leaving=false;
bool validDimensions=true, registerPanel=true, panelTouch=false;
std::function<void()> job, duringLoad, duringCreate;
engine::world::Probe result=engine::world::Probe::Clear;
engine::Handle obstruction{};
void work() { assert(job); auto f=std::move(job); job={}; f(); }
}
namespace jobs {
bool busy() { return bool(job); }
bool post(const char*,std::function<void()> f) { assert(!job); job=std::move(f); return true; }
}
namespace {
std::string session="creation-pid", tag, panelTag, capability;
std::string& variable(const char* name) {
    if (!std::strcmp(name,"MANGOMENU_NEXTBOT_PEDS")) return tag;
    if (!std::strcmp(name,"MANGOMENU_NEXTBOT_PANELS")) return panelTag;
    assert(!std::strcmp(name,"MANGO_NEXTBOT_OBJECT"));
    return capability;
}
bool markerWorks=true;
int SetEnvironmentVariableA(const char* name,const char* value) {
    if(!markerWorks)return FALSE;
    variable(name)=value?value:"";
    return TRUE;
}
unsigned GetEnvironmentVariableA(const char* name,char* data,unsigned n) {
    const auto& text=variable(name);
    assert(text.size()<n);
    std::memcpy(data,text.c_str(),text.size()+1);
    return unsigned(text.size());
}
}
namespace util {
const std::string& gameSessionId() { return session; }
double now() { return clockTime; }
uint64_t modelKey(const char* name) {
    return !std::strcmp(name,"prop_am_wall_board_cork_01a")?panelKey:key;
}
}
namespace game {
bool nativeOk(uint64_t) { return true; }
bool exists(Entity p) { return p.valid() && get(p).alive; }
bool isPed(Entity p) { return exists(p) && p!=vehicleRef && p!=secondCar && !get(p).object; }
bool modelIsPed(uint64_t k) { return k==key; }
bool modelIsBoat(uint64_t k) { return k==boatKey; }
uint64_t modelOf(Entity p) { return get(p).model; }
bool spawnedByKerosene(Entity p) { return get(p).owned; }
Ped me() { return playerPed; }
Ped basePed() { return original; }
Vehicle vehicle() { return inCar?currentCar:Vehicle{}; }
Vector3 coords(Entity p) { return get(p).pos; }
float heading(Entity e) { return get(e).rotation.z; }
Vector3 offset(Entity e,float x,float y,float z) {
    const auto& f=get(e);
    assert(f.object && std::abs(f.rotation.y-1.570796327f)<.001f);
    const float c=std::cos(f.rotation.z),s=std::sin(f.rotation.z);
    return {f.pos.x+z*c-y*s,f.pos.y+z*s+y*c,f.pos.z-x};
}
float dist(Vector3 a,Vector3 b) { return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z); }
bool groundZ(Vector3,float* z) { *z=-.9f; return groundOK; }
bool loadModel(uint64_t k,int) { assert(k==key || k==panelKey); ++loads; if(duringLoad)duringLoad(); return loadOK; }
void releaseModel(uint64_t k) { assert(k==key || k==panelKey); ++releases; }
bool createObject(uint64_t k,Vector3 pos,Object* out) {
    assert(k==panelKey);
    *out={uint64_t(next++),1};
    auto& f=get(*out);
    f.owned=registerPanel;
    f.object=true;
    f.model=k;
    f.pos=pos;
    return true;
}
bool createHelperPed(uint64_t k,Vector3 pos,float,Ped* out) {
    if(!createOK)return false;
    assert(k==key);
    *out={uint64_t(next++),1};
    get(*out).owned=true;
    get(*out).pos=pos;
    if(duringCreate)duringCreate();
    return true;
}
bool deleteEntity(Entity& p) {
    assert(p!=playerPed && p!=original && get(p).owned && get(p).model==(get(p).object?panelKey:key));
    if(refuseDelete)return false;
    get(p).alive=false;
    ++removals;
    p={};
    return true;
}
void teleport(Entity e,Vector3 at) { ++teleports; get(e).pos=at; }
}
namespace bodyguards { bool isBodyguard(Ped) { return false; } }
namespace ENTITY {
bool DOES_ENTITY_BELONG_TO_THIS_SCRIPT(Entity p) { return get(p).owned; }
bool IS_ENTITY_VISIBLE(Entity p) { return !get(p).hidden; }
bool GET_ENTITY_CAN_BE_DAMAGED(Entity p) { return !get(p).immune; }
bool IS_ENTITY_DEAD(Entity p) { return !get(p).alive; }
bool IS_ENTITY_TOUCHING_ENTITY(Entity e,Entity other) {
    assert(e==currentCar || get(other).object);
    return touching || (panelTouch && get(other).object);
}
bool IS_ENTITY_IN_AIR(Entity p) { return get(p).air; }
bool IS_ENTITY_IN_WATER(Entity p) { return get(p).water; }
void SET_ENTITY_HEADING(Entity e,float heading) {
    assert(get(e).owned && std::isfinite(heading));
    get(e).rotation.z=heading;
}
bool IS_ENTITY_A_VEHICLE(Entity p) { return p==vehicleRef || p==secondCar; }
bool IS_ENTITY_AN_OBJECT(Entity p) { return get(p).object; }
void FREEZE_ENTITY_POSITION(Entity e,int on) { get(e).frozen=on; }
void SET_ENTITY_HAS_GRAVITY(Entity e,int on) { get(e).gravity=on; }
void SET_ENTITY_CAN_BE_DAMAGED(Entity e,int on) { get(e).damageable=on; }
void SET_ENTITY_COLLISION(Entity e,int on,int,int) { get(e).collision=on; }
void SET_ENTITY_NO_COLLISION_ENTITY(Entity e,Entity other,int frame) { assert(frame); get(e).ignored=other; }
void SET_ENTITY_ROTATION(Entity e,Vector3 v,int order,int) { assert(order==2); get(e).rotation=v; }
void SET_ENTITY_COORDS_NO_OFFSET(Entity e,Vector3 v,int,int,int,float) {
    assert(get(e).owned && std::isfinite(v.x+v.y+v.z));
    get(e).pos=v;
}
void SET_ENTITY_VISIBLE(Entity p,int on) { get(p).hidden=!on; }
void SET_ENTITY_AS_NO_LONGER_NEEDED(Any p) {
    const auto& f=get(*reinterpret_cast<Entity*>(p));
    assert(!f.hidden && !f.immune && f.events && f.ragdoll);
    assert(!f.frozen && f.gravity && !f.unbreakable && !f.fragProtected && f.damageable);
    ++refused;
}
}
namespace PHYSICS {
void SET_DISABLE_BREAKING(Entity e,int on) { get(e).unbreakable=on; }
void SET_DISABLE_FRAG_DAMAGE(Entity e,int on) { get(e).fragProtected=on; }
}
namespace TASK {
void CLEAR_PED_TASKS(Ped,int,int) {}
bool IS_PED_SPRINTING(Ped) { return true; }
bool IS_PED_RUNNING(Ped) { return false; }
}
namespace PATHFIND {
bool GET_SAFE_COORD_FOR_PED(Vector3,int,Any,int) { return false; }
}
namespace AITRANSPORT {
bool IS_PED_EXITING_TRANSPORT(Ped, Vehicle) { return leaving; }
}
namespace PED {
bool IS_PED_A_PLAYER(Ped p) { return p==playerPed; }
bool IS_PED_ON_FOOT(Ped) { return true; }
bool IS_PED_IN_ANY_VEHICLE(Ped,int,int,int) { return inCar; }
bool IS_PED_JUMPING(Ped) { return false; }
bool IS_PED_FALLING(Ped) { return false; }
bool IS_PED_CLIMBING(Ped) { return false; }
bool IS_PED_VAULTING(Ped) { return false; }
bool IS_PED_RAGDOLL(Ped) { return false; }
bool IS_PED_SWIMMING(Ped) { return false; }
void SET_PED_KEEP_TASK(Ped,int) {}
void SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(Ped p,int on) { get(p).events=!on; }
}
namespace SHAPETEST {
Vector3 start{},finish{};
int flags=0,probes=0;
int START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(Vector3 a,Vector3 b,int mask,Entity,int) {
    assert(std::isfinite(a.x+a.y+a.z+b.x+b.y+b.z));
    start=a; finish=b; flags=mask;
    return ++probes;
}
}
namespace vh {
template<class T> T invoke(uint64_t id,int h,uint64_t* hit,uint64_t* end,uint64_t* normal,uint64_t* ent,int finalFlag) {
    assert(id==0xAEF704E212175383ull && h==SHAPETEST::probes && !finalFlag);
    for (auto ptr:{hit,end,normal,ent}) assert(reinterpret_cast<uintptr_t>(ptr)%16==0);
    using engine::world::Probe;
    auto at=SHAPETEST::finish;
    const bool down=SHAPETEST::flags==1;
    if (down) assert(SHAPETEST::start.z>at.z);
    const auto answer=down?(groundOK?Probe::Hit:Probe::Unknown):result;
    if (answer==Probe::Unknown) return 1;
    hit[0]=answer==Probe::Hit;
    if (down) at.z=-.9f;
    const Vector3 up{0,0,1};
    std::memcpy(end,&at,sizeof at);
    std::memcpy(normal,&up,sizeof up);
    ent[0]=down?0:obstruction.a;
    ent[1]=down?0:obstruction.b;
    return 2;
}
template<class T> T invoke(uint64_t id,Ped p,int) { assert(id==0x95BE623A0D24F67Eull); return get(p).velocity; }
template<class T> T invoke(uint64_t id,uint64_t model,Any lo,Any hi) {
    assert(id==0x2FAB58182347222Aull && model==panelKey);
    auto mn=reinterpret_cast<float*>(lo),mx=reinterpret_cast<float*>(hi);
    mn[0]=-.95f; mn[1]=-.04f; mn[2]=0;
    mx[0]=.95f; mx[1]=validDimensions?.04f:1.f; mx[2]=1.5f;
}
}
engine::Vec3 toVec3(Vector3 v) { return {v.x,v.y,v.z}; }
engine::Handle toHandle(Entity p) { return {p.a,p.b}; }
Fake& fake(engine::Handle h) { return get({h.a,h.b}); }
namespace engine::screen {
float cameraYaw(){return 1.570796327f;}
Vec3 cameraPosition(){return {0,0,1.5f};}
}
namespace engine::world {
Probe probe(Vec3,Vec3,Handle,Vec3*,Handle* hit) { if(hit)*hit=obstruction; return result; }
}
namespace engine::entity {
void keep(Handle p) { assert(fake(p).owned); }
void setInvincible(Handle p,bool on) { fake(p).immune=on; }
void push(Handle p,Vec3 f) {
    assert(std::isfinite(f.x+f.y+f.z));
    fake(p).force=f;
    ++fake(p).pushes;
}
void setHealthBy(Handle p,int hp,Handle src) { assert(p==toHandle(playerPed) && !hp && fake(src).owned); ++deaths; }
}
namespace engine::ped {
float heightAboveGround(Handle h) { return fake(h).altitude; }
bool inWater(Handle h) { return fake(h).water; }
void ignoreEvents(Handle p) { fake(p).events=false; }
void setRagdoll(Handle p,bool on) { fake(p).ragdoll=on; }
void follow(Handle p,Handle target,Vec3,float pace) {
    assert(pace==3.f);
    fake(p).target={target.a,target.b};
    ++fake(p).tasks;
}
}

#define MANGO_NEXT_CHASE_TEST
#include "../src/mango_next_chase.cpp"
namespace ch=nextbots::chase;
void step(double delta,int count=1,bool lethal=true,float speed=13.f) { ch::tick(clockTime+=delta,count,speed,lethal); }

void checkTargetChanges() {
    step(.1); work();
    const auto p=ch::bot(0);
    auto& runner=get(p);
    const int before=ch::impacts(),warps=teleports;
    step(.05);
    assert(runner.target==playerPed);
    // Every change occurs before the regular follow task would be due.
    inCar=true;
    step(.05);
    assert(runner.target==vehicleRef);
    currentCar=secondCar;
    step(.05);
    assert(runner.target==secondCar);
    get(secondCar).alive=false;
    step(.05);
    assert(runner.target==playerPed);
    get(secondCar).alive=true;
    step(.05);
    assert(runner.target==secondCar);
    inCar=false;
    currentCar=vehicleRef;
    step(.05);
    assert(runner.target==playerPed && ch::bot(0)==p);
    assert(!job && ch::impacts()==before && teleports==warps);
    ch::clear();
}

float firstPush(float speed) {
    step(.1,1,false,speed); work();
    auto& runner=get(ch::bot(0));
    runner.velocity={-4,3,0};
    step(.05,1,false,speed);
    const auto f=runner.force;
    assert(runner.pushes==1 && f.z==0 && f.x<0 && f.y>0);
    assert(std::abs(3*f.x+4*f.y)<.001f);
    ch::clear();
    return std::hypot(f.x,f.y);
}

void checkSpeed() {
    const float slow=firstPush(9), normal=firstPush(13), fast=firstPush(22);
    assert(slow<normal && normal<fast);
    assert(firstPush(std::numeric_limits<float>::quiet_NaN())==normal);
    assert(firstPush(90)==firstPush(30));
}

void drive(float speed,int frames) {
    auto& car=get(currentCar);
    car.velocity={speed,0,0};
    for (int i=0;i<frames;++i) {
        car.pos.x+=speed*.05f;
        get(playerPed).pos=car.pos;
        step(.05,1,false);
    }
}

void checkDriving() {
    using engine::world::Probe;
    inCar=true;
    auto& car=get(vehicleRef);
    const int before=ch::impacts(), warps=teleports;
    for (float speed:{24.f,45.f}) {
        result=Probe::Clear;
        get(playerPed).pos=car.pos={};
        car.velocity={};
        step(.05); work();
        const auto p=ch::bot(0);
        auto& runner=get(p);
        runner.pos={-32,0,0};
        runner.velocity={7,0,0};
        drive(speed,20);
        const float peak=ch::pack[0].pace;
        assert(ch::trail.speed>speed-1 && peak>speed);
        assert(runner.pos.x>-32 && std::abs(runner.pos.y)<.001f && ch::bot(0)==p);
        drive(0,1);
        assert(ch::pack[0].pace>13);
        drive(0,6);
        assert(ch::pack[0].pace<peak);
        inCar=false;
        step(.05,1,false);
        assert(runner.target==playerPed && ch::pack[0].pace==13.f);
        ch::clear();
        inCar=true;
    }
    for (const auto blocked:{Probe::Unknown,Probe::Hit}) {
        get(playerPed).pos=car.pos={};
        car.velocity={};
        step(.05); work();
        auto& runner=get(ch::bot(0));
        runner.velocity={7,0,0};
        const auto start=runner.pos;
        result=blocked;
        obstruction={};
        drive(30,20);
        assert(game::dist(runner.pos,start)<.001f && runner.target==vehicleRef);
        ch::clear();
    }
    assert(ch::impacts()==before && teleports==warps);
    result=Probe::Clear;
    get(playerPed).pos=car.pos={};
    car.velocity={};
    capability="1";
    step(.05); work();
    get(ch::bot(0)).pos={0,6,0};
    step(.1,1,false);
    assert(ch::impacts()==before);
    panelTouch=true;
    leaving=true;
    step(.1,1,false);
    assert(ch::impacts()==before);
    leaving=false;
    const int parkedPushes=car.pushes;
    step(.1,1,false);
    assert(ch::impacts()==before+1 && car.pushes==parkedPushes);
    panelTouch=false;
    ch::clear();
    capability.clear();
    inCar=false;
}

void checkStalledPursuit() {
    using engine::world::Probe;
    get(playerPed).pos={};
    inCar=false;
    int before=teleports;
    step(.05); work();
    auto& runner=get(ch::bot(0));
    result=Probe::Hit;
    obstruction={};
    // Oscillation beside a fence looks like movement to a displacement
    // watchdog. The runner must recover even if it never stands still.
    for(int i=0;i<70;++i){
        runner.pos={26,(i%2)?2.f:-2.f,0};
        step(.1,1,false);
    }
    assert(teleports==before+1);
    ch::clear();
    step(.05); work();
    auto& second=get(ch::bot(0));
    second.pos={26,0,0};
    for(int i=0;i<17;++i) step(.1,1,false);
    assert(second.pos.x==26);
    result=Probe::Clear;
    for(int i=0;i<6;++i) step(.1,1,false);
    assert(second.pos.x<23 && teleports==before+1);
    ch::clear();
}

void checkRoute() {
    // Missing passenger-seat velocity: estimate motion from position samples.
    ch::Trail road;
    auto& car=get(vehicleRef);
    car.velocity={};
    for (int i=0;i<=20;++i) road.record(vehicleRef,{i*3.f,0,0},1.+i*.1);
    for (int i=1;i<=20;++i) road.record(vehicleRef,{60,i*3.f,0},3.+i*.1);
    assert(std::abs(road.speed-30)<.01f);
    const Vector3 center{60,60,0};
    auto turn=road.aim({18,0,0},center,40);
    assert(turn.x>18 && turn.y==0);
    Vector3 reset{};
    assert(road.recover(center,reset,0) && reset.x==60 && reset.y<60);
    groundOK=false;
    assert(!road.recover(center,reset,0));
    groundOK=true;
    // A large discontinuity must not contaminate the next speed sample.
    road.record(vehicleRef,{1000,0,0},5.1);
    assert(road.count==1 && road.speed==0);

    car.air=true;
    car.altitude=15;
    road.record(vehicleRef,center,5.2);
    road.record(vehicleRef,center,5.5);
    assert(!road.flying);
    road.record(vehicleRef,center,5.8);
    assert(road.flying);
    car.water=true;
    road.record(vehicleRef,center,5.9);
    assert(!road.flying && road.water);
    car.air=car.water=false;
    car.altitude=0;
    get(secondCar).model=boatKey;
    road.record(secondCar,center,6.);
    assert(road.water && road.count==1);
    get(secondCar).model=key;
}

void checkPanels() {
    capability="0";
    assert(!ch::objectMode());
    capability="1";
    assert(ch::objectMode());
    result=engine::world::Probe::Clear;
    for (int round=0; round<3; ++round) {
        step(.1,2,false); work();
        assert(ch::size()==2 && loads==releases && ch::objectMode());
        assert(!tag.empty() && !panelTag.empty() && tag!=panelTag);
        assert(!ch::prop(-1).valid() && !ch::prop(2).valid());
        const auto p=ch::bot(0),e=ch::prop(0),other=ch::prop(1);
        auto& guide=get(p);
        auto& wall=get(e);
        assert(guide.hidden && wall.object && wall.owned && !wall.hidden && wall.immune);
        assert(wall.frozen && !wall.gravity && wall.collision && !wall.damageable);
        assert(wall.unbreakable && wall.fragProtected && wall.ignored==p && guide.ignored==e);
        assert(game::dist(game::offset(e,.95f,0,.75f),{guide.pos.x,guide.pos.y,guide.pos.z-.9f})<.001f);
        Vector3 tl{},tr{},bl{};
        assert(ch::face(0,game::offset(e,0,2,0),tl,tr,bl));
        assert(tl.x>tr.x && std::abs(tl.z-tr.z)<.001f && std::abs(tl.z-bl.z-1.85f)<.001f);
        assert(ch::face(0,game::offset(e,0,-2,0),tl,tr,bl) && tl.x<tr.x);
        guide.pos={3,4,2};
        guide.rotation.z=1.570796327f;
        step(.1,1,false);
        assert(ch::size()==1 && !get(other).alive && ch::prop(0)==e);
        assert(game::dist(game::offset(e,.95f,0,.75f),{3,4,1.1f})<.001f);
        const int before=ch::impacts(),fatal=deaths;
        guide.pos={0,1,0};
        touching=true;
        step(.1,1,false);
        touching=false;
        assert(ch::impacts()==before+1 && deaths==fatal);
        ch::clear(); ch::clear();
        assert(!guide.alive && !wall.alive && !ch::size() && tag.empty() && panelTag.empty());
    }

    validDimensions=false;
    step(.1); work();
    assert(!ch::size() && loads==releases);
    validDimensions=true;
    ch::clear();
    registerPanel=false;
    const int first=next;
    step(.1); work();
    assert(!ch::size() && !state[first].alive && state[first+1].alive && !state[first+1].frozen);
    registerPanel=true;
    ch::clear();

    step(.1); work();
    const auto lost=ch::prop(0), guide=ch::bot(0);
    get(lost).owned=false;
    step(.1);
    assert(!ch::size() && get(lost).alive && !get(guide).alive);
    ch::clear();
    step(.1); work();
    const int before=refused;
    refuseDelete=true;
    ch::clear();
    refuseDelete=false;
    assert(refused==before+2 && tag.empty() && panelTag.empty());

    step(.1,3); work();
    const auto good=ch::prop(0),released=ch::prop(1),changed=ch::prop(2),ped=ch::bot(0);
    get(released).owned=false;
    get(changed).model=12;
    ch::live=0; ch::owner={}; ch::material=false;
    capability.clear();
    ch::recoverAfterReload();
    assert(!get(good).alive && !get(ped).alive && get(released).alive && get(changed).alive);
    assert(tag.empty() && panelTag.empty() && !ch::objectMode() && loads==releases);
}

int main() {
    assert(!ch::objectMode());
    step(0,9); work();
    assert(!ch::prop(0).valid() && panelTag.empty());
    assert(ch::size()==5 && !ch::bot(-1).valid() && !ch::bot(5).valid());
    assert(get(ch::bot(0)).pos.x < -17.9f);
    assert(loads==1 && releases==1);
    step(.1,2);
    assert(ch::size()==2 && removals==3);
    const auto a=ch::bot(0), b=ch::bot(1);
    auto& runner=get(a);
    assert(runner.hidden && runner.immune && !runner.events && !runner.ragdoll);
    assert(runner.target==playerPed && runner.tasks==1 && runner.pushes==1);
    runner.air=true;
    step(.1,2);
    assert(runner.pushes==1);
    runner.air=false;
    runner.velocity={};
    step(.1,2);
    assert(runner.pushes==1);
    step(5.1,2);
    assert(teleports==2 && !job && loads==1);
    runner.pos={0,1,0};
    result=engine::world::Probe::Unknown;
    step(.1,2);
    result=engine::world::Probe::Hit;
    obstruction={};
    step(.1,2);
    assert(!ch::impacts() && !deaths && !get(playerPed).pushes);
    get(b).pos=runner.pos;
    obstruction=toHandle(playerPed);
    step(.1,2,false);
    assert(ch::impacts()==1 && !deaths && get(playerPed).pushes==1);
    step(.1,2);
    assert(ch::impacts()==1 && !deaths);
    inCar=true;
    obstruction=toHandle(vehicleRef);
    runner.pos={2.5f,0,0};
    step(1.2);
    assert(ch::impacts()==2 && deaths==1 && get(vehicleRef).pushes==1 && get(playerPed).pushes==1);
    step(.1);
    assert(runner.target==vehicleRef);
    runner.pos={5,0,0};
    step(1.2);
    assert(ch::impacts()==2);
    touching=true;
    step(.1,1,false);
    assert(ch::impacts()==3 && deaths==1 && get(vehicleRef).pushes==2);
    touching=false;
    runner.model=key+1; // replaced reference must never be deleted
    step(.1);
    assert(ch::size()==0 && runner.alive && !job);
    ch::clear();
    assert(ch::impacts()==3);

    inCar=false;
    step(.1); ch::clear(); step(.1); work();
    assert(ch::size()==0 && loads==1);
    duringLoad=ch::clear;
    step(.1); work(); duringLoad={};
    assert(!ch::size() && loads==releases);
    duringCreate=ch::clear;
    const int before=removals;
    step(.1,3); work(); duringCreate={};
    assert(!ch::size() && removals==before+1 && loads==releases);
    loadOK=false;
    step(.1); work(); loadOK=true;
    step(2.);
    assert(!job && loads==releases);
    createOK=false;
    step(3.1); work(); createOK=true;
    step(1.);
    assert(!job && !ch::size());
    groundOK=false;
    step(4.1); work(); groundOK=true;
    assert(!ch::size() && loads==releases);
    step(5.1); work();
    assert(ch::size()==1);
    refuseDelete=true;
    ch::clear(); ch::clear();
    assert(refused==1 && !job && !ch::size() && loads==releases);
    refuseDelete=false;
    markerWorks=false;
    step(.1); work();
    assert(!ch::size() && tag.empty());
    markerWorks=true;
    ch::clear();
    step(.1,5); work();
    assert(!tag.empty());
    const auto recorded=tag;
    const auto clean=ch::bot(0), released=ch::bot(1), seen=ch::bot(2), mortal=ch::bot(3), changed=ch::bot(4);
    // Simulate fresh DLL state while the original world and process survive.
    ch::live=0;
    ch::owner={};
    session="other-process";
    ch::recoverAfterReload();
    assert(get(clean).alive && tag.empty());
    session="creation-pid";
    tag=recorded;
    tag.back()='!';
    ch::recoverAfterReload();
    assert(get(clean).alive && tag.empty());
    tag=recorded;
    get(released).owned=false;
    get(seen).hidden=false;
    get(mortal).immune=false;
    get(changed).model=12;
    ch::recoverAfterReload();
    assert(!get(clean).alive && get(released).alive && get(seen).alive && get(mortal).alive && get(changed).alive);
    assert(tag.empty());
    checkPanels();
    checkTargetChanges();
    checkSpeed();
    checkDriving();
    checkStalledPursuit();
    checkRoute();
    std::puts("Nextbot chase simulation passed (panels, vehicle pursuit, speed, route recovery)");
}
