// Local physics tool. All game state belongs to this fiber. Only publish a
// camera-space snapshot to the renderer, never a world pointer or a ped.
#include "kerosene.h"
#include "mango_physgun.h"
#include "mango_manager.h"
#include "mango_phys_body.h"
#include "mango_phys_input.h"
#include "mango_phys_render.h"
#include "mango_tool_props.h"
#include <memory>
#include <mutex>
#include "mango_tool_menu.inc"
extern HMODULE g_module;
namespace physgun {
bool on=false;
#include "mango_tool_use.inc"
namespace {
using render::V;
using render::Shot;
using Overlay=uint64_t (*)(unsigned,unsigned,const uint32_t*,const uint32_t*,unsigned,uint64_t,uint64_t);
std::mutex guard;
std::shared_ptr<const render::Model> model;
std::shared_ptr<const render::Model> assets[2];
Shot published{};
Overlay overlay=nullptr;
uint64_t session=0;
bool live=false,sceneMode=false;
std::vector<uint32_t> scratch;
struct Runtime {
    Body body;
    Ped owner{};
    uint32_t wasArmed=0,fists=0;
    bool first=false,started=false,resumeView=false;
    V front{},lastHit{};
    float sway=0,lift=0,pull=0,flash=0;
    double last=0;
} st;
V v(Vector3 a){return {a.x,a.y,a.z};}
Vector3 vec(V a){return game::vec(a.x,a.y,a.z);}
bool nativesAvailable(){
    if(!game::nativeOk(0x5CE1AA79C886F927ull)||!game::nativeOk(0xAEF704E212175383ull)||
       !game::nativeOk(0x13D4BE90ACAD1FDAull)||!game::nativeOk(0x7A22D9359FD97A42ull)||
       !game::nativeOk(0xE1AF7095FB508868ull))return false;
    return true;
}
bool init(){
    if(!nativesAvailable())return false;
    wchar_t ready[4]{};
    sceneMode=GetEnvironmentVariableW(L"MANGO_CJ_SCENE",ready,4)==1 && ready[0]==L'1';
    if(!sceneMode){
        HMODULE hook=GetModuleHandleW(L"ViceHook.dll");
        if(!hook)return false;
        overlay=reinterpret_cast<Overlay>(reinterpret_cast<void*>(GetProcAddress(hook,"mangoSkinOverlayV1")));
        if(!overlay)return false;
    }
    auto& asset=assets[toolOn?1:0];
    if(!asset){
        auto res=FindResourceW(g_module,MAKEINTRESOURCEW(toolOn?211:203),MAKEINTRESOURCEW(10));
        if(!res)return false;
        auto raw=LoadResource(g_module,res);
        auto m=std::make_shared<render::Model>();
        if(!raw||!m->load(LockResource(raw),SizeofResource(g_module,res),toolOn))return false;
        asset=std::move(m);
    }
    {
        std::lock_guard<std::mutex> lock(guard);
        published={};
        model=asset;
    }
    util::log("%s: 3D model loaded (%s)",toolOn?"Toolgun":"Physgun",sceneMode?"scene":"portable");
    return true;
}
void hide(){
    if(!live)return;
    if(sceneMode){
        SetEnvironmentVariableW(L"MANGO_CJ_ACTIVE",nullptr);
        std::lock_guard<std::mutex> lock(guard);
        published={};
    }else if(overlay)overlay(0,0,nullptr,nullptr,0,session,0);
    live=false;
}
void present(Shot s,float fov){
    s.stamp=GetTickCount64();
    if(sceneMode){
        {
            std::lock_guard<std::mutex> lock(guard);
            published=s;
        }
        if(!live){
            SetEnvironmentVariableW(L"MANGO_CJ_DRAWN",nullptr);
            live=SetEnvironmentVariableW(L"MANGO_CJ_ACTIVE",L"1")!=FALSE;
        }
        return;
    }
    float ratio=game::nativeOk(0xF9F0FE6C20641BA6ull)?GRAPHICS::_GET_ASPECT_RATIO():0.f;
    if(!(ratio>=.75f && ratio<=3.55f))ratio=16.f/9.f;
    const unsigned h=720,w=unsigned(h*ratio+.5f);
    if(!live){session=std::max(session+1,s.stamp);live=true;}
    if(scratch.size()<2*w*h)scratch.resize(2*w*h);
    uint32_t box[4]{};
    if(render::draw(*model,s,w,h,fov,box,scratch.data(),unsigned(scratch.size())))
        overlay(w,h,box,scratch.data(),box[2]*box[3]*2,session,s.stamp);
}
struct Lens {
    V eye,front,right,up;
    float fov;
    bool read(){
        eye=v(CAM::GET_FINAL_RENDERED_CAM_COORD());
        V rot=v(CAM::GET_FINAL_RENDERED_CAM_ROT(2));
        if(!finite(rot)||!finite(eye))return false;
        float rad=game::rotIsDegrees()?.01745329252f:1.f;
        float yaw=rot.z*rad,pitch=rot.x*rad,roll=rot.y*rad;
        front={-std::sin(yaw)*std::cos(pitch),std::cos(yaw)*std::cos(pitch),std::sin(pitch)};
        V side{std::cos(yaw),std::sin(yaw),0},n=cross(side,front);
        right=side*std::cos(roll)-n*std::sin(roll);
        up=side*std::sin(roll)+n*std::cos(roll);
        fov=CAM::GET_FINAL_RENDERED_CAM_FOV();
        if(fov>3.f)fov*=.01745329252f;
        return fov>.12f && fov<2.8f;
    }
    V local(V p)const{V a=p-eye;return {dot(a,right),dot(a,front),dot(a,up)};}
};
// VODKA's result uses 16-byte output slots, including the entity token.
Entity trace(const Lens& cam,V& point,toolbox::Contact* contact=nullptr){
    point=cam.eye+cam.front*215.f;
    int h=SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(
        vec(cam.eye),vec(point),-1,game::me(),7);
    alignas(16) uint64_t hit[2]{},end[2]{},normal[2]{},ent[2]{};
    if(vh::invoke<uint32_t>(0xAEF704E212175383ull,h,hit,end,normal,ent,FALSE)!=2 || !(hit[0]&255))return {};
    Vector3 pos{};std::memcpy(&pos,end,sizeof pos);
    if(!finite(v(pos)))return {};
    point=v(pos);
    Entity e{};e.a=ent[0];e.b=ent[1];
    if(contact){
        Vector3 n{};std::memcpy(&n,normal,sizeof n);
        if(!finite(v(n))||dot(v(n),v(n))<.01f)n=game::vec(0,0,1);
        *contact={e,pos,n,true};
    }
    return e;
}
uint32_t equipped(Ped me){
    alignas(16) uint64_t cur[2]{};
    vh::invoke<uint64_t>(0x465FE2ABC5781BB4ull,me,cur,0,FALSE);
    return uint32_t(cur[0]);
}
void begin(Ped p){
    st.owner=p;
    // The viewmodel has its own lens. Borrow first person only on supported
    // ports, and never write inventory or first-person preferences.
    if(!firstperson::on() && firstperson::supported()){
        firstperson::set(true);
        st.first=firstperson::on();
    }
    if(game::nativeOk(0x465FE2ABC5781BB4ull)&&game::nativeOk(0x12D191DEF700EF66ull)&&
       game::nativeOk(0xAB6883F352096D4Dull)&&game::nativeOk(0x770BD74372134FD0ull)){
        uint32_t prior=equipped(p);
        st.fists=WEAPON::_GET_DEFAULT_UNARMED_WEAPON_HASH(p);
        if(prior&&st.fists&&prior!=st.fists){
            st.wasArmed=prior;
            WEAPON::SET_CURRENT_PED_WEAPON(p,st.fists,TRUE,0,FALSE,FALSE,0);
        }
    }
}
void end(){
    hide();
    st.body.clear();
    if(st.first&&firstperson::on())firstperson::set(false);
    Ped p=st.owner;
    if(st.wasArmed&&p==game::me()&&game::exists(p)&&!ENTITY::IS_ENTITY_DEAD(p)&&
       !game::vehicle().valid()&&equipped(p)==st.fists&&WEAPON::HAS_PED_GOT_WEAPON(p,st.wasArmed,0,FALSE))
        WEAPON::SET_CURRENT_PED_WEAPON(p,st.wasArmed,TRUE,0,FALSE,FALSE,0);
    st={};
}
void operate(const Input& in,float dt,const Lens& cam,double now){
    Body& b=st.body;
    Shot s{};
    s.phase=float(std::fmod(now*13.,6.283185307));
    st.flash=std::max(0.f,st.flash-dt*4.f);
    if(toolOn){
        auto& cfg=toolbox::cfg;
        if(cfg.first.entity.valid()&&!cfg.first.valid())cfg.reset();
        if(toolbox::keys(in)){
            st.flash=0;
            if(ui::isOpen()){hide();return;}
        }else if(in.primary||in.thaw||in.thawAll){
            toolbox::Contact hit;
            trace(cam,st.lastHit,&hit);
            if(toolbox::use(hit,in.thaw||in.thawAll)&&hit.hit)st.flash=1;
        }
        s.mode=unsigned(cfg.mode);
        s.locked=cfg.first.entity.valid()||cfg.copying;
        s.beam=st.flash>.53f;
        toolbox::hint(in.pad);
    }else{
        if(!in.grab)b.release();
        if(in.thawAll){
            if(b.unfreezeAll()){st.flash=1;st.lastHit=cam.eye+cam.front*3.f;}
        }else if(in.thaw){
            V at;
            Entity e=trace(cam,at);
            if(e.valid()&&b.unfreeze(e)){st.flash=1;st.lastHit=at;}
        }
        if(in.grab){
            if(!b.holding()){
                Entity e=trace(cam,st.lastHit);
                if(e.valid()&&!spooner::tool::attached(e))b.grab(e,vec(st.lastHit),vec(cam.eye),vec(cam.front));
            }
            if(b.holding()&&b.move(vec(cam.eye),vec(cam.front),dt,in.wheel,in.yaw,in.pitch,in.roll,in.snap)){
                st.lastHit=v(b.point());
                if(in.freeze){
                    if(b.freeze())st.flash=1;
                    else if(b.holding())util::notify("Physgun: release a frozen object first");
                }
            }
            s.beam=!in.freeze;
        }
        s.locked=b.holding();
    }
    s.flash=st.flash;
    if(s.beam || s.flash>0){
        s.endpoint=cam.local(st.lastHit);
        if(s.endpoint.y<=.1f)s.endpoint={0,1,0};
        if((s.locked||s.flash>0)&&game::nativeOk(0xF206D80B2D261FB3ull))
            GRAPHICS::DRAW_LIGHT_WITH_RANGE(vec(st.lastHit),40,172,255,1.5f,.45f+st.flash);
    }
    float f=1-std::exp(-dt*12.f);
    V dq=st.front-cam.front;
    if(dot(st.front,st.front)<.5f)dq={};
    st.front=cam.front;
    st.sway+=(std::clamp(dot(dq,cam.right)*.35f,-.03f,.03f)-st.sway)*f;
    st.lift+=(std::clamp(dot(dq,cam.up)*.35f,-.025f,.025f)-st.lift)*f;
    st.pull+=((s.locked?1.f:0.f)-st.pull)*f;
    s.sway=st.sway;s.lift=st.lift+.003f*std::sin(float(std::fmod(now*2.,6.283185307)));s.pull=st.pull;
    present(s,cam.fov);
}
} // namespace
bool frame(unsigned w,unsigned h,float lens,uint32_t* box,uint32_t* pixels,unsigned count){
    Shot s;std::shared_ptr<const render::Model> m;
    {
        std::lock_guard<std::mutex> lock(guard);
        if(!published.stamp)return false;
        s=published;m=model;
    }
    if(!m||GetTickCount64()-s.stamp>260)return false;
    return render::draw(*m,s,w,h,lens,box,pixels,count);
}
void toolbox::transferPins(){
    st.body.transferPins(spooner::tool::keepFrozen);
}
void off(){
    toolOn=on=false;
    toolbox::cfg.reset();
    toolbox::shortcuts={};
    spooner::tool::stop();
    readInput(false,false,util::now(),0);
    if(st.started||live)end();
    std::vector<uint32_t>().swap(scratch);
}
bool supported(){
    if(!nativesAvailable())return false;
    for(int id:{203,211}){
        auto res=FindResourceW(g_module,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));
        if(!res||!SizeofResource(g_module,res))return false;
    }
    return true;
}
void unload(){
    off();
    spooner::tool::releaseWelds();
    std::vector<toolbox::props::Prop>().swap(toolbox::models);
    std::lock_guard<std::mutex> lock(guard);
    published={};
    model.reset();
    for(auto& asset:assets)asset.reset();
}
void tick(double now){
    if(!active()){
        if(st.started)off();
        else readInput(false,false,now,0);
        return;
    }
    if(st.started && model->tool!=toolOn)end();
    if(!st.started){
        if(!init()){const bool tool=toolOn;off();util::notify(tool?"Toolgun unavailable on this build":"Physgun unavailable on this build");return;}
        fun::stopSkin(); // only take over the shared overlay after successful initialization
        st.started=true;
    }
    auto p=game::me();
    if(st.owner.valid() && (p!=st.owner || !game::exists(p) || ENTITY::IS_ENTITY_DEAD(p))){
        off();return;
    }
    float dt=st.last?std::clamp(float(now-st.last),.004f,.1f):1.f/60.f;
    st.last=now;
    st.body.maintain();
    auto in=readInput(true,st.body.holding(),now,dt);
    if(toolOn&&game::vehicle().valid()){
        // Release the borrowed first-person view on entry. The scene editor
        // owns welded props and continues following their vehicles separately.
        if(st.first&&firstperson::on()){
            firstperson::set(false);
            st.first=false;
            st.resumeView=true;
        }
        hide();st.front={};st.flash=0;
        toolbox::cfg.reset();toolbox::shortcuts={};
        return;
    }
    Lens cam;
    if(!in.active||!cam.read()){
        toolbox::shortcuts={};
        if(st.body.holding())st.body.release();
        hide();st.front={};st.flash=0;
        return;
    }
    if(!st.owner.valid())begin(p);
    else if(st.resumeView){
        st.resumeView=false;
        if(!firstperson::on() && firstperson::supported()){
            firstperson::set(true);
            st.first=firstperson::on();
        }
    }
    operate(in,dt,cam,now);
}
} // namespace physgun
