#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

// Procedural upper-body clips. The script publishes only a move and a phase.
// A pose pass always sees one consistent pair, even while the menu changes.
namespace atlas {
enum class Action : unsigned { None, Rise, Hoist, Carry, Launch, Clap, Dash, Dive, Rift, Land, Lower };
struct Cue { Action action; float t; };
inline std::atomic<uint32_t> current{0};
inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline float ease(float x){x=sat(x);return x*x*(3-2*x);}
inline void send(Action a=Action::None,float t=0) {
    current.store((uint32_t(a)<<16)|uint32_t(65535.f*sat(t)),std::memory_order_release);
}
inline Cue cue(){
    auto v=current.load(std::memory_order_acquire);
    return {Action(v>>16),(v&65535)/65535.f};
}
struct Pose {
    // First three components in arm lengths from the shoulder. Lean in radians.
    float out=0,forward=0,up=0,weight=0,lean=0,asymmetry=0;
};
inline Pose between(Pose a,Pose b,float t) {
    float x=ease(t),y=1-x;
    // At rest the game controls the limb. Fade the rotation only, otherwise
    // the wrist target collapses into the shoulder as the pose fades out.
    const float weight=y*a.weight+x*b.weight,lean=y*a.lean+x*b.lean;
    if(weight<=0)return {};
    x=x*b.weight/weight;y=1-x;
    return {y*a.out+x*b.out,y*a.forward+x*b.forward,y*a.up+x*b.up,
            weight,lean,y*a.asymmetry+x*b.asymmetry};
}
inline Pose clip(Cue c) {
    const Pose rest{},carry{.22f,.13f,.93f,1,-.06f},reach{.24f,.69f,-.58f,1,.46f},
        chest{.34f,.78f,.11f,1,.18f},wide{.86f,.22f,.13f,1,-.18f},
        strike{-.34f,.86f,-.05f,1,.28f},push{.10f,.92f,.27f,1,.30f},
        brace{.31f,.45f,-.71f,1,.39f},cock{.28f,-.22f,.86f,1,-.28f},
        dash{.20f,.22f,-.42f,1,.45f,.56f},dive{.05f,.26f,-.91f,1,.26f};
    const float t=c.t;
    switch(c.action) {
    case Action::Rise: return t<.32f?between(rest,brace,t/.32f):t<.67f?
        between(brace,wide,(t-.32f)/.35f):between(wide,rest,(t-.67f)/.33f);
    case Action::Hoist: return t<.24f?between(rest,reach,t/.24f):t<.58f?
        between(reach,chest,(t-.24f)/.34f):between(chest,carry,(t-.58f)/.42f);
    case Action::Carry:return carry;
    case Action::Launch:return t<.30f?between(carry,cock,t/.30f):t<.60f?
        between(cock,push,(t-.30f)/.30f):between(push,rest,(t-.60f)/.4f);
    case Action::Lower:return clip({Action::Hoist,1-t});
    case Action::Clap:return t<.30f?between(rest,wide,t/.3f):t<.54f?
        between(wide,strike,(t-.30f)/.24f):between(strike,rest,(t-.54f)/.46f);
    case Action::Dash:return between(rest,dash,std::min(t*6,(1-t)*4));
    case Action::Dive:return between(rest,dive,t*5);
    case Action::Rift:return t<.37f?between(rest,carry,t/.37f):t<.61f?
        between(carry,brace,(t-.37f)/.24f):between(brace,rest,(t-.61f)/.39f);
    case Action::Land:return between(brace,rest,t);
    default:return {};
    }
}
struct V {
    float x=0,y=0,z=0;
    V operator+(V v)const{return {x+v.x,y+v.y,z+v.z};}
    V operator-(V v)const{return {x-v.x,y-v.y,z-v.z};}
    V operator*(float s)const{return {x*s,y*s,z*s};}
    float dot(V v)const{return x*v.x+y*v.y+z*v.z;}
    V cross(V v)const{return {y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x};}
    float length()const{return std::sqrt(dot(*this));}
    V unit()const{return *this*(1.f/std::max(length(),1.e-6f));}
};
struct Q {
    V v{};float w=1;
    Q inverse()const{return {v*(-1),w};}
    Q operator*(Q b)const{return {b.v*w+v*b.w+v.cross(b.v),w*b.w-v.dot(b.v)};}
    float norm()const{return v.dot(v)+w*w;}
    Q unit()const {
        const float k=1.f/std::sqrt(std::max(1.e-10f,norm()));
        return {v*k,w*k};
    }
    V turn(V p)const{return p+v.cross(p*w+v.cross(p))*2;}
    Q blend(float weight)const {
        float s=w<0?-weight:weight;
        return Q{v*s,(1-weight)+w*s}.unit();
    }
};
inline Q swing(V from,V to) {
    from=from.unit();to=to.unit();
    float d=from.dot(to);
    if(d<-.99995f) {
        V other=std::fabs(from.x)<.75f?V{1,0,0}:V{0,1,0};
        return {from.cross(other).unit(),0};
    }
    return Q{from.cross(to),1+d}.unit();
}
struct Arm { V shoulder,elbow,wrist; };
struct Turns { Q shoulder,elbow; };
inline bool solve(const Arm& arm,V right,V forward,V up,float side,Pose pose,Turns& out) {
    const V upper=arm.elbow-arm.shoulder,lower=arm.wrist-arm.elbow;
    const float a=upper.length(),b=lower.length();
    if(!(a>.12f && b>.12f && a<.85f && b<.85f))return false;
    const V reach=right*(pose.out*side)+forward*(pose.forward+side*pose.asymmetry)+up*pose.up;
    if(!(reach.length()>.05f))return false;
    const V axis=reach.unit();
    const float d=std::clamp(reach.length()*(a+b),std::fabs(a-b)+.01f,(a+b)*.985f);
    // Circle of valid elbows for this wrist. Pick an outward, downward elbow,
    // keeping the bend on the same side during the entire overhead press.
    const V pole=right*(side*.88f)-up*.65f-forward*.45f;
    const V bend=(pole-axis*axis.dot(pole)).unit();
    if(!(bend.length()>.98f))return false;
    const float along=(d*d+a*a-b*b)/(2*d);
    const V elbow=axis*along+bend*std::sqrt(std::max(0.f,a*a-along*along));
    const Q upperTurn=swing(upper,elbow);
    const Q lowerTurn=swing(upperTurn.turn(lower),axis*d-elbow);
    out={upperTurn.blend(pose.weight),(upperTurn.inverse()*lowerTurn*upperTurn).blend(pose.weight)};
    return std::abs(out.shoulder.norm()-1)<.01f && std::abs(out.elbow.norm()-1)<.01f;
}
} // namespace atlas
