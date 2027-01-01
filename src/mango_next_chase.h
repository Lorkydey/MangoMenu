#pragma once
#include "types.h"

// Script thread only. Positions are normal ped roots. Read after tick.
namespace nextbots::chase {
bool nativesAvailable();
bool supported();
void tick(double now, int count, float speed, bool lethal);
void clear();
void recoverAfterReload();  // first game frame with a valid player
int size();
Ped bot(int i);
Entity prop(int i);
bool objectMode();
bool face(int i, Vector3 eye, Vector3& topLeft, Vector3& topRight, Vector3& bottomLeft);
int impacts();  // cumulative across starts and stops
}
