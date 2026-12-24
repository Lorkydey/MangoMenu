#pragma once
#include <algorithm>
#include <cmath>

namespace tide::physics {
constexpr int maxHeight=180;
constexpr float lowLimit=-9.f;
inline float unit(float t){return std::clamp(t,0.f,1.f);}
inline float ease(float t){t=unit(t);return t*t*(3.f-2.f*t);}
inline float ramp(float a,float b,float t){return a+(b-a)*ease(t);}

// Water physics and rendering both consume this single absolute offset.
// Each bore rides on the water left by its predecessor, with a deeper
// withdrawal before the final breaker. The last peak is the requested height.
struct Plan {
    int peak=64, speed=1, hold=35, swell=12, waves=3;
    float reach=0.f; // extra metres travelled inland after the shoreline
    void bound(){
        peak=std::clamp(peak,3,maxHeight); speed=std::clamp(speed,0,2);
        hold=std::clamp(hold,0,180); swell=std::clamp(swell,0,12);
        waves=std::clamp(waves,1,5);
    }
    float retreat()const{return speed==0?13.f:speed==1?7.f:4.f;}
    float approach()const{
        const float base=speed==0?38.f:speed==1?23.f:14.f;
        return std::max(base,peak*(waves==1?.185f:.155f));
    }
    float crossing()const{
        return reach/(speed==0?62.f:speed==1?119.f:210.f);
    }
    float surge()const{return approach()+crossing();}
    float ebb()const{return speed==0?9.f:speed==1?5.f:3.f;}
    float start(int i)const{return retreat()+i*(surge()+ebb());}
    float crest()const{return start(waves-1)+surge();}
    float flood()const{return crest()+ebb();}
    float drain()const{return flood()+hold;}
    float end()const{return drain()+std::max(15.f,.56f*peak);}
    float top(int i)const{
        float fraction=float(i+1)/waves;
        return peak*(.5f*fraction+.5f*fraction*fraction);
    }
    float bottom(int i)const{
        if(i==0)return -std::min(-lowLimit,peak*.25f);
        return top(i-1)*.52f;
    }
};
enum class Stage {Retreat, Rise, Backwash, Crest, Flood, Drain, Off};
struct Frame {
    Stage stage=Stage::Off;
    int index=0;
    float level=0,progress=0;
    float inland=0,velocity=0;
    const char* name()const{
        switch(stage){
        case Stage::Retreat:return "Drawdown";
        case Stage::Rise:return "Surge";
        case Stage::Backwash:return "Backwash";
        case Stage::Crest:return "Crest";
        case Stage::Flood:return "High water";
        case Stage::Drain:return "Receding";
        default:return "Off";
        }
    }
    float current()const{
        float pulse=4.f*progress*(1.f-progress);
        if(stage==Stage::Rise)return pulse;
        if(stage==Stage::Backwash)return -.52f*pulse;
        if(stage==Stage::Drain)return -.30f*pulse;
        return 0.f;
    }
};
inline Frame sample(const Plan& p,float t){
    if(!std::isfinite(t)||t<0||t>=p.end())return {};
    if(t<p.retreat()){
        float u=t/p.retreat();
        return {Stage::Retreat,0,ramp(0,p.bottom(0),u),u};
    }
    for(int i=0;i<p.waves;++i){
        float age=t-p.start(i);
        if(age<p.surge()){
            // Splice a long moving crest into the middle of the approach.
            // Match both position and derivative at the two joins. The
            // shoreline impact still happens on the short sequence's clock.
            const float beat=p.approach(),duration=p.crossing();
            const float local=age-beat*.5f;
            const float u=unit((age-std::clamp(local,0.f,duration))/beat);
            const float v0=920.f/(.86f*beat);
            float inland=0.f,velocity=v0*unit(std::min(u,1.f-u)/.14f);
            if(duration>0){
                const float f=unit(local/duration);
                inland=v0*duration*f+(p.reach-v0*duration)*ease(f);
                if(f>0 && f<1)velocity=v0+(p.reach/duration-v0)*6.f*f*(1.f-f);
            }
            // Fill the trough up to the shoreline first. Let the moving
            // wall break before lifting the whole ocean into its wake.
            const float floor=p.bottom(i),top=p.top(i);
            const float toe=std::max(floor,.005f*top);
            const float base=ramp(floor,toe,u/.205f);
            return {Stage::Rise,i,base+(top-toe)*ease((u-.513f)/.487f),u,inland,velocity};
        }
        if(i+1<p.waves && t<p.start(i+1)){
            float u=unit((age-p.surge())/p.ebb());
            return {Stage::Backwash,i,ramp(p.top(i),p.bottom(i+1),u),u};
        }
    }
    const int last=p.waves-1;
    const float high=.86f*p.peak;
    if(t<p.flood()){
        float u=unit((t-p.crest())/p.ebb());
        return {Stage::Crest,last,ramp(float(p.peak),high,u),u};
    }
    if(t<p.drain()){
        float a=t-p.flood();
        float envelope=ease(a/3.f)*ease((p.drain()-t)/3.f);
        float chop=.67f*std::sin(.67f*a)+.33f*std::sin(1.13f*a);
        return {Stage::Flood,last,high+std::min(2.f,.03f*p.peak)*envelope*chop,a/p.hold};
    }
    float u=unit((t-p.drain())/(p.end()-p.drain()));
    return {Stage::Drain,last,ramp(high,0,u),u};
}
// Metres from the fixed impact line. The middle of the arc breaks first.
inline float front(float u,float side){
    // A long, steady run into shore with eased acceleration and runoff.
    // Keep the side offset bounded across the entire map. The old parabola
    // displaced foam by kilometres when viewed far down the coast.
    u=unit(u);
    constexpr float rampTime=.14f;
    float f=std::min(u,1.f-u);
    float d=(f<rampTime?f*f/(2.f*rampTime):f-.5f*rampTime)/(1.f-rampTime);
    float bend=side/120.f;
    return (u<.5f?1.f:-1.f)*(460.f-920.f*d)+3.5f*(1.f-1.f/(1.f+bend*bend));
}
inline float front(const Frame& f,float side){
    return front(f.progress,side)-f.inland;
}
inline float lift(const Plan& p,const Frame& f){
    if(f.stage!=Stage::Rise)return 0.f;
    float wall=ease((f.progress-.008f)/.223f)*(1.f-ease((f.progress-.62f)/.30f));
    return wall*std::max(0.f,p.top(f.index)-std::max(f.level,0.f));
}
inline float flightLift(float z,float target,float dt){
    if(!std::isfinite(z)||!std::isfinite(target)||!std::isfinite(dt))return 0;
    dt=std::clamp(dt,0.f,.1f);
    return std::min(28.f*dt,std::max(0.f,target-z)*(1.f-std::exp(-4.f*dt)));
}
} // namespace tide::physics
