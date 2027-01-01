// Screen-space roulette strip. Heights are fractions of the screen height,
// so the die stays square and the slot stays centered on ultrawide screens.
#pragma once
#include "core.h"

namespace chaoshud {
namespace detail {
struct Label {
    std::string source, locale, text;
    float width=0, size=0;
    const std::string& fit(const char* name,const std::string& lang,float room,float height) {
        if(width!=room || size!=height || source!=name || locale!=lang) {
            source=name;
            locale=lang;
            width=room;
            size=height;
            text=ui::fitText(i18n::tr(source),room,height);
        }
        return text;
    }
};
inline uint32_t tint(uint32_t color,float opacity) {
    return (color&0xffffff00u)|uint32_t(255.f*std::clamp(opacity,0.f,1.f)+.5f);
}
inline float smooth(float t) {
    t=std::clamp(t,0.f,1.f);
    return t*t*(3.f-2.f*t);
}
inline void die(float x,float y,float side,float aspect,int face,uint32_t color) {
    // Rounded corners and the six possible pip layouts, no font icons.
    float unit=side/8.f;
    ui::rect(x+unit/aspect,y,6*unit/aspect,side,color);
    ui::rect(x,y+unit,side/aspect,6*unit,color);
    constexpr int pips[]={0x010,0x101,0x111,0x145,0x155,0x16d};
    for(int k=0;k<9;++k) if(pips[face]&(1<<k)) {
        const float u=1.1f+2.25f*(k%3), v=1.1f+2.25f*(k/3);
        ui::rect(x+u*unit/aspect,y+v*unit,1.3f*unit/aspect,1.3f*unit,0x100C18FF);
    }
}
} // namespace detail

inline void draw(int round,const char* active,const char* previous,const char* following,
                 float elapsed,float duration,const char* const* picks,const int* votes) {
    if(ui::hidden() || ui::isOpen() || !active || !*active || !std::isfinite(elapsed) ||
       !(duration>0.f && duration<=3600.f))return;
    const float aspect=ui::winAspect();
    if(!(aspect>=.5f && aspect<=10.f))return;
    const auto X=[aspect](float h){return h/aspect;};
    const bool voting=picks && votes;
    const float t=std::clamp(elapsed,0.f,duration), left=duration-t;
    const float w=X(.424f), x=.5f-.5f*w, y=voting?.006f:.021f, h=.040f, cy=y+h*.5f;
    const auto accent=ui::accent()|0xffu, secondary=ui::accent2()|0xffu;
    const std::string lang=i18n::language();
    // Cached strings own their contents. An imported preset or a language
    // change can replace the source strings in the middle of a round.
    static detail::Label names[6];
    ui::rect(x,y+.0025f,w,h+.003f,0x00000055u);
    ui::rect(x,y,w,h,0x0F0B19ECu);
    ui::rect(x,y,w,ui::PY(1),0xFFFFFF20u);
    const int number=std::clamp(round,0,999999);
    const int turn=int(9.f*detail::smooth(t/.59f));
    detail::die(x+X(.009f),cy-.011f,.022f,aspect,(number+turn)%6,accent);
    const auto tag=util::fmt("#%02d",number);
    const float rule=x+X(.041f)+std::max(X(.029f),ui::textWidth(tag,.0135f))+X(.011f);
    ui::text(tag,x+X(.040f),cy,.0135f,0xE2DFEFFFu,0);
    ui::rect(rule,cy-.009f,ui::PX(1),.018f,0xFFFFFF40u);
    const float tx=rule+X(.012f), room=x+w-X(.070f)-tx;
    const auto slot=[&](int i,const char* name,float offset,float opacity){
        if(!name || opacity<.012f)return;
        ui::text(names[i].fit(name,lang,room,.018f),tx,cy+offset,.018f,detail::tint(0xFFFFFF00u,opacity),0);
    };
    // Two vertical transitions. The second runs slower as the reel settles.
    if(t<.56f && previous && following) {
        const bool second=t>=.19f;
        const float f=detail::smooth(second?(t-.19f)/.37f:t/.19f);
        slot(second?1:0,second?following:previous,-.015f*f,1.f-f);
        slot(second?2:1,second?active:following,.015f*(1.f-f),f);
    } else slot(2,active,0,1);
    const int seconds=int(std::ceil(left));
    ui::text(util::fmt("%d:%02d",seconds/60,seconds%60),x+w-X(.012f),cy,.017f,
             left<=3.f?secondary:0xFFFFFFFFu,2);
    ui::rect(x,y+h,w,.0028f,0x30283FF0u);
    if(left>0.f){
        const float fill=std::max(ui::PX(1),w*(left/duration));
        ui::rect(x,y+h,fill,.0028f,accent);
        const float head=std::min(fill,X(.007f));
        ui::rect(x+fill-head,y+h,head,.0028f,secondary);
    }

    if(!voting)return;
    const int best=std::max({votes[0],votes[1],votes[2]});
    const float step=std::min(.296f,X(.226f)), card=step-X(.004f), baseline=y+h+.016f;
    for(int i=0;i<3;++i) {
        const bool top=best>0 && votes[i]==best;
        const float l=.5f+(i-1)*step-.5f*card;
        ui::rect(l,baseline-.011f,card,.022f,0x0F0B19E6u);
        if(top)ui::rect(l,baseline-.011f,card,.022f,detail::tint(secondary,.17f));
        ui::text(std::to_string(i+1),l+X(.007f),baseline,.013f,accent,0);
        const auto count=std::to_string(std::clamp(votes[i],0,1000000));
        const float free=card-X(.036f)-ui::textWidth(count,.013f);
        if(picks[i] && free>X(.025f))ui::text(names[i+3].fit(picks[i],lang,free,.013f),
            l+X(.022f),baseline,.013f,top?0xFFFFFFFFu:0xE6E1F2FFu,0);
        ui::text(count,l+card-X(.007f),baseline,.013f,top?secondary:0xFFFFFFFFu,2);
    }
}
} // namespace chaoshud
