// Read stats only while the home or player page is visible.
struct MangoVitals {
    int hp=0, hpMax=0, armor=0, armorMax=0, stars=0;
    bool valid=false;
};
void mangoVitals(float x,float y,float w,float h) {
    static MangoVitals live;
    static double next=0.;
    const double t=util::now();
    if(t>=next) {
        next=t+.25;
        live={};
        const Ped p=game::me();
        if(game::exists(p)) {
            live.hp=std::max(0,ENTITY::GET_ENTITY_HEALTH(p));
            live.hpMax=std::max(0,ENTITY::GET_ENTITY_MAX_HEALTH(p,FALSE));
            const float a=PED::VI_GET_PED_VITAL(p,1), maxA=PED::VI_GET_PED_VITAL_MAX(p,1);
            live.armor=(a>0 && a<100000.f)?int(a+.5f):0;
            live.armorMax=(maxA>0 && maxA<100000.f)?int(maxA+.5f):0;
            live.stars=std::clamp(PLAYER::GET_PLAYER_WANTED_LEVEL(p),0,6);
            live.valid=true;
        }
    }
    const float gap=w*.035f, span=(w-th::PadX*2-gap*2)/3.f;
    auto stat=[&](int i,const char* name,int value,int max,uint32_t color){
        const float left=x+th::PadX+(span+gap)*i;
        const float font=std::min(th::TextSmall,span*winAspect()*.108f);
        const float cy=y+h*.36f;
        const std::string number=!live.valid?"--":std::to_string(value);
        text(fit(i18n::tr(name),span-estW(number,font)-PX(4),font),left,cy,font,th::TextDim,0);
        text(number,left+span,cy,font,color,2);
        const float thickness=std::max(PY(2),h*.075f);
        const float barY=y+h*.72f;
        if(i==2){
            const float step=span/6;
            for(int j=0;j<6;++j)rect(left+j*step,barY,step-PX(2),thickness,j<value?color:0xFFFFFF29);
        } else {
            rect(left,barY,span,thickness,0xFFFFFF29);
            if(value>0 && max>0)rect(left,barY,span*std::min(1.f,float(value)/max),thickness,color);
        }
    };
    stat(0,"HEALTH",live.hp,live.hpMax,g_look.compact?th::On:0xB6EA52FF);
    stat(1,"ARMOR",live.armor,live.armorMax,g_look.compact?0x87BFFDFF:0x6BCEF8FF);
    stat(2,"WANTED",live.stars,6,g_look.compact?accent():0xFFB232FF);
}
