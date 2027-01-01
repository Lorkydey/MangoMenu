#include "mango_world.h"
#include "mango_tide.h"
#include "mango_flood.h"
#include <charconv>

namespace tide {
namespace {
// Xbox Series 1.0.2.1, VISE WATER documentation. The engine raises the entire
// ocean. Local water regions form the wave face, topped by native foam.
using namespace storm::motion;
using physics::Stage;
constexpr uint64_t kLevel=0x0E6AB09603F21411ull;
constexpr uint64_t kSea=0x077EC09603F21411ull;
constexpr uint64_t kCalm=0x72311B09CC69CACFull;
constexpr uint64_t kClock=0x582C0998B0981713ull;
constexpr uint64_t kMean=0x5D9D3FC0230C96F5ull;
constexpr uint64_t kSurface=0xD77EC09603574DC0ull;
constexpr uint64_t kOnce=0xAEF262DAD70A4BA1ull;
constexpr wchar_t marker[]=L"MANGOMENU_STORY_OCEAN_OWNER";
physics::Plan options{70,1,35,12,1};
bool movingCrest=true;
bool enabled=false,spray=true,drift=true,assist=true,hold=false;
bool streets=true,crossMap=true;
// This optional part is specific to the water data in 1.0.2.1. The native
// ocean continues to work independently if any of the layout checks fail.
bool mapped(const void* ptr,size_t bytes,bool write=false){
    auto p=reinterpret_cast<uintptr_t>(ptr);
    if(p<0x10000 || p+bytes<p)return false;
    for(auto end=p+bytes;p<end;){
        MEMORY_BASIC_INFORMATION m{};
        if(!VirtualQuery(reinterpret_cast<const void*>(p),&m,sizeof m) || m.State!=MEM_COMMIT ||
           (m.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;
        if(write && !(m.Protect&(PAGE_READWRITE|PAGE_WRITECOPY|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))return false;
        auto next=reinterpret_cast<uintptr_t>(m.BaseAddress)+m.RegionSize;
        if(next<=p)return false;
        p=next;
    }
    return true;
}
struct Flood {
    uintptr_t base=0;
    ocean::Window window;
    double check=0;
    bool blocked=false;
    void init(){
        auto b=reinterpret_cast<uintptr_t>(getGameBase());
        if(!streets||!b||getGameVersion()!=KEROSENE_GAME_BUILD||!mapped(reinterpret_cast<void*>(b),0x1100))return;
        auto read=[b](uintptr_t off){
            uint32_t v=0;std::memcpy(&v,reinterpret_cast<void*>(b+off),4);return v;
        };
        auto pe=read(0x3c);
        if(pe<64||pe>4096||read(pe)!=0x4550||read(pe+8)!=KEROSENE_GAME_BUILD||read(pe+0x50)!=0x0B06D000u)return;
        base=b;
    }
    ocean::Table* view()const{
        if(!base)return nullptr;
        auto slot=reinterpret_cast<const void*>(base+0x092DB3B0);
        ocean::Table* t=nullptr;
        if(!mapped(slot,sizeof t))return nullptr;
        std::memcpy(&t,slot,sizeof t);
        if(!mapped(t,sizeof *t,true)||t->ready!=1||t->room!=ocean::capacity||
           !mapped(t->regions,ocean::capacity*sizeof(ocean::Area),true))return nullptr;
        return t;
    }
    void restore(){
        if(window.table)window.release(view());
    }
    void update(Vector3 pos,float level,double time,ocean::Bore bore,float peak){
        if(!base||blocked||time<check)return;
        check=time+(bore.valid()?0.:.10);
        if(level<=.05f&&!bore.valid()){restore();return;}
        auto t=view();
        if(!t&&!window.table){check=time+1;return;}
        bool first=!window.table;
        if(!window.cover(t,pos.x,pos.y,level,bore,peak)){
            if(bore.valid() && level<=.05f && !window.table)return;
            blocked=true;
            util::log("Tsunami: local water unavailable, keeping ocean waves. Grid slots used %d",t?int(t->count):-1);
        }else if(first)util::log("Tsunami: world flood active, %d tiles",ocean::columns*ocean::rows);
    }
} flood;
struct Event {
    physics::Plan plan;
    physics::Frame frame;
    Ped owner{};
    uint32_t previous=0;
    double elapsed=0,wall=0,nextProbe=0,nextSpray=0,nextFlow=0;
    float offset=0,actual=0,scale=1.f;
    Vector3 origin{},seaward{};
    int strip=0;
    bool running=false,clock=false,reading=false,swell=false,calm=false;
    bool mean=false,surface=false,fx=false,flow=false,held=false;
} wave;
void normal(bool sea,bool calm){
    if(game::nativeOk(kLevel))vh::invoke<void>(kLevel,0.f);
    if(sea && game::nativeOk(kSea))vh::invoke<void>(kSea,-1,FALSE);
    if(calm && game::nativeOk(kCalm))WATER::SET_CALMED_WAVE_HEIGHT_SCALER(1.f);
    SetEnvironmentVariableW(marker,nullptr);
}
void setLevel(float metres){
    if(!std::isfinite(metres))metres=0.f;
    float z=std::clamp(metres,physics::lowLimit,float(physics::maxHeight));
    if(z!=wave.offset){
        vh::invoke<void>(kLevel,z);
        wave.offset=z;
    }
}
bool playable(Ped p){
    return game::exists(p) && !ENTITY::IS_ENTITY_DEAD(p) && !CAM::IS_SCREEN_FADED_OUT()
        && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS();
}
bool water(Vector3 at,bool waves,float& result){
    if(!sane(at))return false;
    at.z=std::max(at.z+3.f,wave.offset+physics::lift(wave.plan,wave.frame)+10.f);
    alignas(16) float out[4]{};
    const auto ptr=reinterpret_cast<Any>(out);
    const bool found=waves && wave.surface ? WATER::GET_WATER_HEIGHT(at,ptr) :
        wave.mean && WATER::GET_WATER_HEIGHT_NO_WAVES(at,ptr);
    if(!found || !std::isfinite(out[0]) || out[0]<=-500.f || out[0]>=1000.f)return false;
    result=out[0];return true;
}
void beginFront(const Vector3& here);
void start(){
    if(!enabled){reset();return;}
    if(wave.running)return;
    const Ped p=game::me();
    if(!playable(p)||!CAM::IS_GAMEPLAY_CAM_RENDERING()||teleport::busy()){
        enabled=false;return util::notify("Wait for free roam");
    }
    if(!game::nativeOk(kLevel)){
        enabled=false;return util::notify("Water height unavailable in this build");
    }
    wave={};
    wave.plan=options;wave.plan.bound();
    wave.owner=p;wave.wall=util::now();
    wave.clock=game::nativeOk(kClock);
    if(wave.clock)wave.previous=uint32_t(MISC::GET_GAME_TIMER());
    wave.swell=game::nativeOk(kSea);
    wave.calm=wave.plan.swell>0 && game::nativeOk(kCalm);
    wave.mean=game::nativeOk(kMean);wave.surface=game::nativeOk(kSurface);
    wave.fx=game::nativeOk(kOnce) && game::nativeOk(0x6EC70A299A448D0Dull) &&
            game::nativeOk(0x3DCB22ED5EF24F80ull);
    wave.flow=game::nativeOk(0x53BB98DC221A3EDAull) && game::nativeOk(0x95BE623A0D24F67Eull) &&
              game::nativeOk(0x91692E90E3664484ull);
    auto tag=std::to_wstring(GetCurrentProcessId())+(wave.swell?L"+":L"-")+(wave.calm?L"c":L"");
    if(!SetEnvironmentVariableW(marker,tag.c_str())){
        enabled=false;return util::notify("Cannot set up water recovery");
    }
    wave.running=true;wave.frame=physics::sample(wave.plan,0);
    flood={};flood.init();
    if(wave.swell)vh::invoke<void>(kSea,wave.plan.swell,TRUE);
    // Find open water before the beach is exposed by drawdown.
    beginFront(game::coords(p));
    if(crossMap && movingCrest && flood.view()){
        const auto v=wave.seaward;
        const float reach=v.x>0?wave.origin.x-ocean::west:
                          v.x<0?ocean::west+ocean::span*ocean::columns-wave.origin.x:
                          v.y>0?wave.origin.y-ocean::south:
                                ocean::south+ocean::span*ocean::rows-wave.origin.y;
        if(std::isfinite(reach) && reach>460.f && reach<=ocean::span*ocean::rows)
            wave.plan.reach=reach;
    }
    util::notify("Tsunami | %d waves | +%d m",wave.plan.waves,wave.plan.peak);
}

// Choose the most open water visible from the launch point. The direction
// stays fixed as the camera turns. Later breakers use the same fixed impact line.
void beginFront(const Vector3& here){
    wave.origin=here;wave.strip=0;
    auto f=game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));f.z=0;
    if(!sane(f)||length(f)<.05f)f={0,1,0};
    f=add({},f,1.f/length(f));
    float best=-100.f;
    // The full water grid no longer favors a direction near a cell boundary.
    for(Vector3 v:{Vector3{1,0,0},Vector3{-1,0,0},Vector3{0,1,0},Vector3{0,-1,0}}){
        const float facing=v.x*f.x+v.y*f.y;
        float score=facing*.8f,height=0;
        for(float range:{50.f,120.f,235.f,395.f}){
            const auto eye=add(here,v,range);
            if(water(eye,false,height)&&std::abs(height)<3.f)score+=1.25f;
        }
        if(score>best){best=score;wave.seaward=v;}
    }
}
ocean::Bore profile(){
    const float h=physics::lift(wave.plan,wave.frame);
    if(h<=.1f)return {};
    const auto v=wave.seaward;
    const auto p=add(wave.origin,v,physics::front(wave.frame,0.f));
    wchar_t ready[4]{};
    const bool continuous=GetEnvironmentVariableW(L"MANGO_BREAKER_READY",ready,4)==1 && ready[0]==L'1';
    return {p.x,p.y,h,int(v.x+v.y*2),continuous,wave.plan.reach>0};
}
constexpr wchar_t visualKey[]=L"MANGO_BREAKER_FRAME";
bool projected=false;
void clearFace(){
    if(projected)SetEnvironmentVariableW(visualKey,nullptr);
    projected=false;
}
// The optional local renderer reads a single coherent snapshot and depth
// tests its surface before UI composition. Coordinates are in metres in
// the moving wave's own frame (offshore, lateral, up).
bool drawFace(const ocean::Bore& bore){
    if(!bore.valid() || !flood.window.shaped || wave.frame.stage!=Stage::Rise ||
       !bore.continuous ||
       !game::nativeOk(0x13D4BE90ACAD1FDAull)||!game::nativeOk(0x7A22D9359FD97A42ull)||
       !game::nativeOk(0xE1AF7095FB508868ull))return false;
    auto cam=CAM::GET_FINAL_RENDERED_CAM_COORD();
    auto rot=CAM::GET_FINAL_RENDERED_CAM_ROT(2);
    if(!sane(cam)||!sane(rot))return false;
    const auto v=wave.seaward;
    const auto local=[&](Vector3 p){return Vector3{p.x*v.x+p.y*v.y,p.y*v.x-p.x*v.y,p.z};};
    const Vector3 eye=local({cam.x-bore.x,cam.y-bore.y,cam.z-wave.offset-flood.window.pattern.z});
    const float h=flood.window.ridge;
    if(h<.25f||eye.z<-.5f)return false;
    float fov=CAM::GET_FINAL_RENDERED_CAM_FOV();
    if(!(fov>1.f&&fov<170.f))fov=55.f;
    float rad=game::rotIsDegrees()?.01745329252f:1.f;
    const float az=rot.z*rad,el=rot.x*rad,bank=rot.y*rad;
    const auto dir=local({-std::sin(az)*std::cos(el),std::cos(az)*std::cos(el),std::sin(el)});
    const auto side=local({std::cos(az),std::sin(az),0.f});
    const Vector3 normal{side.y*dir.z,-side.x*dir.z,side.x*dir.y-side.y*dir.x};
    const auto right=add(add({},side,std::cos(bank)),normal,-std::sin(bank));
    const auto up=add(add({},side,std::sin(bank)),normal,std::cos(bank));
    float hour=14.f;
    if(game::nativeOk(0x3D4E6E6637D30DF7ull)&&game::nativeOk(0x47DC2440B1E9DDCEull))
        hour=CLOCK::GET_CLOCK_HOURS()+CLOCK::GET_CLOCK_MINUTES()/60.f;
    const float angle=(hour-6.f)*.261799388f;
    const auto sun=local({std::cos(angle),-.42f,.90f*std::sin(angle)});
    float daylight=unit(4.f*sun.z+.42f);
    const auto phase=wave.frame.progress;
    const float speed=wave.frame.velocity;
    const float data[24]={eye.x,eye.y,eye.z,h,dir.x,dir.y,dir.z,std::tan(fov*.00872664626f),
        right.x,right.y,right.z,float(wave.elapsed),up.x,up.y,up.z,phase,sun.x,sun.y,sun.z,daylight,
        physics::ease(h/3.f)*physics::ease((eye.z+.5f)*2.f),speed,40000.f,spray?1.f:0.f};
    char buf[640];
    auto p=std::to_chars(buf,buf+sizeof(buf),GetTickCount64());
    if(p.ec!=std::errc{})return false;
    for(float a:data){
        if(!std::isfinite(a)||p.ptr>=buf+sizeof(buf)-1)return false;
        *p.ptr++=' ';
        p=std::to_chars(p.ptr,buf+sizeof(buf)-1,a,std::chars_format::fixed,6);
        if(p.ec!=std::errc{})return false;
    }
    *p.ptr=0;
    if(!SetEnvironmentVariableA("MANGO_BREAKER_FRAME",buf))return false;
    projected=true;
    return true;
}
void breaker(const Vector3& here){
    const auto& frame=wave.frame;
    if(!wave.fx || !spray || frame.stage!=Stage::Rise || frame.progress>.86f ||
       wave.elapsed<wave.nextSpray)return;
    const auto dir=wave.seaward;
    const Vector3 side{-dir.y,dir.x,0.f};
    const auto delta=add(here,wave.origin,-1.f);
    const float across=delta.x*side.x+delta.y*side.y;
    const float along=delta.x*dir.x+delta.y*dir.y;
    const float separation=std::abs(along-physics::front(frame,across));
    // Keep particle work local even when the continuous crest spans the map.
    // Anchor spray to world bins so turning or strafing doesn't drag it.
    if(separation>(projected?112.f:168.f))return;
    wave.nextSpray=wave.elapsed+(projected?.12:flood.window.shaped?.095:.12);
    // Both dictionaries are already resident during normal gameplay.
    // One-shots leave no running handles or assets to unload.
    static const auto coast=util::joaat("ent_core"),core=util::joaat("core");
    static const auto lip=util::joaat("ent_wtr_shorewave_crest"),foam=util::joaat("ent_wtr_splash_cliff");
    static const auto wall=util::joaat("ent_wtr_splash_wall");
    static const auto splash=util::joaat("obj_splash_in");
    const bool shore=STREAMING::HAS_NAMED_PTFX_ASSET_LOADED(coast)!=0;
    const bool basic=STREAMING::HAS_NAMED_PTFX_ASSET_LOADED(core)!=0;
    if(!shore && !basic)return;
    const bool color=game::nativeOk(0x9A885CA49F47A412ull);
    const bool alpha=game::nativeOk(0x58FD9315175CA6C7ull);
    const float energy=unit(wave.plan.top(frame.index)/48.f);
    const float width=64.f+energy*98.f;
    const int row=wave.strip++;
    const bool wallUp=flood.window.shaped;
    const auto now=float(wave.elapsed);
    const auto ridge=physics::lift(wave.plan,frame);
    const float span=wallUp?(projected?width*.55f:105.f):86.f;
    const float step=span/11.f;
    const float center=std::round(across/step)*step;
    for(int n=0;n<(projected?2:wallUp?6:3);n++){
        const int slot=(row*5+n*11)%23;
        const float x=center+step*(slot-11);
        const float r=.048f*std::sin(.041f*x+now*.99f)+.031f*std::sin(.105f*x-now*1.41f);
        const float front=physics::front(frame,x);
        auto at=add(add(wave.origin,side,x),dir,front+4.f*r);
        float height;
        if(!water(at,true,height))continue;
        const bool tip=wallUp && (projected?n==0:n==4);
        const bool toe=wallUp && (projected?n==1:n==5);
        float scale=(shore?3.f:4.f)+energy*2.f+frame.current()*3.f;
        if(wallUp){
            const float u=toe?.01f:tip?.96f:((row+n)%3)*.255f+.045f;
            float shift=projected?(toe?-.52f*ridge:.04f*ridge):(toe?-24.f:tip?1.f:-16.f+13.f*u);
            at=add(at,dir,shift+1.4f*std::sin(.13f*x+.72f*now));
            height=wave.offset+ridge*std::max(0.f,u+r);
            scale=projected?(tip?2.7f:3.1f):tip?5.5f:toe?4.8f:std::clamp(6.f+ridge*.42f,5.f,31.f);
        }
        at.z=height+.12f;
        const bool crest=shore && (!basic || tip || toe || (!wallUp && (n+row)%3!=0));
        const auto asset=crest?coast:core;
        const auto effect=crest?(tip?lip:toe?foam:wall):splash;
        GRAPHICS::USE_PARTICLE_FX_ASSET(int(asset));
        if(wallUp&&!tip&&!toe){
            if(color)GRAPHICS::SET_PARTICLE_FX_NON_LOOPED_COLOUR(.032f,.13f,.176f);
            if(alpha)GRAPHICS::SET_PARTICLE_FX_NON_LOOPED_ALPHA(.92f);
        }
        vh::invoke<int>(kOnce,int(effect),at,Vector3{},scale,FALSE,FALSE,FALSE,FALSE,0);
    }
}
void current(){
    const float power=wave.frame.current();
    if(!wave.flow || !drift || std::abs(power)<.07f || wave.elapsed<wave.nextFlow)return;
    wave.nextFlow=wave.elapsed+.14;
    const auto mine=game::vehicle();
    // Bound the work on busy streets. Never move a dry car, player vehicle,
    // a mission/spawned vehicle or traffic reserved by a different mode.
    for(const auto car:game::nearbyVehicles(95.f,18)){
        if(!storm::canDrift(car,mine,wave.owner))continue;
        auto pos=game::coords(car);
        float z;
        if(!water(pos,true,z) || pos.z>z+1.6f || pos.z<z-5.f)continue;
        const auto d=add(pos,wave.origin,-1.f);
        const auto v=wave.seaward;
        const float across=d.y*v.x-d.x*v.y;
        const float along=d.x*v.x+d.y*v.y;
        float gain=1.f;
        if(power>0)gain*=unit(.55f+(along-physics::front(wave.frame,across))/26.f);
        if(gain<=0)continue;
        const auto old=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,car,FALSE);
        if(!sane(old)||length(old)>50.f)continue;
        const float target=-power*(7.f+10.f*unit(wave.plan.top(wave.frame.index)/54.f));
        float push=std::clamp(target-(old.x*v.x+old.y*v.y),-8.f,8.f);
        // Only change velocity along the current. The engine owns buoyancy.
        ENTITY::SET_ENTITY_VELOCITY(car,add(old,v,push*gain*.38f));
    }
}
} // namespace
void recoverAfterReload(){
    if(wave.running)return;
    wchar_t text[32]{};
    DWORD len=GetEnvironmentVariableW(marker,text,DWORD(std::size(text)));
    if(!len || len>=std::size(text))return;
    auto id=std::to_wstring(GetCurrentProcessId());
    for(bool sea:{false,true})for(bool calm:{false,true})
        if(text==id+(sea?L"+":L"-")+(calm?L"c":L"")){normal(sea,calm);return;}
}
bool active(){return wave.running;}
void unload(){clearFace();flood.restore();} // Data only. No natives during plugin unload.
void reset(){
    clearFace();flood.restore();flood={};
    if(wave.running)normal(wave.swell,wave.calm);
    wave={};enabled=false;hold=false;
}
float flightLift(float z,float dt){
    if(!assist||!wave.running || !wave.reading || wave.frame.stage==Stage::Drain)return 0;
    return physics::flightLift(z,wave.actual+16.f,dt);
}
void tick(double now){
    if(!wave.running)return;
    if(!enabled || wave.owner!=game::me() || !playable(wave.owner)){reset();return;}
    double dt=now-wave.wall;
    wave.wall=now;
    if(wave.clock){
        auto ms=uint32_t(MISC::GET_GAME_TIMER());
        dt=double(ms-wave.previous)*.001;
        wave.previous=ms;
    }
    if(!std::isfinite(dt)||dt<=0)return;
    const auto& plan=wave.plan;
    // Keep game time, even while the menu is open. Do not fast-forward a
    // surge after a stall. Holding parks at the top of the flood, before drain.
    const double previous=wave.elapsed;
    wave.elapsed+=std::min(dt,.20);
    wave.held=hold && wave.elapsed>=plan.flood() && (previous<plan.drain() || wave.held);
    if(wave.held)wave.elapsed=std::max(previous,double(plan.flood()));
    if(wave.elapsed>=plan.end()){reset();return;}
    float t=float(wave.elapsed);
    wave.frame=physics::sample(plan,t);
    setLevel(wave.frame.level);
    if(wave.calm){
        const float strength=plan.swell/12.f;
        const float scale=1.f+strength*(.5f*unit(wave.offset/plan.peak)+1.2f*std::abs(wave.frame.current()));
        if(std::abs(wave.scale-scale)>.025f){
            WATER::SET_CALMED_WAVE_HEIGHT_SCALER(scale);
            wave.scale=scale;
        }
    }
    auto here=game::coords(wave.owner);
    if(!sane(here)){reset();return;}
    auto bore=movingCrest?profile():ocean::Bore{};
    flood.update(here,wave.offset,wave.elapsed,bore,float(plan.peak));
    if(plan.reach>0 && wave.frame.stage==Stage::Rise && !flood.window.table &&
       (flood.blocked || wave.frame.progress>.30f)){
        const float local=wave.frame.progress*plan.approach();
        const int index=wave.frame.index;
        wave.plan.reach=0;
        wave.elapsed=plan.start(index)+local;
        flood.check=wave.elapsed;
        wave.nextSpray=wave.nextFlow=wave.elapsed;
    }
    if(now>=wave.nextProbe){
        wave.nextProbe=now+(noclip::active()?.08:.25);
        wave.reading=water(here,!wave.mean,wave.actual);
    }
    if(!drawFace(bore))clearFace();
    breaker(here);current();
}

static void visit(Vector3 where,const char* name){
    if(active())return util::notify("Restore the ocean first");
    if(!playable(game::me())||teleport::busy()||game::vehicle().valid()||noclip::active())
        return util::notify("Stand on foot in free roam");
    teleport::Request r;r.to=where;r.label=i18n::tr(name);teleport::go(r);
}
void build(int page){
    int menu=ui::create("Tsunami","mx_ocean");
    ui::get(page).link("Tsunami",menu,"Watch the sea retreat, then ride out a series of breaking waves.")
       .val([]{return active()?(wave.held?"Holding":wave.frame.name()):"";});
    auto& m=ui::get(menu);m.remember=false;
    m.toggle("Tsunami",&enabled,"Try Go to Coast first. Face the ocean and watch the breaker roll inland.",start).noSave()
     .action("Restore Ocean","End the flood immediately and return waves to the weather.",reset)
     .action("Go to Rooftop","Watch the city go under. Leave Flood Streets on. Undo Last Teleport brings you back.",[]{
         visit({1810.f,1305.24f,9.94f},"Tsunami rooftop");
     })
     .action("Go to Coast","Visit a tested shoreline before starting. Undo Last Teleport brings you back.",[]{
         visit({2160.f,-274.76f,3.45f},"Tsunami coast");
     })
     .integer("Crest Height",&options.peak,3,physics::maxHeight,1,"+%d m","Final peak on the next run. Tall waves can submerge you.").noSave()
     .integer("Waves",&options.waves,1,5,1,"%d","Successive breakers with a partial retreat in between. Next run.").noSave()
     .list("Surge Speed",&options.speed,{"Slow","Fast","Flash"},"Pace of the next wave train.").noSave()
     .integer("High Water",&options.hold,0,180,5,"%d s","How long the flood lasts before draining. Next run.").noSave()
     .integer("Sea State",&options.swell,0,12,1,"%d","Next run. 0 calm, 12 hurricane swell.").noSave()
     .toggle("Flood Streets",&streets,"Extend the flood across the map. Next run. Use without other water mods.").noSave()
     .toggle("Cross Map",&crossMap,"Carry the crest to the far edge. Off for a short beach break. Next run.").noSave()
     .toggle("Keep Flooded",&hold,"Pause at high water. Switch off to continue the countdown.").noSave()
     .toggle("Wave Front (Beta)",&movingCrest,"Moving sea front. The continuous surface uses Mango VODKA with FSR.").noSave()
     .toggle("Breaking Foam",&spray,"Sea spray along the advancing front, only over water.").noSave()
     .toggle("Vehicle Current",&drift,"Sweep wet street cars inland, then pull them back.").noSave()
     .toggle("Flight Assist",&assist,"While flying, climb with the water. Hold descend to dive.").noSave()
     .info("Flight Key","Turn flight on or off yourself. Move up to see the whole coast.",[]{
         return ui::keyName(ui::hotkey(ui::Hotkey::Noclip));
     })
     .info("Phase","Wave number and time left.",[]{
         if(!active())return std::string("Off");
         if(wave.held)return std::string("Holding");
         return util::fmt("%s %d/%d | %.0fs",i18n::tr(wave.frame.name()).c_str(),wave.frame.index+1,wave.plan.waves,wave.plan.end()-wave.elapsed);
     })
     .info("Water Offset","Global rise above the normal sea.",[]{return util::fmt("%+.1f m",wave.offset);})
     .info("Water Renderer","The local FSR renderer adds a breaking face above the native ocean.",[]{
         wchar_t ready[4]{};
         const bool gpu=GetEnvironmentVariableW(L"MANGO_BREAKER_READY",ready,4)==1 && ready[0]==L'1';
         return std::string(!movingCrest || !streets?"Ocean":gpu?"3D breaker":"Native");
     })
     .info("Coverage","Map-wide water when the game has spare regions. Higher ground can stay dry.",[]{
         return std::string(!active()?"Off":flood.window.table?"Map + ocean":flood.base&&!flood.blocked?"Waiting for surge":"Ocean only");
     })
     .info("Local Surface","Water reported here. Inland areas without an ocean surface may stay dry.",[]{
         return wave.reading?util::fmt("%.1f m",wave.actual):std::string("--");
     });
}
} // namespace tide
