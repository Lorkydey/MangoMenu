// Standalone native simulation: g++ -std=c++17 tests/phys_body.cpp -o phys_body
#include "../third_party/menu-sdk/types.h"
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
constexpr Entity self{1,1}, original{2,1}, prop{3,1}, npc{4,1}, testCar{5,1};
constexpr Vector3 eye{}, aimRay{0.f,1.f,0.f}, grabPoint{0.f,10.f,0.f};
enum Kind { object, person, vehicle };
struct Fake {
    uint64_t model=0x100000042ull;
    Kind kind=object;
    Vector3 pos=grabPoint, angle{}, vel{};
    bool gravity=true, frozen=false, attached=false, solid=true, fixed=false, spawned=false;
    bool player=false, bodyguard=false, persistent=false, ragdoll=false;
    unsigned pop=4;
    int changes=0, kicks=0;
    Entity seated{}, driver{}, passenger{};
};
Fake world[80];
Fake& get(Entity e) { assert(e.a && e.a<80 && e.b==1); return world[e.a]; }
void reset() {
    for (auto& f:world) f=Fake{};
    get(self).pos=eye;
    get(self).kind=get(original).kind=get(npc).kind=person;
    get(testCar).kind=vehicle;
}
bool near(float a, float b, float eps=.001f) { return std::fabs(a-b)<eps; }
}
namespace game {
bool nativeOk(uint64_t) { return true; }
bool exists(Entity e) { return e.a && e.a<80 && e.b==1 && get(e).model; }
bool isPed(Entity e) { return exists(e) && get(e).kind==person; }
uint64_t modelOf(Entity e) { return get(e).model; }
bool spawnedByKerosene(Entity e) { return get(e).spawned; }
bool streetEntity(Entity e) { return spawnedByKerosene(e) || (get(e).pop>=1 && get(e).pop<=5); }
Ped me() { return self; }
Ped basePed() { return original; }
Vehicle vehicle() { return get(self).seated; }
Vector3 coords(Entity e) { return get(e).pos; }
}
namespace ENTITY {
bool IS_ENTITY_A_VEHICLE(Entity e) { return get(e).kind==vehicle; }
bool IS_ENTITY_A_PED(Entity e) { return game::isPed(e); }
bool IS_ENTITY_AN_OBJECT(Entity e) { return get(e).kind==object; }
bool IS_ENTITY_ATTACHED(Entity e) { return get(e).attached; }
bool DOES_ENTITY_HAVE_PHYSICS(Entity e) { return get(e).solid; }
bool IS_ENTITY_STATIC(Entity e) { return get(e).fixed; }
unsigned GET_ENTITY_POPULATION_TYPE(Entity e) { return get(e).pop; }
bool _IS_ENTITY_FROZEN(Entity e) { return get(e).frozen; }
Vector3 GET_ENTITY_ROTATION(Entity e,int order) { assert(order==2); return get(e).angle; }
float GET_ENTITY_HEADING(Entity e) { return get(e).angle.z; }
void SET_ENTITY_ROTATION(Entity e,Vector3 r,int order,int) { assert(order==2); get(e).angle=r; }
Vector3 GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(Entity,Vector3);
Vector3 GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(Entity,Vector3);
void SET_ENTITY_ANGULAR_VELOCITY(Entity e,Vector3) { ++get(e).changes; }
void SET_ENTITY_DYNAMIC(Entity e,int on) { assert(on); ++get(e).changes; }
void SET_ENTITY_HAS_GRAVITY(Entity e,int on) { ++get(e).changes; get(e).gravity=on!=0; }
void SET_ENTITY_NO_COLLISION_ENTITY(Entity,Entity p,int frame) { assert(p==self && frame==TRUE); }
void SET_ENTITY_VELOCITY(Entity e,Vector3 v) { ++get(e).changes; get(e).vel=v; }
void FREEZE_ENTITY_POSITION(Entity e,int frozen) { ++get(e).changes; get(e).frozen=frozen!=0; }
void APPLY_FORCE_TO_ENTITY(Entity e,int,Vector3,Vector3,int,int,int,int,int,int) { ++get(e).kicks; }
}
namespace PED {
bool IS_PED_A_PLAYER(Entity e) { return get(e).player; }
bool IS_PED_IN_ANY_VEHICLE(Entity e,int,int,int) { return get(e).seated.valid(); }
Entity GET_VEHICLE_PED_IS_USING(Entity e,int) { return get(e).seated; }
bool IS_PED_RAGDOLL(Entity e) { return get(e).ragdoll; }
}
namespace PERSCHAR {
Entity _GET_PERSCHAR_INDEX_FROM_PED_INDEX(Entity e) { return get(e).persistent?e:Entity{}; }
unsigned VI_GET_PERSCHAR_CHARACTER_HASH(Entity e) { return get(e).persistent?1:0; }
}
namespace VEHICLE {
void SET_VEHICLE_GRAVITY(Entity e,int on) { assert(get(e).kind==vehicle && on);get(e).gravity=true; }
Entity GET_PED_IN_VEHICLE_SEAT(Entity e,int seat) { return seat<0?get(e).driver:get(e).passenger; }
int GET_VEHICLE_NUMBER_OF_PASSENGERS(Entity e) { return get(e).passenger.valid()?1:0; }
int GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(Entity) { return 1; }
}
namespace PHYSICS { void ACTIVATE_PHYSICS(Entity e) { assert(!get(e).frozen); } }
namespace bodyguards { bool isBodyguard(Entity e) { return get(e).bodyguard; } }

#define MANGO_PHYS_BODY_TEST
#include "../src/mango_phys_body.h"

namespace ENTITY {
// Grab starts axis-aligned. Test the resulting off-centre rotation against
// the independent planar transform below, not the implementation's basis.
Vector3 GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(Entity e,Vector3 at) {
    const auto& f=get(e);
    assert(f.angle.z==0.f);
    return {at.x-f.pos.x,at.y-f.pos.y,at.z-f.pos.z};
}
Vector3 GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(Entity e,Vector3 at) {
    const auto& f=get(e);
    const float s=std::sin(f.angle.z), c=std::cos(f.angle.z);
    return {f.pos.x+c*at.x-s*at.y,f.pos.y+s*at.x+c*at.y,f.pos.z+at.z};
}
}
using physgun::Body;
using namespace physgun::bodymath;
static void motion() {
    reset();
    Body b;
    Fake& f=get(prop);
    f.pos.x=-2.f;
    assert(b.grab(prop,grabPoint,eye,aimRay));
    assert(!f.gravity && b.entity()==prop && near(b.distance(),10.f));
    assert(b.move(eye,aimRay,1.f/60.f));
    assert(near(dot(f.vel,f.vel),0.f)); // no snap to centre
    assert(b.move(eye,aimRay,1.f/60.f,0,90));
    assert(near(b.point().x,-2.f) && near(b.point().y,12.f));
    assert(f.vel.x>0 && f.vel.y<0);
    for (int i=0;i<30;++i) {
        f.pos=add(f.pos,mul(f.vel,1.f/60.f));
        assert(b.move(eye,aimRay,1.f/60.f));
    }
    assert(near(b.point().x,0.f) && near(b.point().y,10.f));
    assert(b.move(eye,aimRay,1.f/60.f,1));
    assert(b.distance()>10.f && f.vel.y>0);
    assert(b.move(eye,aimRay,1.f/60.f,-1));
    assert(near(b.distance(),10.f));
    for (int i=0;i<10;++i) assert(b.move(eye,aimRay,1.f/60.f,15));
    assert(near(b.distance(),220.f) && near(f.vel.y,90.f));
    b.release();
    assert(!b.holding() && f.gravity && near(f.vel.y,90.f));
    reset();
    get(self).pos.y=4.f;
    assert(b.grab(prop,grabPoint,eye,aimRay));
    assert(b.move(eye,aimRay,1.f/30.f,-15));
    assert(near(b.distance(),5.4f));
    for (int i=0;i<5;++i) assert(b.move(eye,aimRay,1.f/30.f,0,5,0,0,true));
    assert(near(f.angle.z,45.f*rad));
    assert(b.move(eye,aimRay,1.f/30.f,0,1));
    assert(near(f.angle.z,46.f*rad));
    assert(!b.move(eye,{},1.f/60.f) && !b.holding() && f.gravity);
    assert(!b.grab(prop,grabPoint,eye,{NAN,0,0}));
    assert(!b.grab(prop,grabPoint,eye,{0,-1,0}));
    assert(!b.grab(prop,{0,300,0},eye,aimRay));
}
static void simulation() {
    for (int hz:{20,30,60,120}) {
        reset();
        Body b;
        Fake& f=get(prop);
        const float dt=1.f/hz;
        assert(b.grab(prop,grabPoint,eye,aimRay));
        for (int i=0;i<hz/10;++i) {
            assert(b.move({2.f,0,0},aimRay,dt));
            f.pos=add(f.pos,mul(f.vel,dt));
            assert(f.pos.x>0 && f.pos.x<=2.f);
        }
        assert(near(f.pos.x,2.f*(1.f-std::exp(-1.6f))));
        b.clear();
    }
    Rotation r;
    r.set({});
    auto a=r.rotate(aimRay,0,90,0,false);
    assert(near(a.x,90.f*rad));
    for (int i=0;i<10000;++i) {
        a=r.rotate(aimRay,1.f,2.f,3.f,false);
        Rotation check;
        check.set(a);
        assert(near(dot(r.forward,check.forward),1.f));
        assert(near(dot(r.right,check.right),1.f));
    }
}
static void ice() {
    reset();
    Body b;
    Fake& f=get(prop);
    f.frozen=true;
    assert(!b.grab(prop,grabPoint,eye,aimRay) && !b.unfreeze(prop) && !f.changes);
    f.frozen=false;
    assert(b.grab(prop,grabPoint,eye,aimRay) && b.freeze());
    assert(!b.holding() && b.frozen(prop) && f.gravity && f.frozen);
    f.fixed=true;
    f.solid=false;
    b.maintain();
    assert(b.frozen(prop));
    assert(b.grab(prop,grabPoint,eye,aimRay) && !f.frozen && !b.frozenCount());
    assert(b.move(eye,aimRay,.05f));
    assert(b.freeze() && b.unfreeze(prop) && !f.frozen && !b.unfreeze(prop));
    assert(f.gravity && f.vel.z<0);
    f.fixed=false;
    f.solid=true;
    assert(b.grab(prop,grabPoint,eye,aimRay) && b.freeze());
    assert(b.grab(testCar,grabPoint,eye,aimRay) && b.freeze());
    b.transferPins([](Entity e){return e==prop;});
    assert(b.frozenCount()==1 && b.frozen(testCar));
    b.clear();
    assert(f.frozen && !get(testCar).frozen);
    f.frozen=false;
    for (uint64_t i=6;i<70;++i) assert(b.grab({i,1},grabPoint,eye,aimRay) && b.freeze());
    assert(b.grab(prop,grabPoint,eye,aimRay) && !b.freeze() && b.holding());
    get({25,1}).model=0;
    assert(b.freeze() && b.frozenCount()==64);
    ++f.model;
    const int writes=f.changes;
    assert(!b.frozen(prop) && b.unfreezeAll()==63 && !b.frozenCount() && writes==f.changes);
    reset();
    assert(b.grab(prop,grabPoint,eye,aimRay));
    f.model+=0x100000000ull; // same low hash, new model
    const int before=f.changes;
    b.maintain();
    assert(!b.holding() && before==f.changes);
    reset();
    assert(b.grab(testCar,grabPoint,eye,aimRay) && b.freeze());
    get(self).seated=testCar;
    b.maintain();
    assert(!get(testCar).frozen && !b.frozenCount());
    get(self).seated={};
    assert(b.grab(prop,grabPoint,eye,aimRay) && b.freeze() && b.grab(testCar,grabPoint,eye,aimRay));
    b.clear();
    assert(!b.holding() && !f.frozen && get(testCar).gravity);
    assert(b.grab(prop,grabPoint,eye,aimRay) && b.freeze() && b.grab(testCar,grabPoint,eye,aimRay));
    get(self).model=0; // the player unloads while switching sessions
    b.maintain();
    assert(!b.holding() && !b.frozenCount() && !f.frozen && get(testCar).gravity);
}
static void creator() {
    reset();
    Body b;
    for (auto e:{prop,testCar}) {
        Fake& f=get(e);
        f.fixed=true;
        f.solid=false;
        f.pop=7;
        assert(!b.grab(e,grabPoint,eye,aimRay));
        f.spawned=true;
        assert(b.grab(e,grabPoint,eye,aimRay));
        assert(b.freeze() && b.unfreeze(e) && !f.frozen);
        f.frozen=true;
        assert(b.grab(e,grabPoint,eye,aimRay) && !f.frozen);
        assert(b.move(eye,aimRay,.05f,1));
        b.clear();
        assert(f.frozen && f.gravity && !b.unfreeze(e));
        assert(b.grab(e,grabPoint,eye,aimRay) && b.freeze() && f.frozen && !b.unfreezeAll());
    }
    get(testCar).driver=npc;
    get(npc).bodyguard=true;
    assert(!b.grab(testCar,grabPoint,eye,aimRay));
}
static void guards() {
    reset();
    Body b;
    auto grab=[&](Entity e){return b.grab(e,grabPoint,eye,aimRay);};
    assert(!grab(self) && !grab(original) && !grab({}) && !grab({3,2}));
    Fake& p=get(npc);
    p.player=true;
    assert(!grab(npc));
    p.player=false;
    p.persistent=true;
    assert(!grab(npc));
    get(testCar).passenger=npc;
    assert(!grab(testCar));
    p.persistent=false;
    p.bodyguard=true;
    assert(!grab(npc) && !grab(testCar));
    p.bodyguard=false;
    p.pop=7;
    assert(!grab(npc) && !grab(testCar));
    p.pop=6;
    get(testCar).pop=6;
    assert(!grab(npc));
    p.seated=testCar;
    assert(grab(npc) && b.entity()==testCar);
    assert(b.freeze() && b.unfreeze(npc));
    assert(grab(testCar));
    get(self).seated=testCar;
    assert(!b.move(eye,aimRay,.05f) && get(testCar).gravity && !grab(testCar));
    reset();
    get(prop).attached=true;
    assert(!grab(prop));
    get(prop).attached=false;
    get(prop).pop=8;
    assert(!grab(prop));
    get(prop).pop=0;
    get(prop).fixed=true;
    assert(!grab(prop));
    get(prop).fixed=false;
    get(prop).solid=false;
    assert(!grab(prop));
    assert(grab(npc));
    for (int i=0;i<30;++i) assert(b.move(eye,aimRay,1.f/60.f));
    assert(p.kicks==1);
    p.seated=testCar;
    b.maintain();
    assert(!b.holding() && p.gravity);
}
int main() {
    motion();
    simulation();
    ice();
    creator();
    guards();
    std::puts("Physgun motion, rotation, freezing, target guards and cleanup passed.");
}
