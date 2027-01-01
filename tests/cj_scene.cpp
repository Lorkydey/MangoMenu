// Offline CJ bridge test. Pass a local resource root containing characters/cj.msk.
// This harness supplies a deterministic clock and mock game natives.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "types.h"
#include "mango_cj_mesh.h"
#include <iostream>
#include <cassert>
#include <chrono>
using namespace cjskin;
Pose samplePose(const Skeleton& b,float cycle,bool rest){
    Pose p; for(int i=0;i<LEye;++i)p.found[i]=true;
    p.p[Head]=b[5];p.p[Neck]=b[4];
    p.p[LEye]={.034f,-.097f,1.72f};p.p[REye]={-.034f,-.097f,1.72f};
    p.found[LEye]=p.found[REye]=true;
    for(int s=0;s<2;s++){
        int i=6+8*s,arm=LShoulder+s*3,leg=LHip+s*3;
        float dir=s?-1.f:1.f,phase=cycle+3.14159265f*s;
        auto& shoulder=p.p[arm]=b[i+1];
        auto& elbow=p.p[arm+1]=b[i+2];
        auto& wrist=p.p[arm+2]=b[i+3];
        auto& hip=p.p[leg]=b[i+4];
        auto& knee=p.p[leg+1]=b[i+5];
        auto& ankle=p.p[leg+2]=b[i+6];
        if(!rest){
            float u=std::sin(phase);
            float swing=.70f*u-.05f;
            float bend=swing-.85f;
            elbow=shoulder+V{dir*.063f,.286f*std::sin(swing),-.286f*std::cos(swing)};
            wrist=elbow+V{dir*.012f,.28f*std::sin(bend),-.28f*std::cos(bend)};
            swing=-.70f*u-.23f;bend=swing+.22f+std::max(0.f,std::cos(phase))*1.40f;
            knee=hip+V{dir*.006f,.404f*std::sin(swing),-.404f*std::cos(swing)};
            ankle=knee+V{dir*.003f,.434f*std::sin(bend),-.434f*std::cos(bend)};
        }
        p.p[LToe+s]=ankle+(b[i+7]-b[i+6]);
        p.found[LToe+s]=true;
    }
    return p;
}
static std::wstring dir;
static Pose input;
static Ped current{1,1};
static int alpha[3]={255,255,255};
static bool isVisible[3]={true,true,true},hiding=false,ghost=false,fitting=false,natives=true,available=true;
namespace game {
static bool riding=false;
Vehicle vehicle(){return riding?Vehicle{3,3}:Vehicle{};}
bool nativeOk(uint64_t){return natives;}
Ped me(){return current;}
bool exists(Ped x){return x.valid();}
Vector3 coords(Ped){return {0,0,.92f};}
bool rotIsDegrees(){return true;}
}
namespace bodyshape {
bool characterPose(const char*const* list,Vector3* out,bool* found,int count,int required){
    assert(count==JointCount&&required==LEye&&!strcmp(list[LHip],"skel_l_thigh"));
    if(!available)return false;
    for(int i=0;i<count;i++){
        auto v=input.p[i];
        out[i]={v.x,v.y,v.z};found[i]=input.found[i];
    }
    return true;
}
}
namespace ENTITY {
int GET_ENTITY_ALPHA(Ped p){return alpha[p.a];}
void RESET_ENTITY_ALPHA(Ped p){alpha[p.a]=255;}
void SET_ENTITY_ALPHA(Ped p,int v,BOOL cascade){assert(!cascade);alpha[p.a]=v;}
bool IS_ENTITY_VISIBLE(Ped p){return isVisible[p.a];}
void SET_ENTITY_VISIBLE(Ped p,BOOL v){isVisible[p.a]=v!=0;}
}
namespace player {struct State{bool invisible;};State state(){return {hiding};}}
namespace freecam {bool ghostOn(){return ghost;}}
namespace wardrobe {bool fittingCamera(){return fitting;}}
namespace util {
void log(const char*,...){}
void notify(const char* msg){std::cout<<msg<<std::endl;}
std::wstring dataDir(){return dir;}
}
namespace GRAPHICS {float _GET_ASPECT_RATIO(){return 16.f/9.f;}}
namespace CAM {
bool IS_SCREEN_FADED_OUT(){return false;}
bool IS_SCREEN_FADING_OUT(){return false;}
Vector3 eye={0,-2.35f,.92f};
Vector3 GET_FINAL_RENDERED_CAM_ROT(int){return {0,0,0};}
Vector3 GET_FINAL_RENDERED_CAM_COORD(){return eye;}
float GET_FINAL_RENDERED_CAM_FOV(){return 50.f;}
}
namespace CLOCK {int GET_CLOCK_HOURS(){return 12;}int GET_CLOCK_MINUTES(){return 3;}}
static uint64_t fakeClock=92000;
#define GetTickCount64() fakeClock
// This isolated fixture exercises the character path with no tool active.
namespace physgun { bool frame(unsigned,unsigned,float,uint32_t*,uint32_t*,unsigned){return false;} }
#include "mango_cj_live.inc"
int wmain(int argc,wchar_t**argv){
    assert(argc==2);dir=std::wstring(argv[1])+L"\\";
    Mesh mesh;assert(mesh.read(cjlocal::path()));
    input=samplePose(mesh.bind,0,false);
    std::vector<uint32_t> px(1920*1080*2);
    uint32_t box[4]{};
    auto frame=[&](){return MangoSkinFrameV1(1920,1080,.85f,box,px.data(),unsigned(px.size()));};
    auto submit=[&](){
        assert(frame());
        SetEnvironmentVariableW(L"MANGO_CJ_DRAWN",std::to_wstring(GetTickCount64()).c_str());
    };
    auto begin=[](){cjlocal::on=true;cjlocal::change();};
    auto tick=[](){cjlocal::tick(current,true);};
    cjlocal::recover();assert(!frame());
    SetEnvironmentVariableW(L"MANGO_CJ_SCENE",nullptr);
    begin();assert(!cjlocal::on&&alpha[1]==255);
    SetEnvironmentVariableW(L"MANGO_CJ_SCENE",L"1");
    natives=false; begin();assert(!cjlocal::on);natives=true;
    begin();tick();assert(alpha[1]==255);
    submit();tick();assert(alpha[1]==0);
    for(int i=0;i<60;i++){
        input=samplePose(mesh.bind,i*.12f,false);
        tick();submit();assert(alpha[1]==0);
    }

    // Equipped guns inherit visibility from the ped, but not body-only alpha.
    assert(isVisible[1] && alpha[1]==0);
    for(int swap=0;swap<6;++swap){
        alpha[1]=255;fakeClock+=60;tick();submit();
        assert(isVisible[1]&&alpha[1]==0&&cjlocal::on);
    }
    puts("PASS weapon swaps keep attachment visibility and conceal only the story geometry");
    // Reproduce both measured stalls from the local VODKA log.
    for(int ms : {1448,1468,8000}) {
        fakeClock+=ms;
        assert(!frame()); // expired snapshot is not reused
        tick(); assert(cjlocal::on&&cjlocal::active&&alpha[1]==0);
        submit(); fakeClock+=36;tick();assert(alpha[1]==0);
    }
    puts("PASS repeated weapon stalls 1448ms, 1468ms, pause 8s");
    // Seated pose, both knees bent. The driver's bone transforms remain valid.
    auto standing=input;
    for(int leg:{LHip,RHip}){
        input.p[leg+1]=input.p[leg]+V{0,-.42f,-.05f};
        input.p[leg+2]=input.p[leg+1]+V{0,-.12f,-.38f};
    }
    fakeClock+=250;tick();submit();tick();assert(alpha[1]==0);
    input=standing;fakeClock+=210;tick();submit();tick();assert(alpha[1]==0);
    // Close camera on a shoulder, not the camera inside the head.
    CAM::eye={.24f,-.35f,1.58f};
    tick();submit();tick();assert(alpha[1]==0);
    CAM::eye={input.p[Head].x,input.p[Head].y,input.p[Head].z};
    tick();assert(alpha[1]==255&&!frame()&&cjlocal::on);
    CAM::eye={0,-2.35f,.92f};
    tick();submit();tick();assert(alpha[1]==0);
    puts("PASS shoulder and seated poses, near guard + return");
    available=false;fakeClock+=70;tick();assert(alpha[1]==0&&frame());
    fakeClock+=105;tick();assert(alpha[1]==255&&!frame()&&cjlocal::on);
    fakeClock+=3400;tick();assert(alpha[1]==255&&!frame()&&cjlocal::on);
    available=true;tick();submit();tick();assert(alpha[1]==0);
    current={2,2};tick();assert(alpha[1]==255&&alpha[2]==255);submit();tick();assert(alpha[2]==0);
    cjlocal::tick(current,false);assert(alpha[2]==255&&cjlocal::on);
    ghost=true;tick();assert(alpha[2]==255&&!frame());ghost=false;
    tick();submit();tick();assert(alpha[2]==0);
    fitting=true;tick();assert(cjlocal::on&&!frame());fitting=false;
    tick();submit();tick();assert(alpha[2]==0);
    puts("PASS temporary pose, sustained skeleton loss, owner swap, ghost, fitting");
    SetEnvironmentVariableW(L"MANGO_CJ_DRAWN",L"1");tick();assert(alpha[2]==0&&cjlocal::on);
    fakeClock+=300;tick();assert(alpha[2]==255&&cjlocal::active&&cjlocal::on);
    fakeClock+=3900;tick();assert(alpha[2]==255&&cjlocal::on);
    SetEnvironmentVariableW(L"MANGO_CJ_DRAWN",std::to_wstring(fakeClock+9999).c_str());tick();assert(alpha[2]==255);
    submit();tick();assert(alpha[2]==0&&cjlocal::on);
    cjlocal::off();assert(!cjlocal::on&&alpha[2]==255&&!frame());
    begin();tick();fakeClock+=5000;tick();assert(cjlocal::on&&alpha[2]==255);
    submit();tick();assert(alpha[2]==0);
    SetEnvironmentVariableW(L"MANGO_CJ_DRAWN",nullptr);
    tick();cjlocal::off();assert(alpha[2]==255&&!frame());
    fakeClock+=1500;tick();assert(!cjlocal::active&&!cjlocal::on&&alpha[2]==255&&!frame());
    puts("PASS sustained renderer loss, delayed start, fresh draw recovery, off during loss");
    alpha[2]=173;begin();tick();submit();tick();assert(alpha[2]==0);
    cjlocal::off();assert(alpha[2]==173);
    begin();tick();submit();tick();alpha[2]=118;cjlocal::off();
    assert(alpha[2]==118);
    begin();tick();submit();tick();assert(alpha[2]==0);
    cjlocal::recovered=false;cjlocal::recover();assert(alpha[2]==118);
    cjlocal::off();
    alpha[2]=0;begin();tick();assert(!frame()&&cjlocal::on);cjlocal::off();assert(alpha[2]==0);
    alpha[2]=255;begin();tick();submit();tick();assert(alpha[2]==0);
    hiding=true;isVisible[2]=false;tick();
    assert(!isVisible[2]&&alpha[2]==255&&!frame());cjlocal::off();
    puts("PASS restore custom alpha, preserve external changes and hot reload, respect invisibility");
    SetEnvironmentVariableW(L"MANGO_CJ_SCENE",nullptr);
    static uint64_t sessionSeen=0,lastPresented=0;
    static int clears=0;
    cjlocal::overlay=[](unsigned w,unsigned h,const uint32_t* rect,const uint32_t* pixels,
                      unsigned count,uint64_t session,uint64_t stamp)->uint64_t{
        assert(session);
        if(!count){
            assert(!rect&&!pixels&&session==sessionSeen);
            ++clears;lastPresented=0;return 0;
        }
        assert(w==1280&&h==720&&pixels&&rect&&rect[2]*rect[3]*2==count);
        if(session!=sessionSeen){sessionSeen=session;lastPresented=0;}
        auto previous=lastPresented; lastPresented=stamp;return previous;
    };
    hiding=false;isVisible[2]=true;alpha[2]=255;CAM::eye={0,-2.35f,.92f};
    begin();tick();assert(alpha[2]==255);
    fakeClock+=40;tick();assert(alpha[2]==0&&cjlocal::on&&cjlocal::portable&&!frame());
    fakeClock+=1450;tick();fakeClock+=40;tick();assert(alpha[2]==0);
    game::riding=true;tick();assert(alpha[2]==255&&clears==1&&cjlocal::on);
    const auto old=sessionSeen;
    game::riding=false;tick();assert(alpha[2]==255&&sessionSeen!=old);
    fakeClock+=40;tick();assert(alpha[2]==0);
    cjlocal::unload();assert(clears==2&&alpha[2]==255&&!cjlocal::on);
    assert(!cjlocal::asset && !cjlocal::scratch.capacity() && !frame());
    puts("PASS portable CJ first present, weapon stall, vehicle suppression, fresh session, clear");
    return 0;
}
