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
struct Anchor {uint32_t slot;float x,y,z;};
struct Point {uint32_t slot;float x,y;};
}
