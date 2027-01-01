#pragma once
#include "kerosene.h"
#include "mango_cast.h"
#include "mango_storm.h"
namespace tide {
void build(int); void tick(double); void reset(); bool active(); void recoverAfterReload();
float flightLift(float z,float dt);
void unload();
}
namespace playground {
int build(); void tick(double); void reset(); int activeCount();
}
namespace mx {bool chaosPreset(const util::Ini&); void exportChaos(ui::Menu&); bool loadChaos(const util::Ini&);}
namespace mx {bool challengePreset(const util::Ini&); bool loadChallenge(const util::Ini&); int challengeEditor();}
namespace mx {bool rouletteOn();}
