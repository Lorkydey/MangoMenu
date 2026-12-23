#include "../src/mango_weapon_groups.h"
#include "../src/mango_catalog.h"

static void checkWeaponGroups(int inventory, int offer) {
    using namespace weapons::groups;
    // Recorded item IDs and spec groups for build 1.0.2.1. In particular,
    // GROUP_HEAVY is used for the two LMGs and GROUP_LAUNCHER includes a speargun.
    const auto heavy = util::joaat("GROUP_HEAVY"), launcher = util::joaat("GROUP_LAUNCHER");
    const auto rifle = util::joaat("GROUP_RIFLE"), melee = util::joaat("GROUP_MELEE");
    const auto pistol = util::joaat("GROUP_PISTOL");
    for (auto h : {0xD1882243u, 0xF2FB85F4u}) assert(display(h, heavy) == MachineGuns);
    for (auto h : {0x7115D13Au, 0x1FEF3CBDu, 0x9A605B86u, 0x5DDF8E20u})
        assert(display(h, launcher) == Launchers);
    assert(display(0x9C7767FEu, launcher) == SpecialGuns);
    assert(display(0xCECD88ABu, pistol) == SpecialGuns && baseFamily(pistol) == Pistols);
    assert(display(0xF591E1D5u, util::joaat("GROUP_STUNGUN")) == SpecialGuns);
    for (auto h : {0xE685E32Fu, 0xACBF3E81u, 0xCF339C0Du, 0x77080F3Eu, 0x5694B416u})
        assert(display(h, rifle) == Rifles);
    assert(display(0x5DD5E66Du, rifle) == AssaultRifles);
    for (auto h : {0x0208AC5Fu, 0x2B14D923u, 0x74FBF8D2u, 0x1D1EABBBu, 0x6D3C24F6u, 0x7B806ACEu})
        assert(display(h, melee) == Sports && baseFamily(melee) == Melee);
    assert(display(0x665A20B5u, util::joaat("GROUP_SPORTS")) == Sports);
    assert(display(0xA120AF7Bu, util::joaat("GROUP_HELD")) == Tools);
    assert(display(0x63900E61u, util::joaat("GROUP_REVOLVER")) == Revolvers);
    assert(display(0x8A47693Cu, util::joaat("GROUP_SHOTGUN")) == Shotguns);
    assert(display(0xF6F083A9u, util::joaat("GROUP_SNIPER")) == Snipers);
    assert(display(0xC24E18BFu, util::joaat("GROUP_THROWN")) == Throwables);
    assert(display(0x78F78BADu, util::joaat("GROUP_SMG")) == Smgs);
    assert(display(0x12345678u, 0) == Tools);
    assert(ui::galleryGroup(names[Launchers]) == "groups/heavylaunchers");
    for (auto name : names) {
        auto* model = mango_native::find(util::toWide(ui::galleryGroup(name)));
        assert(model && mango_native::find(model->id) == model);
    }
    assert(mango_native::find(L"groups/specialguns") == mango_native::find(L"items/CECD88AB"));
    assert(mango_native::find(L"groups/sportstoys") == mango_native::find(L"items/665A20B5"));

    // The test bridge exposes a subset. Open each category through its actual
    // callback and compare every item with search and Modify without giving it.
    std::map<std::string, std::string> families;
    for (const auto& link : ui::get(offer).items) {
        if (link.type != ui::Type::Link) continue;
        assert(link.fn && link.value && link.mangoImage == ui::galleryGroup(link.mangoFamily));
        link.fn();
        ui::Menu category;
        ui::get(link.target).rebuild(category);
        assert(!category.items.empty() && link.value() == std::to_string(category.items.size()));
        for (const auto& item : category.items) {
            assert(item.mangoFamily == link.mangoFamily);
            assert(families.emplace(item.mangoImage, item.mangoFamily).second);
        }
    }
    ui::Menu search, modify;
    weapons::matching(search, "");
    ui::get(mangoTarget(inventory, "Modify")).rebuild(modify);
    assert(!families.empty() && search.items.size() == families.size());
    for (const auto* page : {&search, &modify}) {
        size_t seen = 0;
        for (const auto& item : page->items) {
            if (item.mangoImage.empty()) continue;
            assert(families.at(item.mangoImage) == item.mangoFamily);
            ++seen;
        }
        assert(seen == families.size());
    }
    puts("PASS weapon categories, previews, counts, search and workbench");
}
