#include "../src/wear_parts.h"

static void testWardSync() {
    util::Ini data, old;
    data.set("slot.1", "model|part");
    data.set("jason_1", "shirt");
    data.set("lucia_1", "jacket");
    old.set("slot.1", "Original");
    old.set("slot.2", "Leftover");
    old.set("jason_1", "Wrong");
    wearparts::legacyNames(data, old);
    assert(data.get("slot.1.name") == "Original" && data.get("slot.2.name").empty());
    assert(data.get("jason_1.name").empty());
    assert(wearparts::rename(data, "jason_1", "shirt", "", "Work"));
    assert(wearparts::rename(data, "lucia_1", "jacket", "", "Night"));
    assert(data.get("jason_1.name") == "Work" && data.get("lucia_1.name") == "Night");
    assert(!wearparts::rename(data, "jason_1", "shirt", "", "Stale name"));
    assert(!wearparts::rename(data, "jason_1", "pants", "Work", "Stale pieces"));
    assert(!wearparts::rename(data, "jason_1", "shirt", "Work", "Bad\nkey"));
    assert(wearparts::rename(data, "jason_1", "shirt", "Work", ""));
    assert(data.get("jason_1.name").empty() && data.get("jason_1") == "shirt");
    wearparts::putSlot(data, "slot.1", "model|part2");
    assert(data.get("slot.1.name") == "Original");
    wearparts::putSlot(data, "slot.1", "");
    wearparts::putSlot(data, "slot.1", "model|part3");
    assert(data.get("slot.1.name").empty());
    assert(wearparts::samePart("proxyarmorleg", {"altarmorleg"}));
    assert(!wearparts::samePart("armorarm", {"altarmorleg", "armortorso"}));
    assert(wearparts::sameItems({7,8,2}, {8,7,2}));
    assert(!wearparts::sameItems({7,8,2}, {7,8,3}));
    const auto parts = wearparts::swap({7,8,2}, {7,8,3});
    assert(parts.on == std::vector<uint32_t>{3} && parts.off == std::vector<uint32_t>{2});
    puts("PASS outfit labels, old studio names, stale rename protection, armor slots and beard part selection");
}
