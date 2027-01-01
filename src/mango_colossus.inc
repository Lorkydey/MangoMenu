// Local Colossus moves. No collision, attachment or gravity flags are written to vehicles.
// Releasing a grip always just stops steering the car. The simulation owns its motion.
enum Move { Grab, Clap, Rush, Ultimate, Drop };
constexpr int keys[] = {'H','J','K','L'};
constexpr int combos[] = {0x8100,0x4100,0x2100,0x1100};  // LB plus Y, X, B, A.
bool hints = true, shortcuts = true;
struct Hand {
    Vehicle car{};
    uint64_t model = 0;
    double until=0,began=0,wind=0,push=0,last=0;
    float bottom=.84f,radius=2.65f,raised=0;
    double lower=0;
    float dropFloor=-.83f;
    bool floorChecked=false;
    Vector3 source{},previous{},placeDir{};
};
struct Powers {
    Hand hand{};
    atlas::Action action=atlas::Action::None;
    double since=0,duration=0,clapAt=0;
    bool entered=false;
    double nextClap = 0, nextRush = 0, burst = 0, nextRam = 0, diveUntil = 0;
    double finisher = 0, last = 0;
    float charge = 100.f;
    Vector3 center{};
} power;

void charge(float add) { power.charge = std::min(100.f, power.charge + add); }

Vector3 look(Ped owner) {
    auto d = game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));
    float l = std::hypot(d.x, d.y);
    if (!sane(d) || l < .05f) {
        const float h = game::heading(owner);
        return game::vec(-std::sin(h), std::cos(h), 0);
    }
    return game::vec(d.x/l, d.y/l, std::clamp(d.z, -.42f, .8f));
}
bool mobile(Ped p) {
    return PED::IS_PED_ON_FOOT(p) && !player::state().freeze && !PED::IS_PED_SWIMMING(p) &&
           !PED::IS_PED_CLIMBING(p) && !PED::IS_PED_RAGDOLL(p) && !PED::IS_PED_DEAD_OR_DYING(p, TRUE);
}
bool looseCar(Vehicle v) {
    if (!game::exists(v) || !ENTITY::IS_ENTITY_A_VEHICLE(v) || v == game::vehicle() ||
        ENTITY::IS_ENTITY_DEAD(v) || ENTITY::IS_ENTITY_ATTACHED(v) ||
        ENTITY::GET_ENTITY_POPULATION_TYPE(v)==7) return false;
    for (const auto& jet : planes) if (jet.entity == v) return false;
    return !VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,-1).valid() &&
           VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(v)==0;
}
void animate(atlas::Action action,double now,double seconds) {
    power.action=action;
    power.since=now;
    power.duration=seconds;
    atlas::send(action);
}
void releaseHand() {
    if(power.hand.car.valid()){
        power.duration=0;
        atlas::send();
    }
    power.hand={};
}
bool gripValid(Vector3 at,double now) {
    auto& h=power.hand;
    if(now>h.until || !looseCar(h.car) || game::modelOf(h.car)!=h.model ||
       !(game::dist(at,game::coords(h.car))<10.f)) {
        releaseHand();
        return false;
    }
    return true;
}
constexpr double liftSeconds=1.36;
void putDown(double now) {
    auto& h=power.hand;
    if(!h.car.valid() || h.lower)return;
    // Before the car moves overhead it can simply settle on its own wheels.
    if(h.raised<.52f || !ready(run.owner)){releaseHand();return;}
    h.placeDir=look(run.owner);
    if(!sane(h.placeDir)){releaseHand();return;}
    h.placeDir.z=0;
    h.wind=h.push=0;
    h.lower=h.raised>=1.f?now:std::max(now,h.began+liftSeconds);
    h.until=std::max(h.until,h.lower+liftSeconds+.1);
}
void lift(Ped p,Vector3 at,double now) {
    auto& h=power.hand;
    auto d=look(p);
    if(!sane(d))return;
    if(h.car.valid()) {
        if(!gripValid(at,now) || h.wind>0 || h.lower)return;
        // A second press during the hoist queues the throw, never a launch
        // from the street. Track the crosshair until the hands extend.
        h.wind=std::max(now,h.began+liftSeconds);
        h.until=std::max(h.until,h.wind+1.8);
        return;
    }
    if(power.clapAt || power.diveUntil || power.finisher)return;
    float best=100;
    for(auto car:game::vehiclesNear(p,16)) {
        if(!looseCar(car))continue;
        auto pos=game::coords(car);
        float distance=game::dist(at,pos);
        if(!sane(pos) || distance>5.25f || distance<.3f || std::fabs(pos.z-at.z)>2.1f)continue;
        if(game::nativeOk(0x5ACC207E04945AEFull) && ENTITY::GET_ENTITY_SPEED(car)>3.5f)continue;
        float alignment=((pos.x-at.x)*d.x+(pos.y-at.y)*d.y)/distance;
        float score=distance+(1.f-alignment)*4.f;
        if(alignment<.48f || score>=best)continue;
        auto model=game::modelOf(car);
        if(!model)continue;
        float bottom=.84f,radius=2.65f;
        if(game::nativeOk(0x2FAB58182347222Aull)) {
            alignas(16) float mn[8]{},mx[8]{};
            vh::invoke<void>(0x2FAB58182347222Aull,model,reinterpret_cast<Any>(mn),reinterpret_cast<Any>(mx));
            if(mx[0]-mn[0]>3.5f || mx[1]-mn[1]>7.8f || mx[2]-mn[2]>3.6f)continue;
            if(mn[2]<-.22f && mn[2]>-2.2f)bottom=-mn[2];
            const float size=std::hypot(std::max(std::fabs(mx[0]),std::fabs(mn[0])),
                                        std::max(std::fabs(mx[1]),std::fabs(mn[1])));
            if(size>1.f && size<4.6f)radius=size;
        }
        h={};
        h.car=car;h.model=model;h.began=now;h.until=now+25.;
        h.source=pos;h.bottom=bottom;h.radius=radius;h.last=now;h.previous=at;best=score;
    }
    if(!h.car.valid()) {util::notify("Face a parked, empty car within 5 m");return;}
    if(game::nativeOk(0xD557018F55A58131ull))
        PED::SET_PED_DESIRED_HEADING(p,std::atan2(at.x-h.source.x,h.source.y-at.y));
    animate(atlas::Action::Hoist,now,liftSeconds);
}
void steer(Ped p,Vector3 at,double now) {
    auto& h=power.hand;
    if(!h.car.valid() || !gripValid(at,now))return;
    const auto car=h.car;
    const auto pos=game::coords(car);
    const auto dir=look(p);
    if(!sane(pos) || !sane(dir)) {releaseHand();return;}
    const bool lowering=h.lower && now>=h.lower;
    const float t=lowering?1.f-atlas::sat(float((now-h.lower)/liftSeconds)):
                           atlas::sat(float((now-h.began)/liftSeconds));
    h.raised=t;
    if(lowering) {
        if(t<=.12f){releaseHand();return;}
        atlas::send(atlas::Action::Lower,1.f-t);
        // Clear the player's head before descending. Keep the target in
        // front even if walking; gravity settles the last few centimetres.
        h.source=step(at,h.placeDir,h.radius+.92f);
        if(t<.68f && !h.floorChecked){
            float ground=0;
            if(game::groundZ(h.source,&ground) && std::abs(ground-at.z)<2.5f)
                h.dropFloor=ground-at.z+.12f;
            h.floorChecked=true;
        }
        h.source.z+=h.bottom+h.dropFloor;
    }
    else if(t<1)atlas::send(atlas::Action::Hoist,t);
    else atlas::send(atlas::Action::Carry,1);
    float swing=0.f;
    if(h.wind>0 && now>=h.wind) {
        const double wind=now-h.wind;
        if(game::nativeOk(0xD557018F55A58131ull))
            PED::SET_PED_DESIRED_HEADING(p,std::atan2(-dir.x,dir.y));
        const bool held=ui::keyDown('H') && !ui::isOpen();
        if(!h.push && ((!held && wind>=.19) || wind>=1.15))h.push=now;
        if(h.push) {
            swing=atlas::sat(float((now-h.push)/.18));
            if(swing>=1) {
                const float extra=atlas::sat(float(h.push-h.wind-.19));
                const float speed=(opt.form==1?54.f:46.f)+extra*26.f;
                const float pitch=std::clamp(dir.z+.095f,-.2f,.96f);
                const float k=speed/std::sqrt(1.f+pitch*pitch);
                ENTITY::SET_ENTITY_VELOCITY(car,game::vec(k*dir.x,k*dir.y,k*pitch));
                h={};charge(18);
                animate(atlas::Action::Launch,now-.36,.60);
                atlas::send(atlas::Action::Launch,.6f);
                return;
            }
        }
        atlas::send(atlas::Action::Launch,h.push?.30f+.30f*swing:.30f*atlas::sat(float(wind/.19)));
    }
    // Clear the bonnet vertically before the centre of mass comes over the
    // shoulders. Blend toward the animated palms once both arms are extended.
    auto goal=step(at,dir,.18f);
    goal.z=at.z+1.96f;
    Vector3 palms{};
    if(t>.62f && bodyshape::palmCenter(&palms) && sane(palms) && game::dist(at,palms)<3.8f &&
       palms.z-at.z>.9f && palms.z-at.z<3.3f){
        float w=atlas::ease((t-.62f)/.38f);
        goal=step(goal,step(palms,goal,-1.f),w);
        goal.z+=.09f*w;
    }
    goal.z+=h.bottom;
    auto raised=h.source;
    raised.z+=(goal.z-h.source.z)*atlas::ease((t-.14f)/.55f);
    const float across=atlas::ease((t-.52f)/.48f);
    goal=step(raised,step(goal,raised,-1.f),across);
    goal=step(goal,game::vec(dir.x,dir.y,.18f),.65f*atlas::ease(swing));
    float dt=std::clamp(float(now-h.last),.005f,.12f);
    auto follow=step(at,h.previous,-1.f);
    h.last=now;h.previous=at;
    // Velocity matching keeps the vehicle in the hands when walking. No
    // attachment flags or changes to collisions/gravity survive a release.
    const float rate=std::min(13.f,.86f/dt);
    auto vel=step(Vector3{},step(goal,pos,-1.f),rate);
    if(game::dist(follow,Vector3{})<1.6f)vel=step(vel,follow,across/dt);
    vel.z+=.5f*9.81f*dt;
    if(t<.12f)return;
    if(!sane(vel)){releaseHand();return;}
    float k=18.f/std::max(18.f,game::dist(vel,Vector3{}));
    ENTITY::SET_ENTITY_VELOCITY(car,game::vec(vel.x*k,vel.y*k,vel.z*k));
    if(game::nativeOk(0x6C024422F1CAC1EAull) && t>.25f)
        ENTITY::SET_ENTITY_ANGULAR_VELOCITY(car,game::vec(0,0,0));
    light(pos,opt.form==1?45:245,opt.form==1?191:75,opt.form==1?255:24,3.f,.9f);
}
void cast(Move move, double now) {
    if (move == Drop) { putDown(now); return; }
    const auto p=game::me();
    if (!opt.form) {util::notify("Choose Atlas or Ember first");return;}
    if (!ready(p) || p!=run.owner || !mobile(p)) {util::notify("Return to gameplay on foot");return;}
    const auto at=game::coords(p);
    if (!sane(at)) return;
    const bool green=opt.form==1;
    if(move!=Grab && power.hand.car.valid()) {util::notify("H Throw    Shift + H Drop");return;}
    if(power.clapAt && move!=Clap)return;
    switch(move) {
    case Grab: lift(p,at,now);break;
    case Clap:
        if (now < power.nextClap) return;
        power.nextClap=now+1.25;
        animate(atlas::Action::Clap,now,.68);
        power.clapAt=now+.367;
        charge(12.f);
        break;
    case Rush: {
        if (now < power.nextRush) return;
        if (ENTITY::IS_ENTITY_IN_AIR(p)) {
            if (!player::canDive(p)) return;
            power.diveUntil=now+3.;
            animate(atlas::Action::Dive,now,.72);
            power.nextRush=now+.65;
            break;
        }
        auto dir=look(p);
        if (!sane(dir)) return;
        const float speed=green ? 23.f : 32.f;
        power.nextRush=now+1.4;
        power.burst=now+.38;
        animate(atlas::Action::Dash,now,.5);
        power.nextRam=now+.12;
        ENTITY::SET_ENTITY_VELOCITY(p,game::vec(dir.x*speed,dir.y*speed,1.4f));
        pulse(p,at,Pulse::Shield,6.f,100.f);
        charge(10.f);
        break;
    }
    case Ultimate:
        if (power.charge < 100.f) {util::notify("Charge  %.0f / 100",std::floor(power.charge));return;}
        power.charge=0.f;
        animate(atlas::Action::Rift,now,.86);
        if (green) {
            // Launch traffic vertically first. Disperse it on the second beat.
            pulse(p,at,Pulse::Popcorn,23.f,100.f);
            power.center=at;
            power.finisher=now+.52;
        } else {
            // Independent, limited ring. Other meteor modes keep their own slots.
            for (int i=0;i<6;++i) {
                const float a=1.04719755f*i;
                auto hit=game::vec(at.x+20.f*std::cos(a),at.y+20.f*std::sin(a),at.z);
                float z;
                if (game::groundZ(hit,&z) && std::fabs(z-at.z)<28.f) {
                    hit.z=z+.3f;
                    fall(hit,false,now+.115*i,true);
                }
            }
            pulse(p,at,Pulse::Slam,12.f,85.f);
        }
        break;
    default:break;
    }
}
void controls(Ped p, Vector3 at, double now) {
    if(!power.entered) {
        power.entered=true;
        if(!power.duration && !power.hand.car.valid())animate(atlas::Action::Rise,now,1.08);
    }
    if(power.clapAt && now>=power.clapAt) {
        if(now-power.clapAt<.4) {
            bool first=opt.form==1;
            pulse(p,at,Pulse::Slam,first?26.f:16.f,first?135.f:106.f);
            if(!first){run.impact=at;run.followUp=now+.28;}
        }
        power.clapAt=0;
    }
    if (power.last>0) charge(4.f*float(std::clamp(now-power.last,0.,.15)));
    power.last=now;
    if (power.diveUntil && (now > power.diveUntil || !player::canDive(p))) power.diveUntil=0;
    if (power.finisher && now>=power.finisher) {
        if (now-power.finisher<.45 && game::dist(at,power.center)<20.f)
            pulse(p,power.center,Pulse::Slam,32.f,160.f);
        power.finisher=0;
    }
    if (now<power.burst && now>=power.nextRam) {
        pulse(p,at,Pulse::Shield,6.f,82.f);
        power.nextRam=now+.12;
    }
    const bool show=!ui::isOpen() && !ui::textInputActive() && !ui::capturingKey();
    if (shortcuts && show) {
        for (int i=0;i<4;i++) {
            if ((ui::keyPressed(keys[i]) && !(ui::keyMods(keys[i]) & (ui::kModAlt|ui::kModCtrl))) ||
                ui::padComboPressed(combos[i])) {
                cast(i==0 && (ui::keyMods(keys[i])&ui::kModShift)?Drop:Move(i),now);
                break;
            }
        }
    }
    if(!power.hand.car.valid()) {
        if(power.duration>0 && now<power.since+power.duration)
            atlas::send(power.action,float((now-power.since)/power.duration));
        else if(power.diveUntil)atlas::send(atlas::Action::Dive,1);
        else atlas::send();
    }
    steer(p,at,now);
    if (!hints || !show || ui::hidden()) return;
    const bool green=opt.form==1;
    const unsigned tint=green ? 0x6DE6FFFF : 0xFF8559FF;
    const float w=.32f,x=.5f-w*.5f;
    drawRect(x,.905f,w,.036f,0x0C0D17DC);
    drawRect(x,.941f,w,.003f,0x3B4050F0);
    if (power.charge>0) drawRect(x,.941f,w*power.charge/100.f,.003f,tint);
    drawText(green?"ATLAS":"EMBER",x+.008f,.916f,.014f,tint,0);
    const auto status=power.charge>=100.f ? std::string("READY") : util::fmt("%d%%",int(power.charge));
    drawText(status.c_str(),x+w-.008f,.916f,.014f,tint,2);
    if (shortcuts && ui::gameplayHintsEnabled()) {
        const auto& hand=power.hand;
        const auto text=hand.lower?i18n::tr("Lowering car"):
            hand.wind>0?util::fmt("Throw %d%%   Release H",int(100*atlas::sat(float((hand.push?hand.push:now)-hand.wind-.19)/.96f))):
            hand.car.valid()?i18n::tr("H Throw   Hold H Charge   Shift+H Drop"):
            util::fmt("H Lift   J Clap   K %s   L %s",
            i18n::tr(player::canDive(p)?"Dive":"Rush").c_str(),i18n::tr(green?"Rift":"Flare").c_str());
        drawText(text.c_str(),.5f,.916f,.014f,0xFAF8F5FF,1);
    }
}
