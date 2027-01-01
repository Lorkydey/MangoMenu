// Prefer the depth-aware scene pass. The bundled ViceHook can also present
// the same CPU-skinned mesh on a normal Windows host without that pass.
#include "mango_cj_mesh.h"
#include <cwchar>
#include <mutex>
#include <memory>
namespace bodyshape {
bool characterPose(const char* const*,Vector3*,bool*,int,int);
}
namespace cjlocal {
using namespace cjskin;
static std::mutex guard;
static std::shared_ptr<const Mesh> asset;
static Snapshot published;
static bool on=false,active=false,recovered=false;
// 'on' is the player's selection. The lifetime of a scene pass is shorter:
// weapon selection, ADS, streaming and pauses can all interrupt submission.
static constexpr uint64_t frameAge=260, poseGrace=160, lostGrace=250;
static uint64_t waiting=0,missingSince=0,lastPose=0;
static Palette lastBones{};
static Ped hidden{},owner{};
static int priorAlpha=255;
using OverlayFn=uint64_t (*)(unsigned,unsigned,const uint32_t*,const uint32_t*,unsigned,uint64_t,uint64_t);
static OverlayFn overlay=nullptr;
static bool portable=false;
static uint64_t session=0;
static std::vector<uint32_t> scratch;
static constexpr auto marker=L"MANGO_CJ_HIDDEN";
static std::wstring path(){return util::dataDir()+L"characters\\cj.msk";}
static std::wstring identity(Ped p){
    return std::to_wstring(GetCurrentProcessId())+L"/"+std::to_wstring(p.a)+L"/"+std::to_wstring(p.b);
}
static bool otherHide(){return player::state().invisible||freecam::ghostOn()||wardrobe::fittingCamera();}
static bool alphaSupported(){
    return game::nativeOk(0xB050D415E44AFE9Dull)&&game::nativeOk(0xE2618458F20896D4ull)&&
           game::nativeOk(0xB88626548BB4610Bull);
}
static void restoreAlpha(Ped ped,int original){
    if(ENTITY::GET_ENTITY_ALPHA(ped)!=0)return;
    if(original==255)ENTITY::RESET_ENTITY_ALPHA(ped);
    else if(original>0&&original<255)ENTITY::SET_ENTITY_ALPHA(ped,original,FALSE);
}
static void recover(){
    if(recovered)return;
    wchar_t tag[90]{};
    auto size=GetEnvironmentVariableW(marker,tag,90);
    if(!size||size>=90){recovered=true;return;}
    auto p=game::me();
    if(!game::exists(p))return;
    const auto id=identity(p);
    if(id==tag&&!otherHide())ENTITY::SET_ENTITY_VISIBLE(p,TRUE); // previous build
    const auto prefix=id+L"/alpha/";
    if(std::wstring(tag).compare(0,prefix.size(),prefix)==0&&alphaSupported()){
        wchar_t* end=nullptr;
        const auto level=std::wcstol(tag+prefix.size(),&end,10);
        if(end&&!*end&&level>0&&level<=255)restoreAlpha(p,int(level));
    }
    SetEnvironmentVariableW(marker,nullptr);
    SetEnvironmentVariableW(L"MANGO_CJ_ACTIVE",nullptr);
    recovered=true;
}
static void restoreBody(){
    if(hidden.valid()){
        if(game::exists(hidden))restoreAlpha(hidden,priorAlpha);
        SetEnvironmentVariableW(marker,nullptr);hidden={};
    }
}
static void release(){
    if(active&&portable&&overlay)overlay(0,0,nullptr,nullptr,0,session,0);
    if(active&&!portable){
        SetEnvironmentVariableW(L"MANGO_CJ_ACTIVE",nullptr);
        std::lock_guard<std::mutex> lock(guard);
        published={};
    }
    active=false;waiting=missingSince=lastPose=0;
    restoreBody();
    owner={};
}
static void off(){release();on=false;std::vector<uint32_t>().swap(scratch);}
static void unload(){
    off();
    std::lock_guard<std::mutex> lock(guard);
    published={};
    asset.reset();
}
static bool cameraSupported(){
    return game::nativeOk(0x13D4BE90ACAD1FDAull)&&game::nativeOk(0x7A22D9359FD97A42ull)&&
        game::nativeOk(0xE1AF7095FB508868ull)&&game::nativeOk(0x37B27ED0E86B4B03ull)&&
        game::nativeOk(0x805BFB3500369134ull);
}
static void fail(const char* msg){
    off();util::log("CJ: %s",msg);util::notify(msg);
}
static void change(){
    if(!on){off();return;}
    release();
    wchar_t ready[4]{};
    portable=GetEnvironmentVariableW(L"MANGO_CJ_SCENE",ready,4)!=1||ready[0]!=L'1';
    if(portable&&!overlay){
        HMODULE hook=GetModuleHandleW(L"ViceHook.dll");
        if(hook)overlay=reinterpret_cast<OverlayFn>(reinterpret_cast<void*>(GetProcAddress(hook,"mangoSkinOverlayV1")));
        if(!overlay)return fail("CJ needs the matching ViceHook.dll");
    }
    if(!alphaSupported())return fail("CJ body transparency unavailable");
    if(!cameraSupported())return fail("CJ camera unavailable");
    if(!asset){
        auto file=std::make_shared<Mesh>();
        if(!file->read(path()))return fail("CJ model missing or invalid");
        std::lock_guard<std::mutex> lock(guard);
        asset=std::move(file);
    }
    util::log("CJ: local mesh loaded, waiting for the first visible frame");
}
static V v3(Vector3 v){return {v.x,v.y,v.z};}
static bool pose(Ped ped,Snapshot& s){
    Pose p;Vector3 raw[JointCount]{};
    if(!bodyshape::characterPose(names,raw,p.found,JointCount,LEye))return false;
    for(int i=0;i<JointCount;++i)p.p[i]=v3(raw[i]);
    auto at=v3(game::coords(ped));
    if(!finite(at)||len(p.p[LHip]-at)>2.35f||!retarget(asset->bind,p,s.bones))return false;
    if(game::me()!=ped)return false;
    return true;
}
static bool camera(Snapshot& s){
    s.eye=v3(CAM::GET_FINAL_RENDERED_CAM_COORD());
    auto rot=v3(CAM::GET_FINAL_RENDERED_CAM_ROT(2));
    if(!finite(rot)||!finite(s.eye))return false;
    float rad=game::rotIsDegrees()?.01745329252f:1.f;
    float a=rot.z*rad,b=rot.x*rad,r=rot.y*rad;
    s.front={-std::sin(a)*std::cos(b),std::cos(a)*std::cos(b),std::sin(b)};
    V side{std::cos(a),std::sin(a),0};
    V n=cross(side,s.front);
    s.right=side*std::cos(r)-n*std::sin(r);
    s.up=side*std::sin(r)+n*std::cos(r);
    float d=dot(s.bones[0].to-s.eye,s.front);
    // Over-the-shoulder aim can be close to the head, or place the waist
    // behind the camera. Keep the near guard for a lens inside the skull.
    float headDepth=dot(s.bones[5].to-s.eye,s.front);
    if(!(std::max(d,headDepth)>.18f&&d<55.f)||len(s.eye-s.bones[5].to)<.23f)return false;
    float fov=CAM::GET_FINAL_RENDERED_CAM_FOV();
    s.fov=fov>3.f?fov*.01745329252f:fov;
    if(game::nativeOk(0x3D4E6E6637D30DF7ull)&&game::nativeOk(0x47DC2440B1E9DDCEull)){
        float angle=(CLOCK::GET_CLOCK_HOURS()+CLOCK::GET_CLOCK_MINUTES()/60.f-6.f)*.261799388f;
        s.light=unit({std::cos(angle),-.42f,.90f*std::sin(angle)});
        s.day=sat(s.light.z*4.f+.42f);
    }
    return true;
}
// Do not give the hook a pointer into plugin memory beyond this call.
// Keep the render scratch buffer across frames, bounded even on ultrawide.
static uint64_t presentPortable(const Snapshot& s){
    constexpr unsigned height=720;
    float aspect=game::nativeOk(0xF9F0FE6C20641BA6ull)?GRAPHICS::_GET_ASPECT_RATIO():0.f;
    if(!(aspect>=.75f&&aspect<=3.55f))aspect=16.f/9.f;
    const unsigned width=unsigned(height*aspect+.5f);
    const unsigned words=width*height*2;
    if(scratch.size()<words)scratch.resize(words);
    uint32_t box[4]{};
    if(!draw(*asset,s,width,height,s.fov,box,scratch.data(),words))return 0;
    return overlay(width,height,box,scratch.data(),box[2]*box[3]*2,session,s.stamp);
}
static void tick(Ped ped,bool play){
    if(!on){if(active||hidden.valid())off();return;}
    if(!asset){change();if(!on||!asset)return;}
    if(owner.valid()&&owner!=ped)release();
    if(!play||otherHide()||!ENTITY::IS_ENTITY_VISIBLE(ped)||
       (!hidden.valid()&&ENTITY::GET_ENTITY_ALPHA(ped)<=0)){
        release();return;
    }
    // The Windows surface has no scene depth. Yield to enclosed vehicles,
    // screen fades and scripted transitions rather than drawing over them.
    if(portable&&(game::vehicle().valid()||
       (game::nativeOk(0x20D007B80AB8D37Full)&&CAM::IS_SCREEN_FADED_OUT())||
       (game::nativeOk(0x184772FFFD0C6410ull)&&CAM::IS_SCREEN_FADING_OUT()))){
        release();return;
    }
    uint64_t now=GetTickCount64();
    Snapshot s;
    if(pose(ped,s)){
        lastBones=s.bones;lastPose=now;
    }else{
        // A weapon animation may briefly invalidate a hand or shoulder.
        // Only reuse this ped's last pose, and always sample the current camera.
        if(!active||!hidden.valid()||!lastPose||now-lastPose>poseGrace||game::me()!=ped){
            release();return;
        }
        s.bones=lastBones;
    }
    if(!camera(s)){release();return;}
    s.stamp=now;
    uint64_t last=0;
    if(portable){
        if(!active){owner=ped;waiting=now;session=std::max(session+1,now);active=true;}
        last=presentPortable(s);
    }else{
        {
            std::lock_guard<std::mutex> lock(guard);
            published=s;
        }
        if(!active){
            owner=ped;waiting=now;
            SetEnvironmentVariableW(L"MANGO_CJ_DRAWN",nullptr);
            if(!SetEnvironmentVariableW(L"MANGO_CJ_ACTIVE",L"1"))return fail("CJ renderer unavailable");
            active=true;return;
        }
        wchar_t drawn[32]{};
        auto n=GetEnvironmentVariableW(L"MANGO_CJ_DRAWN",drawn,32);
        last=n&&n<32?_wcstoui64(drawn,nullptr,10):0;
    }
    // Sample time AFTER reading the render worker's acknowledgement. A stall
    // before this tick (e.g. the weapon wheel) is not a failed resubmission.
    now=GetTickCount64();
    if(!last||last<waiting||last>now||now-last>frameAge){
        if(!hidden.valid())return;
        if(!missingSince)missingSince=now;
        if(now-missingSince>=lostGrace){
            // Show the base body if the scene pass really stopped. Stay armed
            // and keep publishing until a fresh draw, without touching inventory.
            restoreBody();
            waiting=now;
            util::log("CJ: waiting for scene to resume");
        }
        return;
    }
    missingSince=0;
    if(!hidden.valid()){
        priorAlpha=ENTITY::GET_ENTITY_ALPHA(ped);
        if(priorAlpha<=0||priorAlpha>255){release();return;}
        const auto tag=identity(ped)+L"/alpha/"+std::to_wstring(priorAlpha);
        if(!SetEnvironmentVariableW(marker,tag.c_str()))return fail("CJ could not save visibility");
        hidden=ped;
        util::log("CJ: skin submitted, following player (%s)",portable?"ViceHook":"scene");
    }
    // Hide only the story geometry. SET_ENTITY_VISIBLE also suppresses
    // attached weapons, including guns equipped after CJ was activated.
    ENTITY::SET_ENTITY_ALPHA(ped,0,FALSE);
}
} // namespace cjlocal
// Called synchronously on the scene worker. Only immutable CPU data crosses
// the boundary. All game and visibility operations stay on the script fiber.
extern "C" __declspec(dllexport) int WINAPI MangoSkinFrameV1(unsigned w,unsigned h,float lens,
    uint32_t* rect,uint32_t* target,unsigned count) noexcept {
    try {
        if(physgun::frame(w,h,lens,rect,target,count))return 1;
        cjskin::Snapshot shot;std::shared_ptr<const cjskin::Mesh> mesh;
        {
            std::lock_guard<std::mutex> lock(cjlocal::guard);
            mesh=cjlocal::asset;shot=cjlocal::published;
        }
        if(!mesh||!shot.stamp||GetTickCount64()-shot.stamp>cjlocal::frameAge)return 0;
        return cjskin::draw(*mesh,shot,w,h,lens,rect,target,count)?1:0;
    } catch(...) {return 0;}
}
