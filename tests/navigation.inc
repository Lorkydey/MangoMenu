// Simulated hosts only. Exercise the actual two layouts with the same menu data.
extern "C" __declspec(dllimport) void testPursuit(int);
static void controlTap(int vk) {
    ui::onKeyboard(VK_CONTROL,1,0,FALSE,FALSE,FALSE,FALSE);
    tap(vk);
    ui::onKeyboard(VK_CONTROL,1,0,FALSE,FALSE,TRUE,TRUE);
    step();
}
static void checkCategoryShortcuts(int player,int police) {
    ui::open();step();
    assert(ui::isOpen() && ui::currentMenu()==0 && ui::focused()->key=="Player");
    // Test shortcuts through the real keyboard handler with a dummy callback.
    bool launched=false;
    auto& manager=named(0,"Mango Manager");
    auto original=manager.fn;
    manager.fn=[&]{launched=true;};
    tap('8');assert(ui::focused()->key=="Player");
    controlTap('8');
    assert(ui::currentMenu()==0 && ui::focused()->key=="Mango Manager" && !launched);
    manager.fn=original;
    auto& assigned=ui::settings.keys[int(ui::Hotkey::VehicleJump)];
    const int prior=assigned;
    assigned='2';
    controlTap('2');assert(ui::currentMenu()==0 && ui::focused()->key=="Mango Manager");
    assigned=prior;
    controlTap('1');
    assert(ui::currentMenu()==player && ui::focused()->key=="God Mode");
    const bool god=*ui::focused()->b;
    controlTap(VK_RIGHT);
    assert(ui::focused()->key!="God Mode" && *named(player,"God Mode").b==god);
    controlTap(VK_LEFT);
    assert(ui::focused()->key=="God Mode" && *ui::focused()->b==god);

    // All destinations adjust a switch. A held key must not fall through
    // to the normal arrows, even if Ctrl is released first.
    int calls=0;
    bool enabled=false;
    ui::Menu synthetic;
    for (int i=0;i<28;++i)
        synthetic.toggle("Item "+std::to_string(i),&enabled,"",[&]{++calls;});
    auto& rows=ui::get(player).items;
    rows.swap(synthetic.items);
    ui::onKeyboard(VK_CONTROL,1,0,FALSE,FALSE,FALSE,FALSE);
    ui::onKeyboard(VK_RIGHT,1,0,FALSE,FALSE,FALSE,FALSE);
    step();
    ui::onKeyboard(VK_CONTROL,1,0,FALSE,FALSE,TRUE,TRUE);
    for(int i=0;i<12;++i) step();
    ui::onKeyboard(VK_RIGHT,1,0,FALSE,FALSE,TRUE,TRUE);step();
    assert(ui::focused()==&rows.back() && !calls && !enabled && testInBounds());
    rows.swap(synthetic.items);
    ui::push(police);step();
    // Typing takes precedence. Remove one UTF-8 character, then one word.
    std::string submitted;
    ui::textInput("Search",u8"Menu vélo猫",[&](const std::string& value){submitted=value;});
    tap(VK_BACK);assert(testCopy(L"Menu vélo") && !testCopy(L"猫"));
    controlTap(VK_BACK);assert(ui::currentMenu()==police && ui::textInputActive());
    tap(VK_RETURN);assert(!ui::textInputActive() && submitted=="Menu");
    controlTap(VK_BACK);assert(ui::currentMenu()==0 && ui::focused()->key=="Player");
    controlTap(VK_BACK);assert(ui::isOpen() && ui::currentMenu()==0);
    ui::close();step();step();
    puts("PASS direct categories, user hotkeys, inert actions, held page strides, UTF-8 editing and Home");
}
static void checkNavigation() {
    using namespace mango_nav;
    assert(modern() && catalog.size()==110);
    ui::rebuildMenu(0);
    const int settings=mangoTarget(0,"Settings");
    auto& mode=named(settings,"Menu Layout");
    assert(*mode.i==1 && !mode.remember && mode.fn);
    const Strings expected={"Player","Vehicles","Weapons","Appearance","World","FUN","Quick Access","Mango Manager","Settings"};
    assert(ui::get(0).items.size()==expected.size()+1);
    for(size_t n=0;n<expected.size();++n)assert(ui::get(0).items[n].key==expected[n]);
    Layout legacy,migrated;
    legacy.order=previousOrder;
    assert(parse(encode(legacy),migrated)&&migrated.order==homeOrder);
    std::swap(legacy.order[2],legacy.order[9]);
    assert(parse(encode(legacy),migrated)&&migrated.order==legacy.order);
    std::set<std::string> ids;
    for(auto& row:catalog){
        assert(ids.insert(row.id).second && sources.count(row.source));
        ui::Menu page;
        append(page,row);
        // The two opt-in modules must not leak into a new profile.
        if(row.id=="super_speed" || row.id=="dont_stop_driving")assert(page.items.empty());
        else assert(page.items.size()==1 && page.items.front().quickOrigin>=0);
    }
    const int player=mangoTarget(0,"Player");
    ui::rebuildMenu(player);
    assert(mangoTarget(player,"Physique")>0 && named(player,"God Mode").b);
    assert(ui::get(player).items.at(3).key=="Police" && ui::get(player).items.at(4).key=="Money");
    const int police=mangoTarget(player,"Police");
    assert(police>0 && mangoTarget(player,"Money")>0);
    assert(named(player,"Police").value && named(player,"Money").value);
    assert(named(player,"Police").quickOrigin==playerLinks());
    checkCategoryShortcuts(player,police);
    ui::rebuildMenu(police);
    assert(named(police,"Clear Wanted Level").fn && named(police,"Never Wanted").b);
    assert(ui::get(police).items.front().label=="Lose Cops" && mangoTarget(police,"Criminal Profile")>0);
    assert(!jobs::busy());
    const auto now=util::now();
    auto& stars=*named(police,"Stars").i;
    const int previous=stars;
    testPursuit(4);
    named(police,"Clear Wanted Level").fn();
    assert(PLAYER::GET_PLAYER_WANTED_LEVEL(game::me())==0 && !*named(police,"Never Wanted").b);
    testPursuit(1); // residual report, followed by a short delay before the heat job
    heat::tick(now+.3);
    assert(PLAYER::GET_PLAYER_WANTED_LEVEL(game::me())==0 && !jobs::busy());
    heat::tick(now+.95);
    heat::tick(now+1.25);
    assert(jobs::queued()==1);
    // A deliberate new pursuit must supersede the delayed clear. This also keeps
    // the simulator from scanning its host process for real game records.
    stars=3;
    named(police,"Set Wanted Level").fn();
    jobs::runNext();
    heat::tick(now+3);
    assert(!jobs::busy() && PLAYER::GET_PLAYER_WANTED_LEVEL(game::me())==3);
    testPursuit(0); // a search can still be active with no stars
    named(police,"Clear Wanted Level").fn();
    named(police,"Clear Wanted Level").fn();
    heat::tick(now+.3);
    assert(jobs::queued()==1);
    heat::cancelPursuit();
    jobs::runNext();
    stars=previous;testPursuit(-1);
    testToasts(); // action feedback must not leak into the isolated startup test
    puts("PASS Lose Cops clears stars, retries renewed reports, searches at zero, coalesces and respects a new chase");
    const int appearance=mangoTarget(0,"Appearance");
    ui::rebuildMenu(appearance);
    assert(ui::get(mangoTarget(appearance,"Saved Looks")).image=="wardrobe_outfits");
    const int studio=mangoTarget(appearance,"Outfit Studio");
    assert(studio>0 && mangoTarget(appearance,"Wardrobe")>0);
    state.groups["custom2"]={"Workshop",{"modifycar","modifygun"}};
    ui::Menu workshop;
    populate("custom2",workshop);
    assert(workshop.items.size()==2 && workshop.items[0].label!=workshop.items[1].label);
    state.groups.clear();
    const auto file=mango_nav::path();
    assert(!util::fileExists(file));
    Layout customLayout;
    customLayout.groups["custom1"]={"Night shift",{"heal","repair","lose","ammo"}};
    customLayout.order.insert(customLayout.order.begin(),"custom1");
    customLayout.hidden={"weapons","heal","money"};
    const auto exported=encode(customLayout);
    Layout parsed;
    assert(parse(exported,parsed)&&encode(parsed)==exported);
    assert(!parse(exported+"custom1=Title\theal\n",parsed));
    assert(!parse(exported+"custom2=Bad\tforeign\n",parsed));
    auto unsafe=customLayout;unsafe.hidden.insert("settings");assert(!parse(encode(unsafe),parsed));
    unsafe=customLayout;unsafe.order.back()="custom1";assert(!parse(encode(unsafe),parsed));
    unsafe=customLayout;unsafe.groups.begin()->second.items.push_back("ammo");assert(!parse(encode(unsafe),parsed));
    assert(write(exported));reload(true);
    ui::rebuildMenu(0);
    assert(ui::get(pages.at("custom1").id).title=="Night shift");
    assert(write(encode(Layout{})));reload(false);
    assert(write(exported));reload(false);
    assert(ui::get(0).items[0].label=="Night shift");
    const int customPage=ui::get(0).items.front().target;
    ui::open();controlTap('1');
    assert(ui::currentMenu()==customPage && ui::focused()->key=="Heal & Restore Vitals");
    controlTap(VK_BACK);
    assert(ui::currentMenu()==0 && ui::focused()->label=="Night shift");
    ui::close();step();step();
    ui::rebuildMenu(customPage);
    assert(ui::get(customPage).items.size()==4 && ui::get(customPage).items[0].fn);
    assert(named(customPage,"Infinite Ammo").b==named(sources.at("weapons"),"Infinite Ammo").b);
    for(auto& item:ui::get(player).items)assert(item.label!="Heal"&&item.key!="Money");
    assert(mangoTarget(player,"Police")==police);
    for(auto& item:ui::get(0).items)assert(item.label!="Weapons");
    *mode.i=0;mode.fn();assert(!modern() && ui::get(0).items[0].key=="Player");
    *mode.i=1;mode.fn();assert(modern() && ui::get(0).items[0].label=="Night shift");
    // All legacy fixtures below cover Classic. Leave the temp host on that preset.
    assert(DeleteFileW(file.c_str()));reload(false);
    *mode.i=0;mode.fn();
    assert(!modern() && ui::get(0).items.front().key=="Player");
    puts("PASS Modern, Classic, custom layout live reload, action identity and malformed layout rejection");
}
