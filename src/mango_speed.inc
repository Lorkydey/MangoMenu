// Included in fun.cpp beside the other local story effects.
namespace speed {
using Trial=mango_speed::Trial;
struct Runner {
    bool on=false, trail=true;
    int multiplier=5;
    Ped owner{};
    Vector3 last{};
    bool sample=false;
} runner;
struct Drive {
    bool on=false, explosive=false;
    int minimum=60, seconds=90;
    Ped driver{};
    Vehicle car{};
    uint64_t model=0;
    Trial trial{};
} drive;

bool clearScene(Ped p){
    return ready(p) && !spooner::active() && !wardrobe::fittingCamera() &&
        !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() && !CAM::IS_SCREEN_FADED_OUT() &&
        !CAM::IS_SCREEN_FADING_OUT() && !CAM::IS_SCREEN_FADING_IN() &&
        (!game::nativeOk(0x93551A734004CA67ull) || PLAYER::IS_PLAYER_PLAYING(game::player()));
}
bool paused(){
    return ui::isOpen() || ui::textInputActive() || ui::capturingKey() ||
        mango_manager::overlayOpen() || !ui::padReachesMenu();
}
void release(){
    if(game::exists(runner.owner) && player::state().runSpeed<=1.001f &&
       (runner.owner!=run.owner || (!opt.form && !opt.sprint)))
        PED::SET_PED_MOVE_RATE_OVERRIDE(runner.owner,1.f);
    runner.owner={};runner.sample=false;
}
void stopRunner(){
    release();
    runner.on=false;
}
void runTick(){
    if(!runner.on)return;
    if(!mango_manager::enabled(mango_manager::SuperSpeed))return stopRunner();
    const Ped p=game::me();
    if(runner.owner.valid() && p!=runner.owner)release();
    if(paused() || !clearScene(p) || !PED::IS_PED_ON_FOOT(p) || !TASK::IS_PED_SPRINTING(p) ||
       ENTITY::IS_ENTITY_IN_AIR(p) || PED::IS_PED_RAGDOLL(p) || PED::IS_PED_SHOOTING(p) || aiming())
        return release();
    // player::runBoost owns force, collision and jump limits. Never add a
    // second impulse on top of Rocket Run, Colossus or Player > Run Speed.
    runner.owner=p;
    if(!runner.trail || ui::hidden() || ENTITY::GET_ENTITY_SPEED(p)<10.f){
        runner.sample=false;
        return;
    }
    const auto at=game::coords(p);
    if(!sane(at)){runner.sample=false;return;}
    if(runner.sample && game::dist(at,runner.last)<5.f){
        light(step(at,game::vec(0,0,-1),.6f),255,153,51,1.9f,2.1f);
        light(step(runner.last,game::vec(0,0,-1),.6f),255,65,41,1.3f,1.2f);
    }
    runner.last=at;runner.sample=true;
}
void disarm(){
    drive.on=drive.explosive=false;
    drive.driver={};drive.car={};drive.model=0;
    drive.trial={};
}
void cancel(){
    if(drive.on || drive.driver.valid())util::notify("Challenge stopped");
    disarm();
}
bool stillDriving(){
    return drive.driver==game::me() && clearScene(drive.driver) && game::exists(drive.car) &&
        !ENTITY::IS_ENTITY_DEAD(drive.car) && drive.car==game::vehicle() && game::driverSeat() &&
        drive.model && drive.model==game::modelOf(drive.car);
}
void arm(){
    if(!drive.on || !mango_manager::require(mango_manager::DontStopDriving))return disarm();
    drive.driver=game::me();
    drive.car=game::vehicle();
    drive.model=game::exists(drive.car)?game::modelOf(drive.car):0;
    if(!stillDriving()){
        disarm();
        return util::notify("Take the driver's seat first.");
    }
    drive.trial={};
}
void drawTrial(float kmh){
    const auto& t=drive.trial;
    const bool waiting=!t.started, low=t.state==Trial::Warning;
    const auto color=low?0xFF6950FFu:waiting?0xFFB457FFu:0x65E8B4FFu;
    const uint32_t total=low?Trial::graceMs:waiting?Trial::launchMs:1000u*drive.seconds;
    const uint32_t left=total-(low?t.slow:waiting?t.launch:t.elapsed);
    const auto label=i18n::tr(low?"Speed up!":waiting?"Reach target":"Don't Stop Driving");
    const auto value=util::fmt("%.0f / %d km/h    %.1f s",kmh,drive.minimum,left*.001);
    constexpr float x=.328f, y=.122f, width=.344f;
    ui::rect(x,y,width,.046f,0x10121AEC);
    ui::rect(x,y+.046f,width,.004f,0x2F3342EC);
    ui::rect(x,y+.046f,width*(float(left)/total),.004f,color);
    ui::text(ui::fitText(label,width-ui::textWidth(value,.016f)-.03f,.016f),x+.01f,y+.014f,.016f,color,0);
    ui::text(value,x+width-.01f,y+.014f,.016f,0xFFFFFFFF,2);
}
void driveTick(){
    if(!drive.on)return;
    if(!mango_manager::enabled(mango_manager::DontStopDriving))return disarm();
    if(!stillDriving())return cancel();
    if(paused()){drive.trial.pause();return;}
    const float kmh=3.6f*ENTITY::GET_ENTITY_SPEED(drive.car);
    const auto result=drive.trial.advance(uint32_t(MISC::GET_GAME_TIMER()),kmh,drive.minimum,drive.seconds);
    if(result==Trial::Cancelled)return cancel();
    if(result==Trial::Won || result==Trial::Failed){
        const auto car=drive.car;
        const bool explode=result==Trial::Failed && drive.explosive && stillDriving();
        disarm(); // no callbacks or queued jobs can detonate a later vehicle
        if(explode)VEHICLE::EXPLODE_VEHICLE(car,TRUE,FALSE,Entity{});
        return util::notify(result==Trial::Won?"Challenge complete":"Challenge failed");
    }
    if(!ui::hidden())drawTrial(kmh);
}
int runnerPage(){
    const int id=ui::create("Super Speed","mx_super_speed");
    auto& m=ui::get(id);
    m.remember=false;
    m.toggle("Super Speed",&runner.on,"Sprint to boost. Release sprint to slow down.",[]{
        if(!runner.on || !mango_manager::require(mango_manager::SuperSpeed))stopRunner();
    }).noSave()
     .integer("Sprint multiplier",&runner.multiplier,2,5,1,"%dx","Only boosts your sprint.")
     .toggle("Speed trail",&runner.trail,"Light up the ground while sprinting.");
    return id;
}
int drivePage(){
    const int id=ui::create("Don't Stop Driving","mx_dont_stop_driving");
    auto& m=ui::get(id);
    m.remember=false;
    auto change=[] {if(drive.on)cancel();};
    m.toggle("Start challenge",&drive.on,"Reach the target in 15 seconds. Below it, you have 5 seconds to recover.",arm).noSave()
     .integer("Minimum speed",&drive.minimum,30,150,10,"%d km/h","Changing the rules stops the run.",change)
     .integer("Duration",&drive.seconds,30,300,30,"%d s","Changing the rules stops the run.",change);
    if(game::nativeOk(0x13A896288A231261ull))
        m.toggle("Explode on failure",&drive.explosive,"Destroys your vehicle if you fail. Next run only.",change).noSave();
    return id;
}
}
