#include "kerosene.h"
#include "mango_cast.h"
#include "mango_manager.h"
#include "mango_traffic.h"
#include <cstdio>

namespace castmode {
namespace {
// A shared form is a single exact local model name. No script, path, runtime
// handle, numeric hash, user-edited catalog entry or story character is accepted.
struct Form {const char* id;const char* label;};
constexpr Form forms[]={
    {"a_c_parrot_01","Parrot"},
    {"crb_eagle_bald_m_00","Bald Eagle"},
    {"crb_flamingo_american_m_00","Flamingo"},
    {"crb_crow_american_m_00","Crow"},
    {"a_c_turkeywild_01","Wild Turkey"},
    {"crm_bear_blackamerican_m_00","Black Bear"},
    {"crm_boar_wild_m_00","Wild Boar"},
    {"crm_bobcat_florida_m_00","Florida Bobcat"},
    {"crm_cat_domestic_m_00","Domestic Cat"},
    {"crm_deer_whitetailed_m_00","Whitetail Deer"},
    {"crm_dog_retrieverlabrador_m_00","Labrador"},
    {"crm_dog_rottweiler_m_00","Rottweiler"},
    {"crm_panther_florida_m_00","Florida Panther"},
    {"crm_rabbit_cottontaileastern_m_00","Cottontail"},
    {"s_m_x_vb_policeambient_00","Patrol Officer M"},
    {"s_f_x_vb_policeambient_00","Patrol Officer F"},
    {"a_m_x_aa_rydemedriver_mixed_mixed_mid_00","RydeMe Driver M"},
    {"a_f_x_aa_rydemedriver_mixed_mixed_mid_00","RydeMe Driver F"},
    {"a_m_x_aa_tourist_casual_mixed_low_00","Tourist M"},
    {"a_f_x_aa_tourist_casual_mixed_low_00","Tourist F"}
};
const Form* findForm(const std::string& name){
    if(name.empty() || name.size()>64)return nullptr;
    for(const auto& item:forms)if(name==item.id)return &item;
    return nullptr;
}
bool same(const Entity& actor,uint64_t key){
    return actor.valid() && key && game::exists(actor) && game::modelOf(actor)==key;
}
Ped backup{};
uint64_t backupKey=0;


bool onStreet(Ped p,bool animalsAllowed=false){
    if(!game::exists(p)||!game::isPed(p)||p==game::me()||p==game::basePed()||p==backup ||
        PED::IS_PED_A_PLAYER(p)||PED::IS_PED_DEAD_OR_DYING(p,TRUE)||bodyguards::isBodyguard(p) ||
        PED::IS_PED_IN_ANY_VEHICLE(p,FALSE,FALSE,FALSE))return false;
    if(!rules::street(ENTITY::GET_ENTITY_POPULATION_TYPE(p)) && !(animalsAllowed&&game::spawnedByKerosene(p)))return false;
    if(PED::IS_PED_HUMAN(p))return !game::npcRefused(p);
    if(!animalsAllowed)return false;
    auto model=models::find(models::PEDS,game::modelOf(p));
    return model && (model->category=="Animals" || model->category.rfind("Animals/",0)==0);
}
Ped findTarget(){
    auto p=game::recentAimedPed(4.);
    if(game::exists(p) && game::dist(game::coords(p),game::coords(game::me()))<=42.f)
        return onStreet(p,true)?p:Ped{};
    const auto cam=CAM::GET_GAMEPLAY_CAM_COORD(),dir=game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));
    float best=1000.f;
    Ped choice{};
    for(auto candidate:game::nearbyPeds(42.f,40)){
        if(!onStreet(candidate,true))continue;
        auto at=game::coords(candidate);
        at.z+=PED::IS_PED_HUMAN(candidate)?.45f:0.f;
        const float d=game::dist(cam,at);
        if(d<.2f)continue;
        const float s=rules::score(d,((at.x-cam.x)*dir.x+(at.y-cam.y)*dir.y+(at.z-cam.z)*dir.z)/d);
        if(s<best){best=s;choice=candidate;}
    }
    return choice;
}
struct Actor {
    Ped controlled{};
    bool officer=false,busy=false,uniformPending=false,restorePending=false;
    unsigned token=0;
} actor;
using Stop=rules::Stop;
struct Traffic {
    Stop phase=Stop::Braking;
    double last=0,deadline=0,brakeAt=0,footSince=0,waitAt=0;
    float ceiling=0;
};
struct Shift {
    bool active=false,radio=true,bodycam=false,shortcut=true,priorView=false,viewSaved=false;
    bool backupPending=false,trafficCall=false,typeSixDriver=false,restoreEvents=false;
    int district=0;
    Vehicle car{};
    uint64_t subjectKey=0,carKey=0;
    double scan=0;
    Traffic stop{};
    Ped subject{};
    double next=0,until=0,orderUntil=0;
    int cleared=0;
    std::string task;
} shift;
void restore(){
    ++actor.token;
    actor.restorePending=false;
    if(!actor.controlled.valid()){actor.officer=false;return;}
    if(actor.controlled!=game::me() || !game::transformed()){actor.controlled={};actor.officer=false;return;}
    if(actor.busy)return;
    const auto who=actor.controlled;
    actor.busy=jobs::post("Returning to player",[who]{
        std::string why;
        if(game::me()!=who || !game::transformed() || game::restoreOriginal(&why)){
            actor.controlled={};actor.officer=false;
        }else util::notify("Retry Return to Player. %s",why.c_str());
        actor.busy=false;
    });
    // Stop All may be called with a full queue. Retry scheduling once space
    // opens. Don't retry a rejected switch inside a mission automatically.
    actor.restorePending=!actor.busy;
}
void switchTo(bool officer){
    if(actor.busy || jobs::busy())return util::notify("Wait for the current action");
    if(const char* msg=game::npcSwitchBlocked())return util::notify("%s",i18n::tr(msg).c_str());
    if(game::transformed() || wearlook::active())return util::notify("Restore your story character first");
    if(shift.active && !officer)return util::notify("End your patrol first");
    const auto target=officer?Ped{}:findTarget();
    if(!officer && !target.valid())return util::notify("Look at a street NPC or animal on foot");
    const auto who=game::me();
    uint64_t key=0;
    if(officer){
        const int lead=game::lead();
        if(lead<0)return util::notify("Restore your story character first");
        for(int i=0;i<3 && !key;++i){
            const auto candidate=util::modelKey(rules::officer(lead==0,(shift.district+i)%3));
            const auto* model=models::find(models::PEDS,candidate);
            if(model && model->state>=0 && game::modelIsPed(candidate))key=candidate;
        }
        if(!key)return util::notify("No patrol uniform available in this build");
    }else key=game::modelOf(target);
    const auto serial=++actor.token;
    actor.busy=jobs::post("Switching roles",[=]{
        struct Finish {
            ~Finish(){
                if(actor.uniformPending && !actor.officer)shift.active=false;
                actor.busy=false;actor.uniformPending=false;
            }
        } finish;
        if(serial!=actor.token || who!=game::me() || game::npcSwitchBlocked())return;
        if(!officer && (!same(target,key)||!onStreet(target,true)))return util::notify("Target unavailable");
        bool borrowed=!officer && PED::IS_PED_HUMAN(target);
        auto at=borrowed?game::coords(target):Vector3{};
        auto yaw=borrowed?game::heading(target):0.f;
        // The native NPC switch refuses animals. Use Model Changer's supported
        // animal path and leave the wildlife entity alone.
        if(!game::modelIsPed(key) || !(borrowed?game::playAsNpc(target):game::setPlayerModel(key)))
            return util::notify("This character is unavailable");
        actor.controlled=game::me();
        if(serial!=actor.token || !same(actor.controlled,key)){
            if(game::restoreOriginal())actor.controlled={};
            else util::notify("Use Return to Player to restore your character");
            return;
        }
        actor.officer=officer;
        if(officer){
            shift.priorView=firstperson::on();shift.viewSaved=true;
            if(shift.bodycam!=shift.priorView)firstperson::set(shift.bodycam);
            shift.bodycam=firstperson::on();
        }
        if(borrowed && actor.controlled==target){
            game::teleport(target,at);
            ENTITY::SET_ENTITY_HEADING(target,yaw);
        }
        if(!officer && !borrowed)animals::becameAnimal(actor.controlled);
        util::notify(officer?"Patrol uniform ready":borrowed?"Control acquired":"Animal form ready");
    });
    actor.uniformPending=actor.busy && officer;
}

bool ready(){
    return rules::available(shift.active,actor.busy,actor.officer) &&
        actor.controlled==game::me() && game::exists(actor.controlled);
}
bool checkDuty(){
    if(ready())return true;
    util::notify(actor.uniformPending?"Changing into uniform":"Go on duty first");
    return false;
}
void releaseBackup(Ped p,uint64_t key){
    if(!same(p,key)||game::me()==p || game::basePed()==p || PED::IS_PED_A_PLAYER(p))return;
    if(PED::IS_PED_IN_ANY_VEHICLE(p,FALSE,FALSE,FALSE)){
        Entity ref=p;
        ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
    }else{
        Entity e=p;game::deleteEntity(e);
    }
}
void dismiss(){
    releaseBackup(backup,backupKey);
    backup={};backupKey=0;
}
std::string patrolTitle(const std::string& model,const vpresets::Setup& kit){
    // Same vehicle_variant key as the spawner. Keep the preset hashes locale independent.
    std::string key=model+"|";
    auto append=[&](uint32_t preset){
        char hash[11];
        std::snprintf(hash,sizeof(hash),"0x%08X",static_cast<unsigned>(preset));
        if(key.back()!='|')key+=',';
        key+=hash;
    };
    if(kit.preset)append(kit.preset);
    else for(auto preset:kit.presets)append(preset);
    return i18n::name("vehicle_variant",key,kit.name);
}
void patrolFleet(ui::Menu& m){
    // The game uses police kits on ordinary models. Pick the actual service
    // entry, since the base civilian car has the very same model key.
    for(const char* id:{"stanierg2","buffalo6","granger","lowline","gauntlet4","coquette4","buffalo","riot"}){
        for(const auto& model:models::list(models::VEHICLES)){
            if(model.name!=id||model.state<0||!model.key||model.setup.empty())continue;
            const auto kit=vpresets::decode(model.setup);
            if(kit.empty()||kit.name.rfind("Police ",0)!=0)continue;
            const auto title=patrolTitle(model.name,kit);
            m.action(title,"Spawn the police version using your Vehicle Spawner settings.",[model,title]{
                if(!checkDuty())return;
                if(!vpresets::supported())return util::notify("Police equipment is unavailable on this build");
                vehicles::spawnWith(model.key,title,model.setup,{});
            }).saveAs(kit.name);
            m.items.back().mangoImage="cars/"+model.name;
            m.items.back().vehiclePreview=model.state>0?model.key:0;
            break;
        }
    }
    if(m.items.empty())m.info("No police kits","Check Police & Service in vehicles.txt.");
}
void requestBackup(){
    if(!checkDuty())return;
    if(backup.valid()){dismiss();return util::notify("Unit released");}
    if(shift.backupPending)return;
    const auto officer=game::me();
    if(game::vehicle().valid())return util::notify("Request foot patrol on foot");
    const auto key=util::modelKey(rules::officer(game::lead()==1,shift.district));
    const auto ticket=actor.token;
    shift.backupPending=jobs::post("Requesting backup",[=]{
        if(ticket!=actor.token || !ready())return;
        Ped p{};
        bool made=false;
        if(game::modelIsPed(key)){
            const bool loaded=game::loadModel(key,4000);
            if(loaded && ticket==actor.token && ready() && !game::vehicle().valid()){
                auto pos=game::offset(officer,-1.8f,-4.f,.2f);
                made=game::createHelperPed(key,pos,game::heading(officer),&p);
            }
            game::releaseModel(key);
        }
        if(ticket==actor.token)shift.backupPending=false;
        if(!made || !same(p,key) || ticket!=actor.token || !ready()){
            releaseBackup(p,key);
            if(ticket==actor.token)util::notify("No unit available");
            return;
        }
        backup=p;backupKey=key;
        TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(p,officer,game::vec(-1.5f,-1.8f,0),2.f,-1,.75f,TRUE,FALSE,FALSE,FALSE,FALSE);
        util::notify("Backup on scene");
    });
}
bool streetDriver(Ped p,Vehicle v){
    return p.valid() && p!=backup && streettraffic::driver(v,p);
}
bool driverOnFoot(){
    // This exception is scoped to the same validated driver, never to the
    // pedestrian search, possession, dispatch or a future call.
    const Ped p=shift.subject;
    if(!shift.trafficCall || !shift.typeSixDriver || p==backup || !game::exists(p))return false;
    return rules::continuingDriver(shift.typeSixDriver,game::modelOf(p)==shift.subjectKey,
        PED::IS_PED_ON_FOOT(p) && !PED::IS_PED_IN_ANY_VEHICLE(p,FALSE,FALSE,FALSE),
        streettraffic::civilian(p),ENTITY::GET_ENTITY_POPULATION_TYPE(p));
}
bool validCall(){
    if(!same(shift.subject,shift.subjectKey))return false;
    if(!shift.car.valid())return onStreet(shift.subject)||driverOnFoot();
    return same(shift.car,shift.carKey)&&streetDriver(shift.subject,shift.car);
}
void closeCall(bool completed){
    if(shift.restoreEvents && same(shift.subject,shift.subjectKey))
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(shift.subject,FALSE);
    shift.restoreEvents=false;
    if(shift.orderUntil>util::now() && validCall()){
        if(!shift.car.valid())TASK::TASK_WANDER_STANDARD(shift.subject,10.f,10);
        else if(shift.stop.phase!=Stop::Pursuit && shift.stop.phase!=Stop::Exiting)
            TASK::TASK_VEHICLE_DRIVE_WANDER(shift.subject,shift.car,10.f,786603,FALSE);
    }
    if(completed && shift.subject.valid())++shift.cleared;
    shift.trafficCall=shift.typeSixDriver=false;
    shift.stop={};
    shift.subject={};shift.car={};shift.orderUntil=0;
    shift.next=util::now()+12;shift.task.clear();
}
void takeCall(Ped p,const char* task,Vehicle car={}){
    closeCall(false);
    shift.task=task;shift.subject=p;shift.subjectKey=game::modelOf(p);
    shift.car=car;shift.carKey=car.valid()?game::modelOf(car):0;
    shift.trafficCall=car.valid();
    shift.typeSixDriver=car.valid() && ENTITY::GET_ENTITY_POPULATION_TYPE(p)==6 &&
        ENTITY::GET_ENTITY_POPULATION_TYPE(car)==6;
    shift.until=util::now()+120;
    util::notify("Dispatch / %s",i18n::tr(task).c_str());
}
void dispatch(){
    if(!checkDuty())return;
    if(shift.trafficCall)return util::notify("Release the driver first");
    shift.next=util::now()+5;
    Ped selected{};int rank=-1;
    for(auto p:game::nearbyPeds(85.f,48)){
        if(p==shift.subject||!onStreet(p))continue;
        const int priority=rules::incident(PED::IS_PED_SHOOTING(p),PED::IS_PED_IN_MELEE_COMBAT(p),
            PED::IS_PED_FLEEING(p),TASK::IS_PED_SPRINTING(p));
        if(priority>rank){rank=priority;selected=p;}
        if(rank==4)break;
    }
    if(!selected.valid())return;
    static constexpr const char* calls[]={"Welfare check","Runner","Witness fleeing","Street fight","Shots fired"};
    takeCall(selected,calls[rank]);
}
void signalDriver(){
    auto& t=shift.stop;
    if(t.phase==Stop::Exiting)return util::notify("Driver exiting");
    const auto now=util::now();
    const auto speed=ENTITY::GET_ENTITY_SPEED(shift.car);
    if(game::dist(game::coords(game::me()),game::coords(shift.car))>65.f)
        return util::notify("Get within 65 m");
    t={};
    t.ceiling=speed;
    t.last=now;
    t.deadline=now+2.5+speed/5.8;
    shift.until=now+120;
    shift.task="Traffic stop";
    util::log("patrol: stop requested at %.1f km/h",speed*3.6f);
}
void followStop(double now,Ped me){
    auto& t=shift.stop;
    if(!validCall()){
        const Ped p=shift.subject;
        // The ambient driver can reacquire its drive task the very frame
        // the door closes. Keep the vehicle reserved through that handoff.
        if(same(p,shift.subjectKey) && same(shift.car,shift.carKey) &&
           !VEHICLE::GET_PED_IN_VEHICLE_SEAT(shift.car,-1).valid() &&
           streettraffic::civilian(p) && p!=backup){
            const bool clear=PED::IS_PED_ON_FOOT(p) && (onStreet(p)||driverOnFoot());
            if(clear && t.phase!=Stop::Exiting){
                t.phase=Stop::Exiting;t.deadline=now+3.;
            }
            if(t.phase==Stop::Exiting && now<t.deadline){
                if(!clear){t.footSince=0;return;}
                if(!t.footSince)t.footSince=now;
                if(now>=t.waitAt){
                    TASK::TASK_STAND_STILL(p,20000);
                    shift.orderUntil=now+20.;
                    t.waitAt=now+.3;
                }
                if(!rules::stableExit(t.footSince,now,true))return;
                shift.car={};shift.stop={};
                shift.task="Driver on foot";
                util::log("patrol: driver on foot");
                return;
            }
        }
        closeCall(false);
        return util::notify("Lost contact");
    }
    const auto car=shift.car;
    const float range=game::dist(game::coords(car),game::coords(me));
    const float speed=ENTITY::GET_ENTITY_SPEED(car);
    if(!std::isfinite(range)||!std::isfinite(speed)||range>180.f||now>shift.until){
        closeCall(false);
        return;
    }
    if(t.phase==Stop::Exiting){
        t.footSince=0;
        if(now<t.deadline)return;
        t.phase=Stop::Braking;
        signalDriver();
        return;
    }
    const double dt=now-t.last;
    t.last=now;
    const auto next=rules::stopPhase(t.phase,speed,range,PED::IS_PED_FLEEING(shift.subject),now>t.deadline);
    if(next!=t.phase){
        t.phase=next;
        shift.task=next==Stop::Held?"Driver stopped":next==Stop::Pursuit?"Pursuit":"Traffic stop";
        util::log("patrol: %s, %.1f km/h, %.1f m",shift.task.c_str(),speed*3.6f,range);
    }
    if(next==Stop::Pursuit || ENTITY::IS_ENTITY_IN_AIR(car) || ENTITY::IS_ENTITY_IN_WATER(car))return;
    // Short, expiring brake requests only. No freeze, speed limiter, changed
    // handbrake or vehicle ownership to undo when the call or plugin ends.
    if(now>=t.brakeAt){
        TASK::TASK_VEHICLE_TEMP_ACTION(shift.subject,car,27,1300);
        t.brakeAt=now+.9;
        shift.orderUntil=now+1.3;
    }
    // Ambient traffic sometimes ignores its task. Bleed horizontal speed
    // smoothly without steering, jolting the suspension or adding momentum.
    if(next==Stop::Held && speed>.01f && game::nativeOk(0x60ED09180606D50Bull))
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(car,0.f,FALSE);
    if(!game::nativeOk(0x95BE623A0D24F67Eull)||!game::nativeOk(0x91692E90E3664484ull))return;
    const auto v=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,car,FALSE);
    const auto horizontal=std::hypot(v.x,v.y);
    if(!std::isfinite(horizontal)||!std::isfinite(v.z)||std::abs(v.z)>3.f)return;
    t.ceiling=rules::brakeSpeed(horizontal,t.ceiling,dt);
    if(horizontal>.01f && t.ceiling<horizontal){
        const auto scale=t.ceiling/horizontal;
        ENTITY::SET_ENTITY_VELOCITY(car,game::vec(v.x*scale,v.y*scale,v.z));
    }
}
void trafficStop(){
    if(!checkDuty())return;
    if(shift.car.valid() && validCall())return signalDriver();
    if(shift.trafficCall)return util::notify("Release the driver first");
    const auto me=game::mover();
    const auto at=game::coords(me);
    const auto ahead=game::offset(me,0,1,0);
    const auto camera=CAM::GET_GAMEPLAY_CAM_COORD();
    const auto dir=game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));
    Vehicle car{};Ped driver{};
    float best=1e6f;
    for(auto v:game::nearbyVehicles(65.f,56)){
        if(!game::exists(v)||v==me||ENTITY::IS_ENTITY_IN_AIR(v)||ENTITY::IS_ENTITY_IN_WATER(v))continue;
        const auto q=game::coords(v);
        float d=game::dist(at,q);
        if(d<1.f||std::abs(at.z-q.z)>5.f)continue;
        float c=((ahead.x-at.x)*(q.x-at.x)+(ahead.y-at.y)*(q.y-at.y))/d;
        const auto camRange=game::dist(q,camera);
        const float aim=camRange>.1f?((q.x-camera.x)*dir.x+(q.y-camera.y)*dir.y+(q.z-camera.z)*dir.z)/camRange:-1.f;
        const float total=rules::targetScore(d,c,aim,ENTITY::GET_ENTITY_SPEED(v)*2.23694f);
        if(total<0.f||total>=best)continue;
        auto p=VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,-1);
        if(streetDriver(p,v)){best=total;car=v;driver=p;}
    }
    if(!driver.valid())return util::notify("Face a civilian vehicle within 65 m");
    takeCall(driver,"Traffic stop",car);
    signalDriver();
}
void contact(int choice){
    if(!checkDuty())return;
    if(choice==2){
        if(!shift.subject.valid())return util::notify("No active call");
        closeCall(true);
        return util::notify("Dispatch / Code 4");
    }
    if(!validCall()){
        if(shift.trafficCall)return util::notify("Driver unavailable");
        auto p=findTarget();
        if(!onStreet(p))return util::notify("Face a civilian or request a call");
        takeCall(p,"Street contact");
    }
    auto p=shift.subject;
    const float d=game::dist(game::coords(game::me()),game::coords(p));
    if(shift.car.valid()){
        if(shift.stop.phase==Stop::Exiting)return util::notify("Driver exiting");
        if(choice==1){
            if(!rules::canExitCar(ENTITY::GET_ENTITY_SPEED(shift.car),d))
                return util::notify("Get within 12 m once stopped");
            if(game::nativeOk(0x0FCD5772D974C514ull) && game::nativeOk(0x9268240B607556B2ull) &&
               !PED::_GET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p)){
                PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p,TRUE);
                shift.restoreEvents=true;
            }
            TASK::TASK_LEAVE_VEHICLE(p,shift.car,0,{},Any(0),0);
            shift.stop.phase=Stop::Exiting;
            shift.stop.deadline=util::now()+5.;
            shift.task="Driver exiting";
        }else return signalDriver();
    }else{
        if(d>12.f)return util::notify("Get within 12 m");
        if(choice==0)TASK::TASK_STAND_STILL(p,9000);
        else TASK::TASK_HANDS_UP(p,12000,game::me(),-1,0);
        shift.task=choice==0?"Interview":"Surrender";
    }
    shift.orderUntil=util::now()+(choice==0 && !shift.car.valid()?9.:12.);
    shift.until=util::now()+120;
}
void endShift(){
    closeCall(false);
    dismiss();
    if(shift.viewSaved && shift.priorView!=firstperson::on())firstperson::set(shift.priorView);
    Shift old=shift;shift={};
    shift.radio=old.radio;shift.bodycam=old.bodycam;
    shift.shortcut=old.shortcut;shift.district=old.district;
    if(actor.officer || actor.uniformPending)restore();
}
void patrol(){
    if(!shift.active){endShift();return;}
    if(actor.busy || game::npcSwitchBlocked() || !PED::IS_PED_HUMAN(game::me())){
        shift.active=false;return util::notify("Start patrol on foot");
    }
    switchTo(true);
    if(!actor.uniformPending)shift.active=false;
}
bool shortcut(int dir){
    const int combo=0x100|dir;
    if(!ui::padComboPressed(combo))return false;
    for(int k=0;k<int(ui::Hotkey::Count);++k){
        if(ui::Hotkey(k)==ui::Hotkey::FavoritesWheel && !mango_manager::enabled(mango_manager::FavoritesWheel))continue;
        if(ui::padCombo(ui::Hotkey(k))==combo)return false;
    }
    std::string reserved;
    return !keybinds::padUsed(combo,&reserved);
}
void policeTick(double now,Ped me){
    if(!shift.active||actor.uniformPending)return;
    if(!ready()){endShift();return;}
    shift.bodycam=firstperson::on();
    if(shift.shortcut && !ui::isOpen() && !ui::hidden() && !ui::textInputActive() && !ui::capturingKey()){
        if(shortcut(1))dispatch();
        else if(shortcut(2))requestBackup();
        else if(shortcut(4))contact(2);
        else if(shortcut(8)){
            if(game::driverSeat())trafficStop();
            else contact(1);
        }
    }
    if(shift.car.valid())followStop(now,me);
    if(now>=shift.scan){
        shift.scan=now+.25;
        if(backup.valid() && (!same(backup,backupKey)||ENTITY::IS_ENTITY_DEAD(backup)))dismiss();
        if(shift.subject.valid() && !shift.car.valid() && (!validCall() || now>shift.until))closeCall(false);
        if(!shift.subject.valid() && shift.radio && now>=shift.next)dispatch();
    }
    if(ui::hidden()||ui::isOpen())return;
    const auto active=same(shift.subject,shift.subjectKey);
    const bool live=firstperson::on() && firstperson::mode()==2 && !game::vehicle().valid() &&
        CAM::IS_GAMEPLAY_CAM_RENDERING();
    ui::rect(.749f,.055f,.225f,.081f,0x051524C9);
    ui::rect(.749f,.055f,.002f,.081f,0x71D8F4FF);
    if(live && std::fmod(now,1.)<.7)ui::rect(.761f,.072f,.005f,.009f,0xFF4545FF);
    const auto clock=util::fmt("%02d:%02d:%02d",CLOCK::GET_CLOCK_HOURS(),CLOCK::GET_CLOCK_MINUTES(),CLOCK::GET_CLOCK_SECONDS());
    const auto unit=i18n::tr(live?"REC   /   UNIT 06":"PATROL   /   06");
    ui::text(ui::fitText(unit,.183f-ui::textWidth(clock,.015f),.015f),.771f,.077f,.015f,0xF5FAFFFF,0);
    ui::text(clock,.962f,.077f,.015f,0xF5FAFFFF,2);
    float room=.201f;
    if(active){
        const auto q=game::coords(shift.subject);
        const auto distance=util::fmt("%.0f m",game::dist(game::coords(me),q));
        room-=ui::textWidth(distance,.016f)+.008f;
        ui::text(distance,.962f,.111f,.016f,0x9DE4FFFF,2);
        float x,y;
        if(game::worldToScreen(game::offset(shift.subject,0,0,1.25f),&x,&y) && x>.06f&&x<.94f&&y>.05f&&y<.95f)
            ui::text(i18n::tr("CONTACT"),x,y,.013f,0x9DE4FFFF,1);
    }
    ui::text(ui::fitText(i18n::tr(active?shift.task:"Available"),room,.016f),.761f,.111f,.016f,0x9DE4FFFF,0);
}
}
bool validForm(const std::string& name){return findForm(name)!=nullptr;}
bool trafficTarget(const Vehicle& v){return shift.active && shift.car.valid() && shift.car==v;}
std::string currentForm(){
    const Ped me=game::me();
    if(actor.busy || !game::exists(me) || !game::transformed())return {};
    const uint64_t key=game::modelOf(me);
    for(const auto& item:forms)if(util::modelKey(item.id)==key)return item.id;
    return {};
}
bool tryForm(const std::string& name){
    const auto* form=findForm(name);
    if(!form)return false;
    if(actor.busy || shift.active || game::npcSwitchBlocked() ||
       game::transformed() || wearlook::active() || game::lead()<0){
        util::notify("Return to your story character on foot first");
        return false;
    }
    const auto key=util::modelKey(form->id);
    auto* entry=models::find(models::PEDS,key);
    if(!entry || entry->state<0 || !game::modelIsPed(key)){
        util::notify("This form is unavailable in your build");
        return false;
    }
    const auto player=game::me();
    const auto serial=++actor.token;
    actor.busy=jobs::post("Trying a shared form",[=]{
        struct Done {~Done(){actor.busy=false;}} done;
        if(serial!=actor.token || player!=game::me() || game::npcSwitchBlocked() ||
            game::transformed() || wearlook::active() || game::lead()<0)return;
        if(!game::setPlayerModel(key))return util::notify("Form unavailable");
        actor.controlled=game::me();actor.officer=false;
        if(serial!=actor.token || !same(actor.controlled,key)){
            std::string reason;
            if(game::restoreOriginal(&reason))actor.controlled={};
            else util::notify("Try Return to Player. %s",reason.c_str());
            return;
        }
        if(animals::controlling())animals::becameAnimal(actor.controlled);
        util::notify("%s • NPC Possession > Return to Player",i18n::tr(form->label).c_str());
    });
    return actor.busy;
}
static bool roleActive(){
    return (actor.controlled.valid() || actor.busy) && !(shift.active && (actor.officer || actor.uniformPending));
}
int activeCount(){
    return int(roleActive())+int(shift.active);
}
void tick(double now){
    if(!shift.active&&!actor.controlled.valid())return;
    const auto me=game::me();
    if(!game::exists(me)||CAM::IS_SCREEN_FADED_OUT()||STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS())return;
    if(actor.restorePending && !jobs::busy())restore();
    if(actor.controlled.valid() && actor.controlled!=me && !actor.busy){actor.controlled={};actor.officer=false;}
    if(ENTITY::IS_ENTITY_DEAD(me)){
        if(shift.active)endShift();
        return;
    }
    policeTick(now,me);
}
void reset(){
    endShift();
    if(!actor.officer)restore();
}
void build(int page){
    const int role=ui::create("NPC Possession","mx_cast"),
        body=ui::create("LSPDFR","mx_patrol");
    const int formsPage=ui::create("Shareable Forms","mx_forms");
    const int fleet=ui::create("Patrol Vehicles","mx_patrol_cars");
    ui::get(fleet).remember=false;
    ui::get(fleet).rebuild=patrolFleet;
    for(int id:{role,body,formsPage})ui::get(id).remember=false;
    ui::get(formsPage).action("Return to Player","Restore your original character.",restore);
    for(const auto& form:forms){
        const char* name=form.id;
        ui::get(formsPage).action(form.label,"Try this model on foot. Share it from Mango Community.",[name]{tryForm(name);});
    }
    ui::get(page)
        .link("NPC Possession",role,"Control a civilian or take an animal's form.")
        .val([]{return roleActive()?(actor.busy?"Switching":"On"):"";})
        .link("LSPDFR",body,"Officer patrol, backup, traffic stops and dispatch.")
        .val([]{return shift.active?(actor.uniformPending?"Changing":"On duty"):"";});
    ui::get(role)
        .action("Take Control","Aim at a civilian or animal. Story actors stay protected.",[]{switchTo(false);})
        .action("Return to Player","Restore the original story character after a takeover.",restore)
        .link("Shareable Forms",formsPage,"Try local forms supported by Mango Community.")
        .info("Wildlife","For animals, Mango copies the model and leaves the original in place.");
    ui::get(body)
        .toggle("On Duty",&shift.active,"On foot, change into uniform. End duty to return.",patrol).noSave()
        .list("District",&shift.district,{"Vice Beach","Leonida County","Vice City"},"Uniform for your next patrol.").noSave()
        .link("Patrol Vehicles",fleet,"Choose a marked unit after going on duty.")
        .toggle("First Person",&shift.bodycam,"Enable the bodycam view on duty.",[]{
            if(ready()){firstperson::set(shift.bodycam);shift.bodycam=firstperson::on();}
        }).noSave()
        .toggle("Auto Dispatch",&shift.radio,"Pick up nearby incidents during your shift.").noSave()
        .action("Next Call","Look for a new contact on the street.",dispatch).val([]{return shift.task;})
        .action("Traffic Stop","Face a civilian driver within 65 m. Release to change targets.",trafficStop)
        .action("Ask to Stop","Ask the contact to wait or signal the driver again.",[]{contact(0);})
        .action("Challenge","Within 12 m, ask a stopped driver to exit. Press again for hands up.",[]{contact(1);})
        .action("Backup","Request or dismiss a partner on foot.",requestBackup)
            .val([]{return shift.backupPending?"Coming":backup.valid()?"On scene":"";})
        .action("Release","Close the call and let them leave.",[]{contact(2);})
        .info("Calls Closed","Resolved this shift.",[]{return std::to_string(shift.cleared);})
        .toggle("Pad Shortcuts",&shift.shortcut,"Hold the left bumper and tap the D-pad. Custom bindings take priority.").noSave()
        .info("Radio Controls","Only when the menu is closed.",[]{return util::fmt("%s + D-pad",ui::padButtonName(0x100).c_str());})
        .info("Up / Down","New incident or request a partner.",[]{return "Dispatch / Backup";})
        .info("Right / Left","Right signals traffic while driving. On foot it challenges the contact.",[]{return "Stop / Release";});
}
} // namespace castmode
