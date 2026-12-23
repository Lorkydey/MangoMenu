// Keep all world emitters in the same registry as Sandbox for reload cleanup.
namespace sandbox {
bool otherFunnel(){return g_tornado;}
void stormFx(Vector3 center,float t,float power,float radius,float height){
    static std::vector<pfx::Emitter> effects;
    if(power<=0){
        if(!effects.empty()){pfx::stopAll(effects);effects.clear();}
        return;
    }
    // A dense, low-speed spine joins the swept outer eddies. More than
    // 40 of one effect can starve the particle pool and break the trails.
    constexpr int spine=16,bands=10,skirt=4,smokes=spine+2*bands;
    constexpr float tau=6.2831853f;
    if(effects.empty()){
        const auto smoke=util::joaat("veh_engine_smoke_plane");
        const auto dirt=util::joaat("veh_air_downwash_dirt");
        const auto debris=util::joaat("veh_air_downwash_debris");
        effects.reserve(smokes+skirt);
        for(int i=0;i<spine;++i){
            const float h=(i+.5f)/spine;
            effects.push_back(pfx::make(smoke,13.5f+14.f*h*h));
        }
        for(int i=0;i<bands;++i){
            const float h=(i+.5f)/bands;
            for(int j=0;j<2;++j)effects.push_back(pfx::make(smoke,9.0f+11.5f*h*h));
        }
        for(int i=0;i<skirt;++i)effects.push_back(pfx::make(i&1?debris:dirt,i&1?2.3f:4.2f));
    }
    static const bool clip=game::nativeOk(0x25F5285564FB2B8Eull);
    static const bool scale=game::nativeOk(0x672F6C48E561E3F2ull);
    static const bool opacity=game::nativeOk(0xDCB08FAB77879189ull);
    static float lastScale=-1;
    const float growth=.13f+.87f*power;
    const bool resizing=std::abs(lastScale-growth)>.05f || (growth==1.f && growth!=lastScale);
    if(resizing)lastScale=growth;
    auto place=[&](int i,Vector3 at){
        auto& fx=effects[i];
        const int last=fx.h;
        pfx::place(fx,at);
        if(fx.h<=0)return;
        if(clip && last!=fx.h)GRAPHICS::SET_PARTICLE_FX_LOOPED_FAR_CLIP_DIST(fx.h,340.f);
        // Sky and street light should show through the rotating edges.
        if(opacity && last!=fx.h && i<smokes)
            GRAPHICS::SET_PARTICLE_FX_LOOPED_ALPHA(fx.h,i<spine?.64f:.58f);
        if(scale && (last!=fx.h || resizing))GRAPHICS::SET_PARTICLE_FX_LOOPED_SCALE(fx.h,fx.scale*growth);
    };
    auto spiral=[&](float h,float ring,float a){
        // The tall, bent neck trails the foot. The upper collar rolls
        // more slowly than the fast, compact dust funnel at street level.
        const float lean=radius*h*(.25f+.18f*std::sin(.58f*t+3.1f*h));
        const float bend=radius*h*.21f*std::cos(.72f*t-4.1f*h);
        return game::vec(center.x+lean+ring*std::cos(a),center.y+bend+ring*std::sin(a),
                         center.z+.4f+h*height);
    };
    for(int i=0;i<spine;++i){
        const float h=(i+.5f+.21f*std::sin(t*1.58f+i*.81f))/spine;
        const float a=2.27f*t-9.3f*h;
        place(i,spiral(h,radius*(.025f+.087f*h*h),a));
    }
    for(int i=0;i<bands;++i){
        const float level=(i+.5f)/bands;
        for(int j=0;j<2;++j){
            const float h=level+.044f*std::sin(t*2.35f-6.2f*level+j*3.14f);
            const float ring=radius*(.125f+.18f*h+.39f*h*h*h)*(1.f+.047f*std::sin(t*1.8f+i));
            // Keep the spiral phase bounded. Linear shear winds up into
            // unrelated puffs after several revolutions.
            const float a=1.94f*t+j*tau*.5f-6.4f*h+.81f*std::sin(.89f*t-2.8f*h);
            place(spine+i*2+j,spiral(h,ring,a));
        }
    }
    for(int i=0;i<skirt;++i){
        const float a=t*2.55f+tau*i/skirt;
        const float ring=radius*(.31f+.064f*std::sin(3.f*t+i));
        place(smokes+i,spiral(.006f,ring,a));
    }
}
} // namespace sandbox
