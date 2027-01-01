#pragma once
#ifndef MANGO_PHYS_BODY_TEST
#include "kerosene.h"
#endif
#include <array>
#include <cmath>
#include <cstdint>

namespace physgun {
namespace bodymath {
constexpr float rad = 0.017453292519943295f;
inline Vector3 add(Vector3 a, Vector3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline Vector3 sub(Vector3 a, Vector3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline Vector3 mul(Vector3 a, float b) { return {a.x*b,a.y*b,a.z*b}; }
inline float dot(Vector3 a, Vector3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vector3 cross(Vector3 a, Vector3 b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
inline float limit(float f, float lo, float hi) { return f < lo ? lo : (f > hi ? hi : f); }
inline bool sane(Vector3 v) { return dot(v,v) < 1.e10f; } // Reject NaNs, infinities and corrupt world coords.
inline bool normalize(Vector3& v) {
    const float d=dot(v,v);
    if (!(d>1.e-8f && d<1.e10f)) return false;
    v=mul(v,1.f/std::sqrt(d));
    return true;
}
inline Vector3 steer(Vector3 delta, float dt) {
    // Exact exponential step for a stationary target. Do not feed stale
    // velocities back into the servo when the game drops a frame.
    const float gain=(1.f-std::exp(-16.f*dt))/dt;
    const float speed=90.f;
    float sq=dot(delta,delta);
    return mul(delta,sq*gain*gain > speed*speed ? speed/std::sqrt(sq) : gain);
}

// Convert the native's order 2 (Z-X-Y) at the boundary only. Rotating a
// basis keeps a grab stable across the +/-180 seam and at the vertical.
struct Rotation {
    Vector3 right{}, forward{};
    void set(Vector3 r) {
        const float sx=std::sin(r.x), cx=std::cos(r.x), sy=std::sin(r.y), cy=std::cos(r.y);
        const float sz=std::sin(r.z), cz=std::cos(r.z);
        right={cz*cy-sz*sx*sy,sz*cy+cz*sx*sy,-cx*sy};
        forward={-sz*cx,cz*cx,sx};
    }
    void spin(Vector3 axis, float degrees) {
        if (degrees==0.f) return;
        const float s=std::sin(degrees*rad), c=std::cos(degrees*rad);
        auto turn=[&](Vector3 v) {
            return add(add(mul(v,c),mul(cross(axis,v),s)),mul(axis,dot(axis,v)*(1.f-c)));
        };
        right=turn(right);
        forward=turn(forward);
    }
    Vector3 rotate(Vector3 ray, float yaw, float pitch, float roll, bool snap) {
        Vector3 lateral{ray.y,-ray.x,0.f};
        if (!normalize(lateral)) lateral={1.f,0.f,0.f};
        spin({0.f,0.f,1.f},yaw);
        spin(lateral,pitch);
        spin(ray,roll);
        normalize(forward);
        right=sub(right,mul(forward,dot(right,forward)));
        normalize(right);
        const float horizontal=std::sqrt(forward.x*forward.x+forward.y*forward.y);
        Vector3 r{std::atan2(forward.z,horizontal),0.f,0.f};
        if (horizontal>1.e-5f) {
            r.y=std::atan2(-right.z,cross(right,forward).z);
            r.z=std::atan2(-forward.x,forward.y);
        } else r.z=std::atan2(right.y,right.x);
        if (snap) {
            constexpr float step=45.f*rad;
            r={std::round(r.x/step)*step,std::round(r.y/step)*step,std::round(r.z/step)*step};
        }
        return r;
    }
};
} // namespace bodymath

// All mutations run on the game fiber. No native calls from a C++ destructor.
class Body {
    struct Ref {
        Entity e{};
        uint64_t model=0;
        bool live() const { return e.valid() && game::exists(e) && model && game::modelOf(e)==model; }
    };
    static constexpr int maxFrozen=64;
    static constexpr float maxDist=220.f;
    std::array<Ref,maxFrozen> ice{};
    int count=0, cursor=0;
    Ref held{};
    Vector3 local{}, contact{}, shown{};
    bodymath::Rotation rotation{};
    float reach=0.f, kick=0.f;
    bool ped=false, degrees=false, snapping=false, restorePin=false;

    static bool personAllowed(Ped p, bool traffic) {
        if (!game::isPed(p) || p==game::me() || p==game::basePed() ||
            PED::IS_PED_A_PLAYER(p) || bodyguards::isBodyguard(p)) return false;
        const Entity story=PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(p);
        if (story.valid() && PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(story)) return false;
        return game::streetEntity(p) || (traffic && ENTITY::GET_ENTITY_POPULATION_TYPE(p)==6);
    }
    static bool carAllowed(Vehicle v) {
        if (v==game::vehicle() || !game::nativeOk(0x8832864DA60C0E9Aull)) return false;
        const bool traffic=ENTITY::GET_ENTITY_POPULATION_TYPE(v)==6;
        if (!traffic && !game::streetEntity(v)) return false;
        const Ped driver=VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,-1);
        if (driver.valid() && !personAllowed(driver,traffic)) return false;
        const int passengers=VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(v);
        if (!passengers) return true;
        if (!game::nativeOk(0xEA19D1F9563AA0E3ull)) return false;
        const int capacity=VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v);
        if (passengers<0 || capacity<passengers || capacity>16) return false;
        int seen=0;
        for (int i=0;i<capacity;++i) {
            const Ped occupant=VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,i);
            if (!occupant.valid()) continue;
            if (!personAllowed(occupant,traffic)) return false;
            ++seen;
        }
        return seen==passengers;
    }
    static bool allowed(Entity e, bool managed) {
        if (ENTITY::IS_ENTITY_ATTACHED(e)) return false;
        if (ENTITY::IS_ENTITY_A_VEHICLE(e)) return carAllowed(e);
        if (ENTITY::IS_ENTITY_A_PED(e))
            return personAllowed(e,false) && !PED::IS_PED_IN_ANY_VEHICLE(e,FALSE,FALSE,FALSE);
        if (!ENTITY::IS_ENTITY_AN_OBJECT(e)) return false;
        // Creator props can start static in population 7. A freeze can also
        // put a previously validated prop to sleep and remove its physics.
        if (game::spawnedByKerosene(e)) return true;
        if (ENTITY::GET_ENTITY_POPULATION_TYPE(e)>5) return false;
        return managed || (game::nativeOk(0x4D5F4AE35AED4C0Eull) &&
               ENTITY::DOES_ENTITY_HAVE_PHYSICS(e) && !ENTITY::IS_ENTITY_STATIC(e));
    }
    static bool insideCar(Entity e) {
        return game::isPed(e) && PED::IS_PED_IN_ANY_VEHICLE(e,FALSE,FALSE,FALSE);
    }
    int find(Entity e) const {
        for (int i=0;i<count;++i) if (ice[i].e==e) return i;
        return -1;
    }
    // Frozen vehicles may be asleep even after the freeze bit clears.
    // Wake the rigid body before giving it back to the world.
    static void wake(Entity e,bool falling) {
        ENTITY::SET_ENTITY_HAS_GRAVITY(e,TRUE);
        if (game::isPed(e) || ENTITY::IS_ENTITY_ATTACHED(e) || e==game::vehicle()) return;
        if (ENTITY::IS_ENTITY_A_VEHICLE(e) && game::nativeOk(0x588ADBCC60B33179ull))
            VEHICLE::SET_VEHICLE_GRAVITY(e,TRUE);
        if (falling) ENTITY::SET_ENTITY_DYNAMIC(e,TRUE);
        if (game::nativeOk(0x0F1DF8CF8EFCEE52ull)) PHYSICS::ACTIVATE_PHYSICS(e);
        if (falling) ENTITY::SET_ENTITY_VELOCITY(e,{0.f,0.f,-.48f});
    }
    bool thaw(int i) {
        const Ref ref=ice[i];
        ice[i]=ice[--count];
        ice[count]={};
        if (!ref.live()) return false;
        ENTITY::FREEZE_ENTITY_POSITION(ref.e,FALSE);
        wake(ref.e,true);
        return true;
    }
    static void stopSpin(Entity e) {
        if (game::nativeOk(0x6C024422F1CAC1EAull)) ENTITY::SET_ENTITY_ANGULAR_VELOCITY(e,{});
    }
    bool abandon() { release(); return false; }

public:
    bool holding() const { return held.e.valid(); }
    Entity entity() const { return held.e; }
    Vector3 point() const { return contact; }
    float distance() const { return reach; }
    int frozenCount() const { return count; }
    bool frozen(Entity e) const {
        const int i=find(e);
        return i>=0 && ice[i].live();
    }
    bool grab(Entity e, Vector3 hit, Vector3 origin, Vector3 dir) {
        using namespace bodymath;
        if (holding() || !game::exists(e) || !game::exists(game::me()) ||
            !sane(origin) || !sane(hit) || !normalize(dir)) return false;
        if (insideCar(e)) {
            if (!personAllowed(e,true)) return false;
            e=PED::GET_VEHICLE_PED_IS_USING(e,FALSE);
            if (!game::exists(e) || !ENTITY::IS_ENTITY_A_VEHICLE(e)) return false;
        }
        const Ref ref{e,game::modelOf(e)};
        if (!ref.model) return false;
        const int i=find(e);
        const bool own=i>=0 && ice[i].model==ref.model;
        if (!allowed(e,own)) return false;
        const bool pinned=!own && game::nativeOk(0xA848BFF0F7C2B682ull) && ENTITY::_IS_ENTITY_FROZEN(e);
        if (pinned && !game::spawnedByKerosene(e)) return false;
        const Vector3 ray=sub(hit,origin);
        const float depth=dot(ray,dir);
        if (depth<=0.f || depth>maxDist || !game::nativeOk(0xD3651963B68394E5ull) ||
            !game::nativeOk(0x4F1ED7B7E7660CD7ull)) return false;
        const Vector3 anchor=ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(e,hit);
        if (!(dot(anchor,anchor)<100.f*100.f)) return false;
        const Vector3 error=sub(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(e,anchor),hit);
        if (!(dot(error,error)<1.f)) return false;
        const Vector3 r=ENTITY::GET_ENTITY_ROTATION(e,2);
        if (!sane(r)) return false;
        const float h=ENTITY::GET_ENTITY_HEADING(e);
        degrees=std::fabs(r.x)>6.4f || std::fabs(r.y)>6.4f || std::fabs(r.z)>6.4f ||
                (std::fabs(h)>.3f && std::fabs(r.z-h/rad)<1.5f);
        shown=degrees ? mul(r,rad) : r;
        rotation.set(shown);
        if (i>=0) thaw(i);
        restorePin=pinned;
        if (restorePin) ENTITY::FREEZE_ENTITY_POSITION(e,FALSE);
        held=ref;
        local=anchor;
        contact=hit;
        reach=depth;
        ped=ENTITY::IS_ENTITY_A_PED(e)!=FALSE;
        snapping=false;
        kick=0.f;
        ENTITY::SET_ENTITY_DYNAMIC(e,TRUE);
        ENTITY::SET_ENTITY_HAS_GRAVITY(e,FALSE);
        if (!ped) stopSpin(e);
        return true;
    }
    bool move(Vector3 origin, Vector3 dir, float dt, float wheel=0.f, float yaw=0.f,
              float pitch=0.f, float roll=0.f, bool snap=false) {
        using namespace bodymath;
        const Entity e=held.e;
        const Ped me=game::me();
        if (!held.live() || !game::exists(me) || !allowed(e,true) || !sane(origin) || !normalize(dir) ||
            !std::isfinite(dt) || !std::isfinite(wheel) || !sane({yaw,pitch,roll})) return abandon();
        dt=limit(dt,1.f/240.f,0.125f);
        const Vector3 player=game::coords(me);
        if (!sane(player)) return abandon();
        // Keep the grab in front of the player in third person. The lens
        // itself can be metres behind them.
        const float minimum=limit(dot(sub(player,origin),dir)+1.4f,1.4f,maxDist);
        reach=limit((reach+2.f)*std::pow(1.13f,limit(wheel,-15.f,15.f))-2.f,minimum,maxDist);
        if (ped && (kick-=dt)<=0.f && !PED::IS_PED_RAGDOLL(e)) {
            ENTITY::APPLY_FORCE_TO_ENTITY(e,1,{0.f,0.f,5.f},{},0,FALSE,TRUE,TRUE,FALSE,TRUE);
            kick=.6f;
        }
        // Keep adding small mouse deltas to the unsnapped orientation. On
        // leaving snap, take the displayed angle as the new baseline.
        if (snapping && !snap) rotation.set(shown);
        if (yaw!=0.f || pitch!=0.f || roll!=0.f || (snap && !snapping)) {
            shown=rotation.rotate(dir,yaw,pitch,roll,snap);
            ENTITY::SET_ENTITY_ROTATION(e,degrees ? mul(shown,1.f/rad) : shown,2,TRUE);
        }
        snapping=snap;
        if (!ped) stopSpin(e);
        contact=ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(e,local);
        const Vector3 delta=sub(add(origin,mul(dir,reach)),contact);
        if (!(dot(delta,delta)<(2.f*maxDist+50.f)*(2.f*maxDist+50.f))) return abandon();
        ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(e,me,TRUE); // this frame only
        ENTITY::SET_ENTITY_VELOCITY(e,steer(delta,dt));
        return true;
    }
    void release() {
        // Leave the velocity from the last step intact for a flick throw.
        if (held.live()) {
            wake(held.e,false);
            // Return a Creator placement to the original owner's control.
            if (restorePin && (!game::exists(game::me()) || allowed(held.e,true))) {
                ENTITY::SET_ENTITY_VELOCITY(held.e,{});
                stopSpin(held.e);
                ENTITY::FREEZE_ENTITY_POSITION(held.e,TRUE);
            }
        }
        restorePin=false;
        held={};
        contact={};
        reach=0.f;
    }
    bool freeze() {
        if (!held.live() || !game::exists(game::me()) || !allowed(held.e,true)) return abandon();
        if (restorePin) { release(); return true; }
        if (count==maxFrozen) {
            for (int i=count-1;i>=0;--i) if (!ice[i].live()) thaw(i);
            if (count==maxFrozen) return false; // still holding, no untracked freezes
        }
        const Ref ref=held;
        release();
        ENTITY::SET_ENTITY_VELOCITY(ref.e,{});
        stopSpin(ref.e);
        ENTITY::FREEZE_ENTITY_POSITION(ref.e,TRUE);
        ice[count++]=ref;
        return true;
    }
    bool unfreeze(Entity e) {
        if (insideCar(e)) e=PED::GET_VEHICLE_PED_IS_USING(e,FALSE);
        const int i=find(e);
        return i>=0 && thaw(i);
    }
    int unfreezeAll() {
        int n=0;
        while (count) if (thaw(count-1)) ++n;
        cursor=0;
        return n;
    }
    void maintain() {
        if (!holding() && !count) return;
        if (!game::exists(game::me())) { clear(); return; }
        if (holding() && (!held.live() || !allowed(held.e,true))) release();
        if (!count) return;
        if (cursor>=count) cursor=0;
        const auto ref=ice[cursor];
        // At most one full passenger check per frame. Never leave the car
        // the player has just entered pinned until its turn in the list.
        const int car=find(game::vehicle());
        if (car>=0) thaw(car);
        else if (!ref.live() || !allowed(ref.e,true)) thaw(cursor);
        else ++cursor;
    }
    // Let the editor take ownership of pinned props on a direct tool switch.
    // Vehicles, NPCs and stale handles still follow normal teardown.
    template<class Accept> void transferPins(Accept accept) {
        for (int i=count-1;i>=0;--i) {
            if (!ice[i].live() || !accept(ice[i].e)) continue;
            ice[i]=ice[--count];
            ice[count]={};
        }
        cursor=0;
    }
    void clear() { release(); unfreezeAll(); }
};
} // namespace physgun
