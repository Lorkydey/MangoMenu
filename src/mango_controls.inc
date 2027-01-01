// Menu-only controls. All dimensions follow the overlay's font metrics, so
// the same controls work at the user's zoom, on ultrawide and in the editor.
namespace controls {
void rounded(float x,float y,float w,float h,float radius,uint32_t color) {
    // The bridge accepts rectangles. Use five non-overlapping bands, with
    // shared snapped edges, instead of allocating a texture for each width.
    const float r=std::min({radius,h*.5f,w*winAspect()*.5f});
    if (r*menuScale<PY(2)) { rect(x,y,w,h,color); return; }
    const float a=r*.28f,b=r*.70f;
    const float u=r*.50f/winAspect(),v=r*.13f/winAspect();
    rect(x+u,y,w-2*u,a,color);
    rect(x+v,y+a,w-2*v,b-a,color);
    rect(x,y+b,w,h-2*b,color);
    rect(x+v,y+h-b,w-2*v,b-a,color);
    rect(x+u,y+h-a,w-2*u,a,color);
}
void keycap(const std::string& key,float x,float cy,float width,float font,bool active=false) {
    const float h=font*1.50f;
    rounded(x,cy-h*.5f,width,h,font*.28f,active?accent():0xFFFFFF16);
    text(key,x+width*.5f,cy,font,active?0x171411FF:th::TextDim,1);
}
int categoryIcon(const std::string& key,bool active) {
    struct Icon {const char* key; const char* file; int normal=-2,selected=-2;};
    static Icon icons[]={{"Player","player"},{"Vehicles","vehicles"},{"Weapons","weapons"},
        {"Appearance","looks"},{"World","world"},{"FUN","fun"},{"Quick Access","quick"},
        {"Mango Manager","manager"},{"Settings","settings"},{"","group"}};
    for (auto& icon:icons) {
        if (*icon.key && key!=icon.key) continue;
        int& id=active?icon.selected:icon.normal;
        if (id==-2) id=loadTexture(std::string("themes/graphite/")+(active?"amber-":"")+icon.file+".png");
        return id;
    }
    return -1;
}
void category(const std::string& key,int ordinal,float x,float cy,bool selected) {
    const int icon=categoryIcon(key,selected);
    const float h=th::TextRow*1.14f;
    if (icon>=0 && !(ordinal<=9 && !g_usingPad && modsNow()==kModCtrl && !g_pick)) {
        menuImage(icon,x,cy-h*.5f,h/winAspect(),h,g_alpha);
    } else keycap(std::to_string(ordinal),x,cy,th::TextRow*1.25f/winAspect(),th::TextSmall,selected);
}
void masthead(float x,float y,float w,int logo) {
    const float cy=y+th::BannerH*.5f;
    const bool shortcuts=settings.showHints && !g_usingPad && !draft.active && !g_pick &&
                         !g_capturing && !g_text.active && w*winAspect()>.30f;
    const float band=shortcuts?w*.52f:w*.78f;
    const float lh=std::min(th::BannerH*.72f,band*winAspect()/4.6f);
    const float u=lh/winAspect();
    const float cx=shortcuts ? x+th::PadX+u*2.15f : x+w*.5f;
    if (logo>=0) {
        const int fruit=fruitTexture();
        if (fruit>=0) menuImage(fruit,cx-2.27f*u,cy-.54f*lh,1.15f*u,1.06f*lh,g_alpha);
        menuImage(logo,cx-1.48f*u,cy-.50f*lh,3*u,lh,g_alpha);
        text("M E N U",cx+1.42f*u,cy+.15f*lh,lh*.185f,0xFFF6E7FF,0);
    } else {
        text("MANGO  MENU",cx,cy,std::min(lh*.44f,band*winAspect()*.12f),th::TextSel,1);
    }
    if (!shortcuts) return;
    const float font=std::min(th::TextSmall,w*winAspect()*.033f);
    const float keyW=estW("Ctrl+F",font)+font*1.1f/winAspect();
    const float right=x+w-th::PadX;
    const float gap=font*.72f/winAspect();
    const auto label=fit(i18n::tr("Search"),w*.38f-keyW-gap*3.f,font);
    const float left=right-keyW-gap-estW(label,font);
    static const int search=loadTexture("themes/graphite/search.png");
    const float iconH=font*1.2f;
    rounded(left-gap*3.5f,cy-iconH,right-left+gap*4.f,iconH*2.f,iconH*.35f,0x101419DE);
    if (search>=0) menuImage(search,left-gap*2.7f,cy-.5f*iconH,iconH/winAspect(),iconH,g_alpha);
    keycap("Ctrl+F",right-keyW,cy,keyW,font);
    text(label,right-keyW-gap,cy,font,th::Text,2);
}
void selection(float x,float y,float w,float h,uint32_t color) {
    const float inset=std::min(th::PadX*.42f,h*.24f/winAspect());
    const float pad=h*.05f;
    rounded(x+inset,y+pad,w-2*inset,h-2*pad,h*.12f,WithA(color,0x25));
    rounded(x+inset,y+h*.25f,h*.08f/winAspect(),h*.50f,h*.04f,color);
}
// The bridge snaps neither edge of drawRect. Align the rows in device
// pixels, but keep the ends fractional for Direct2D's subpixel coverage.
// Only the two diameters need a cache, independent of theme and row count.
struct SwitchMask {
    int diameter=0;
    std::vector<float> inset;
    void resize(int size) {
        if (diameter==size) return;
        diameter=size;
        inset.resize((size+1)/2);
        const float radius=size*.5f;
        for (int row=0; row<int(inset.size()); ++row) {
            float width=0.f;
            // Integrate over each row, including the steep ends of the arc.
            constexpr int samples=8;
            for (int i=0;i<samples;++i) {
                const float y=radius-(row+(i+.5f)/samples);
                width+=std::sqrt(std::max(0.f,radius*radius-y*y));
            }
            inset[row]=radius-width/samples;
        }
    }
    void paint(float left,int top,int width,uint32_t color) const {
        color=Faded(color);
        if (!(color&255)) return;
        const float dx=PX(1),dy=PY(1);
        for (int row=0;row<diameter;++row) {
            const float edge=inset[std::min(row,diameter-1-row)];
            drawRect((left+edge)*dx,(top+row)*dy,(width-2*edge)*dx,dy,color);
        }
    }
};

struct ToggleMotion {
    const bool* value=nullptr;
    double last=0;
    float position=0;
};
float toggle(const bool* state,float right,float cy,int slot,double now) {
    // Bind motion to visible rows. Scrolling or changing pages never animates
    // a different setting from the previous control's position.
    static ToggleMotion motion[20];
    auto& anim=motion[std::clamp(slot,0,19)];
    const bool on=*state;
    const float to=on?1.f:0.f;
    const double dt=now-anim.last;
    if (anim.value!=state || dt<0 || dt>.18) anim.position=to;
    else if (anim.position!=to) {
        anim.position+=(to-anim.position)*(1.f-std::exp(-float(dt)*24.f));
        if (std::abs(to-anim.position)<.01f) anim.position=to;
    }
    anim.value=state;
    anim.last=now;

    const float height=std::min(th::TextRow*1.075f,th::RowH*.55f);
    const int h=std::clamp(int(std::round(height*menuScale*g_winH)),5,160);
    const int w=int(std::round(h*1.85f));
    const int pad=std::max(1,int(std::round(h*.135f)));
    const int d=h-2*pad;
    const float x=std::round(right*menuScale*g_winW)-w;
    const int top=int(std::round(cy*menuScale*g_winH-h*.5f));
    const float v=anim.position;
    static SwitchMask track,thumb;
    track.resize(h);
    thumb.resize(d);
    track.paint(x,top,w,LerpColor(th::TrackOff,th::On,v));
    thumb.paint(x+pad+v*(w-h),top+pad,d,LerpColor(th::Text,0x103124FF,v));

    const auto label=i18n::tr(on?"ON":"OFF");
    const float tx=x/(g_winW*menuScale);
    const float gap=th::TextSmall*.72f/winAspect();
    text(label,tx-gap,cy,th::TextSmall,on?th::On:th::Off,2);
    return tx-2*gap-estW(label,th::TextSmall);
}
void input(float x,float y,float w,double now) {
    const float pad=th::PadX, font=th::TextRow;
    const float h=.122f, width=w-2*pad, left=x+pad;
    rect(x,y,w,h,WithA(th::TitleBar,255));
    rect(x,y,w,PY(2),accent());
    text(fit(g_text.prompt,width*.73f,th::TextSmall),left,y+h*.19f,th::TextSmall,th::Text,0);
    const float limit=PadKeyboard::limit;
    text(util::fmt("%d / %d",int(g_text.value.size()),int(limit)),left+width,y+h*.19f,
         th::TextSmall,g_text.value.size()>=size_t(limit)?accent():th::TextMuted,2);
    rounded(left,y+h*.35f,width,h*.33f,h*.045f,0xFFFFFF10);
    std::string tail=g_text.value;
    const float room=width-2*pad;
    for (size_t pos=0;pos<g_text.value.size() && estW(tail,font)>room;) {
        nextCp(g_text.value,pos);
        tail="…"+g_text.value.substr(pos);
    }
    const float cx=left+pad*.76f,cy=y+h*.51f;
    text(tail,cx,cy,font,th::TextSel,0);
    if (std::fmod(now,1.)<.56) rect(cx+estW(tail,font)+PX(2),cy-font*.52f,PX(2),font*1.04f,accent());
    const auto tip=i18n::tr("Type, Enter to save, Esc to cancel");
    text(fit(tip,width,th::TextFooter),left,y+h*.83f,th::TextFooter,th::TextDim,0);
}
} // namespace controls
