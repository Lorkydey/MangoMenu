// Standalone input simulation. No game, Windows hooks or physical devices.
#include "../third_party/menu-sdk/types.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

enum { VK_LBUTTON=1, VK_RBUTTON, VK_TAB, VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN };
namespace {
bool front=true, menu=false, capture=false, car=false, down[256]={}, shotBlocked=false, wheelBlocked=false;
int wheel=0, dx=0, dy=0, mods=0, timerMs=1;
}
namespace ui {
enum class Hotkey { Menu, FavoritesWheel };
enum { kModAlt=1, kModCtrl=2, kModShift=4 };
bool keyDown(int k) { assert(front); return down[k]; }
bool keyPressed(int) { return false; }
int modsNow() { return mods; }
bool gameInFront() { return front; }
bool isOpen() { return menu; }
bool textInputActive() { return false; }
bool capturingKey() { return false; }
bool editingLayout() { return false; }
bool padComboHeld(int) { return false; }
int hotkey(Hotkey) { return 0; }
int padCombo(Hotkey) { return 0; }
}
namespace util {
struct Pad { unsigned buttons=0; int leftTrigger=0,rightTrigger=0,lx=0,ly=0,rx=0,ry=0; } pad;
bool padState(Pad* p) { assert(front); *p=pad; return true; }
unsigned joaat(const char* s) { return !std::strcmp(s,"INPUT_WEAPON_WHEEL"); }
}
namespace game {
bool nativeOk(uint64_t) { return true; }
bool exists(Entity p) { return p.valid(); }
Ped me() { return {1,1}; }
int player() { return 1; }
Vehicle vehicle() { return car ? Vehicle{2,1} : Vehicle{}; }
}
namespace PLAYER {
bool IS_PLAYER_PLAYING(int) { return true; }
void DISABLE_PLAYER_FIRING(Any,BOOL b) { shotBlocked=b; }
}
namespace PAD {
void DISABLE_CONTROL_ACTION(int,unsigned id,BOOL b) { if(id) wheelBlocked=b; }
float GET_CONTROL_NORMAL(int,unsigned) { return 0.f; }
}
namespace pads { void blockKey(int) {} void keepCameraPad(bool) {} void keepFromGame() {} }
namespace MISC { int GET_GAME_TIMER() { return timerMs; } }
namespace ENTITY { bool IS_ENTITY_DEAD(Entity) { return false; } }
namespace CAM {
bool IS_GAMEPLAY_CAM_RENDERING() { return true; }
bool IS_SCREEN_FADED_OUT() { return false; }
bool IS_SCREEN_FADING_OUT() { return false; }
}
namespace STREAMING { bool IS_PLAYER_SWITCH_IN_PROGRESS() { return false; } }
namespace freecam { bool active() { return false; } }
namespace noclip { bool active() { return false; } }
namespace teleport { bool busy() { return false; } }
namespace wardrobe { bool fittingCamera() { return false; } }
namespace spooner {
bool active() { return false; }
void physMouseOpen() { assert(!capture); capture=true; wheel=0; }
void physMouseClose() { assert(capture); capture=false; }
bool physMouseButton(int k) { assert(front); return down[k]; }
int physWheel() { int old=wheel; wheel=0; return old; }
void physMotion(bool turning, int& x, int& y) { x=turning ? dx : 0; y=turning ? dy : 0; }
}

namespace mango_manager {
enum Module { FavoritesWheel };
bool wheel=false;
bool enabled(Module){return wheel;}
}
#define MANGO_PHYS_INPUT_TEST
#include "../src/mango_phys_input.h"

int main() {
    using namespace physgun;
    mods=ui::kModAlt;down['X']=true;
    assert(!controls::menuBusy());
    mango_manager::wheel=true;
    assert(controls::menuBusy());
    mango_manager::wheel=false;
    assert(!controls::menuBusy());
    mods=0;down['X']=false;
    {
        controls::State edges;
        controls::Sample sample;
        sample.grab=true;  // Ignore a click carried over from selecting a prop.
        assert(!edges.poll(sample,false,0,.01f).primary);
        sample.grab=false;edges.poll(sample,false,.01,.01f);
        sample.grab=true;
        assert(edges.poll(sample,false,.02,.01f).primary);
        assert(!edges.poll(sample,false,.03,.01f).primary);
        sample.grab=false;sample.freeze=true;sample.wheel=-3;
        auto action=edges.poll(sample,false,.04,.01f);
        assert(action.secondary && action.step==-1 && !action.freeze);
        sample.wheel=5;
        action=edges.poll(sample,false,.05,.01f);
        assert(!action.secondary && action.step==1 && !action.primary);
    }
    double now=0;
    auto tick=[&](bool holding=false, bool enabled=true, bool pause=false) {
        now+=.02;
        if(!pause) timerMs+=20;
        shotBlocked=wheelBlocked=false;
        return readInput(enabled,holding,now,.02f);
    };
    assert(!tick(false,false).active && !capture && !shotBlocked);
    down[VK_LBUTTON]=true;
    assert(!tick().grab && capture && shotBlocked && wheelBlocked);
    down[VK_LBUTTON]=false;
    assert(!tick().grab && shotBlocked && wheelBlocked);
    down[VK_LBUTTON]=true;
    assert(tick().grab);
    wheel=2;
    assert(tick(true).wheel==2.f && tick(true).wheel==0.f);
    down['E']=down['Z']=true; mods=ui::kModShift; dx=10; dy=-10;
    auto i=tick(true);
    assert(i.rotate && i.snap && i.yaw<0 && i.pitch>0 && i.wheel>0);
    down['Z']=false; down['S']=true; mods=ui::kModCtrl;
    i=tick(true);
    assert(!i.snap && i.roll>0 && i.yaw==0 && i.wheel<0);
    down['S']=down['E']=false; mods=0;
    down[VK_RBUTTON]=true;
    i=tick(true);
    assert(i.grab && i.freeze);
    down[VK_RBUTTON]=false;
    assert(!tick().grab);
    down[VK_LBUTTON]=false; tick();
    down['R']=true; assert(tick().thaw && !tick().thaw);
    down['R']=false; tick();
    down['R']=true; i=tick(); assert(!i.thaw && i.thawAll);
    down['R']=false; tick();
    down['R']=true; assert(tick().thaw); down['R']=false;
    menu=true;
    assert(!tick().active && !capture && shotBlocked);
    wheel=3; menu=false; tick();
    down['R']=true; assert(tick().thaw); down['R']=false;
    util::pad.rightTrigger=180;
    assert(tick().grab);
    util::pad.rightTrigger=29; util::pad.buttons=0x301; util::pad.rx=32767;
    i=tick(true);
    assert(i.pad && i.grab && i.snap && i.rotate && i.yaw<0 && i.wheel>0);
    util::pad.leftTrigger=90; assert(tick(true).freeze);
    util::pad={}; tick();
    util::pad.buttons=0x4000; assert(tick().thaw); util::pad={};
    front=false; assert(!tick().active && !capture);
    front=true; down[VK_LBUTTON]=true;
    assert(!tick().grab && !tick().grab);
    down[VK_LBUTTON]=false; tick();
    down[VK_LBUTTON]=true; assert(tick().grab);
    assert(tick(true,true,true).grab);
    for(int k=0;k<5;++k) i=tick(true,true,true);
    assert(!i.active && !capture && !tick().grab);
    car=true; assert(!tick().active && !capture && !shotBlocked);
    car=false; down[VK_LBUTTON]=false; tick();
    down[VK_LBUTTON]=true; assert(tick().grab);
    assert(!tick(true,false).active && !capture && shotBlocked);
    down[VK_LBUTTON]=false; tick(false,false);
    assert(!tick(false,false).active && !shotBlocked);
    std::puts("Physgun keyboard, mouse, pad and handoff tests passed.");
}
