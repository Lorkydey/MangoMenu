// Quick sets use the story wardrobe's normal dressing path. Each row has a
// separate set of four catalog items per lead. Never borrow the other's items.
namespace fitting {
    int sets=-1;
    void bind(ui::Menu& m,uint32_t id,bool rotate=true);
    void bindOutfit(ui::Menu& m,uint32_t id,bool rotate=true);
}
namespace {
struct MangoLook {
    const char* name;
    const char* description;
    std::array<uint32_t, 4> jason, lucia;
};
constexpr MangoLook mangoLooks[] = {
    {"Robbery", "Dark hoodie, face cover and boots.",
     {0xAB96D66Cu, 0x918988BBu, 0x8CD5D915u, 0x75549C46u}, {0x2165E156u, 0xF53B2587u, 0xD59D86AEu, 0x196F5A4Fu}},
    {"Suit", "Black tailoring and a white shirt.",
     {0x1DEDADECu, 0x9519B992u, 0x7F78BCDDu, 0x115CF667u}, {0xF92F9309u, 0xD2F83DFFu, 0x6E3733F4u, 0xFA01D66Fu}},
    {"Vacation", "Island print, shorts and aviators.",
     {0x661296B5u, 0x0D7BED20u, 0x119490C0u, 0xE6F27FC5u}, {0x9406A31Eu, 0x7A7F5A24u, 0x50B825AAu, 0x27723DCBu}},
    {"Night Ride", "Leather, denim and boots.",
     {0x3FF8BCDFu, 0xB8D6C42Au, 0x1BEE720Du, 0x7D943A92u}, {0x97E3270Fu, 0x8F23675Eu, 0x0DCF56DAu, 0xE54125F5u}},
    {"Track Day", "Eris sportswear and trainers.",
     {0xA60049E7u, 0x15D89735u, 0xAF70594Au, 0x53AFAC64u}, {0x17DBE602u, 0x40BC4CFDu, 0x2CAD880Bu, 0x14B437ABu}},
    {"Ocean Drive", "Cuban shirt, shades and slip-ons.",
     {0x6C7B677Eu, 0x70B3D736u, 0x9BC2FFFEu, 0xFCDEBB38u}, {0xF11C5D68u, 0xE4FF680Du, 0xA86DA246u, 0x14D1B93Au}},
    {"After Hours", "Black bomber, joggers and high tops.",
     {0xFB36335Bu, 0xFDDAE7E3u, 0x918988BBu, 0x5A5B6506u}, {0xF45EE009u, 0x9C48837Du, 0x9A8CA226u, 0xB0C4A5B6u}},
};
std::string beforeLooks[2];

bool validLook(const MangoLook& look, int male) {
    const auto& ids = male ? look.jason : look.lucia;
    bool seen[kCatCount] = {};
    for (uint32_t id : ids) {
        const auto* c = catalog(id);
        if (!c || c->flags || c->gender != (male ? 1 : 2) ||
            c->cat >= kCatCount || kCats[c->cat].group || c->parts >= kCatCount || seen[c->parts]) return false;
        seen[c->parts] = true;
    }
    return true;
}

void wearSet(const MangoLook* look) {
    const Ped p = game::me();
    if (!game::exists(p) || p != game::basePed() || p != persPed())
        return util::notify("Select your active story character in Wardrobe.");
    if (!reload()) return util::notify("Wardrobe unavailable.");
    auto& previous = beforeLooks[g_male];
    if (!look) {
        if (previous.empty()) return util::notify("Choose a preset first.");
        applyList(previous, "Previous Outfit", g_male);
        return;
    }
    if (!validLook(*look, g_male)) return util::notify("Outfit unavailable.");
    if (previous.empty()) {
        previous = storySaveList();
        if (previous.empty()) return util::notify("Could not save your current outfit.");
        rememberOriginal();
    }

    std::string list;
    auto add = [&](uint32_t id, bool live) {
        list += util::fmt("%s%s%08X", list.empty() ? "" : ",", live ? "live:" : "", id);
    };
    for (const auto& o : g_c.items) {
        if (!o.worn) continue;
        const auto* c = catalog(o.item);
        if (isBody(o.item) || !c || kCats[c->cat].group == 1) add(o.item, false);
    }
    for (const auto& [id, cat] : storyLivePieces()) {
        const auto* c = catalog(id);
        if (metaped::bodyPart(cat) || (c && kCats[c->cat].group == 1)) add(id, true);
    }
    for (uint32_t id : g_male ? look->jason : look->lucia) add(id, false);
    applyList(list, look->name, g_male);
}
}  // namespace

int buildMangoOutfits() {
    const int page = ui::create("Presets", "mango_outfits");
    fitting::sets=page;
    auto& m = ui::get(page);
    m.action("Restore Outfit", "Before your first preset this session.", [] { wearSet(nullptr); });
    for (const auto& look : mangoLooks) {
        m.action(look.name, look.description, [set = &look] { wearSet(set); });
        if (!validLook(look, 1) || !validLook(look, 0)) m.na();
        else fitting::bindOutfit(m,uint32_t(&look-mangoLooks)+1);
    }
    return page;
}
