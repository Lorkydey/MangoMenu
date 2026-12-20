#pragma once
#include <cstdint>
#include <cstring>

// Versioned, fixed-width transfer between the menu and the overlay.
// All strings are copied. The overlay never owns a pointer into the menu.
namespace mango_inspect {
constexpr uint32_t version=3;
struct Pointer {
    int x=0,y=0,width=0,height=0,wheel=0;
    uint32_t held=0,pan=0;
};
struct Sheet {
    uint32_t abi=version,socket=0;
    float scale=1,fade=1,focus=1;
    float edge=.235f,row=.3f,panX=0,panY=0;
    bool operator==(const Sheet& other)const{
        return abi==other.abi && socket==other.socket && scale==other.scale && fade==other.fade &&
               focus==other.focus && edge==other.edge && row==other.row && panX==other.panX && panY==other.panY;
    }
};
// Optional extension. The original Sheet and mangoInspect ABI remain intact.
struct Motion {
    Sheet view;
    float yaw=0,pitch=0,vx=0,vy=0;
    int32_t x=0,y=0,height=0;
    uint32_t dragging=0,reset=0;
    bool operator==(const Motion& o)const{
        return view==o.view && yaw==o.yaw && pitch==o.pitch && vx==o.vx && vy==o.vy &&
            x==o.x && y==o.y && height==o.height && dragging==o.dragging && reset==o.reset;
    }
};
struct Anchor {uint32_t slot;float x,y,z;};
struct Point {uint32_t slot;float x,y;};
}
