#pragma once
#include <cstdint>
struct Entity {
    uint64_t a=0, b=0;
    bool valid() const { return a!=0; }
    bool operator==(const Entity& o) const {return a==o.a && b==o.b;}
    bool operator!=(const Entity& o) const {return !(*this==o);}
};
using Vehicle = Entity;
using Ped = Entity;
using Object = Entity;
struct Vector3 { float x=0, y=0, z=0; };
namespace PED { inline bool IS_PED_ON_ANY_BIKE(Ped) { return false; } }
namespace vh {
void remove(uint64_t native, Vehicle car, uint64_t item);
template<class R> R invoke(uint64_t native, Vehicle car, uint64_t item) { return remove(native,car,item); }
}
