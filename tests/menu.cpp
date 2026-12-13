#include "../src/main.cpp"
#include "../src/mango_wallet.h"
#include <cassert>
#include "../src/mango_studio.h"
#include <objbase.h>
#include <set>
extern "C" __declspec(dllimport) void testBegin();
extern "C" __declspec(dllimport) int testSave(const wchar_t*,int,int);
extern "C" __declspec(dllimport) uint32_t testTime(int);
extern "C" __declspec(dllimport) unsigned testStream(unsigned);
extern "C" __declspec(dllimport) int testInBounds();
extern "C" __declspec(dllimport) unsigned testCar(unsigned);
static double t=0.;
void step(){ testBegin(); t+=.06; ui::tick(t,.06f); }
void tap(int key) {
    ui::onKeyboard(key,1,0,FALSE,FALSE,FALSE,FALSE); step();
    ui::onKeyboard(key,1,0,FALSE,FALSE,TRUE,TRUE); step();
}
void capture(const wchar_t* stem) {
    for(int i=0;i<8;i++) step();
    std::wstring name=std::wstring(stem)+L".png";
    assert(testSave(name.c_str(),1920,1080));
}
void enterRow(int page,int row) {
    const auto item=ui::get(page).items.at(row);
    assert(item.type==ui::Type::Link && item.target>=0);
    if(item.fn) item.fn();
    ui::push(item.target);
}
void checkStudio(){
    using namespace mango_studio;
    assert(classify(L"C:/mods/MangoMenu/gallery/cars/example.png")==Kind::Car);
    assert(classify(L"C:/mods/MangoMenu/gallery/hd/items/example.png")==Kind::HD);
    assert(classify(L"C:/mods/Other/gallery/items/example.png")==Kind::Other);
    std::vector<Pixel> src(160*88);
    for(int y=20;y<60;y++) for(int x=20;x<140;x++) src[y*160+x]={60,100,180,255};
    auto raw=src;
    shade(raw,160,88,Kind::HD);
    assert(!raw.front().a && raw[40*160+80].r==180);
    shade(src,160,88,Kind::Car);
    assert(src.front().a==255 && src[61*160+80].r<src[77*160+80].r);
    auto photo=src;
    shade(photo,160,88,Kind::Car);
    assert(photo[40*160+80].r==src[40*160+80].r);
    puts("PASS contact shadow, transparent cutouts, HD and opaque art passthrough");
}
void checkStreaming(){
    testStream(4);
    game::focusVehicle(1234,10.);
    game::focusVehicle(5678,10.1);
    game::focusVehicle(5678,10.2);
    assert(testStream(0)==0);
    game::focusVehicle(5678,10.3);
    game::focusVehicle(5678,10.4);
    assert(testStream(0)==1 && testStream(2)==0);
    game::focusVehicle(1234,10.5);
    assert(testStream(1)==1);
    game::focusVehicle(1234,10.8);
    assert(testStream(0)==2);
    assert(game::loadModel(1234,5000));
    assert(testStream(0)==2 && testStream(2)==1 && testStream(3)==2);
    game::focusVehicle(0,11.);
    assert(testStream(1)==1);
    game::releaseModel(1234);
    game::focusVehicle(9999,12.);
    game::focusVehicle(9999,13.);
    game::focusVehicle(0,14.);
    assert(testStream(0)==2 && testStream(1)==2);
    puts("PASS scroll debounce, invalid model, one preload, handoff, first-ready frame and release");
}
void checkCarHack(){
    const auto& row=ui::get(ui::currentMenu()).items.at(1);
    assert(row.key=="Car Hack" && row.b==&vnokey::enabled() && !*row.b);
    assert(!row.remember && row.badge==ui::Badge::None);
    const double start=util::now();
    testCar(0);testCar(1);
    vnokey::tick(start);assert(testCar(1)==0);
    tap(VK_DOWN);tap(VK_RETURN);assert(*row.b);
    capture(L"CarHack");
    vnokey::setEnabled(false);settingsm::load();assert(*row.b);
    vnokey::tick(start+.2);assert(testCar(1)==1);
    vnokey::tick(start+.4);assert(testCar(2)==1);
    vnokey::tick(start+.6);assert(testCar(2)==2);
    vnokey::tick(start+1.7);assert(testCar(2)==3);
    vnokey::tick(start+4.7);assert(testCar(2)==4);
    vnokey::tick(start+8);assert(testCar(3)==4);
    vnokey::tick(start+9);assert(testCar(4)==4);
    vnokey::tick(start+10);assert(testCar(2)==4);
    vnokey::tick(start+11);assert(testCar(2)==5);
    vnokey::watch(Vehicle{101,0});
    tap(VK_RETURN);assert(!*row.b);
    vnokey::tick(start+16);assert(testCar(3)==5);
    vnokey::setEnabled(true);settingsm::load();assert(!*row.b);
    tap(VK_RETURN);assert(*row.b);
    vnokey::tick(start+17);assert(testCar(3)==5);
    vnokey::watch(Vehicle{101,0});
    vnokey::tick(start+18);assert(testCar(3)==6);
    tap(VK_RETURN);tap(VK_UP);testCar(0);
    puts("PASS Car Hack entry, driver, retries, passenger, deleted vehicles, spawns, OFF and reload");
}
void checkLayout(){
    auto& prefs=ui::settings;
    const auto start=prefs;
    assert(ui::get(ui::currentMenu()).items.front().key=="Move & Resize");
    tap(VK_RETURN); assert(ui::editingLayout());
    capture(L"Layout");
    tap(VK_RIGHT); tap(VK_PRIOR); tap(VK_BACK);
    assert(!ui::editingLayout() && prefs.x==start.x && prefs.zoom==start.zoom);
    tap(VK_RETURN);
    tap(VK_RIGHT);tap(VK_DOWN);tap(VK_NEXT);tap(VK_RETURN);
    assert(!ui::editingLayout() && prefs.x>start.x && prefs.y>start.y && prefs.zoom==95);
    prefs=start;
    settingsm::load();
    assert(prefs.zoom==95 && prefs.x>start.x && prefs.y>start.y);
    tap(VK_RETURN);
    for (int i=0;i<15;i++) tap(VK_PRIOR);
    for (int i=0;i<5;i++){tap(VK_TAB); assert(testInBounds());}
    tap(VK_TAB);tap(VK_TAB);tap(VK_TAB);
    capture(L"MaxSize");assert(testInBounds());
    tap(VK_RETURN); assert(prefs.zoom==150);
    ui::push(ui::get(0).items.at(0).target);
    for(int i=0;i<11;i++){tap(VK_DOWN);assert(testInBounds());}
    ui::pop();
    tap(VK_RETURN);
    for(int i=0;i<18;i++) tap(VK_NEXT);
    tap(VK_RETURN);assert(prefs.zoom==75 && testInBounds());
    tap(VK_RETURN);tap(VK_HOME);tap(VK_RETURN);
    assert(prefs.zoom==100 && prefs.x==.027f && prefs.y==.055f);
    tap(VK_RETURN);tap(VK_TAB);tap(VK_F11);
    assert(!ui::isOpen() && !ui::editingLayout() && prefs.x==.027f);
    tap(VK_F11);assert(ui::isOpen());
    prefs=start;
    settingsm::save();
    puts("PASS layout move, zoom, cancel, save/reload, docks, edge scrolling, reset, F11");
}
int main(){
    setbuf(stdout,nullptr); CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    g_module=GetModuleHandleW(nullptr);
    settingsm::load(); models::load(); buildMenus();
    printf("layer %s\n",ui::layerName());
    assert(ui::hotkey(ui::Hotkey::Menu)==VK_F11);
    for (int n=0;n<int(ui::Hotkey::Count);n++){
        auto h=ui::Hotkey(n);
        if(h!=ui::Hotkey::Menu)assert(ui::hotkey(h)!=VK_F11);
        if(h!=ui::Hotkey::Noclip)assert(ui::hotkey(h)!=VK_F4);
    }
    assert(ui::hotkey(ui::Hotkey::Noclip)==VK_F4);
    assert(i18n::language()=="en-US");
    assert(!updates::enabled());
    assert(ui::themeFile(ui::settings.accent)=="mango.ini");
    assert(!ui::isOpen());
    tap(VK_F11);assert(ui::isOpen());assert(ui::currentMenu()==0);
    auto& home=ui::get(0);
    assert(home.items.size()==6);
    assert(home.items.back().type==ui::Type::Link && home.items.back().label=="Made by Lorkydey");
    assert(std::size(mango::contacts)==3);
    assert(!ui::settings.fullHelp);
    const char* expected[]={"Player","Vehicles","Weapons","World","Settings"};
    for (int i=0;i<5;++i){const auto& it=home.items.at(i);assert(it.target>0&&it.label==expected[i]);}
    const int playerPage=home.items[0].target;
    auto& quick=ui::get(playerPage);
    const char* rows[]={"Fly","Invincible","Invisible","Infinite Ammo","Infinite Stamina","Heal","Give Armor","Lose Cops","Never Wanted","Money","More"};
    assert(quick.items.size()==11);
    for(int i=0;i<11;++i){
        auto& it=quick.items.at(i);
        assert(it.badge!=ui::Badge::NA&&it.label==rows[i]&&it.desc.size()<=52);
        if(i<5) assert(it.type==ui::Type::Toggle && it.b);
        if(it.type==ui::Type::Link)assert(it.target>0);
    }
    const int inventory=home.items.at(2).target;
    assert(quick.items[3].b==ui::get(inventory).items[2].b);
    assert(quick.items[1].b==&player::state().god);
    capture(L"Accueil");
    tap(VK_UP);assert(ui::currentMenu()==0);capture(L"Signature");
    tap(VK_RETURN);assert(ui::currentMenu()==home.items.back().target);
    const auto& credits=ui::get(ui::currentMenu());
    assert(credits.image=="mango_credits" && credits.items.size()==3);
    const char* addresses[]={"heythomas.dev","github.com/lorkydey","@lorkydey"};
    for (int i=0;i<3;i++) {
        assert(credits.items[i].type==ui::Type::Info && credits.items[i].value()==addresses[i]);
        assert(home.items.back().desc.find(addresses[i])==std::string::npos);
    }
    capture(L"Lorkydey");
    tap(VK_BACK);assert(ui::currentMenu()==0);
    tap(VK_DOWN);assert(ui::currentMenu()==0);
    printf("PASS contacts only on Enter, Back to home\n");
    tap(VK_RETURN);assert(ui::currentMenu()==playerPage);
    capture(L"Player");
    for(int i=0;i<3;i++)tap(VK_DOWN);
    bool before=*quick.items[3].b;
    tap(VK_RETURN);assert(*quick.items[3].b!=before);
    capture(L"Rapide");tap(VK_RETURN);assert(*quick.items[3].b==before);
    int advanced=quick.items.back().target;
    enterRow(playerPage,10);
    int movement=mangoTarget(advanced,"Movement");assert(movement>0);
    assert(ui::get(movement).items[0].b==quick.items[0].b);
    ui::push(movement);capture(L"Vol");ui::pop();
    enterRow(advanced,0);capture(L"Profil");ui::pop();ui::pop();
    enterRow(playerPage,9);capture(L"Argent");ui::pop();
    tap(VK_BACK);assert(ui::currentMenu()==0);
    tap(VK_DOWN);tap(VK_RETURN);assert(ui::currentMenu()==home.items[1].target);
    checkCarHack();capture(L"Vehicles");enterRow(ui::currentMenu(),0);
    int sp=ui::currentMenu();int cat=-1;
    for(int i=0;i<ui::menuCount();i++)if(ui::get(i).image=="vehicle_category")cat=i;
    int groups=0;std::set<std::string> gallery;
    assert(ui::get(sp).items[0].key=="Search All Vehicles");
    bool shared=false;
    for(const auto& row:ui::get(sp).items)if(row.key=="Car Hack") shared=row.b==&vnokey::enabled() && !row.remember;
    assert(shared);
    int j=0;
    for(const auto& it:ui::get(sp).items){
        if(it.type==ui::Type::Link&&it.target==cat) {
            enterRow(sp,j);
            if(!groups){tap(VK_DOWN);capture(L"Garage");}
            for(auto& row:ui::get(cat).items)if(row.mangoImage.size())gallery.insert(row.mangoImage);
            ui::pop();++groups;
        }++j;
    }
    printf("gallery %zu vehicles, %d groups\n",gallery.size(),groups);
    assert(gallery.size()==327&&groups==17);
    for (const auto& key : gallery) { assert(key.rfind("cars/",0)==0 && key.find("..")==std::string::npos); }
    ui::pop();ui::pop();enterRow(0,2);assert(ui::currentMenu()==inventory);enterRow(inventory,0);
    int offer=ui::currentMenu();
    for(size_t i=0;i<ui::get(offer).items.size();i++)if(ui::get(offer).items[i].type==ui::Type::Link){enterRow(offer,(int)i);break;}
    assert(ui::currentMenu()!=offer);auto& catitems=ui::get(ui::currentMenu()).items;
    assert(catitems.size()==3);for(const auto& row:catitems)assert(row.mangoImage.size()==14);
    capture(L"Inventaire");ui::pop();ui::pop();ui::pop();assert(ui::currentMenu()==0);
    enterRow(0,3);enterRow(ui::currentMenu(),0);capture(L"Meteo");
    auto invoke=[](const char* key){
       for(const auto& row:ui::get(ui::currentMenu()).items) if (row.key==key) {assert(row.fn);row.fn();return;}
       printf("Missing %s\n",key);assert(false);
    };
    invoke("Noon 12:00");assert(testTime(0)==12);
    invoke("Midnight 00:00");assert(testTime(0)==0);
    invoke("Sunny");assert(testTime(1)==util::joaat("am_sunny"));
    invoke("Rain");assert(testTime(1)==util::joaat("am_rain"));
    invoke("Storm");assert(testTime(1)==util::joaat("am_thunder_storm"));
    printf("PASS noon, midnight and 3 weather callbacks\n");
    ui::pop();ui::pop();enterRow(0,4);
    vnokey::setEnabled(true);
    vnokey::watch(Vehicle{101,0});
    invoke("Turn Everything Off");assert(!vnokey::enabled());
    vnokey::tick(util::now()+10);assert(testCar(1)==0);testCar(0);
    printf("PASS master switch stops automatic car access\n");
    checkLayout(); checkStudio(); checkStreaming();
    tap(VK_F11);assert(!ui::isOpen());
    mango::Debit d;
    assert(!d.confirm(300,300,0,20000));assert(!d.confirm(300,0,0,20000));assert(!d.confirm(300,100,1,20000));
    assert(!d.confirm(300,100,6,20000));assert(!d.confirm(300,200,7,20000));
    assert(!d.confirm(200,100,8,20000));assert(d.confirm(200,100,9,20000));assert(!d.confirm(200,100,10,20000));
    printf("PASS F11 open + close, F4, EN, 5 tabs, 11 player controls, ammo toggle, linked shortcuts, navigation, vehicle and item metadata, debit guard\n");
    return 0;
}
