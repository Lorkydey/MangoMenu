#pragma once
#include "kerosene.h"
#include "mango_persist_store.h"

namespace mango_persist {
int menu();
void tick(double now);
inline constexpr char help[]="Saved separately for Jason and Lucia.";
}
namespace wardrobe {
bool snapshotReady();
void snapshotAppearance(mango_persist::Snapshot& snapshot);
bool restoreAppearance(const mango_persist::Snapshot& snapshot, const std::function<bool()>& current);
}
namespace wearlook {
bool wearForSnapshot(int lead,uint64_t model,int index);
}
namespace vehicles {
Vector3 snapshotArrival(uint64_t model,Vector3 position,float heading);
bool snapshotParking(uint64_t model,Vector3& position,float& heading,bool& nearby);
bool snapshotPreset(const Vehicle& car,uint32_t preset);
}
