#include "../src/wear_parts.h"

static void testDeleteSavedLook() {
    int saved = -1;
    for (int i = 0; i < ui::menuCount(); ++i)
        if (ui::get(i).image == "mango_saved_looks") saved = i;
    assert(saved >= 0);
    const auto path = util::dataDir() + L"outfits.ini";
    assert(!util::fileExists(path));  // isolated bridge test directory only
    util::Ini fixture;
    fixture.set("slot.1", "0x99|look:1");
    fixture.set("slot.1.name", "Work");
    fixture.set("slot.2", "0x99|look:2");
    fixture.set("slot.2.name", "Other");
    fixture.set("count.slots", "20");
    fixture.set("lucia_1", "shirt");
    assert(fixture.save(path, "# test\n"));
    const bool wasOpen = ui::isOpen();
    if (!wasOpen) ui::open();
    ui::push(saved);
    assert(ui::focused()->onRight && ui::focused()->onDelete);
    tap(VK_DELETE);
    assert(ui::focused()->deleteUntil > t);
    ui::onKeyboard(VK_DELETE, 1, 0, FALSE, FALSE, TRUE, FALSE); step();  // OS auto-repeat
    ui::onKeyboard(VK_DELETE, 1, 0, FALSE, FALSE, TRUE, TRUE); step();
    assert(ui::focused()->onDelete && ui::focused()->deleteUntil > t);
    tap(VK_DOWN); tap(VK_UP);
    assert(ui::focused()->deleteUntil == 0);
    tap(VK_DELETE);
    t += 3.1;
    tap(VK_DELETE);
    assert(ui::focused()->onDelete && ui::focused()->deleteUntil > t);
    fixture.set("slot.1.name", "Renamed");
    assert(fixture.save(path, "# changed outside the menu\n"));
    tap(VK_DELETE);
    assert(ui::focused()->onDelete && ui::focused()->label.find("Renamed") != std::string::npos);
    tap(VK_DELETE); tap(VK_DELETE);
    assert(!ui::focused()->onDelete && !ui::focused()->fittingId);
    ui::pop(); ui::push(saved);
    assert(!ui::focused()->onDelete && ui::get(saved).items.at(1).onDelete);
    ui::pop();
    if (!wasOpen) ui::close();
    util::Ini current;
    assert(current.load(path) && current.get("slot.1").empty() && current.get("slot.1.name").empty());
    assert(current.get("slot.2") == "0x99|look:2" && current.get("slot.2.name") == "Other");
    assert(current.get("lucia_1") == "shirt" && current.get("count.slots") == "20");
    assert(current.get("slot.namesMigrated") == "1");
    testCloset(1);
    testFitting(1);
    util::Ini pack;
    const auto model=game::modelOf(game::me());
    assert(model);
    const auto look=util::fmt("0x%016llX|look:1",static_cast<unsigned long long>(model));
    pack.set("look",look);pack.set("title","Été à Miami");
    assert(wardrobe::importLook(pack));
    pack.set("title",std::string(41,'x'));
    assert(wardrobe::importLook(pack));
    testFitting(0);testCloset(-1);
    util::Ini imported;
    assert(imported.load(path) && imported.get("slot.1")==look && imported.get("slot.1.name")=="Été à Miami");
    assert(imported.get("slot.2.name")=="Other" && imported.get("slot.3")==look && imported.get("slot.3.name").empty());
    assert(DeleteFileW(path.c_str()));
    puts("PASS DEL saved look confirmation, repeat, cancellation, timeout, stale edit and persistence");
}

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
    assert(!wearparts::eraseSlot(data, "lucia_1", "pants", "Night"));
    assert(!wearparts::eraseSlot(data, "lucia_1", "jacket", "Stale"));
    assert(wearparts::eraseSlot(data, "lucia_1", "jacket", "Night"));
    assert(data.get("lucia_1").empty() && data.get("lucia_1.name").empty() && data.get("jason_1") == "shirt");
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
    testDeleteSavedLook();
}
