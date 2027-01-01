#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "types.h"

namespace spooner::tool {
struct Prop { uint64_t key; std::string name, category; };
std::vector<Prop> catalog();
bool owned(const Entity& prop);
bool attached(const Entity& prop);
// This only queues creation. The placement point is captured on the
// target before streaming, so a moving target keeps the same anchor.
bool spawn(uint64_t key, Vector3 hit, Vector3 normal, Entity parent, bool frozen);
bool weld(const Entity& prop, const Entity& parent, Vector3 hit, Vector3 normal, bool snap);
bool detachProp(const Entity& prop);
bool freeze(const Entity& prop);
bool keepFrozen(const Entity& prop);
bool collision(const Entity& prop);
bool remove(const Entity& prop);
bool undo();
void clear();
size_t count();
void stop();
void releaseWelds();
}
