// A single time-based path drives the world light, projected rock and wake.
// No objects or fires are left in the world. Reserve six slots for Ember.
struct Meteor {
    Vector3 end{}, path{};
    double start=0, flight=0;
    float phase=0;
    bool targeted=false,active=false,flare=false;
    Vector3 position(float t) const {
        auto p=step(end,path,1.f-t);
        if(targeted || flare)p.z=end.z+path.z*(1.f-t*(.60f+.40f*t));
        else {
            // Far above the skyline, a vertical drop looks like a stationary
            // dot. Reduce elevation throughout the approach, including at the
            // beginning, and sweep across the frame on the way down.
            const float s=1.f-t;
            p.z=end.z+path.z*s*(.30f+.70f*s);
        }
        return p;
    }
};
std::array<Meteor,14> sky{};
float randomUnit() { return float(std::rand()) / RAND_MAX; }
Vector3 horizontalView() {
    auto rot=CAM::GET_FINAL_RENDERED_CAM_ROT(2);
    if(!sane(rot))rot=CAM::GET_GAMEPLAY_CAM_ROT(2);
    return game::rotToDir(game::vec(0,0,std::isfinite(rot.z)?rot.z:0.f));
}
void fall(Vector3 at,bool targeted,double now,bool flare=false) {
    if(!sane(at))return;
    for(int i=flare?8:0;i<(flare?14:8);++i) {
        auto& m=sky[i];
        if(m.active)continue;
        // Approach from farther down the street, rather than starting
        // almost vertically above the camera and spending the fall offscreen.
        auto forward=horizontalView();
        const float side=(randomUnit()<.5f?-1.f:1.f)*(17.f+randomUnit()*12.f);
        auto path=step(game::vec(forward.y*side,-forward.x*side,0),forward,44.f+randomUnit()*24.f);
        path.z=flare?26.f:34.f;
        if(!flare && !targeted) {
            auto rot=CAM::GET_FINAL_RENDERED_CAM_ROT(2);
            float fov=CAM::GET_FINAL_RENDERED_CAM_FOV();
            if(!(fov>12.f && fov<120.f))fov=50.f;
            const float pitch=sane(rot)?rot.x*(game::rotIsDegrees()?.017453293f:1.f):0.f;
            const float angle=std::clamp(pitch+fov*.00665f,.115f,.51f);
            const float altitude=155.f+randomUnit()*55.f;
            const float depth=std::clamp(altitude/std::tan(angle),300.f,1400.f);
            const float tilt=(run.rainIndex%2==0?1.f:-1.f)*(.17f+.18f*randomUnit());
            path=game::vec(depth*(forward.x+tilt*forward.y),depth*(forward.y-tilt*forward.x),altitude);
        }
        const double seconds=flare?.94:targeted?1.48:6.2+randomUnit()*1.3;
        m={at,path,now,seconds,randomUnit(),targeted,true,flare};
        break;
    }
}
void rain(Vector3 center,double now) {
    if(now<run.nextRain)return;
    run.nextRain=now+1.85+randomUnit()*.45;
    auto forward=horizontalView();
    // Alternate the landing lanes so one close streak cannot hide the next.
    constexpr float lanes[]={.32f,-.41f,.08f,-.16f,.48f,-.31f};
    const float angle=lanes[run.rainIndex++%std::size(lanes)]+(randomUnit()-.5f)*.13f;
    const float distance=40.f+randomUnit()*32.f;
    auto at=step(center,forward,distance*std::cos(angle));
    at=step(at,game::vec(forward.y,-forward.x,0),distance*std::sin(angle));
    float ground=0;
    if(!game::groundZ(at,&ground) || std::fabs(ground-center.z)>60.f)return;
    at.z=ground+.3f;
    fall(at,false,now);
}
void trail(const Meteor& m,Vector3 head,float t,float distance) {
    auto visible=[](Vector3 p,float& x,float& y){
        return game::worldToScreen(p,&x,&y) && std::isfinite(x) && std::isfinite(y);
    };
    float x,y;
    if(!visible(head,x,y))return;
    const float aspect=std::max(1.f,ui::winAspect());
    // Measured in fractions of screen height, independent of menu zoom and DPI.
    const float size=(m.flare || m.targeted)
        ? std::clamp(2.75f/std::max(distance,1.f),.026f,.082f)*(m.flare?.78f:1.f)
        : std::clamp(.030f+3.8f/std::max(distance,1.f),.033f,.093f);
    auto sprite=[](const wchar_t* name) {
        auto path=util::dataDir()+L"xmas\\"+name;
        return util::fileExists(path)?createTexture(util::toUtf8(path).c_str()):-1;
    };
    static const int gold=sprite(L"glow_gold.png"),red=sprite(L"glow_red.png"),hot=sprite(L"dot.png");
    static const int rock[]={sprite(L"meteor_0.png"),sprite(L"meteor_1.png"),sprite(L"meteor_2.png"),
                             sprite(L"meteor_3.png"),sprite(L"meteor_4.png"),sprite(L"meteor_5.png")};
    auto dot=[aspect](float x,float y,float h,int texture,float opacity,uint32_t fallback) {
        float w=h/aspect;
        if(texture>=0)drawImage(texture,x-w*.5f,y-h*.5f,w,h,opacity);
        else drawRect(x-w*.25f,y-h*.25f,w*.5f,h*.5f,fallback);
    };
    float tx=x,ty=y;
    // Clip a partly visible wake at the screen boundary. The tip leaving
    // the frame must not cause the entire streak to disappear.
    float hi=m.targeted || m.flare?.32f:.46f,lo=0;
    for(int i=0;i<5;++i){
        float px,py;
        const float lookback=i?(hi+lo)*.5f:hi;
        if(visible(m.position(std::max(-.30f,t-lookback)),px,py)){
            lo=lookback;tx=px;ty=py;if(!i)break;
        }else hi=lookback;
    }
    const float age=t*float(m.flight);
    const float phase=m.phase+age*1.6f;
    const float pulse=1.f+.07f*std::sin(phase*16.f);
    float dx=(tx-x)*aspect,dy=ty-y,length=std::hypot(dx,dy);
    if(length>.001f){
        const float nx=-dy/length,ny=dx/length;
        const int steps=std::clamp(int(4.f*length/size)+6,10,26);
        for(int i=steps;i>=1;--i) {
            const float k=float(i)/steps;
            float drift=std::sin(phase*9.f+k*10.f)*k*size*.14f;
            float a=x+(dx*k+nx*drift)/aspect,b=y+dy*k+ny*drift;
            dot(a,b,size*(1.9f-1.42f*k),k>.43f?red:gold,.96f*(1.f-.97f*k),
                k>.43f?0xFF471529u:0xFF921C99u);
            if(k<.55f && (i&1))dot(a,b,size*(.58f-.92f*k),hot,.8f-1.36f*k,0xFFE69485u);
        }
        // Hot flecks peel away on either side as the core tumbles.
        for(int i=0;i<7;++i) {
            float k=std::fmod(phase+i*.381966f,1.f);
            float r=(i&1?1.f:-1.f)*size*(.35f+.95f*k);
            dot(x+(dx*k+nx*r)/aspect,y+dy*k+ny*r,size*(.16f-.1f*k),
                i%3?gold:hot,.95f-.75f*k,0xFFA62A9Fu);
        }
    }
    dot(x,y,size*3.35f*pulse,red,.82f,0xFF4F1344u);
    dot(x,y,size*2.15f,gold,1.f,0xFF9B1FFFu);
    const int frame=rock[int(phase*6)%6];
    dot(x,y,1.22f*size,frame>=0?frame:hot,1.f,0xFFF9BFFFu);
}
void meteors(Vector3 center,double now) {
    for(auto& m:sky)if(m.active && now>=m.start) {
        const double age=now-m.start;
        if(!(m.flare?opt.form==2:m.targeted?opt.meteorGun:opt.shower) || age>m.flight+.45) {
            m.active=false;
            continue;
        }
        if(age>=m.flight) {
            m.active=false;
            const float d=game::dist(center,m.end);
            if(d>=10.f && d<220.f)FIRE::ADD_EXPLOSION(m.end,0,1.15f,TRUE,FALSE,.36f);
            continue;
        }
        const float t=float(age/m.flight);
        const auto head=m.position(t);
        light(head,255,104,22,18.f,8.f);
        if(!ui::isOpen())trail(m,head,t,game::dist(center,head));
    }
}
