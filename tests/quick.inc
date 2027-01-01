// Runtime smoke tests on the fake ViceHook implementation only.
extern "C" __declspec(dllimport) float testGarageFX(int,float);
static ui::Item& named(int id,const char* key){
 auto& rows=ui::get(id).items;
 for(auto& row:rows)if(row.key==key)return row;
 printf("Missing %s on %s\n",key,ui::get(id).title.c_str());assert(false);return rows.at(0);
}
extern "C" __declspec(dllimport) bool testCopy(const wchar_t*);
static void checkFavoritesWheel(bool& god){
 using namespace padTest;
 constexpr auto wheel=ui::Hotkey::FavoritesWheel;
 const bool original=god;
 assert(ui::padCombo(wheel)==0 && !ui::hotkey(wheel) && !ui::settings.favoritesWheel);
 auto move=[&](WORD buttons=0,SHORT ry=0){
  frame(buttons,0,0,0,ry);mx::tick(t);assert(!ui::isOpen());
 };
 // Issue #30: pressing either shoulder first, or both at once, must leave
 // the game in control even with a favorite pinned and the stick deflected.
 for(WORD first:{lb,rb,WORD(0)}){
  move(first);move(lb|rb,31000);assert(!testCopy(L"Release to use"));
  move(lb|rb,31000);move(lb);move();assert(god==original);
 }
 constexpr WORD pair=0x0040|rs;
 ui::settings.pads[int(wheel)]=pair;
 auto press=[](int vk,bool release=false){
  ui::onKeyboard(vk,1,0,FALSE,FALSE,release,release);step();mx::tick(t);
 };
 // Issue #32: switched off, neither a bound pair nor Alt+X may open it.
 move(pair,31000);assert(!testCopy(L"Release to use"));move();assert(god==original);
 detach();
 press(VK_MENU);press('X');press(VK_UP);assert(!testCopy(L"Release to use"));
 press(VK_UP,true);press('X',true);press(VK_MENU,true);assert(god==original);
 // A beta 27 shortcut without the switch keeps its wheel; a saved choice wins.
 {
  settingsm::save();settingsm::load();assert(!ui::settings.favoritesWheel);
  ui::settings.favoritesWheel=true;settingsm::save();settingsm::load();assert(ui::settings.favoritesWheel);
  const auto file=util::dataDir()+L"settings.ini";
  auto upgrade=[&](const char* shortcut,const char* saved){
   util::Ini all,old;assert(all.load(file));
   for(auto& row:all.kv)if(row.first!="favorites_wheel"&&row.first!="favorites_wheel_pad")old.kv.push_back(row);
   old.set("favorites_wheel_pad",shortcut);if(saved)old.set("favorites_wheel",saved);
   old.saveSoon(file,"");settingsm::load();
  };
  for(auto pairName:{"LB+RB","RB+LB","B+RS","RB+Left"}){
   upgrade(pairName,nullptr);assert(!ui::padCombo(wheel)&&!ui::settings.favoritesWheel);
  }
  upgrade("RB+LB","1");assert(!ui::padCombo(wheel)&&ui::settings.favoritesWheel);
  move(rb);move(lb|rb,31000);assert(!testCopy(L"Release to use"));move();detach();assert(god==original);
  upgrade("LS+RS",nullptr);assert(ui::padCombo(wheel)&&ui::settings.favoritesWheel);
  settingsm::clearHotkey(wheel);settingsm::load();
  assert(!ui::settings.favoritesWheel && !ui::padCombo(wheel));
  press(VK_MENU);press('X');press(VK_UP);assert(!testCopy(L"Release to use"));
  press(VK_UP,true);press('X',true);press(VK_MENU,true);assert(god==original);
  upgrade("LS+RS","0");assert(ui::padCombo(wheel)&&!ui::settings.favoritesWheel);
  upgrade("none",nullptr);assert(!ui::settings.favoritesWheel);
 }
 constexpr auto module=mango_manager::FavoritesWheel;
 const int quickPage=mangoTarget(0,"Quick Access");
 auto alias=named(quickPage,"Favorites Wheel");
 assert(alias.b && !*alias.b && !mango_manager::enabled(module));
 *alias.b=true;alias.fn();
 assert(*alias.b && mango_manager::enabled(module) && mango_manager_store::load().enabled[0][module]);
 ui::settings.pads[int(wheel)]=pair;
 // A desktop disable mid-gesture cancels the raised wheel. Even an immediate
 // re-enable before the next input tick cannot confirm a stale selection.
 move(pair,31000);assert(testCopy(L"Release to use"));
 assert(mango_manager_store::setModule(0,module,false));mango_manager::tick(990001.);
 assert(!*alias.b && !mango_manager::enabled(module));
 // Reproduce a fast desktop switch on a disk with coarse timestamps.
 const auto configFile=util::dataDir()+L"manager.ini";
 WIN32_FILE_ATTRIBUTE_DATA before{};
 assert(GetFileAttributesExW(configFile.c_str(),GetFileExInfoStandard,&before));
 assert(mango_manager_store::setModule(0,module,true));
 {
  mango_manager_store::storage::File f{CreateFileW(configFile.c_str(),FILE_WRITE_ATTRIBUTES,
    FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
  assert(f.h!=INVALID_HANDLE_VALUE);
  assert(SetFileTime(f.h,&before.ftCreationTime,nullptr,&before.ftLastWriteTime));
 }
 mango_manager::tick(990003.);
 move();assert(god==original && *alias.b && ui::padCombo(wheel)==pair);
 move(pair,31000);assert(testCopy(L"Release to use"));
 move(pair|b);move(pair,31000);move();assert(god==original);
 move(pair,31000);detach();mx::tick(t);assert(god==original);
 move();move(pair,31000);move();move();assert(god!=original);
 move(lb);move(lb|rb,31000);move();assert(god!=original);
 ui::settings.pads[int(wheel)]=0;
 detach();
 press(VK_MENU);press('X');press(VK_UP);assert(testCopy(L"Release to use"));
 press(VK_UP,true);press('X',true);press(VK_MENU,true);assert(god==original);
 // Ctrl+G may not start Spooner Mode from the game unless switched on.
 assert(!ui::settings.spoonerKey);
 bool& spoon=*ui::get(mangoTarget(mangoTarget(mangoTarget(0,"World"),"Mango Creator"),"Scene Editor")).items.at(0).b;
 auto ctrlG=[&]{press(VK_CONTROL);press('G');spooner::tick(t,.016f);const bool on=spoon||spooner::active();
  press('G',true);press(VK_CONTROL,true);return on;};
 assert(!ctrlG());
 ui::settings.spoonerKey=true;assert(ctrlG());assert(!ctrlG());
 ui::settings.spoonerKey=false;spoon=true;assert(!ctrlG());spooner::off();
 // Clearing the shortcut disables the fallback too, without losing pins.
 settingsm::clearHotkey(wheel);settingsm::load();
 assert(!ui::settings.favoritesWheel&&!mango_manager::enabled(module));
 assert(!mango_manager_store::load().enabled[0][module]);
 puts("PASS Favorites Wheel module, quick toggle and desktop cancel while held");
 puts("PASS issue 32 mask binding migration, duplicate rejection and clearing the wheel");
 puts("PASS wheel off by default, mask controls, opt-in favorites wheel, cancel, disconnect and Alt+X");
}
static void checkMangoExpansion(){
 int home=0,quick=mangoTarget(home,"Quick Access"),vehicle=mangoTarget(home,"Vehicles"),worldPage=mangoTarget(home,"World");
 int shop=mangoTarget(vehicle,"Modify"),drive=mangoTarget(vehicle,"Driving"),creator=mangoTarget(worldPage,"Mango Creator");
 int work=mangoTarget(quick,"Workshop"),trial=mangoTarget(drive,"Time Trial");
 assert(quick>0&&drive>0&&work>0&&trial>0&&creator>0);
 assert(mangoTarget(creator,"Camera Tracks")>0&&mangoTarget(creator,"Scene Library")>0);
 assert(mangoTarget(vehicle,"Personal Garage")>0&&mangoTarget(worldPage,"Squad & Convoy")>0);
 assert(mangoTarget(drive,"Seats")>0&&mangoTarget(drive,"Engine")>0&&mangoTarget(drive,"Windows")>0);
 ui::open();ui::push(quick);capture(L"QuickAccess");
 ui::push(drive);capture(L"Drive");ui::pop();
 ui::push(creator);capture(L"Creator");ui::pop();
 ui::push(work);capture(L"Workshop");assert(named(work,"Street Kit").target>0);
 auto theme=named(work,"Miami Sunset");auto initial=ui::themeFile(ui::settings.accent);
 theme.fn();ui::push(theme.target);named(theme.target,"Import").fn();step();
 assert(ui::accent()==0xFF9933FF&&ui::accent2()==0xE72B86FF);
 ui::settings.accent=ui::themeByFile(initial);assert(ui::settings.accent>=0);settingsm::save();step();ui::pop();
 puts("PASS imported workshop palette and restored user theme");
 auto card=named(work,"Street Kit");card.fn();ui::push(card.target);
 named(card.target,"Save Offline").fn();
 ui::pop();int local=mangoTarget(work,"Local Packs");ui::push(local);
 assert(named(local,"Street Kit").target==card.target);
 auto localCount=ui::get(local).items.size();
 const auto selected=ui::focused()->key;
 const auto newPack=util::dataDir()+L"Workshop\\000-desktop.mango";
 assert(!util::fileExists(newPack));
 util::Ini imported;
 imported.set("type","theme");imported.set("title","Desktop A");imported.set("format","MANGO1");
 imported.set("author","PC");imported.set("accent","FF9933FF");imported.set("accent2","E72B86FF");
 assert(imported.save(newPack,"# test\n"));mx::workshopTick(90001.);
 assert(ui::get(local).items.size()==localCount+1 && named(local,"Desktop A").target==card.target);
 assert(ui::focused()->key==selected);
 imported.set("title","Desktop updated");
 assert(imported.save(newPack,"# test\n"));mx::workshopTick(90002.);
 assert(named(local,"Desktop updated").target==card.target && ui::focused()->key==selected);
 assert(DeleteFileW(newPack.c_str()));mx::workshopTick(90003.);
 assert(ui::get(local).items.size()==localCount && ui::focused()->key==selected);
 puts("PASS Local Packs / desktop add, replace and delete without closing the page");
 ui::pop();
 util::Ini invalid;invalid.set("count","1");invalid.set("object.0","0123456 nan 0 0 0 0 0 0 0 1 255 0 0 0");assert(!spooner::importScene(invalid));
 invalid.set("object.0","0123456 0 0 0 0 0 0 0 0 1 255 1 0 0");assert(!spooner::importScene(invalid));
 invalid.set("count","2");invalid.set("object.0","0123456 0 0 0 0 0 0 0 0 1 255 2 0 0");invalid.set("object.1","0123456 0 0 0 0 0 0 0 0 1 255 1 0 0");assert(!spooner::importScene(invalid));
 invalid.set("build","Bad|fake|0000000000000000|00000000|00000000|0.00||");assert(!vsaved::importCar(invalid));
 invalid.set("title","Empty");invalid.set("guns","00000000");assert(!weapons::importSet(invalid));assert(!wardrobe::importLook(invalid));
 puts("PASS workshop local pack round trip, invalid scene, loop, car, guns and outfit rejection");
 ui::pop();
 int profile=mangoTarget(quick,"Profiles");ui::push(profile);assert(ui::get(profile).items.size()==7);ui::pop();
 int live=mangoTarget(quick,"Active Mods");ui::push(live);assert(named(live,"Turn Everything Off").fn);ui::pop();
 int p=mangoTarget(0,"Player");
 ui::push(p);tap(VK_DOWN);auto& god=player::state().god;bool was=god;
 tap(VK_RETURN);assert(god!=was);
 ui::pop();named(quick,"Undo").fn();assert(god==was);
 // Player's alias opts out of duplicate settings entries. Its original Ammo
 // toggle still supports undo, including when invoked from outside that page.
 auto& ammoAlias=named(p,"Infinite Ammo");
 assert(ammoAlias.quickOrigin>=0&&ammoAlias.b);
 const bool hadAmmo=*ammoAlias.b;
 assert(ui::runRow(p,int(&ammoAlias-ui::get(p).items.data()))&&*ammoAlias.b!=hadAmmo);
 named(quick,"Undo").fn();assert(*ammoAlias.b==hadAmmo);
 auto snap=remember::snapshot();assert(!snap.kv.empty());god=!was;
 assert(remember::applyProfile(snap)>0&&god==was);
 ui::push(p);tap(VK_DOWN);
 auto control=[&](int vk){
  ui::onKeyboard(VK_CONTROL,1,0,FALSE,FALSE,FALSE,FALSE);step();
  ui::onKeyboard(vk,1,0,FALSE,FALSE,FALSE,FALSE);step();mx::tick(t);
  ui::onKeyboard(vk,1,0,FALSE,FALSE,TRUE,TRUE);ui::onKeyboard(VK_CONTROL,1,0,FALSE,FALSE,TRUE,TRUE);step();
 };
 assert(ui::focused()->b==&god);control('P');
 ui::close();checkFavoritesWheel(god);
 ui::open();assert(ui::currentMenu()==p);
 ui::pop();int pins=mangoTarget(quick,"Favorites");ui::push(pins);assert(ui::focused()&&ui::focused()->b==&god);control('P');
 assert(ui::get(pins).items.at(0).type==ui::Type::Info);
 const int search=mangoTarget(quick,"Search All"),recent=mangoTarget(quick,"Recent");
 assert(ui::get(quick).items.at(0).target==search&&ui::get(quick).items.at(1).target==pins&&ui::get(quick).items.at(2).target==recent);
 assert(ui::get(quick).items.at(3).target==mangoTarget(quick,"Smart Favorites"));
 auto findAll=[&](const char* term){
  control('F');assert(ui::currentMenu()==search&&ui::textInputActive());
  for(;*term;++term)tap(*term);
  tap(VK_RETURN);assert(!ui::textInputActive()&&*named(search,"Look In").i==0);
 };
 findAll("INVINCIBLE");
 assert(named(search,"God Mode").label=="Invincible"&&named(search,"God Mode").b);
 findAll("NOCLIP");
 assert(named(search,"Noclip").key=="Noclip");
 findAll("REPAIR INSTANT");assert(ui::get(search).items.at(2).key=="Instant Repair");
 assert(i18n::setLanguage("fr-FR"));
 findAll("INSTANTANEE REPARATION");
 assert(ui::get(search).items.at(2).key=="Instant Repair" && named(search,"Instant Repair").quickOrigin==vehicle);
 findAll("REPARATION");assert(named(search,"Instant Repair").quickOrigin==vehicle);
 assert(i18n::setLanguage("en-US"));
 puts("PASS accent-insensitive French and reordered multi-word menu search with stable origins");
 findAll("REPAIR");
 assert(named(search,"Instant Repair").quickOrigin==vehicle);
 for(size_t n=ui::get(search).items.size();n&&ui::focused()->key!="Instant Repair";--n)tap(VK_DOWN);
 assert(ui::focused()->key=="Instant Repair");control('P');
 ui::rebuildMenu(pins);assert(named(pins,"Instant Repair").quickOrigin==vehicle);
 control('P');ui::rebuildMenu(pins);assert(ui::get(pins).items.at(0).type==ui::Type::Info);
 // A binding picked on a search result belongs to Vehicles even after the
 // query changes. Remove this fixture before the other control tests.
 const int bindings=mangoTarget(mangoTarget(0,"Settings"),"Key Bindings");
 ui::push(bindings);tap(VK_RETURN);assert(ui::pickingRow()&&ui::focused()->key=="Instant Repair");
 tap(VK_RETURN);assert(ui::capturingKey());tap('Z');assert(!ui::capturingKey());
 auto bound=named(bindings,"binding 1");bound.fn();ui::push(bound.target);
 assert(named(bound.target,"Runs").value()==i18n::tr("Vehicles")+" > "+i18n::tr("Instant Repair"));
 auto removeBinding=named(bound.target,"Delete Binding").fn;removeBinding();ui::pop();
 assert(ui::currentMenu()==search);
 *named(search,"Look In").i=2;
 findAll("MONEY");
 assert(ui::get(search).items.at(2).key=="Money"&&named(search,"Cash Amount").i);
 // Simulate a home layout that omits Loadouts. Its saved shortcut follows
 // the original link and resolves to the current home when it reappears.
 const int legacy=mango_nav::legacyHome();
 assert(legacy>0&&legacy<quick&&mangoTarget(legacy,"Loadouts")>0);
 findAll("LOADOUTS");
 const auto& hits=ui::get(search).items;
 assert(std::none_of(hits.begin(),hits.end(),[&](const auto& hit){return hit.quickOrigin==legacy;}));
 auto& homeRows=ui::get(0).items;
 homeRows.erase(std::remove_if(homeRows.begin(),homeRows.end(),[](auto& row){return row.key=="Loadouts";}),homeRows.end());
 findAll("LOADOUTS");
 for(size_t n=hits.size();n&&ui::focused()->quickOrigin!=legacy;--n)tap(VK_DOWN);
 assert(ui::focused()->key=="Loadouts"&&ui::focused()->quickOrigin==legacy);
 control('P');ui::rebuildMenu(pins);assert(named(pins,"Loadouts").quickOrigin==legacy);
 ui::rebuildMenu(0);ui::rebuildMenu(pins);assert(named(pins,"Loadouts").quickOrigin==0);
 control('P');ui::rebuildMenu(pins);assert(ui::get(pins).items.at(0).type==ui::Type::Info);
 findAll("WEATHER");
 const int timePage=mangoTarget(worldPage,"Time & Weather");
 assert(ui::get(search).items.at(2).key=="Weather"&&named(search,"Sunny").quickOrigin==timePage);
 control('F');tap(VK_ESCAPE);assert(named(search,"Search All").value()=="weather");
 // Log the original rows without changing the simulated clock or weather.
 for(auto key:{"Time of Day","Minute","Morning 07:00","Noon 12:00","Sunset 19:00","Midnight 00:00",
               "Freeze Clock","Sunny","Storm","Reset Weather","Weather"})mx::logUse(named(timePage,key));
 mx::logUse(named(search,"Sunny")); // repeat via a copy
 mx::logUse(named(0,"Quick Access")); // navigation is not an action
 ui::pop();assert(ui::currentMenu()==pins);ui::pop();
 ui::push(recent);
 const auto& last=ui::get(recent).items;
 assert(last.size()==10&&last.front().key=="Sunny"&&last[1].key=="Weather"&&last.back().key=="Minute");
 std::set<std::string> unique;
 for(const auto& item:last)assert(item.quickOrigin==timePage&&unique.insert(item.key).second);
 tap(VK_DOWN);mx::logUse(*ui::focused());mx::tick(t);
 assert(last.front().key=="Weather"&&ui::focused()==&last.front());
 ui::pop();
 puts("PASS Ctrl+F global search, pin from search and ten distinct recent actions");
 ui::Menu results;vehicles::matching(results,"lazer");
 assert(std::any_of(results.items.begin(),results.items.end(),[](auto& row){return row.mangoImage=="cars/lazer";}));
 results.items.clear();anims::matching(results,"dance");assert(!results.items.empty());
 ui::pop();ui::close();
 puts("PASS expanded navigation, live switch, profile restore and undo");
 testCar(2);
 double now=util::now()+300;
 int perf=mangoTarget(vehicle,"Performance");assert(perf>0);
 auto power=named(perf,"Engine Power").i,boost=named(perf,"Top Speed Boost").i;
 *power=1;*boost=40;vehicles::tick(now);
 assert(testGarageFX(1,0)==.5f&&testGarageFX(2,0)==40);
 *power=*boost=0;vehicles::tick(now+=1);assert(testGarageFX(1,0)==0&&testGarageFX(2,0)==0);
 *power=2;*boost=60;vehicles::tick(now+=1);testCar(1);vehicles::tick(now+=1);
 assert(testGarageFX(1,0)==0&&testGarageFX(2,0)==0);testCar(2);
 vehicles::resetPerformance();
 int carPage=-1;
 for(int i=1;i<ui::menuCount();i++)for(auto& it:ui::get(i).items)if(it.key=="Auto Repair"&&it.b)carPage=i;
 assert(carPage>0);*named(carPage,"Auto Repair").b=true;testRepair();
 for(float health:{1.f,.998f,.98f}){testGarageFX(0,health);vehicles::tick(now+=1);assert(testRepair()==(health==.998f ? 0u : 16u));}
 testGarageFX(0,.84f);vehicles::tick(now+=1);assert(testRepair()==31);
 *named(carPage,"Indestructible").b=true;vehicles::tick(now+=1);assert(testGarageFX(3,0)==0);
 testCar(1);vehicles::tick(now+=1);assert(testGarageFX(3,0)==1);
 testCar(2);vehicles::resetPerformance();testGarageFX(0,1);
 vmods::simKers(true,80,.01f,false);vmods::KersState ks;
 auto c=game::vehicle();assert(vmods::kersAvailable()&&vmods::readKers(c,&ks)&&ks.capacity==80);
 assert(vmods::setKersLevel(c,2.f)&&vmods::readKers(c,&ks)&&ks.level==80);
 assert(vmods::setKersLevel(c,-1)&&vmods::readKers(c,&ks)&&ks.level==0);vmods::simKers(false,0,0,false);
 ui::rebuildMenu(shop);int armor=mangoTarget(shop,"Armour");assert(armor>0);
 ui::rebuildMenu(armor);assert(named(armor,"Full Armour").fn&&named(armor,"Remove Armour").fn);
 auto& density=named(mangoTarget(mangoTarget(worldPage,"Traffic & World"),"Traffic & Peds"),"Traffic Density");assert(density.i);
 *density.i=0;world::tick(now+=1);assert(testGarageFX(4,0)==0&&testGarageFX(5,0)==0);
 *density.i=4;world::tick(now+=1);assert(testGarageFX(4,0)==1&&testGarageFX(5,0)==1);
 testCar(0);mx::reset();vehicles::resetPerformance();
 puts("PASS normalized health, parked scrape, engine x1, boost exit, panels, KERS clamp, armour page, trains and boats");
}
