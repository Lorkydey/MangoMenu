// Included by ViceHook's overlay. One transient command, no menu input,
// extra window or per-frame textures. Time is shared with the script via QPC.
namespace intro {
using namespace mango_startup;
struct Clock {
    double next=0;
    double opening=-1;
    DWORD delay()const{
        return next ? DWORD(std::clamp(std::ceil(next-perfMs()),0.,250.)) : 250;
    }
    bool advance(std::vector<Item>& items,bool fresh,double ms){
        if(!fresh && (!next || ms<next))return false;
        next=0;
        opening=-1;
        for(auto& it:items)if(it.kind==MANGO_STARTUP_){
            double t=std::clamp(ms*.001-it.introStart,0.,duration);
            // Don't start the whole cue late if we only saw the hold or the exit.
            if(t<.22)opening=it.introStart;
            if(t>=settled && t<retract){
                next=(it.introStart+retract)*1000.;
                t=settled; // exactly the same draw list during the hold
            }else if(t<duration)next=ms+1000./90.;
            bool changed=it.x!=float(t);
            it.x=float(t);
            return changed;
        }
        return false;
    }
    bool advance(std::vector<Item>& items,bool fresh){
        return (fresh || next) && advance(items,fresh,perfMs());
    }
};

// Keep this on the overlay thread, separate from the clock reset on focus loss.
// The single track includes both movements, even if game ticks stall in between.
struct Sound {
    double last=-1;
    bool take(const Clock& clock){
        if(clock.opening<=last)return false;
        last=clock.opening;
        return true;
    }
};

inline float scale(int w,int h){
    return std::min(w/490.f,std::max(.75f,h/1080.f));
}
inline float fruitX(float s){return std::round(104*s);}
inline dirty::Box box(const Item& it,int w,int h){
    float s=scale(w,h),cx=fruitX(s),cy=std::min(it.y*h,h-83*s);
    return {cx-98*s,cy-80*s,cx+328*s,cy+81*s};
}
inline float span(float t,float t0,float t1){
    return std::clamp((t-t0)/(t1-t0),0.f,1.f);
}
inline float ease(float t,float t0,float t1){
    float x=span(t,t0,t1);
    return x*x*(3-2*x);
}
inline float out(float t,float t0,float t1){
    float x=1-span(t,t0,t1);
    return 1-x*x*x;
}

void paint(ID2D1RenderTarget* rt,IDWriteFactory* dw,IWICImagingFactory* wic,
           ID2D1SolidColorBrush* ink,const Item& it,int w,int h){
    const float t=it.x;
    if(t<=0 || t>=float(duration))return;
    using namespace D2D1;
    const float s=scale(w,h);
    Matrix3x2F initial;
    rt->GetTransform(&initial);
    // Design units at 1080p, with the origin on the fruit. Keep the
    // dirty-region translation when the overlay only updates this corner.
    const auto local=Matrix3x2F::Scale(s,s) *
        Matrix3x2F::Translation(fruitX(s),std::round(std::min(it.y*h,h-83*s))) * initial;
    rt->SetTransform(local);
    auto color=[&](UINT32 rgb,float a){
        ink->SetColor(ColorF(rgb,std::clamp(a,0.f,1.f)));
        return ink;
    };
    auto pill=[](float x0,float y0,float x1,float y1,float r){
        return RoundedRect(RectF(x0,y0,x1,y1),r,r);
    };
    auto label=[&](const std::wstring& word,float x,float mid,float px,UINT32 tint,float a){
        Item text{TEXT_,0,0,0,px*.01f,0,0,word};
        float ox,oy;
        const auto* l=textLayout(dw,text,400,100,&ox,&oy);
        if(!l)return 0.f;
        DWRITE_TEXT_METRICS m{};
        l->layout->GetMetrics(&m);
        if(a>0)rt->DrawTextLayout(Point2F(x,mid-m.height*.5f),l->layout,color(tint,a));
        return m.width;
    };
    auto glint=[&](float x,float y,float peak,float r,UINT32 tint){
        float pulse=ease(t,peak-.145f,peak)*(1-ease(t,peak,peak+.255f));
        if(pulse<=0)return;
        auto at=Point2F(x,y);
        r*=pulse;
        rt->FillEllipse(Ellipse(at,1.3f*r,1.3f*r),color(tint,.08f*pulse));
        rt->FillEllipse(Ellipse(at,.19f*r,r),color(tint,pulse));
        rt->FillEllipse(Ellipse(at,.81f*r,.15f*r),ink);
        rt->FillEllipse(Ellipse(at,.21f*r,.21f*r),color(0xFFFFFF,pulse));
    };

    const float fold=ease(t,float(retract),3.94f);
    const float reveal=out(t,.22f,.92f)*(1-fold);
    if(reveal>0){
        constexpr float end=306.f;
        const float edge=4+(end-4)*reveal;
        const float r=std::min(38.f,(edge+18)*.5f);
        const float fade=ease(reveal,0,.24f);
        auto plate=pill(-18,-38,edge,38,r);
        for(float d:{9.f,5.f,2.f})
            rt->FillRoundedRectangle(pill(-18-d,-35-d,edge+d,42+d,r+d),color(0x100718,.085f*fade));

        // Warm light spills from the fruit into a dark translucent panel.
        const D2D1_GRADIENT_STOP stops[]={
            {0,ColorF(0x9E412C,.95f*fade)}, {.28f,ColorF(0x361C29,.96f*fade)},
            {.73f,ColorF(0x191320,.94f*fade)}, {1,ColorF(0x15111D,.91f*fade)}};
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> shades;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> band;
        if(SUCCEEDED(rt->CreateGradientStopCollection(stops,4,&shades)) &&
           SUCCEEDED(rt->CreateLinearGradientBrush(LinearGradientBrushProperties(
               Point2F(0,0),Point2F(edge,18)),shades.Get(),&band)))
            rt->FillRoundedRectangle(plate,band.Get());
        else rt->FillRoundedRectangle(plate,color(0x211423,.95f*fade));
        rt->DrawRoundedRectangle(plate,color(0xFFE9CA,.22f*fade),1.f);

        // A travelling mask uncovers the lettering from under the fruit.
        const float mask=std::min(edge-15,32+263*ease(t,.29f,1.01f)-264*fold);
        if(mask>25){
            rt->PushAxisAlignedClip(RectF(25,-35,mask,35),D2D1_ANTIALIAS_MODE_ALIASED);
            float slide=1-out(t,.28f,.94f)+fold;
            float x=48-slide*40;
            float title=ease(t,.27f,.52f)*(1-ease(t,3.69f,3.86f));
            const float name=label(L"Mango Menu",x,-1,24,0xFFF9F2,title);
            label(L"loaded",x+name+7-8*(1-out(t,.61f,.99f)),-1,24,0xFFC654,
                  title*ease(t,.60f,.87f));
            rt->PopAxisAlignedClip();
        }
        // A fine glimmer runs along the top edge once and fades.
        float shine=ease(t,.4f,.66f)*(1-ease(t,1.06f,1.30f));
        if(shine>0){
            float lead=27+245*ease(t,.38f,1.24f);
            for(int i=1;i<=16;++i){
                float u=lead-4*i;
                if(u>22 && u<edge-42)rt->DrawLine(Point2F(u,-38),Point2F(u+4,-38),
                    color(0xFFE3AE,shine*(17-i)/19),1.4f);
            }
        }
    }

    // A short overshoot as the wordmark pulls free, then a soft tuck away.
    const float tuck=ease(t,3.86f,float(duration));
    const float pop=out(t,0,.35f);
    const float bump=ease(t,.10f,.31f)-ease(t,.31f,.58f);
    const float zoom=(.50f+.50f*pop+.12f*bump+.065f*ease(t,3.76f,3.9f))*(1-.65f*tuck);
    const float alpha=ease(t,.015f,.22f)*(1-tuck);
    const float dx=-24*(1-pop)+3*bump;
    const float dy=20*(1-pop)-4*bump+15*tuck;
    const float tilt=-27*(1-pop)+9*bump-18*tuck;
    const float z=zoom*59;
    const auto at=Point2F(dx,dy+2);
    const D2D1_GRADIENT_STOP halo[]={
        {0,ColorF(0xFFD843,alpha*.67f)},{.46f,ColorF(0xFF7917,alpha*(.34f+.21f*bump))},
        {1,ColorF(0xF32E3F,0.f)}};
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> shades;
    Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> glow;
    if(SUCCEEDED(rt->CreateGradientStopCollection(halo,3,&shades)) &&
       SUCCEEDED(rt->CreateRadialGradientBrush(RadialGradientBrushProperties(
           at,Point2F(0,0),z,z),shades.Get(),&glow)))
        rt->FillEllipse(Ellipse(at,z,z),glow.Get());
    rt->SetTransform(Matrix3x2F::Scale(zoom,zoom)*Matrix3x2F::Rotation(tilt)*
                     Matrix3x2F::Translation(dx,dy)*local);
    if(auto* fruit=texture(rt,wic,it.align)){
        // The source logo includes transparent margins around its artwork.
        rt->DrawBitmap(fruit,RectF(-64,-59,58,52.49f),alpha,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    }else{
        rt->FillEllipse(Ellipse(Point2F(0,0),31,31),color(0xFFAA28,alpha));
        rt->DrawLine(Point2F(-13,0),Point2F(-4,10),color(0x321021,alpha),5);
        rt->DrawLine(Point2F(-4,10),Point2F(14,-10),ink,5);
    }
    rt->SetTransform(local);
    glint(-37,-31,.36f,8,0xFFDB82);
    glint(-46,-13,.47f,4,0xFFF3D1);
    glint(24,33,.52f,5,0xFF885C);
    glint(265,-38,1.13f,6,0xFFDE92);
    glint(-15,-17,1.29f,7,0xFFFFFF);
    rt->SetTransform(initial);
}
} // namespace intro
