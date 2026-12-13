// Mango runs offline. Do not query or propose releases of the upstream menu.
#include "kerosene.h"
namespace updates {
bool& enabled(){static bool off=false; return off;}
void tick(double){}
void checkNow(){}
State state(){return State::Unknown;}
std::string latestText(){return {};}
std::string status(){return "Offline";}
bool newer(const std::string&, const std::string&){return false;}
bool valid(const std::string&){return false;}
}  // namespace updates
