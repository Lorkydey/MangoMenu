#pragma once
#include <cstdint>
namespace physgun {
extern bool on;
extern bool toolOn;
inline bool active(){return on||toolOn;}
int buildTools();
void off();
void unload();
bool supported();
void tick(double now);
bool frame(unsigned,unsigned,float,uint32_t*,uint32_t*,unsigned);
}
