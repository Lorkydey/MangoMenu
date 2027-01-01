#pragma once
#ifndef MANGO_PHYS_INPUT_TEST
#include "kerosene.h"
#include "mango_manager.h"
#endif
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace physgun {
struct Input {
    bool active=false, grab=false, freeze=false, thaw=false, thawAll=false;
    bool rotate=false, snap=false, pad=false;
    bool primary=false, secondary=false;
    int step=0;
    float wheel=0, yaw=0, pitch=0, roll=0; // positive = away, left, up; angles in degrees per frame
};

namespace controls {
// Separate the input edges from hardware polling. Menus, focus loss and
// switching tools all reset this state, including the double-tap window.
struct Sample {
    bool grab=false, freeze=false, reload=false, tapped=false, rotate=false, snap=false, roll=false, pad=false;
    float wheel=0, travel=0, dx=0, dy=0, stickX=0, stickY=0;
};
inline float stick(int raw) {
    const float x=std::clamp((std::abs(raw)-6000.f)/26767.f,0.f,1.f);
    return std::copysign(x*(.35f+.65f*x*x),float(raw));
}
inline bool trigger(int raw, bool held) { return raw >= (held ? 23 : 45); }
struct Clock {
    double previous=-1, changed=-1;
    int last=0;
    bool running(double now, int ms) {
        const bool resumed=previous>=0 && now-previous>.45;
        previous=now;
        if(changed<0 || ms!=last) { changed=now; last=ms; }
        // Some hosts give two input ticks for the same simulation frame.
        return !resumed && (!ms || now-changed<.075);
    }
};
struct State {
    bool ready=false, waitRelease=false, prevFreeze=false, prevReload=false, lastPad=false, prevGrab=false;
    double lastTap=-1;
    Input poll(const Sample& s, bool holding, double now, float dt) {
        Input in{};
        in.active=true;
        in.pad=s.pad;
        if(!ready) {
            ready=!s.grab && !s.freeze && !s.reload && !s.tapped;
            return in; // don't start a grab with the click that closed a menu
        }
        if(!s.grab) waitRelease=false;
        in.grab=s.grab && !waitRelease;
        in.primary=s.grab && !prevGrab;
        in.secondary=s.freeze && !prevFreeze;
        in.step=(s.wheel>0)-(s.wheel<0);
        prevGrab=s.grab;
        in.freeze=holding && in.grab && s.freeze && !prevFreeze;
        if(in.freeze) waitRelease=true; // no automatic re-grab while still firing
        prevFreeze=s.freeze;
        if(in.freeze) lastTap=-1;
        if((s.reload || s.tapped) && !prevReload) {
            in.thawAll=lastTap>=0 && s.pad==lastPad && now>lastTap && now-lastTap<=.35;
            in.thaw=!in.thawAll;
            lastPad=s.pad;
            lastTap=in.thawAll ? -1 : now;
        }
        prevReload=s.reload;
        if(!in.grab || !holding || in.freeze) return in;
        dt=std::clamp(dt,0.f,.08f);
        in.wheel=std::clamp(s.wheel,-12.f,12.f)+s.travel*(10.f*dt);
        if(s.rotate) {
            in.rotate=true;
            in.snap=s.snap;
            // Relative mouse samples already include time. Sticks report a rate.
            const float across=std::clamp(s.dx*.22f,-75.f,75.f)+s.stickX*(150.f*dt);
            in.pitch=std::clamp(-s.dy*.22f,-75.f,75.f)+s.stickY*(125.f*dt);
            if(s.roll) in.roll=across;
            else in.yaw=-across;
        }
        return in;
    }
};
} // namespace controls
} // namespace physgun

namespace spooner {
void physMouseOpen();
void physMouseClose();
bool physMouseButton(int vk);
int physWheel();
void physMotion(bool turning, int& x, int& y);
}

namespace physgun {
namespace controls {
inline bool menuBusy() {
    if(ui::isOpen() || ui::textInputActive() || ui::capturingKey() || ui::editingLayout()) return true;
    if(ui::padComboHeld(ui::padCombo(ui::Hotkey::Menu))) return true;
    if(!mango_manager::enabled(mango_manager::FavoritesWheel)) return false;
    const auto key=ui::hotkey(ui::Hotkey::FavoritesWheel);
    const int pair=ui::padCombo(ui::Hotkey::FavoritesWheel);
    return (pair && ui::padComboHeld(pair)) || (key && ui::keyDown(key)) ||
           ((ui::modsNow() & ui::kModAlt) && ui::keyDown('X'));
}
inline bool playing() {
    if(!ui::gameInFront() || spooner::active() || freecam::active() || noclip::active() ||
       teleport::busy() || wardrobe::fittingCamera() || game::vehicle().valid()) return false;
    const auto p=game::me();
    return game::exists(p) && !ENTITY::IS_ENTITY_DEAD(p) && CAM::IS_GAMEPLAY_CAM_RENDERING() &&
           !CAM::IS_SCREEN_FADED_OUT() && !CAM::IS_SCREEN_FADING_OUT() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() &&
           (!game::nativeOk(0x93551A734004CA67ull) || PLAYER::IS_PLAYER_PLAYING(game::player()));
}
inline void muteWeapon() {
    // The host can poll mouse buttons independently of window messages.
    PLAYER::DISABLE_PLAYER_FIRING(static_cast<Any>(game::player()),TRUE);
    if(!game::nativeOk(0xF863094301664992ull)) return;
    static const uint32_t ids[]={
        util::joaat("INPUT_ATTACK"),util::joaat("INPUT_ATTACK2"),util::joaat("INPUT_AIM"),
        util::joaat("INPUT_MELEE_ATTACK"),util::joaat("INPUT_MELEE_ATTACK_LIGHT"),util::joaat("INPUT_MELEE_ATTACK_HEAVY"),
        util::joaat("INPUT_RELOAD"),util::joaat("INPUT_SELECT_WEAPON"),util::joaat("INPUT_WEAPON_WHEEL"),
        util::joaat("INPUT_WEAPON_WHEEL_NEXT"),util::joaat("INPUT_WEAPON_WHEEL_PREV"),
        util::joaat("INPUT_SELECT_NEXT_WEAPON"),util::joaat("INPUT_SELECT_PREV_WEAPON")
    };
    for(auto id:ids) PAD::DISABLE_CONTROL_ACTION(0,id,TRUE);
}
inline float look(uint32_t control) {
    const float v=PAD::GET_CONTROL_NORMAL(0,control);
    return std::isfinite(v) ? std::clamp(v,-4.f,4.f)*33.f : 0.f;
}
inline void turn(Sample& s, bool padTurn, int dx, int dy, const util::Pad& p) {
    static const uint32_t lr=util::joaat("INPUT_LOOK_LR"),ud=util::joaat("INPUT_LOOK_UD");
    if(padTurn) {
        pads::keepCameraPad(true);
        s.stickX=stick(p.rx);
        s.stickY=stick(p.ry);
    } else {
        s.dx=float(dx); s.dy=float(dy);
        if(!dx && !dy && game::nativeOk(0xACD84A9C13C36472ull)) {
            s.dx=look(lr); s.dy=look(ud);
        }
        s.stickX=float(ui::keyDown(VK_RIGHT))-float(ui::keyDown(VK_LEFT));
        s.stickY=float(ui::keyDown(VK_UP))-float(ui::keyDown(VK_DOWN));
        s.travel=float(ui::keyDown('W') || ui::keyDown('Z'))-float(ui::keyDown('S'));
        for(int vk:{'W','Z','S'}) pads::blockKey(vk);
    }
    if(!game::nativeOk(0xF863094301664992ull)) return;
    PAD::DISABLE_CONTROL_ACTION(0,lr,TRUE);
    PAD::DISABLE_CONTROL_ACTION(0,ud,TRUE);
    PAD::DISABLE_CONTROL_ACTION(0,util::joaat("INPUT_MOVE_UD"),TRUE);
    PAD::DISABLE_CONTROL_ACTION(0,util::joaat("INPUT_SPRINT"),TRUE);
}
} // namespace controls

// Call every frame, even when disabled, to end any previous mouse capture.
inline Input readInput(bool enabled, bool holding, double now, float dt) {
    using namespace controls;
    static State state;
    static bool captured=false, draining=false, rt=false, lt=false, pad=false;
    static Clock clock;
    if(!enabled && !captured && !draining) return {};
    const bool live=playing();
    if(live && (enabled || draining)) muteWeapon();
    bool accept=enabled && live && !menuBusy();
    if(accept && game::nativeOk(0x582C0998B0981713ull))
        accept=clock.running(now,MISC::GET_GAME_TIMER());
    else clock={};
    if(!accept) {
        if(captured) {
            spooner::physMouseClose();
            captured=false;
            state={};
        }
        if(draining && live) {
            util::Pad p{};
            draining=spooner::physMouseButton(VK_LBUTTON) || (util::padState(&p) && trigger(p.rightTrigger,true));
        } else draining=false;
        rt=lt=false;
        return {};
    }
    if(!captured) {
        spooner::physMouseOpen();
        captured=true;
    }
    util::Pad p{};
    if(!util::padState(&p)) { p={}; pad=false; }
    rt=trigger(p.rightTrigger,rt); lt=trigger(p.leftTrigger,lt);
    const bool left=spooner::physMouseButton(VK_LBUTTON), right=spooner::physMouseButton(VK_RBUTTON);
    const bool x=(p.buttons & 0x4000)!=0, rb=(p.buttons & 0x0200)!=0;
    if(ui::keyDown('R') || ui::keyPressed('R')) pad=false;
    else if(x) pad=true;
    else if(left || right || ui::keyDown('E')) pad=false;
    else if(rt || lt || rb) pad=true;
    Sample s{};
    s.pad=pad;
    draining=s.grab=left || rt;
    s.freeze=right || lt;
    s.reload=ui::keyDown('R') || x;
    s.tapped=ui::keyPressed('R');
    s.wheel=float(spooner::physWheel());
    pads::blockKey(VK_LBUTTON); pads::blockKey(VK_RBUTTON);
    pads::blockKey('R'); pads::blockKey(VK_TAB);
    if(x && game::nativeOk(0xF863094301664992ull))
        PAD::DISABLE_CONTROL_ACTION(0,util::joaat("INPUT_JUMP"),TRUE);
    const bool held=holding && s.grab && state.ready && !state.waitRelease;
    s.rotate=held && (ui::keyDown('E') || rb);
    int dx,dy;
    spooner::physMotion(s.rotate && !rb,dx,dy);
    if(held) {
        pads::blockKey('E');
        if(game::nativeOk(0xF863094301664992ull)) {
            PAD::DISABLE_CONTROL_ACTION(0,util::joaat("INPUT_CONTEXT"),TRUE);
            PAD::DISABLE_CONTROL_ACTION(0,util::joaat("INPUT_COVER"),TRUE);
        }
        if(s.rotate) {
            s.snap=(ui::modsNow() & ui::kModShift) || (p.buttons & 0x0100);
            s.roll=(ui::modsNow() & ui::kModCtrl) || (p.buttons & 0x0080);
            turn(s,rb,dx,dy,p);
        }
        if(p.buttons & 3) {
            pads::keepFromGame();
            s.travel=float(p.buttons & 1)-float((p.buttons >> 1)&1);
        }
    }
    return state.poll(s,holding,now,dt);
}
} // namespace physgun
