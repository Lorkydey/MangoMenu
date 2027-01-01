// Mango Menu / story shortcuts. Share each original item's live state and callbacks.
int mangoTarget(int parent, const char* key) {
    if (parent < 0 || parent >= ui::menuCount()) return -1;
    for (const auto& it : ui::get(parent).items)
        if (it.key == key && it.type == ui::Type::Link) return it.target;
    util::log("Mango: missing page %s", key);
    return -1;
}
void mangoRow(ui::Menu& out, int page, const char* key, const char* label, const char* help) {
    if (page >= 0) for (const auto& item : ui::get(page).items) {
        if (item.key != key) continue;
        auto slot = item;
        slot.label = label; slot.desc = help; slot.remember = false;
        if (slot.quickOrigin < 0) slot.quickOrigin = page;
        out.items.push_back(std::move(slot));
        return;
    }
    util::log("Mango: missing shortcut %s", key);
    out.info(label,"Unavailable on this version.").na();
}
// Keep the original page IDs and toggle storage, including saved values.
void mangoHint(int id, const char* key, const char* hint) {
    for (auto& it:ui::get(id).items) if (it.key==key && it.badge!=ui::Badge::NA) it.desc=hint;
}
void mangoPlayer(int pl, int weapons) {
    const int ability=mangoTarget(pl,"Health & Abilities"), wanted=mangoTarget(pl,"Wanted Level");
    const int cash=mangoTarget(pl,"Cash & Bank"), move=mangoTarget(pl,"Movement");
    const int profile=mangoTarget(mangoTarget(pl,"Jason & Lucia"),"Criminal Profile");
    const int more=ui::create("More Player Options","mango_player_more");
    auto& advanced=ui::get(more);
    advanced.link("Criminal Profile",profile,"Set Jason or Lucia's profile.");
    for (const auto& it:ui::get(pl).items) {
        if (it.type==ui::Type::Link && it.target!=cash && it.key!="Wardrobe") advanced.items.push_back(it);
    }
    mangoHint(more,"Movement","Flight speed, running and jumps.");
    mangoHint(more,"Health & Abilities","Regeneration, focus and reactions.");
    mangoHint(more,"Wanted Level","Set stars or clear heat.");
    mangoHint(more,"Model Changer","Change your character.");
    mangoHint(more,"Jason & Lucia","Profiles and relationship.");
    ui::Menu q;
    mangoRow(q,move,"Noclip","Fly","WASD / ZQSD   •   Space up   •   Ctrl down");
    mangoRow(q,pl,"God Mode","Invincible","Block damage.");
    q.items.back().remember=true;
    mangoRow(q,ability,"Invisible","Invisible","Hide your character.");
    mangoRow(q,mangoTarget(weapons,"Ammo"),"Infinite Ammo","Infinite Ammo","Keep ammo full.");
    mangoRow(q,ability,"Unlimited Stamina","Infinite Stamina","Sprint without tiring.");
    player::focusMaxRow(q);
    mangoRow(q,pl,"Heal & Restore Vitals","Heal","Restore health and vitals.");
    mangoRow(q,ability,"Armour Vest","Give Armor","Equip or refill your vest.");
    mangoRow(q,wanted,"Clear Wanted Level","Lose Cops","Clear wanted stars and end the police search.");
    mangoRow(q,wanted,"Never Wanted","Never Wanted","Keep your wanted level at zero.");
    q.link("Money",cash,"Add or remove cash.");
    for (const auto& it:ui::get(cash).items) if (it.key=="Cash") q.val(it.value);
    q.link("Outfits",mx::closet(),"Preview outfits, hair, nails and tattoos.");
    q.items.back().label="Outfit Studio";
    q.link("Player Care",player::buildCare(),"Clean up, relax your face and refill stamina.");
    q.link("Physique",bodyshape::buildPhysique(),"Strength, muscle, body fat and conditioning.");
    q.link("More",more,"Profile, abilities and movement.");
    ui::get(pl).items.swap(q.items);
    mangoHint(cash,"Cash","Current pocket cash.");
    mangoHint(cash,"Cash Amount","Choose an amount. Wallet limit $20,000.");
    mangoHint(cash,"Add Cash","Add this amount to your wallet.");
    mangoHint(cash,"Set Cash","Replace your cash balance.");
    mangoHint(cash,"Lock Cash","Keep your balance fixed.");
    for(auto& row:ui::get(move).items) {
        if(row.key=="Noclip") {row.label="Fly";row.desc="Turn off near the ground.";}
        if(row.key=="Noclip Speed") {row.label="Flight Speed";row.desc="Shift to boost. Alt to slow down.";}
        if(row.key=="Noclip Transparency") {row.label="Transparency";row.desc="Fade your character in flight.";}
    }
}
void mangoVehicles(int veh, int spawn) {
    auto& v=ui::get(veh);
    ui::Menu top;
    vshop::addPerfUpgrade(top);
    top.link("Spawn Vehicle",spawn,"Browse or search by name.");
    top.toggle("Car Hack", &vnokey::enabled(), "Start cars before Chapter 3. Includes spawns.", vnokey::changed).noSave();
    top.action("Unlock Current Vehicle","One-time unlock. Leaves Car Hack unchanged.",[]{
        Vehicle car=game::vehicle();
        if (!game::exists(car)) return util::notify("Enter a vehicle first.");
        util::notify(vnokey::unlock(car) ? "Vehicle unlocked." : "Unlock unavailable.");
    });
    top.link("Favorite Vehicles",vsaved::favoriteMenu(),"Save, spawn or remove a favorite.");
    top.link("Modify",vshop::buildMenu(),"Preview parts and customize your current ride.");
    v.items.erase(std::remove_if(v.items.begin(),v.items.end(),[](auto& row){return row.key=="Mod Shop";}),v.items.end());
    v.items.insert(v.items.begin(),top.items.begin(),top.items.end());
    // Keep the original action and its bindings when adding Mango's shortcuts.
    auto repair=std::find_if(v.items.begin(),v.items.end(),[](const auto& row){return row.key=="Instant Repair";});
    if(repair!=v.items.end())std::rotate(v.items.begin(),repair,repair+1);
    v.title="Vehicles";
    mangoHint(veh,"Instant Repair","Repair and wash your vehicle.");
    mangoHint(veh,"Wheels & Tires","Style, fit and grip.");
    mangoHint(veh,"Saved Vehicles","Save or spawn a custom vehicle.");
}
void mangoWeapons(int weapons) {
    auto& menu=ui::get(weapons);
    const int ammo=mangoTarget(weapons,"Ammo");
    ui::Menu top;
    mangoRow(top,weapons,"Give Weapons","Give Weapons","Browse by category.");
    mangoRow(top,ammo,"Refill All Ammo","Refill Ammo","Top up all ammo.");
    mangoRow(top,ammo,"Infinite Ammo","Infinite Ammo","Keep ammo full.");
    mangoRow(top,ammo,"No Reload","No Reload","Skip reloading.");
    for(const auto& item:menu.items) if(item.key!="Give Weapons") top.items.push_back(item);
    menu.items.swap(top.items);
    mangoHint(weapons,"Loadouts","Build or switch your loadout.");
    mangoHint(weapons,"Ammo","More ammo options.");
    mangoHint(weapons,"Bullets & Gun Modes","Change effects.");
}
