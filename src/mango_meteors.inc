// Only the worker creates objects. Each slot has a unique ticket across
// cancellation, character changes and resets, even when reused during WAIT.
struct Meteor {
    Vector3 end{}, path{};
    double start=0, flight=0;
    float phase=0;
    bool targeted=false,active=false,flare=false;
    uint64_t ticket=0, model=0;
    Object rock{};
    bool burning=false;
    float checked=0, impact=1;
    Vector3 contact{};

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
uint64_t nextMeteorTicket=0;

bool ownRock(Object rock,uint64_t model) {
    return model && game::exists(rock) && game::modelOf(rock)==model &&
           ENTITY::IS_ENTITY_AN_OBJECT(rock);
}
void releaseRock(Object rock,uint64_t model,bool burning) {
    if(!ownRock(rock,model))return;
    if(burning)FIRE::STOP_ENTITY_FIRE(rock,TRUE,FALSE);
    if(!game::deleteEntity(rock) && ownRock(rock,model)) {
        ENTITY::FREEZE_ENTITY_POSITION(rock,FALSE);
        ENTITY::SET_ENTITY_COLLISION(rock,TRUE,TRUE,FALSE);
        ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&rock));
    }
}
void clearMeteor(Meteor& m) {
    releaseRock(m.rock,m.model,m.burning);
    m={};
}
bool enabled(const Meteor& m) {
    return m.flare ? opt.form==2 : m.targeted ? opt.meteorGun : opt.shower;
}
void spawnMeteor(Meteor& slot) {
    // All models come from the player's game. Try a dynamic stone if the
    // coastal rocks are missing or the current map refuses a static prop.
    static const uint64_t rocks[]={
        util::modelKey("rock_single_coast_lrg_01"),
        util::modelKey("rock_single_coast_lrg_02"),
        util::modelKey("rock_field_stone_single_01a_dyn")
    };
    const auto ticket=slot.ticket=++nextMeteorTicket;
    const auto owner=run.owner;
    const auto origin=slot.position(0.f);
    const int first=slot.phase<.5f ? 0 : 1;
    if(!jobs::post("Meteor", [=,&slot] {
        auto current=[&] {
            return slot.ticket==ticket && enabled(slot) && owner==game::me() && ready(owner) &&
                   util::now()-slot.start<2.5;
        };
        for(int i=0;i<3 && current();++i) {
            const auto key=rocks[i==2 ? 2 : first^i];
            if(!game::modelValid(key))continue;
            Object rock{};
            const bool loaded=game::loadModel(key,900);
            if(loaded && current())spawnObject(key,origin,&rock);
            game::releaseModel(key);
            if(!ownRock(rock,key))continue;
            // loadModel and spawnObject can both yield to the menu fiber.
            if(!current()) { releaseRock(rock,key,false); return; }
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(rock,TRUE,TRUE);
            ENTITY::SET_ENTITY_COLLISION(rock,FALSE,FALSE,FALSE);
            ENTITY::FREEZE_ENTITY_POSITION(rock,TRUE);
            if(game::nativeOk(0x58378840A04BF80Full))ENTITY::SET_ENTITY_LOD_DIST(rock,500);
            ENTITY::SET_ENTITY_VISIBLE(rock,TRUE);
            slot.rock=rock;
            slot.model=key;
            slot.start=std::max(slot.start,util::now());
            slot.burning=game::nativeOk(0x5BB297DD3B238BE7ull) && game::nativeOk(0x3BF3E1677C6F8AE2ull);
            if(slot.burning)FIRE::START_ENTITY_FIRE(rock,float(slot.flight)+1.f,0,0);
            return;
        }
        if(slot.ticket==ticket) {
            util::log("Meteor: no rock spawned, strike cancelled");
            clearMeteor(slot);
        }
    }))clearMeteor(slot);
}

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
            // Keep the entire arc in range of a streamed world object.
            const float altitude=110.f+randomUnit()*35.f;
            const float depth=170.f+randomUnit()*35.f;
            const float tilt=(run.rainIndex%2==0?1.f:-1.f)*(.25f+.18f*randomUnit());
            path=game::vec(depth*(forward.x+tilt*forward.y),depth*(forward.y-tilt*forward.x),altitude);
        }
        const double seconds=flare?.94:targeted?1.48:6.2+randomUnit()*1.3;
        m={at,path,now,seconds,randomUnit(),targeted,true,flare};
        m.contact=at;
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
// Probe short stretches of static map geometry ahead, rather than doing
// a synchronous raycast per frame or letting a fast rock skip a rooftop.
void checkPath(Meteor& m,float t) {
    if(t<m.checked || m.checked>=1.f || m.impact<1.f)return;
    const float next=std::min(1.f,t+float(.28/m.flight));
    const auto a=m.position(m.checked),b=m.position(next);
    Vector3 hit{};
    if(game::traceSegment(a,b,1,m.rock,&hit) && sane(hit)) {
        const float span=game::dist(a,b),d=game::dist(a,hit);
        if(span>.001f && d+game::dist(hit,b)<=span+.1f) {
            m.impact=m.checked+(next-m.checked)*std::min(1.f,d/span);
            m.contact=hit;
        }
    }
    m.checked=next;
}
void meteors(Vector3 center,double now) {
    for(auto& m:sky)if(m.active) {
        if(!enabled(m)) { clearMeteor(m); continue; }
        const double age=now-m.start;
        if(age<0)continue;
        if(!m.rock.valid()) {
            if(age>2.5)clearMeteor(m);
            else if(!m.ticket)spawnMeteor(m);
            continue;
        }
        if(!ownRock(m.rock,m.model) || age>m.flight+.45) {
            clearMeteor(m);
            continue;
        }
        const float t=float(age/m.flight);
        checkPath(m,t);
        if(t>=m.impact) {
            const auto at=m.contact;
            const float distance=game::dist(center,at);
            clearMeteor(m);
            if(distance>=10.f && distance<220.f)
                FIRE::ADD_EXPLOSION(at,0,1.15f,TRUE,FALSE,.36f);
            continue;
        }
        const auto head=m.position(t);
        const float spin=m.phase*6.283185f+float(age)*2.1f;
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(m.rock,head,TRUE,TRUE,FALSE,-1.f);
        if(game::nativeOk(0x0121BBE16337CEB2ull))
            ENTITY::SET_ENTITY_ROTATION(m.rock,game::vec(spin,spin*.7f,-spin*.38f),2,TRUE);
        // Light the surroundings along the wake. Flames belong to the
        // moving entity and are extinguished before releasing that object.
        light(head,255,104,22,18.f,8.f);
        if(age>.16)light(m.position(t-float(.16/m.flight)),255,64,10,10.f,3.f);
    }
}
