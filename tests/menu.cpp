#include "../src/main.cpp"
#include "../src/mango_manager_store.h"
#include "../src/mango_studio_request.h"
#include "../src/mango_ports.h"
#include "../src/release_feed.h"
#include "../src/mango_wallet.h"
#include "../src/mango_unlocks.h"
#include "../src/mango_hair.h"
#include <cassert>
#include "hotkey_resolution.inc"
#include "../src/mango_models.h"
#include "../src/mango_motion.h"
#include "atlas.inc"
#include "startup_fixture.h"
#include <objbase.h>
#include <set>
// Offline counterparts for release checks and all browser launches.
namespace releases {
static int opens = 0;
static int communityOpens = 0;
bool openCommunity(){++communityOpens;return true;}
static std::string opened;
static std::vector<std::wstring> openedContacts;
bool openContact(std::wstring_view url) {
    openedContacts.emplace_back(url);
    return true;
}
Result check(std::string_view installed) noexcept {
    assert(installed=="v" MANGO_VERSION);
    return {Status::Newer, "v1.1.0-beta.30"};
}
bool openPage(std::string_view tag) {
    ++opens;
    opened = tag;
    return true;
}
}
extern "C" __declspec(dllimport) void testBegin();
extern "C" __declspec(dllimport) int testStartup(double,const wchar_t*);
extern "C" __declspec(dllimport) float testIntroY();
extern "C" __declspec(dllimport) unsigned testToasts();
extern "C" __declspec(dllimport) void testStartupState(StartupPhase,uint32_t);
extern "C" __declspec(dllimport) int testWorkshop(int);
extern "C" __declspec(dllimport) void testPoint(int,int,int,int);
extern "C" __declspec(dllimport) int testSave(const wchar_t*,int,int);
extern "C" __declspec(dllimport) uint32_t testTime(int);
extern "C" __declspec(dllimport) unsigned testStream(unsigned);
extern "C" __declspec(dllimport) int testInBounds();
extern "C" __declspec(dllimport) unsigned testCar(unsigned);
extern "C" __declspec(dllimport) unsigned testCare();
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
#include "controller.inc"
void enterRow(int page,int row) {
    const auto item=ui::get(page).items.at(row);
    assert(item.type==ui::Type::Link && item.target>=0);
    if(item.fn) item.fn();
    ui::push(item.target);
}
void checkOrbit(){
    using namespace mango_scene;
    assert(scenePath(L"C:/mods/MangoMenu/gallery/3d/cars/fixture.m3d"));
    assert(!scenePath(L"C:/mods/MangoMenu/gallery/3d/../wrong.m3d"));
    const std::wstring name=L"surface-fixture.m3d";
    Header h={{'M','N','G','3'},1,4,1,2,500,0};
    std::vector<Sample> points;
    for(int y=0;y<35;y++)for(int x=0;x<72;x++)
        points.push_back({int16_t(x*400-17000),int16_t(y*200-3500),int16_t(x*x),0,125,20,255,140,0,180});
    auto write=[&]{
        std::ofstream out(name,std::ios::binary);
        out.write(reinterpret_cast<char*>(&h),sizeof h);
        for(auto& pt:points)out.write(reinterpret_cast<char*>(&pt),stride);
    };
    Header read{};
    write();assert(!inspect(name,read));
    h.count=uint32_t(points.size()+1);write();assert(!inspect(name,read));
    --h.count;h.y=std::numeric_limits<float>::quiet_NaN();write();assert(!inspect(name,read));
    h.y=1;write();assert(inspect(name,read) && read.span()==4.f);
    Model m;assert(m.load(name));
    const auto nearWing=m.fitted.project(.1f,0,.3f), farWing=m.fitted.project(.1f,0,-.3f);
    assert(nearWing.x>farWing.x && nearWing.scale>farWing.scale && nearWing.y>farWing.y);
    Header big=h;big.x=72.f;big.y=18.f;
    assert(!wideBay(h,0) && wideBay(big,0) && wideBay(h,(zooms-1)*angles));
    const auto large=FlightCamera::fit(big,m.data);
    assert(large.focal/large.eye>m.fitted.focal/m.fitted.eye);
    const auto smallView=FlightCamera::compare(h),bigView=FlightCamera::compare(big);
    auto groundPoint=[](FlightCamera cam,float span){return cam.project(1.f/span,cam.focus,1.f/span);};
    const auto a1=groundPoint(smallView,h.span()),b1=groundPoint(bigView,big.span());
    assert(std::abs(a1.x-b1.x)<.001f && std::abs(a1.y-b1.y)<.001f);
    for(int step=0;step<angles;step++) {
        const float yaw=step*(6.2831853f/angles);
        const float c=std::cos(yaw),s=std::sin(yaw);
        for(auto p:points) {
            const auto v=m.fitted.project((p.x*c-p.z*s)/60000.f,p.y/60000.f,(p.x*s+p.z*c)/60000.f);
            assert(v.x>=20 && v.x<W-20 && v.y>=20 && v.y<H-20);
        }
    }
    puts("PASS perspective, orbit bounds, bay and ground scale");
    const auto sample=[](unsigned kind,unsigned flags){
        return std::wstring(L"C:\\mods\\MangoMenu\\gallery\\3d\\@studio\\")+
            util::toWide(util::fmt("%02u_373737_BDDDEE_%02X_1.m3d",kind,flags));
    };
    Model illustrated;
    assert(!mango_models::load(illustrated,sample(mango_models::Limit,0)));
    for(unsigned i=0;i<mango_models::Limit;++i){
        assert(mango_models::load(illustrated,sample(i,0)));
        assert(illustrated.h.count>1000 && illustrated.h.count<1900000);
        assert(illustrated.h.count*stride==illustrated.data.size());
        assert(illustrated.h.room==(i<mango_models::Sidearm?1:2));
    }
    std::vector<Pixel> stock,changed;
    for(unsigned i:{unsigned(mango_models::Sport),unsigned(mango_models::Sidearm)}) {
        assert(mango_models::load(illustrated,sample(i,0)) && illustrated.project(0,stock));
        assert(mango_models::load(illustrated,sample(i,7)) && illustrated.project(0,changed));
        assert(memcmp(stock.data(),changed.data(),N*sizeof(Pixel)));
    }
    puts("PASS built-in gallery, studios and real pixel changes without any gallery files");
    std::vector<Pixel> a,b;
    assert(!m.project(angles*zooms,a));
    assert(m.project(0,a) && m.project(3,b) && a.size()==N);
    assert(memcmp(a.data(),b.data(),N*sizeof(Pixel)));
    assert(m.project(angles,b) && memcmp(a.data(),b.data(),N*sizeof(Pixel)));
    assert(m.project(3*angles,b) && memcmp(a.data(),b.data(),N*sizeof(Pixel)));
    m.h.room=2;
    assert(m.project(0,b) && memcmp(a.data(),b.data(),N*sizeof(Pixel)));
    puts("PASS 3D rooms, angle, zoom, malformed and truncated samples");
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
extern "C" __declspec(dllimport) unsigned testRepair();
void checkCarHack(){
    const auto& rows=ui::get(ui::currentMenu()).items;
    assert(ui::focused()==&rows.front() && rows.front().key=="Instant Repair");
    assert(rows.front().type==ui::Type::Action && rows.front().fn);
    assert(std::count_if(rows.begin(),rows.end(),[](const auto& r){return r.key=="Instant Repair";})==1);
    assert(rows.at(1).key=="Full Perf Upgrade" && rows.at(1).type==ui::Type::Action && rows.at(1).fn);
    assert(std::count_if(rows.begin(),rows.end(),[](const auto& r){return r.key=="Full Perf Upgrade";})==1);
    assert(rows.at(2).key=="Spawn Vehicle" && rows.at(2).type==ui::Type::Link);
    testCar(0);testRepair();tap(VK_RETURN);assert(testRepair()==0);
    testCar(2);tap(VK_RETURN);assert(testRepair()==31);
    testCar(0);tap(VK_DOWN);tap(VK_RETURN);assert(ui::focused()==&rows.at(1));tap(VK_DOWN);
    puts("PASS Instant Repair first, repair and wash, Full Perf Upgrade second and safe on foot");
    const auto& row=rows.at(3);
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
    tap(VK_RETURN);tap(VK_UP);tap(VK_UP);tap(VK_UP);testCar(0);
    assert(ui::focused()==&rows.front());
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
    tap(VK_RETURN);tap(VK_TAB);tap(ui::hotkey(ui::Hotkey::Menu));
    assert(!ui::isOpen() && !ui::editingLayout() && prefs.x==.027f);
    tap(ui::hotkey(ui::Hotkey::Menu));assert(ui::isOpen());
    prefs=start;
    settingsm::save();
    puts("PASS layout move, zoom, cancel, save/reload, docks, edge scrolling, reset, menu key");
}
extern "C" __declspec(dllimport) uint32_t testStore(unsigned op,uint64_t value);
extern "C" __declspec(dllimport) uint32_t testRim(unsigned op,uint32_t value);
extern "C" __declspec(dllimport) uint32_t testPerf(unsigned op,uint32_t slot,uint32_t value);
static ui::Item byName(const std::string& key) {
    for(const auto& row:ui::get(ui::currentMenu()).items)if(row.key==key)return row;
    puts(key.c_str());assert(false);return {};
}
extern "C" __declspec(dllimport) unsigned testCloset(int);
extern "C" __declspec(dllimport) int testPurchase(int,const uint64_t*,uint32_t,uint32_t*);
extern "C" __declspec(dllimport) int testShop(int,int);
namespace wallet {
int addStorageItem(const Ped& who,int inv,const uint64_t parent[2],uint32_t item,uint32_t* slot){
    assert(who==game::me() && who.valid());
    return testPurchase(inv,parent,item,slot);
}
}
namespace jobs { void runNext(); }
#include "fitting.inc"
static void checkUnlocks(){
    // Exercise the same slot parser the live transaction uses.
    using wallet::purchases::destination;
    constexpr size_t stride=wallet::purchases::entrySize;
    uint8_t rows[3*stride]{};
    const uint64_t parent[]={0x1122334455667788ull,0x9988776655443322ull};
    const uint64_t swapped[]={0x5566778811223344ull,0x5544332299887766ull};
    auto offer=[&](size_t i,const uint64_t* owner,uint32_t slot,int64_t remaining){
        auto row=rows+i*stride;
        std::memcpy(row,owner,16);std::memcpy(row+0x30,&slot,4);std::memcpy(row+0x20,&remaining,8);
    };
    uint32_t slot=0;
    offer(0,parent,7,1);rows[15]^=1; // same low GUID, other character
    offer(1,swapped,12,0);
    assert(!destination(parent,rows,2,3,slot) && !slot);
    offer(1,swapped,12,10);
    assert(destination(parent,rows,2,3,slot)==rows+stride && slot==12);
    offer(2,parent,12,1);
    assert(!destination(parent,rows,3,3,slot) && !slot);
    offer(1,parent,12,4);
    assert(destination(parent,rows,3,3,slot) && slot==12);
    offer(2,parent,13,1);
    assert(!destination(parent,rows,3,3,slot) && !slot);
    assert(!destination(parent,rows,2,1,slot) && !slot);
    puts("PASS storage destinations, both GUID layouts, full, wrong owner and ambiguous slots");
#include "hair.inc"
    using Queue=wardrobe::closet::Queue;
    Queue q;
    std::set<uint32_t> stored={10};
    std::vector<uint32_t> pending={10,0,20,20};
    for(uint32_t i=21;i<65;++i)pending.push_back(i);
    q.start(pending,stored,1);
    assert(q.pending.size()==45 && !q.done());
    for(auto id:q.next())if(id!=22)assert(stored.insert(id).second);
    q.advance();assert(q.cursor==16 && !q.confirmed);
    q.verify(stored,uint32_t(stored.size()));assert(q.confirmed==15);
    q.start(pending,stored,uint32_t(stored.size()));
    assert(q.pending.size()==30 && q.next().front()==22);
    while(!q.done()){
        for(auto id:q.next())if(id!=22)assert(stored.insert(id).second);
        q.advance();q.verify(stored,uint32_t(stored.size()));
    }
    assert(q.confirmed==29 && !stored.count(22));
    q.start(pending,stored,uint32_t(stored.size()));
    assert(q.pending.size()==1 && q.pending.front()==22);
    puts("PASS wardrobe batching, duplicates, cancellation, ownership readback and retry");

    const auto path=util::dataDir()+L"wardrobe_unlocks.ini";
    assert(util::writeFile(path,"# offline fixture\n"));
    auto open=[]{
        ui::refresh(); // Character changes rebuild the studio.
        auto link=byName("Unlock All");
        assert(link.target>=0 && link.fn);
        link.fn();ui::push(link.target);
    };
    auto flags=[&](const char* key){
        util::Ini file;assert(file.load(path));return file.geti(key,0);
    };
    testCloset(2);open();
    assert(byName("Wardrobe unavailable").type==ui::Type::Info);
    ui::pop();
    testCloset(1);open();
    assert(ui::get(ui::currentMenu()).title=="Unlock All / Jason");
    assert(byName("Clothing").value().find("1 / ")==0);
    assert(byName("Tattoos").value().find("0 / ")==0);
    assert(byName("Mango Only").value()=="0");
    assert(byName("Tattoos").type==ui::Type::Info && byName("Hair & Beauty").type==ui::Type::Info);
    assert(std::stoi(byName("Unlock All").value())>2200);
    capture(L"UnlockAll");assert(testInBounds());
    auto old=byName("Unlock All").fn;
    testCloset(0);old();assert(!flags("lucia") && !flags("jason"));
    ui::pop();open();
    assert(ui::get(ui::currentMenu()).title=="Unlock All / Lucia");
    tap(VK_DOWN);tap(VK_RIGHT);tap(VK_RIGHT);tap(VK_RIGHT);
    assert(*byName("Scope").i==3);
    assert(byName("Unlock In").type==ui::Type::Info && byName("Unlock In").value()=="Mango Only");
    const auto count=std::stoi(byName("Unlock Selection").value());
    assert(count>=380 && count<390);
    tap(VK_UP);tap(VK_RETURN);
    assert(flags("lucia")==4 && !flags("jason") && !jobs::busy());
    assert(std::stoi(byName("Mango Only").value())==count);
    assert(byName("Tattoos").value().find("0 / ")==0);
    ui::pop(); // Browse only from Outfit Studio.
    auto rewards=byName("Reward Tattoos");rewards.fn();ui::push(rewards.target);
    size_t wearable=0;
    for(auto& row:ui::get(rewards.target).items)if(row.value && row.value()=="Wear")++wearable;
    assert(wearable>=91 && wearable<=92);ui::pop();
    auto tattoos=byName("Tattoos");tattoos.fn();ui::push(tattoos.target);
    size_t listed=0;
    for(auto& row:ui::get(ui::currentMenu()).items)if(row.value && row.value()=="Mango")++listed;
    assert(listed==size_t(count));
#include "mango_tattoos.inc"
    ui::pop();open();
    assert(std::stoi(byName("Mango Only").value())==count);
    ui::pop();
    testCloset(1);open();assert(byName("Mango Only").value()=="0");
    tap(VK_RETURN);
    assert(flags("jason")==15 && flags("lucia")==4);
    assert(byName("Confirmed").value()=="0" && byName("Stop").fn);
    const int progress=ui::currentMenu();
    ui::pop();
    auto ink=byName("Reward Tattoos");ink.fn();ui::push(ink.target);
    wardrobe::tick(t);assert(!jobs::busy());
    wearable=0;
    for(auto& row:ui::get(ink.target).items)if(row.value && row.value()=="Wear")++wearable;
    assert(wearable>=93 && wearable<=94);ui::pop();ui::push(progress);
    byName("Stop").fn();wardrobe::tick(t);
    assert(!jobs::busy() && testCloset(-2)==0);
    assert(std::stoi(byName("Mango Only").value())>2500);
    byName("Reset Mango Access").fn();assert(!flags("jason") && flags("lucia")==4);
    ui::pop();testCloset(-1);
    assert(util::writeFile(path,"# offline fixture\n"));
    // Hair, nail colour and tattoos must not issue even one inventory request
    // or overwrite an already-applied nail colour. Check both protagonists.
    constexpr int nail=0x11CF6789, otherNail=0x6C4B9D76;
    for(int male:{1,0}){
        testShop(0,0);testCloset(male);
        if(!male)testShop(7,nail);
        open();
        for(int scope:{4,3}){
            *byName("Scope").i=scope;ui::refresh();
            assert(byName("Unlock In").type==ui::Type::Info && byName("Unlock In").value()=="Mango Only");
            byName("Unlock Selection").fn();
            assert(!jobs::busy() && !testShop(4,0) && !testCloset(-2));
            assert(testShop(2,0)==1-male && !testShop(6,otherNail));
            if(!male)assert(testShop(6,nail)==2);
        }
        assert(flags(male?"jason":"lucia")==12);
        byName("Reset Mango Access").fn();
        if(!male)assert(testShop(6,nail)==2);
        ui::pop();
    }
    puts("PASS salon-only scopes never purchase, equip or overwrite a nail colour");
    // Exercise the real Unlock All worker, not just the queue. The simulated
    // transaction only writes a record under the exact container it receives.
    auto tickWorker=[](){
        wardrobe::tick(t);
        assert(jobs::queued()==1);
        jobs::runNext();
        assert(!jobs::busy());
    };
    auto openLocker=[](){
        auto link=byName("Weapon Locker");
        assert(link.target>=0);
        if(link.fn)link.fn();
        ui::push(link.target);
    };
    auto rowExists=[](const char* k){
        const auto& rows=ui::get(ui::currentMenu()).items;
        return std::any_of(rows.begin(),rows.end(),[&](const ui::Item& row){return row.key==k;});
    };
    struct Scenario {int behavior,added,calls;};
    for(auto scenario:{Scenario{1,5,6},Scenario{2,0,1},Scenario{3,0,1},
                       Scenario{4,6,7},Scenario{5,6,6},Scenario{6,0,1}}){
        const auto [behavior,added,calls]=scenario;
        testShop(0,0);testShop(1,behavior);testCloset(1);
        open();assert(byName("Weapon Locker").value()=="1 / 7");
        openLocker();
        assert(byName("Store All Weapons").value()=="6 missing");
        byName("Store All Weapons").fn();
        tickWorker();
        assert(testShop(3,0)==added && !testShop(2,0) && !testCloset(-2));
        assert(testShop(4,0)==calls && !rowExists("Requests"));
        assert(byName("Weapons owned").value()==std::to_string(1+added)+" / 7");
        if(added<6){
            if(behavior==1 || behavior==2)assert(byName("Not confirmed").value()=="1");
            testShop(1,0);byName("Store All Weapons").fn();tickWorker();
            assert(testShop(4,0)==calls+6-added);
        }
        assert(!rowExists("Store All Weapons") && byName("Weapons owned").value()=="7 / 7");
        assert(testShop(3,0)==6 && testShop(2,0)==0);
        ui::pop();ui::pop();
    }
    puts("PASS locker single requests, ignored commit stops, unsupported service, partial refusal, busy, delayed, fault, resume");
    testShop(0,0);testShop(5,1);testCloset(0);open();
    assert(byName("Weapon Locker").value()=="Unavailable");
    openLocker();
    assert(rowExists("Locker unavailable") && !rowExists("Store All Weapons"));
    ui::pop();
    byName("Unlock All").fn();tickWorker();
    assert(testShop(2,0)==16 && !testShop(3,0));
    byName("Stop").fn();tickWorker();ui::pop();
    testShop(0,0);testCloset(1);open();
    *byName("Scope").i=5;ui::refresh();
    assert(byName("Unlock Selection").value()=="6 missing");
    byName("Unlock Selection").fn();tickWorker();
    assert(testShop(3,0)==6 && testShop(2,0)==0 && !flags("jason"));
    ui::pop();
    testShop(0,0);open();
    *byName("Scope").i=6;ui::refresh();
    byName("Unlock Selection").fn();tickWorker();
    assert(testShop(3,0)==0 && testShop(2,0)==16 && flags("jason")==15);
    byName("Stop").fn();tickWorker();ui::pop();
    puts("PASS independent weapons and cosmetics selections, missing locker leaves wardrobe available");
    testShop(0,0);testCloset(1);open();byName("Unlock All").fn();
    testCloset(0);tickWorker();
    assert(!testShop(4,0) && !testCloset(-2));ui::pop();
    testCloset(1);testShop(1,7);open();byName("Unlock All").fn();tickWorker();
    assert(testShop(4,0)==1 && !rowExists("Requests"));
    assert(!testShop(3,0) && !testShop(2,0)); // Lucia received nothing after the switch.
    testCloset(1);assert(testShop(3,0)==1 && !testShop(2,0));
    ui::pop();testShop(0,0);open();
    auto unlock=byName("Unlock All").fn;
    unlock();unlock();
    assert(!testShop(4,0));
    tickWorker();unlock();tickWorker();
    assert(testShop(3,0)==6 && testShop(2,0)==16);
    assert(byName("Confirmed").value()=="22");
    byName("Stop").fn();tickWorker();
    assert(testShop(4,0)==22 && byName("Last run").value()=="+16 pieces / +6 weapons");
    ui::pop();
    puts("PASS missing locker, stale protagonist, switch during request, duplicate activation, cancellation between wardrobe batches");
    for(int male:{1,0}){
        testCloset(male);
        if(!male)testShop(7,nail);
        open();
        const auto before=testShop(2,0)+testShop(3,0);
        const auto initialCalls=testShop(4,0);
        const auto requested=std::stoi(byName("Unlock All").value());
        assert(requested>2200);
        const auto original=testStore(6,0);
        testShop(1,5);
        byName("Unlock All").fn();
        unsigned guard=0;
        while(rowExists("Requests")){
            tickWorker();
            assert(++guard<600);
        }
        assert(testShop(2,0)+testShop(3,0)==before+requested);
        assert(testShop(4,0)==initialCalls+requested);
        assert(testShop(3,0)==6 && byName("Weapon Locker").value()=="7 / 7");
        assert(!rowExists("Unlock All") && !rowExists("Not confirmed"));
        assert(testStore(6,0)==original && !testCloset(-2));
        assert(rowExists("Already available") && flags(male?"jason":"lucia")==15);
        assert(!rowExists("Outfit Studio"));
        assert(byName("Tattoos").value().find("0 / ")==0);
        assert(byName("Hair & Beauty").value().find(male?"0 / ":"1 / ")==0);
        assert(!testShop(6,int(male?0xB54C9127u:0xFBE074E4u))); // Hair
        assert(!testShop(6,int(male?0xC6AAC15Fu:0x2B393269u))); // Earrings under Accessories
        if(!male)assert(testShop(6,nail)==2 && !testShop(6,otherNail));
        ui::pop();
        assert(rowExists("Wearing Now") && rowExists("Clothing") && rowExists("Accessories"));
        auto tattoo=byName("Tattoos");tattoo.fn();ui::push(tattoo.target);
        int localInk=0;
        for(auto& row:ui::get(ui::currentMenu()).items)if(row.value){
            assert(row.value()!="Owned");
            if(row.value()=="Mango")++localInk;
        }
        printf("PASS %s Unlock All %d pieces, %d weapons, %d local tattoos, %u batches\n",
               male?"Jason":"Lucia",testShop(2,0),testShop(3,0),localInk,guard);
        assert(localInk>=380);
        ui::pop();
        open();assert(!rowExists("Unlock All"));ui::pop();
    }
    testShop(0,0);testCloset(-1);
    assert(util::writeFile(path,"# offline fixture\n"));
    puts("PASS Unlock All UI, missing wardrobe, character isolation, tattoo access, persistence and stop without equipping");
}
static void checkModAll(int weaponsPage){
    const auto ini=util::dataDir()+L"weapon_presets.ini";
    auto library=[](bool duplicate){
        return std::string("alias.00000001=Suppressor\nalias.00000002=Optic\nalias.00000004=Laser\n"
                           "alias.00000008=Suppressor\npreset.1=63701876|0|Invalid|ABCD1234\n"
                           "preset.2=63701876|1|Silent|00000001,00000002\n")+
               (duplicate?"alias.00000010=Suppressor\n":"alias.00000010=Reflex\n");
    };
    assert(util::writeFile(ini,library(false)));
    auto advance=[](int n=40){for(int i=0;i<n;++i){t+=.1;weapons::tick(t);}};
    auto fitted=[](unsigned i){return testStore(4,i);};
    auto open=[&]{
        ui::push(weaponsPage);
        auto link=byName("Mod All Weapons");assert(link.fn);link.fn();ui::push(link.target);
    };
    auto back=[]{ui::pop();ui::pop();};
    testStore(3,15);
    open();
    assert(byName("Copy From").opts[1]=="Fav / Silent");
    assert(byName("Apply Mods").value()=="3 ready");
    assert(byName("Duke 1922").value()=="2 / 2 fit");
    assert(byName("Fairview Kalinga .50").value()=="2 / 2 fit");
    assert(byName("Girardi ES9").value()=="1 / 2 fit");
    assert(byName("Girardi ES9").studioParts[1].second=="No match");
    tap(VK_RIGHT);tap(VK_RIGHT);
    assert(byName("Setup unavailable").type==ui::Type::Info);
    tap(VK_LEFT);tap(VK_DOWN);tap(VK_RIGHT);
    assert(byName("Apply Mods").value()=="2 ready");
    assert(byName("Girardi ES9").value()=="Partial only");
    tap(VK_LEFT);tap(VK_DOWN);tap(VK_DOWN);
    capture(L"ModAll");assert(testInBounds());
    tap(VK_DOWN);tap(VK_DOWN);tap(VK_DOWN);
    capture(L"ModAllMatch");assert(testInBounds());
    tap(VK_RETURN);assert(byName("Girardi ES9").value()=="Excluded");
    assert(byName("Apply Mods").value()=="2 ready");
    tap(VK_RETURN);assert(byName("Apply Mods").value()=="3 ready");
    tap(VK_UP);tap(VK_UP);tap(VK_UP);
    assert(!testStore(7,0) && !testStore(11,0));
    tap(VK_RETURN);advance();
    assert(fitted(0)==3 && fitted(1)==26 && fitted(2)==1 && !fitted(3));
    assert(testStore(6,0)==0x63701876 && testStore(7,0)==3);
    auto writes=testStore(11,0);advance();assert(testStore(11,0)==writes);
    assert(byName("Undo Last Batch").value()=="2 saved");
    testStore(5,2);testStore(9,0);
    byName("Undo Last Batch").fn();advance();
    assert(fitted(1)==16 && !fitted(2) && testStore(6,0)==0x362C337E);
    assert(byName("Girardi ES9").value()=="Unchanged");
    back();
    puts("PASS Mod All review, keyboard, exact vs partial, exclusions, alias matching, initial draw and guarded undo");

    // Workbench path. Applying a strict match removes extra parts only on
    // complete targets. A newly carried gun must be drawn before Auto-Fit.
    testStore(3,15);
    ui::push(mangoTarget(weaponsPage,"Modify"));
    byName("Equipped Weapon").fn();
    auto copy=byName("Copy to All");copy.fn();ui::push(copy.target);
    assert(byName("Copy From").opts.front()=="Workbench");
    tap(VK_DOWN);tap(VK_RIGHT);byName("Apply Mods").fn();advance();
    assert(fitted(1)==10 && !fitted(2));
    byName("Undo Last Batch").fn();advance();
    assert(fitted(1)==16);
    ui::pop();ui::pop();ui::pop();
    testStore(3,3);open();
    tap(VK_DOWN);tap(VK_DOWN);tap(VK_RIGHT);
    assert(*byName("Apply To").i==1);
    capture(L"ModAllFuture");assert(testInBounds());
    byName("Apply Mods").fn();advance();
    assert(byName("Stop Auto-Fit").fn && fitted(1)==26);
    testStore(8,15);testStore(5,2);advance(10);
    assert(fitted(2)==1);
    testStore(9,0);advance();assert(fitted(2)==0);
    byName("Stop Auto-Fit").fn();testStore(5,0);advance();testStore(5,2);advance();
    assert(!fitted(2));
    back();
    puts("PASS Mod All workbench, strict replacement, auto-fit on draw only, stop and no continuous writes");

    testStore(3,15);open();
    for(int row=0;row<5;++row)tap(VK_DOWN);
    tap(VK_RIGHT);
    assert(ui::get(ui::currentMenu()).title=="Match Parts");
    tap(VK_DOWN);tap(VK_LEFT); // Replace Optic with the last supported part.
    assert(*byName("Optic").i==4);
    assert(byName("Optic").studioParts[1].second=="Custom");
    capture(L"ModAllParts");assert(testInBounds());
    tap(VK_RETURN);
    assert(byName("Fairview Kalinga .50").studioParts[1].second=="Custom");
    assert(!testStore(11,0));
    byName("Apply Mods").fn();advance();
    assert(fitted(1)==24 && fitted(2)==1);
    byName("Fairview Kalinga .50").onRight();
    byName("Reset Matches").fn();
    assert(*byName("Optic").i==0);
    tap(VK_RIGHT);tap(VK_BACK);
    assert(byName("Fairview Kalinga .50").value()=="1 / 2 fit");
    byName("Apply Mods").fn();advance();
    assert(fitted(1)==26);
    back();
    puts("PASS Mod All manual equivalents, preview without writes, reset and skip");

    assert(util::writeFile(ini,library(true)));
    testStore(3,15);open();
    assert(byName("Fairview Kalinga .50").value()=="1 / 2 fit");
    byName("Apply Mods").fn();advance(4);
    byName("Cancel").fn();advance();
    assert(testStore(6,0)==0x63701876 && !testStore(11,0));
    byName("Apply Mods").fn();advance();
    assert(fitted(1)==18); // ambiguous local aliases must never be guessed
    back();
    testStore(3,15);open();
    testStore(8,11);testStore(12,1);
    byName("Apply Mods").fn();advance();
    assert(!testStore(11,0) && byName("Fairview Kalinga .50").value()=="Skipped");
    back();
    testStore(3,15);open();
    byName("Apply Mods").fn();advance(4);
    testStore(10,13);advance();
    assert(!testStore(11,0));
    back();
    // A native can partially apply an invalid combination before rejecting it.
    assert(util::writeFile(ini,"preset.1=63701876|0|Rejected|00000002,00000004\n"));
    testStore(3,15);testStore(9,1);open();tap(VK_RIGHT);
    tap(VK_DOWN);tap(VK_RIGHT);
    assert(byName("Apply Mods").value()=="1 ready");
    byName("Apply Mods").fn();advance();
    assert(fitted(0)==1 && fitted(1)==16 && !fitted(2) && testStore(11,0)>0);
    assert(byName("Duke 1922").value()=="Refused");
    back();
    assert(util::writeFile(ini,"# no presets\n"));
    testStore(3,15);testStore(9,0);open();
    assert(byName("No parts selected").type==ui::Type::Info);
    assert(byName("Choose a Weapon").type==ui::Type::Link && !testStore(11,0));
    back();
    puts("PASS Mod All post-write rejection, rollback, empty setup and store shortcut");
    // The catalog exposes the barrel but omits the already fitted scope.
    // Neither Add Only nor its undo may remove or re-add the scope.
    assert(util::writeFile(ini,"preset.1=298D4E30|0|Duke barrel|276D19EB\n"));
    testStore(3,16);testStore(15,1);testStore(5,4);testStore(23,100);testStore(25,1);
    testStore(28,0xC46E2FAE);
    open();assert(*byName("Copy From").i==0 && byName("Copy From").opts.front()=="Equipped");
    tap(VK_RIGHT);byName("Apply Mods").fn();advance();
    assert(testStore(16,0xC46E2FAE) && testStore(16,0x276D19EB) && testStore(11,0)==1);
    byName("Undo Last Batch").fn();advance();
    assert(testStore(16,0xC46E2FAE) && !testStore(16,0x276D19EB) && testStore(11,0)==2);
    back();testStore(3,0);
    puts("PASS Mod All Add Only and Undo preserve inventory-only attachments");
    testStore(8,0);testStore(1,0);
    assert(util::writeFile(ini,"# offline fixture\n"));
    puts("PASS Mod All cancellation, ambiguous names, disappeared target, timeout and character change");
}
// The offline executable links this grant in place of the real inventory
// request. All carry, draw, native attachment and UI paths stay intact.
namespace vspawn {
bool giveItemRaw(const Ped& p,uint32_t weapon,uint64_t count,uint64_t reason,uint64_t,std::string*){
    assert(p==game::me() && uint32_t(count)==1 && reason==(0xE4DF46D5ull<<32));
    return testStore(21,weapon)!=0;
}
}
// Only the held rifle's base accepts the replacement optic. The inventory
// must still equip the newly owned child before it appears as fitted.
namespace wallet {
static constexpr uint32_t opticItem=0xC46E2FAEu,opticSlot=0xA801CF6Du;
static constexpr uint64_t baseGuid[]={335,0xabcdef0123456789ull};
static uint32_t expectedSlot(unsigned mode,uint32_t item){
    if(mode>=19 && mode<=21){
        if(item==0xD666D93Du)return 0xB610AD61u;
        if(item==0x7B031D14u)return 0xD7E3F96Bu;
        return 0;
    }
    if(mode==17 || mode==18){
        if(item==0x085E77E2u)return 0x11DF8310u;
        if(item==0x14F20FACu)return 0x2B99CEE9u;
        if(item==0xD389CB9Du)return 0x611CBAF9u;
        return 0;
    }
    if(mode==15)return item==0x725DF018u?0xB610AD61u:0;
    return item==opticItem?opticSlot:0;
}
int slotOwners(const Ped& who,uint32_t item,uint32_t slot,SlotOwner* out,int max){
    const auto mode=testStore(34,0);
    if(!mode)return -1;
    assert(who==game::me() && out && max>0);
    const auto target=expectedSlot(mode,item);
    if(!target || (slot && slot!=target))return 0;
    out[0]={{baseGuid[0],baseGuid[1]},target,mode==9?0:1};
    return 1;
}
int addItemTo(const Ped& who,uint32_t item,const uint64_t parent[2],uint32_t slot,int* offered){
    if(offered)*offered=0;
    const auto mode=testStore(34,0);
    if(!mode)return -3;
    assert(who==game::me() && parent && parent[0]==baseGuid[0] && parent[1]==baseGuid[1]);
    assert(slot && slot==expectedSlot(mode,item));
    // Simulate a busy transaction between the first and second part.
    static bool busy=false;
    if(mode==18 && testStore(32,0)==1 && !busy){busy=true;return 1;}
    busy=false;
    if(offered)*offered=1;
    if(testStore(30,item))return 0;
    return mode==9?6:5;
}
int addItemAt(const Ped& who,uint32_t item,const uint64_t parent[2],uint32_t slot,int quantity){
    if(!testStore(34,0))return -3;
    assert(who==game::me() && parent && parent[0]==baseGuid[0] && parent[1]==baseGuid[1]);
    assert(item==opticItem && slot==opticSlot && quantity==1);
    return testStore(35,item)?0:1;
}
}
static void checkStore(int garage,int weapons) {
    for(auto key:{"Full Upgrade","Full Perf Upgrade"}){
        std::string page="vehicle_shop_advanced",row=key,title="Advanced";
        keybinds::migrateShortcut(page,row,&title);
        assert(page==ui::pageName(garage) && row=="Full Perf Upgrade" && title=="Vehicles");
    }
    {
        std::string page="weapons",row="Modify in Store";
        keybinds::migrateShortcut(page,row);
        assert(page==ui::pageName(weapons) && row=="Modify");
        assert(ui::get(mangoTarget(weapons,row.c_str())).title=="Modify");
    }
    auto drain=[](){
        const int menu=ui::currentMenu();
        const bool manual=ui::get(menu).image=="weapon_workbench";
        assert(ui::isOpen()==!manual && jobs::queued()==1);
        jobs::runNext();
        assert(!jobs::busy() && ui::isOpen()==!manual);
        if(manual){
            tap(ui::hotkey(ui::Hotkey::Menu));
            assert(ui::isOpen() && ui::currentMenu()==menu);
        }
    };
    auto clickApply=[](){
        testPoint(1635,62,0,2);step();testPoint(1635,62,0,0);step();
    };
    assert(ui::settings.previews && ui::settings.orbit);
    const auto ini=util::dataDir()+L"weapon_presets.ini";
    const auto fav=util::dataDir()+L"vehicle_favorites.ini";
    assert(util::writeFile(fav,"# offline fixture\n"));
    assert(util::writeFile(ini,"alias.00000001=Suppressor\nalias.00000002=Optic\nalias.00000004=Laser\n"
         "preset.7=63701876|0|Test refusal|00000002,00000004\npreset.8=63701876|0|Incompatible|ABCD1234\n"
         "preset.9=63701876|1|Duplicate|00000001,00000001\n"));
    testStore(1,0x63701876);
    ui::push(mangoTarget(weapons,"Modify"));
    byName("Equipped Weapon").fn();
    byName("Suppressor").fn();
    byName("Optic").fn();
    assert(byName("Apply").studioFlags==3 && !testStore(0,0));
    capture(L"Workbench");
    assert(byName("Suppressor").onRight);
    byName("Suppressor").onRight();assert(ui::textInputActive());
    tap(VK_RETURN);assert(!ui::textInputActive());
    testPoint(900,510,0,2);step();testPoint(1635,62,0,0);step();
    testPoint(1635,62,0,2);step();testPoint(900,510,0,0);step();
    assert(!jobs::busy() && !testStore(0,0)); // neither drag can equip a gun
    clickApply();assert(!ui::isOpen());clickApply();drain();
    assert(testStore(0,0)==3 && !testStore(22,0));
    testStore(9,0);
    tap(VK_UP);tap(VK_UP); // wrap to Tools, then Apply
    assert(ui::focused()->applyPending);tap(VK_RETURN);assert(!ui::isOpen());drain();
    assert(testStore(0,0)==3);
    puts("PASS mouse and keyboard Apply close Mango, finish fitting and reopen on menu key");
    testStore(9,0);
    padTest::hit(padTest::y);
    assert(!ui::isOpen() && jobs::queued()==1);
    padTest::detach();drain();
    assert(testStore(0,0)==3);
    puts("PASS controller Apply closes once and keeps equipped parts");
    auto inspect=byName("Live Inspect");assert(inspect.b && !*inspect.b);
    *inspect.b=true;inspect.fn();assert(*inspect.b);
    byName("Optic").fn();assert(testStore(0,0)==1);
    byName("Laser").fn();assert(testStore(0,0)==1 && byName("Laser").value()=="Off");
    byName("Optic").fn();assert(testStore(0,0)==3);
    *inspect.b=false;inspect.fn();
    byName("Add to Favorites").fn();assert(ui::textInputActive());
    tap(VK_RETURN);assert(!ui::textInputActive());
    byName("Clear Selection").fn();byName("Apply").fn();drain();
    assert(testStore(0,0)==0);
    ui::pop();ui::pop();
    ui::push(mangoTarget(weapons,"Favorite Presets"));
    assert(ui::get(ui::currentMenu()).items.size()==1);
    auto star=ui::get(ui::currentMenu()).items.front();
    assert(star.onRight && star.fn);star.fn();drain();assert(testStore(0,0)==3);
    star.onRight();byName("Optic").fn();byName("Update Preset").fn();
    byName("Remove from Favorites").fn();ui::pop();
    assert(ui::get(ui::currentMenu()).items.front().key=="No presets yet");
    ui::pop();ui::push(mangoTarget(weapons,"Accessory Presets"));
    byName(star.key).fn();drain();assert(testStore(0,0)==1);
    byName("Test refusal").fn();drain();assert(testStore(0,0)==1);
    byName("Incompatible").fn();assert(!jobs::busy() && testStore(0,0)==1);
    byName(star.key).onRight();byName("Delete Preset").fn();
    assert(ui::get(ui::currentMenu()).items.size()==2);ui::pop();
    testStore(1,0x63701876);testStore(15,1);
    ui::push(mangoTarget(weapons,"Modify"));byName("Equipped Weapon").fn();
    auto barrel=ui::get(ui::currentMenu()).items.front();
    assert(barrel.partChoice==0x5BEE4058 && barrel.browse);
    barrel.browse(1);assert(byName("Barrel 02").kit=="02ABC062");
    byName("Barrel 02").fn();byName("Suppressor 06").fn();
    auto dot=byName("Red dot 01");dot.fn();dot.browse(1);
    assert(byName("Holo 04").kit=="02ABC0627DDBD62F5C42CB37");
    assert(byName("Apply").kit=="02ABC0627DDBD62F9113FF9A");
    for(int k=0;k<12 && ui::focused()->partChoice!=0x669A40E5;++k)tap(VK_DOWN);
    assert(ui::focused()->partChoice==0x669A40E5 && !testStore(0,0));
    capture(L"Workbench3D");
    assert(testWorkshop(0)==1 && testWorkshop(2)==100);
    if(_wgetenv(L"MANGO_EXPECT_PREVIEWS") || _wgetenv(L"VODKA_GAME_DIR"))assert(testWorkshop(1)==0x1301CC6F);
    tap(VK_SPACE);assert(ui::focused()->key=="Apply");
    capture(L"WorkbenchTools");
    tap(VK_SPACE);assert(ui::focused()->partChoice==0x669A40E5);
    const auto initialWrites=testStore(11,0);
    tap(VK_RETURN);tap(VK_DOWN); // Optic > Holo 04
    capture(L"WorkbenchOptions");
    auto holoView=testWorkshop(4);
    assert(byName("Apply").kit=="02ABC0627DDBD62F9113FF9A");
    testPoint(180,240,0,2);step();testPoint(180,240,0,0);step();
    step();step();step();
    assert(testWorkshop(4)==holoView && testStore(11,0)==initialWrites);
    tap(VK_BACK);step();step();step();
    if(_wgetenv(L"MANGO_EXPECT_PREVIEWS") || _wgetenv(L"VODKA_GAME_DIR"))assert(testWorkshop(4)!=holoView);
    assert(byName("Apply").kit=="02ABC0627DDBD62F9113FF9A");
    tap(VK_RIGHT);tap(VK_RETURN); // quick preview and stage
    assert(byName("Apply").kit=="02ABC0627DDBD62F5C42CB37");
    assert(testStore(11,0)==initialWrites);
    auto rapid=[](DWORD key){
        for(int i=0;i<2;++i){
            ui::onKeyboard(key,1,0,FALSE,FALSE,FALSE,FALSE);
            ui::onKeyboard(key,1,0,FALSE,FALSE,TRUE,TRUE);
        }
        step();
    };
    rapid(VK_UP);assert(ui::focused()->partChoice==0x4EB1A5DF);
    tap(VK_RETURN);rapid(VK_UP);tap(VK_RETURN); // Barrel 02 -> None
    assert(byName("Apply").kit=="7DDBD62F5C42CB37");
    testPoint(900,510,WHEEL_DELTA*2,0);step();assert(testWorkshop(2)>100);
    tap(VK_NEXT);capture(L"WorkbenchZoom");assert(testWorkshop(2)==126);
    testPoint(900,510,-WHEEL_DELTA*4,0);step();step();assert(testWorkshop(2)<100);
    testPoint(900,510,0,2);step();testPoint(1110,533,0,2);step();
    const int handle=testWorkshop(4),during=testWorkshop(7);
    testPoint(1110,533,0,0);step();
    assert(testWorkshop(4)==handle && testWorkshop(7)!=during && testWorkshop(8)>0);
    tap(VK_TAB);assert(testWorkshop(2)==100 && !testWorkshop(7) && !testWorkshop(8));
    testPoint(800,410,0,3);step();testPoint(948,518,0,3);step();
    testPoint(948,518,0,0);step();step();
    assert(testWorkshop(5)>65 && testWorkshop(6)>90);
    tap(VK_TAB);
    assert(testWorkshop(5)==0 && testWorkshop(6)==0 && testWorkshop(2)==100);
    tap(VK_BACK);
    assert(ui::get(ui::currentMenu()).image=="weapon_store");
    assert(testStore(11,0)==initialWrites);
    puts("PASS workbench controls, keyboard and pointer Apply, drag cancellation, zoom and reset");
    testStore(1,0x298D4E30);
    byName("Equipped Weapon").fn();capture(L"WorkbenchRifle");
    assert(testWorkshop(0)==1 && testWorkshop(2)==100);
    if(_wgetenv(L"MANGO_EXPECT_PREVIEWS") || _wgetenv(L"VODKA_GAME_DIR"))assert(testWorkshop(1)!=0);
    padTest::workshop();
    for(int k=0;k<65;++k)step();
    capture(L"WorkbenchClean");
    if(_wgetenv(L"MANGO_EXPECT_PREVIEWS") || _wgetenv(L"VODKA_GAME_DIR"))capture(L"WorkbenchDrag");
    assert(testWorkshop(0)==1 && testWorkshop(3)>0);
    tap(VK_DOWN);assert(testWorkshop(3)>0);
    for(int i=1;i<9;++i)tap(VK_DOWN);
    assert(ui::focused()->socket && ui::focused()->socket->name=="Rear sight");
    capture(L"WorkbenchScrolled");
    tap(VK_DOWN);assert(ui::focused()->applyPending);
    tap(VK_DOWN);tap(VK_RETURN);
    assert(ui::focused()->applyPending);
    tap(VK_BACK);assert(ui::focused()->socket && ui::focused()->socket->name=="Rear sight");
    ui::pop();
    testStore(1,0x63701876);
    auto writesBefore=testStore(11,0);
    byName("Duke 556").fn();
    auto& preview=ui::get(ui::currentMenu());
    assert(preview.title.find("Check on equip")!=std::string::npos);
    assert(byName("Apply").applyPending);
    for(const auto& row:preview.items)assert(row.key!="Live Inspect");
    assert(preview.items.front().partChoice);
    auto inspectPart=preview.items.front().fn;
    inspectPart();
    assert(!byName("Reset preview").kit.empty());
    byName("Refresh from game").fn();
    assert(testStore(11,0)==writesBefore && testStore(6,0)==0x63701876);
    byName("Reset preview").fn();
    assert(byName("Reset preview").kit.empty());
    testStore(1,0x298D4E30);byName("Refresh from game").fn();
    assert(byName("Apply").kit.empty());
    assert(testStore(11,0)==writesBefore);
    puts("PASS archive-only weapon inspection and live compatibility refresh");
    ui::pop();
    constexpr uint32_t rifle=0x298D4E30, scope=0x2336101C, handguard=0xD153FD0F;
    constexpr uint32_t scopeMod=0x6C4A7835, guardMod=0x4482F9B0, barrelMod=0x276D19EB;
    // The catalog is only available after a pickup. The first draw is
    // ignored, and the first successfully edited object is then replaced.
    testStore(3,1);testStore(15,1);testStore(17,1);testStore(18,1);testStore(19,1);testStore(20,1);
    byName("Duke 556").fn();
    auto choosePart=[&](uint32_t id){
        auto& rows=ui::get(ui::currentMenu()).items;
        int pos=-1,variant=-1;
        for(int i=0;i<int(rows.size()) && rows[i].socket;++i){
            const auto& opts=rows[i].socket->options;
            for(int j=1;j<int(opts.size());++j)if(opts[j].kit.find(util::fmt("%08X",id))!=std::string::npos){
                pos=i;variant=j;break;
            }
            if(pos>=0)break;
        }
        assert(pos>=0 && variant>0);
        step();
        for(size_t i=0;ui::focused()!=&rows[pos] && i<rows.size()+2;++i)tap(VK_DOWN);
        assert(ui::focused()==&rows[pos]);
        tap(VK_RETURN);
        for(int j=0;j<variant;j++)tap(VK_DOWN);
    };
    choosePart(scope);tap(VK_RETURN);
    choosePart(handguard); // click directly on Apply from the preview
    assert(!testStore(11,0) && !testStore(22,0));
    clickApply();assert(*byName("Apply").applyPending);
    clickApply();assert(jobs::queued()==1);drain();
    assert(!*byName("Apply").applyPending);
    assert(testStore(6,0)==rifle && testStore(22,0)==1 && testStore(7,0)==2);
    assert(testStore(16,scopeMod) && testStore(16,guardMod) && !testStore(16,barrelMod));
    assert(testStore(11,0)==4 && byName("Live Inspect").b);
    testStore(5,0);testStore(5,4);
    assert(testStore(16,scopeMod) && testStore(16,guardMod));
    ui::pop();
    puts("PASS Apply from preview, first give, delayed catalog, ignored draw, pickup replacement and exact attachments");

    testStore(3,17);testStore(15,1);
    byName("Duke 556").fn();choosePart(scope);clickApply();drain();
    assert(!testStore(22,0) && testStore(6,0)==rifle && testStore(16,scopeMod));
    ui::pop();
    // A nonempty list after draw can still be incomplete. A late successful
    // write must get all three readbacks, without a second destructive edit.
    testStore(3,17);testStore(15,1);testStore(23,2);testStore(24,10);
    byName("Duke 556").fn();choosePart(scope);clickApply();drain();
    assert(testStore(16,scopeMod) && testStore(11,0)==1 && !testStore(22,0));
    ui::pop();
    puts("PASS partial catalog on draw and final-frame confirmation without rollback");
    // This pair occurs together in Duke 556 preset 0FF4DB92. It is
    // approved per inventory weapon even when the item catalog stays empty.
    constexpr uint32_t scope10=0xB305AFAD, scope10Mod=0xC46E2FAE;
    for(int mode:{3,4,0}){
        testStore(3,1);testStore(15,1);testStore(19,mode);testStore(25,1);
        if(!mode)testStore(23,100);
        if(mode==4){testStore(29,0xC0000002u);testStore(18,1);}
        byName("Duke 556").fn();
        choosePart(scope10);tap(VK_RETURN);choosePart(handguard);clickApply();drain();
        assert(testStore(6,0)==rifle && testStore(22,0)==1);
        assert(testStore(16,scope10Mod) && testStore(16,guardMod) && testStore(27,0));
        assert(testStore(11,0)==(mode==4?4:2) && byName("Live Inspect").b);
        ui::pop();
        byName("Equipped Weapon").fn();
        assert(byName("Apply").kit.find("B305AFAD")!=std::string::npos);
        assert(byName("Apply").kit.find("D153FD0F")!=std::string::npos);
        byName("Clear Selection").fn();byName("Apply").fn();drain();
        assert(!testStore(16,scope10Mod) && !testStore(16,guardMod));
        ui::pop();
    }
    puts("PASS Apply with missing, empty and partial catalog via held inventory, re-open and clear");
    for(uint32_t invalid:{0u,0xFFFFFFFFu}){
        testStore(3,17);testStore(15,1);testStore(19,3);testStore(25,1);testStore(29,invalid);
        byName("Duke 556").fn();choosePart(scope10);clickApply();drain();
        assert(!testStore(27,0) && !testStore(11,0) && !testStore(22,0));
        ui::pop();
    }
    puts("PASS both signed story inventory IDs accepted and 0/-1 rejected before touching parts");
    // Both discovery APIs are empty. Only the exact held gun's inventory
    // tree can authorize a replacement, and an owned optic may be inactive.
    for(unsigned mode:{4u,5u,6u,7u,8u,9u}){
        const bool noGuid=mode==7 || mode==8;
        const bool blocked=mode==6 || mode==8; // Stash or two possible carried copies.
        const bool success=mode==4 || mode==7 || mode==9;
        testStore(3,17);testStore(15,1);testStore(19,3);testStore(25,mode);
        testStore(29,mode==5?0xC0000002u:0xC0000003u);
        testStore(5,4);
        assert(testStore(31,scopeMod) && !testStore(31,scope10Mod));
        byName("Duke 556").fn();choosePart(scope10);
        assert(!testStore(32,0) && !testStore(33,0) && !testStore(36,0));
        clickApply();drain();
        assert(testStore(6,0)==rifle);
        if(noGuid)assert(testStore(37,0)); // Found the locker through the character's wardrobe.
        else assert(testStore(27,0));
        assert(!testStore(11,0) && !testStore(22,0)); // No object mutation or extra gun.
        assert(testStore(32,0)==(blocked?0u:1u));
        assert((testStore(33,0)>0)==!blocked);
        assert(testStore(36,0)==(mode==9?1u:0u));
        assert(bool(testStore(31,scope10Mod))==success && bool(testStore(31,scopeMod))==!success);
        if(success){
            // Repeat the same Apply after the new optic is owned and equipped.
            const auto equips=testStore(33,0);
            assert(byName("Apply").kit.find("B305AFAD")!=std::string::npos);
            byName("Apply").fn();drain();
            assert(testStore(31,scope10Mod) && !testStore(31,scopeMod));
            assert(testStore(32,0)==1 && testStore(33,0)==equips);
            assert(testStore(36,0)==(mode==9?1u:0u));
            assert(!testStore(11,0) && !testStore(22,0));
        }
        ui::pop();
    }
    puts("PASS held weapon replacement, refusal, stash, missing GUID, duplicate guns, occupied slot and repeat Apply");
    testStore(3,17);testStore(15,1);testStore(19,3);testStore(25,1);
    testStore(28,barrelMod);testStore(28,scopeMod);
    byName("Duke 556").fn();choosePart(scope10);clickApply();drain();
    assert(testStore(16,scope10Mod) && !testStore(16,scopeMod) && testStore(16,barrelMod));
    assert(!testStore(16,scope10) && testStore(11,0)==2 && !testStore(22,0));
    ui::pop();
    puts("PASS Apply replaces only the selected mount on a newly drawn weapon");
    for(int mode:{1,2,3}){
        testStore(3,17);testStore(15,1);testStore(19,3);testStore(25,mode);
        if(mode==1)testStore(26,guardMod);
        byName("Duke 556").fn();
        choosePart(scope10);tap(VK_RETURN);choosePart(handguard);clickApply();drain();
        assert(testStore(27,0) && !testStore(22,0));
        assert(!testStore(16,scope10Mod) && !testStore(16,guardMod));
        assert(testStore(11,0)==(mode==1?2:0)); // rejected add rolled back, or no write
        ui::pop();
    }
    puts("PASS refused part rollback, inventory denial and swapped GUID");
    for(int scenario:{0,1,2,3}){
        testStore(3,17);testStore(15,1);
        if(scenario==3)testStore(23,100); // archive choice never authorized in game
        if(scenario==0)testStore(12,1); // draw refused
        if(scenario==1)testStore(19,2); // malformed engine list
        byName("Duke 556").fn();choosePart(scope);clickApply();
        if(scenario==2)testStore(10,13); // different character, same handle
        drain();
        assert(!testStore(11,0) && !testStore(22,0));
        if(scenario==0 || scenario==2)assert(testStore(6,0)==0x63701876);
        ui::pop();
    }
    puts("PASS carried gun reused, blocked draw, invalid list and character change leave components untouched");
    // The AdB FRA accepts its first draw only after the pickup and ammo grant.
    // Its scope shares the Duke mesh, but the live modification ID is different.
    for(bool optic:{false,true}){
        testStore(3,1);testStore(15,1);testStore(19,optic?1:3);
        byName("AdB FRA").fn();
        if(optic)choosePart(scope10);
        else step(); // Prime pointer input before a direct click with no selection.
        clickApply();drain();
        assert(testStore(22,0)==1 && testStore(38,0)==180 && testStore(7,0)==1);
        assert(testStore(6,0)==0xD20C3144u && !testStore(39,0));
        assert(testStore(11,0)==unsigned(optic) && bool(testStore(16,0x725DF018))==optic);
        assert(!testStore(16,scope10) && !testStore(16,scope10Mod));
        ui::pop();
    }
    puts("PASS AdB FRA pickup, ammo before draw and zero or one weapon-specific optic");
    // The pistol stays in hand until the exact carried rifle's GUID is used.
    testStore(3,17);testStore(15,1);testStore(25,10);testStore(12,1);
    byName("Duke 556").fn();choosePart(scope);clickApply();drain();
    assert(testStore(37,0) && testStore(39,0)==1 && testStore(6,0)==rifle);
    assert(testStore(16,scopeMod) && !testStore(22,0) && !testStore(32,0));
    ui::pop();
    // A sole carried rifle need not be marked worn. Reject stored copies and
    // ambiguous pairs whether both are marked worn (12) or neither is (16).
    for(unsigned mode:{11u,12u,13u,14u,16u}){
        const bool unique=mode==11 || mode==14;
        testStore(3,17);testStore(15,1);testStore(19,3);testStore(25,mode);testStore(12,1);
        byName("Duke 556").fn();choosePart(scope10);clickApply();drain();
        assert(testStore(37,0) && testStore(39,0)==unsigned(unique));
        assert(testStore(6,0)==0x63701876 && !testStore(11,0) && !testStore(22,0));
        assert(testStore(32,0)==unsigned(unique) && bool(testStore(33,0))==unique);
        assert(bool(testStore(31,scope10Mod))==unique && bool(testStore(31,scopeMod))!=unique);
        ui::pop();
    }
    puts("PASS draw by carried GUID, sole worn or unworn fit, duplicate and stash guards");
    testStore(3,1);testStore(15,1);testStore(19,3);testStore(25,15);testStore(12,1);
    byName("AdB FRA").fn();step();clickApply();drain();
    assert(testStore(22,0)==1 && testStore(39,0)==1 && !testStore(32,0) && !testStore(33,0));
    choosePart(scope10);clickApply();drain();
    assert(testStore(31,0x725DF018) && testStore(32,0)==1 && testStore(33,0)==1);
    byName("Apply").fn();drain();
    assert(testStore(31,0x725DF018) && testStore(32,0)==1 && testStore(33,0)==1);
    assert(testStore(22,0)==1 && !testStore(11,0) && testStore(6,0)==0x63701876);
    ui::pop();
    puts("PASS AdB FRA blocked twice, wheel optic confirmed, no duplicate on repeat Apply");
    // With no object, only the inventory can confirm the three parts.
    // 17 refuses every draw. 18 accepts only after the third part fits.
    for(unsigned mode:{17u,18u}){
        testStore(3,0);testStore(1,0x5595784Fu);testStore(15,1);testStore(19,3);
        testStore(25,mode);testStore(29,mode==17?0xC0000004u:0xC0000003u);testStore(12,1);
        byName("AdB PD-90").fn();
        for(auto& row:ui::get(ui::currentMenu()).items)if(row.socket)
            for(auto& opt:row.socket->options)for(auto mesh:{"83720ABF","EFC44760","4AAF458C"})
                assert(opt.kit.find(mesh)==std::string::npos);
        choosePart(0x7DDBD62Fu);tap(VK_RETURN);
        choosePart(0x76BD355Au);tap(VK_RETURN);
        choosePart(0x06A7AEA2u);clickApply();drain();
        assert(testStore(37,0) && testStore(7,0) && testStore(39,0)==2);
        for(int pass=0;pass<2;++pass){
            if(pass){byName("Apply").fn();drain();}
            assert(testStore(6,0)==(mode==17?0x5595784Fu:0x78F78BADu));
            assert(!testStore(11,0) && testStore(22,0)==1);
            assert(testStore(32,0)==3 && testStore(33,0)==3);
            for(auto id:{0x085E77E2u,0x14F20FACu,0xD389CB9Du})assert(testStore(31,id));
        }
        ui::pop();
    }
    puts("PASS PD-90 post-fit draw, busy transaction and no mesh-only attachments");
    puts("PASS AdB PD-90 unarmed, fallback persistent handle, three fitted parts and repeat Apply");
    ui::pop();
    // A fitted factory optic is not the list of compatible upgrades.
    // Inventory slots may still authorize its replacement. A second,
    // unsupported part must stop the entire request before the first add.
    testStore(3,17);testStore(15,1);testStore(19,3);testStore(25,4);
    testStore(5,4);testStore(28,scopeMod);
    assert(util::writeFile(ini,"preset.1=298D4E30|0|New optic|C46E2FAE\n"
                               "preset.2=298D4E30|0|Mixed slots|C46E2FAE,4482F9B0\n"));
    ui::push(mangoTarget(weapons,"Accessory Presets"));
    byName("Mixed slots").fn();drain();
    assert(testStore(31,scopeMod) && !testStore(32,0) && !testStore(33,0));
    byName("New optic").fn();drain();
    assert(testStore(31,scope10Mod) && testStore(32,0)==1 && testStore(33,0)==1);
    assert(!testStore(11,0) && !testStore(22,0));
    ui::pop();
    puts("PASS fitted-only inventory discovery and preflight before any part grant");
    testStore(3,1);testStore(15,1);testStore(19,3);testStore(25,1);
    // Migrate only unambiguous old preview IDs. A pistol barrel cannot
    // authorize a rifle grant, even when the item catalog isn't available.
    assert(util::writeFile(ini,"preset.1=298D4E30|0|Old Duke|B305AFAD,D153FD0F\n"
                               "preset.2=298D4E30|0|Wrong family|B4E5A4D7\n"));
    ui::push(mangoTarget(weapons,"Accessory Presets"));
    byName("Wrong family").fn();
    assert(!jobs::busy() && !testStore(22,0) && !testStore(11,0));
    byName("Old Duke").fn();drain();
    assert(testStore(22,0)==1 && testStore(16,scope10Mod) && testStore(16,guardMod));
    assert(!testStore(16,scope10) && !testStore(16,handguard));
    byName("Old Duke").onRight();byName("Update Preset").fn();
    util::Ini migrated;assert(migrated.load(ini));
    assert(migrated.get("preset.1")=="298D4E30|0|Old Duke|C46E2FAE,4482F9B0");
    ui::pop();ui::pop();
    testStore(3,0);
    puts("PASS old mesh preset to inventory mod IDs, save and reject a foreign part before giving");
    puts("PASS minimal workshop, tools shortcut, bounded labels, zoom and orbit");
    testStore(1,0);
    puts("PASS accessory readback, presets, favorite, renameable parts, deletion, rejection and rollback");
    auto key=util::modelKey("emerus");
    testStore(2,key);testCar(2);
    ui::push(mangoTarget(garage,"Favorite Vehicles"));
    byName("Favorite Current Vehicle").fn();
    auto builds=[]{
        const auto& rows=ui::get(ui::currentMenu()).items;
        return std::count_if(rows.begin(),rows.end(),[](auto& row){
            return row.mangoImage=="cars/emerus" && row.fn && row.onRight;
        });
    };
    assert(builds()==1);
    auto persisted=[&]{
        util::Ini file;assert(file.load(fav));return file.get("favorite.1");
    };
    assert(persisted().find("FDB508CB:100")!=std::string::npos);
    ui::pop();
    vmods::simReset(true,1);vshop::forgetCar();
    for(auto slot:{0x1324C9DAu,0x3A25339Au,0xEFF9F698u,0x975AC445u,0x70CC453Cu,0xFDB508CBu,
                   0x6C5A65DFu,0x659DA09Bu,0x8D48FD33u,0x1E614435u,0x75139CD6u,0x216993EAu,
                   0x290F4879u,0x5F2AC772u,0x75939B79u,0x160C0F75u})vmods::simSlot(slot,{0x200,0x300});
    vmods::simSlot(0xE6DE018F,{}); // no suspension parts on this car
    ui::push(mangoTarget(garage,"Modify"));
    capture(L"VehicleShop");
    {
        const auto first=ui::focused()->key;
        assert(ui::focused()->carGroup);
        tap(VK_RIGHT);assert(ui::focused()->carGroup && ui::focused()->key!=first);
        tap(VK_LEFT);assert(ui::focused()->key==first);
        const int picker=ui::create("Vehicle navigation","vehicle_shop");
        int selected=0,secondary=0;
        ui::get(picker).rebuild=[&](ui::Menu& page){
            for(auto name:{"emerus","buffalo","lazer"}){
                page.action(name,"",[&]{++selected;}).right([&]{++secondary;},"Versions");
                page.items.back().mangoImage=std::string("cars/")+name;
                page.info("Heading","");
            }
        };
        ui::push(picker);
        tap(VK_LEFT);assert(ui::focused()->key=="lazer");
        rapid(VK_RIGHT);assert(ui::focused()->key=="buffalo");
        assert(!selected && !secondary);
        tap(VK_SPACE);assert(!selected && secondary==1);
        tap(VK_RETURN);assert(selected==1 && secondary==1);
        padTest::hit(padTest::right);assert(ui::focused()->key=="lazer");
        padTest::hit(padTest::x);assert(selected==1 && secondary==2);
        padTest::hit(padTest::a);assert(selected==2 && secondary==2);
        padTest::detach();
        puts("PASS controller car browsing, versions and selection");
        ui::pop();ui::get(picker).items.clear();ui::get(picker).rebuild={};
        puts("PASS horizontal vehicle wrap, quick arrows and separate secondary action");
    }
    auto hasRow=[](const char* key){
        auto& menu=ui::get(ui::currentMenu());
        return std::any_of(menu.items.begin(),menu.items.end(),[key](auto& i){return i.key==key;});
    };
    assert(!hasRow("Random Look") && !hasRow("Show Every Slot") && !hasRow("Police & Emergency"));
    auto enterCategory=[](const char* name){
        auto row=byName(name);
        if(row.fn)row.fn();
        ui::push(row.target);
    };
    for(auto name:{"Body","Wheels & Tires","Lights","Windows & Interior","Plates"})assert(hasRow(name));
    enterCategory("Performance");
    assert(hasRow("Engine") && hasRow("Brakes") && !hasRow("Valves") && !hasRow("Suspension"));
    enterCategory("Engine");
    assert(!hasRow("Remove") && !hasRow("Every Part in the Game"));
    assert(ui::get(ui::currentMenu()).items.size()==2);
    ui::pop();ui::pop();
    enterCategory("Paint & Wraps");
    assert(hasRow("Primary Paint") && !hasRow("Dealer Price Sticker"));
    {
        auto slot=ui::focused()->focusSlot;assert(slot);
        auto page=ui::currentMenu();
        tap(VK_RIGHT);
        assert(ui::currentMenu()!=page && ui::focused()->partSlot==slot && ui::focused()->candidate);
        auto part=ui::focused()->partChoice;
        tap(VK_LEFT);assert(ui::focused()->partSlot==slot && ui::focused()->partChoice!=part);
        tap(VK_RIGHT);assert(ui::focused()->partChoice==part);
        tap(VK_BACK);assert(ui::currentMenu()==page && ui::focused()->focusSlot==slot);
        assert(persisted().find("FDB508CB:100")!=std::string::npos);
        puts("PASS slot arrows open, step, back without saving");
    }
    ui::pop();
    ui::push(byName("Advanced").target);
    capture(L"VehicleShopAdvanced");
    enterCategory("Performance");
    assert(hasRow("Valves") && hasRow("Suspension"));
    enterCategory("Engine");
    assert(hasRow("Remove") && hasRow("Every Part in the Game"));
    ui::pop();ui::pop();
    assert(hasRow("Random Look") && hasRow("Show Every Slot"));
    auto expand=byName("Show Every Slot");
    *expand.b=true;ui::refresh();
    assert(hasRow("Police & Emergency") && hasRow("Other Slots"));
    ui::pop();
    assert(!hasRow("Police & Emergency") && !hasRow("Other Slots"));
    enterCategory("Performance");
    assert(!hasRow("Valves") && !hasRow("Suspension"));
    ui::pop();
    *expand.b=false;
    vmods::simReset(false,0);vshop::forgetCar();ui::refresh();
    puts("PASS advanced-only slots and options isolated from Modify");
    assert(ui::get(ui::currentMenu()).items.front().studioPaint==0xE6491A);
    ui::Item view;
    vshop::studio(view,key,{{0x8CB81681,1},{0x75139CD6,1},{0x975AC445,1}});
    assert(view.studioFlags==7 && view.studioDemo && view.mangoImage=="cars/emerus");
    const int bay=vshop::wheelsMenu();
    {
        constexpr uint32_t rim=0x975AC445u,factory=0x9377C44Bu,stock=0x143472DBu,kit=0x008DAB45u;
        constexpr uint32_t dinka=0xFC2E2BCAu,multi=0x1864F386u;
        const Vehicle car{100,0};
        const auto initial=persisted();
        assert(util::joaat("no_wheels")==vshop::kNoWheels);
        testRim(0,1);
        vmods::simReset(true,1);vshop::forgetCar();
        vmods::simSlot(0xFDB508CBu,{0x100u});
        vmods::simSlot(rim,{stock,stock,0,UINT32_MAX,rim,0x0236E661u,vshop::kNoWheels,
                            0x94B4B4BCu,0x74B1193Bu,0x1234FACEu});
        vmods::simSlot(factory,{});
        vmods::simSlot(vshop::kTireRemoval,{vshop::kNoWheels});
        for(auto item:{stock,kit,kit,0x0236E661u,vshop::kNoWheels})vmods::simCatalogItem(item,rim);
        vmods::simCatalogItem(0x1771567Au,factory);
        auto installed=[]{return testRim(1,0);};
        auto clock=std::max(util::now(),t)+1.;
        auto frame=[&](double dt){clock+=dt;vshop::tick(clock);};
        auto hover=[&]{frame(.01);frame(.15);};
        auto leaveRims=[&]{ui::pop();frame(.01);ui::pop();frame(.01);};
        auto openRims=[&]{
            enterCategory("Wheels & Tires");
            assert(hasRow("Rims") && hasRow("Factory Rims") && !hasRow("Tire Removal"));
            enterCategory("Rims");
            assert(!hasRow("Remove") && !hasRow("Every Part in the Game"));
            const auto& rows=ui::get(ui::currentMenu()).items;
            assert(rows.size()==4 && rows[0].partChoice==stock && rows[1].partChoice==kit);
            assert(rows[2].partChoice==dinka && rows[3].partChoice==multi);
            for(const auto& row:rows)assert(row.partSlot==rim && row.candidate && row.key.find('~')==std::string::npos);
        };
        openRims();
        assert(ui::focused()->partChoice==stock);
        hover();assert(!testRim(3,0));
        tap(VK_RIGHT);hover();assert(installed()==kit);
        tap(VK_RIGHT);hover();assert(installed()==dinka);
        tap(VK_LEFT);hover();assert(installed()==kit);
        leaveRims();assert(installed()==stock && persisted()==initial);
        assert(!testRim(2,0) && testStore(13,0)==0x100);
        puts("PASS rim kit and model choices, deduplication, labels, arrows and cancel");
        openRims();testRim(4,3);
        tap(VK_RIGHT);hover();assert(installed()==stock);
        leaveRims();assert(testRim(10,0) && installed()==kit);
        frame(.65);frame(.35);assert(installed()==stock && persisted()==initial);
        openRims();testRim(4,2);
        tap(VK_RIGHT);hover();frame(.02);assert(installed()==stock);
        leaveRims();frame(.55);
        openRims();tap(VK_RIGHT);hover();testRim(5,multi);
        leaveRims();frame(.55);assert(installed()==multi && persisted()==initial);
        testRim(5,stock);
        for(auto mode:{1,2}){
            testRim(4,mode);vshop::fit(car,rim,dinka,true);frame(.55);frame(.55);
            assert(installed()==stock && persisted()==initial);
        }
        auto fits=testRim(3,0);
        for(auto bad:{0u,UINT32_MAX,rim,vshop::kNoWheels,0x0236E661u,0x1234FACEu,0x74B1193Bu})
            vshop::fit(car,rim,bad,true);
        vshop::fit(car,vshop::kTireRemoval,vshop::kNoWheels,false);
        vshop::fit(car,0xFDB508CBu,vshop::kNoWheels,false);
        vshop::fit(car,0xFDB508CBu,kit,false);
        assert(vshop::wheelItem(kit) && vshop::wheelItem(vshop::kNoWheels) && !vshop::wheelItem(0x100u));
        testRim(5,rim);vshop::fit(car,rim,kit,false);
        testRim(5,stock);frame(.6);
        assert(fits==testRim(3,0) && !testRim(2,0) && persisted()==initial);
        assert(testStore(13,0)==0x100 && testRim(9,0)==stock);
        puts("PASS rim refusal, destructive refusal, late write, external edit and invalid favorites");
        ui::push(byName("Advanced").target);
        enterCategory("Wheels & Tires");
        assert(!hasRow("Tire Removal"));
        enterCategory("Factory Rims");
        assert(!hasRow("Remove") && ui::get(ui::currentMenu()).items.size()==2);
        for(auto& row:ui::get(ui::currentMenu()).items)assert(row.partSlot==factory);
        ui::pop();enterCategory("Rims");
        assert(!hasRow("Remove") && !hasRow("Every Part in the Game"));
        ui::pop();ui::pop();ui::pop();
        openRims();tap(VK_RIGHT);hover();tap(VK_RETURN);
        leaveRims();frame(.6);assert(installed()==kit);
        assert(persisted().find("975AC445:8DAB45")!=std::string::npos);
        byName("Back to Stock").fn();frame(.6);
        assert(installed()==stock && !testRim(2,0));
        testRim(5,0);
        ui::push(bay);enterCategory("Rims");
        hover();assert(!installed());
        byName("Race Rims").fn();leaveRims();frame(.6);
        assert(installed()==stock && !testRim(2,0));
        testRim(5,vshop::kNoWheels);ui::push(bay);enterCategory("Rims");hover();
        assert(installed()==vshop::kNoWheels && !hasRow("Wheel 38"));
        byName("Race Rims").fn();leaveRims();frame(.6);
        assert(installed()==stock && !testRim(2,0));
        puts("PASS rim advanced guards, confirmed favorite, stock and empty slot repair");
        vmods::simReset(true,2);vshop::forgetCar();
        vmods::simSlot(rim,{vshop::kNoWheels});
        testStore(2,util::modelKey("sanchez"));testRim(5,0x6E1DFE0Fu);
        ui::push(bay);enterCategory("Rims");
        assert(ui::get(ui::currentMenu()).items.size()==3 && hasRow("Spoke Off-Road Rims"));
        assert(!hasRow("Race Rims"));leaveRims();
        testStore(2,util::modelKey("banshee"));testRim(5,stock);
        ui::push(bay);enterCategory("Rims");
        assert(ui::get(ui::currentMenu()).items.size()==1 && ui::focused()->type==ui::Type::Info);
        fits=testRim(3,0);tap(VK_RIGHT);tap(VK_RETURN);hover();leaveRims();
        assert(installed()==stock && testRim(3,0)==fits && !testRim(2,0));
        testRim(5,0x1234FACEu);vshop::fit(car,rim,stock,false);frame(.6);
        assert(installed()==stock);
        byName("Back to Stock").fn();frame(.6);
        assert(installed()==0x1234FACEu && !testRim(2,0));
        testRim(5,stock);
        puts("PASS rim model switch, Sanchez fallback and read-only no_wheels slot");
        testStore(2,key);vmods::simReset(true,1);vshop::forgetCar();
        vmods::simSlot(0xFDB508CBu,{0x100u});vmods::simSlot(rim,{stock});vmods::simSlot(factory,{});
        ui::refresh();
    }
    auto old=ui::get(bay).rebuild;
    ui::get(bay).rebuild=[](ui::Menu& m){
        m.action("Stock","",[]{});
        m.items.back().partSlot=0xFDB508CB;
        for(auto id:{0x200,0x300,0xBAD})vshop::listedOption(m,0xFDB508CB,id);
    };
    auto openBay=[&]{
        ui::push(bay);
        assert(ui::focused() && ui::focused()->key=="Stock");
        tap(VK_RIGHT);assert(ui::focused()->partChoice==0x200);
        vshop::tick(t);t+=.2;vshop::tick(t);
        assert(testStore(14,0) && vshop::inspecting() && testStore(13,0)==0x200);
        assert(persisted().find("FDB508CB:100")!=std::string::npos);
    };
    openBay();
    tap(VK_RIGHT);vshop::tick(t);t+=.2;vshop::tick(t);
    assert(testStore(13,0)==0x300);
    tap(VK_RIGHT);vshop::tick(t);t+=.5;vshop::tick(t);t+=.4;vshop::tick(t);
    assert(testStore(13,0)==0x100);
    tap(VK_LEFT);vshop::tick(t);t+=.2;vshop::tick(t);assert(testStore(13,0)==0x300);
    ui::pop();vshop::tick(t);
    assert(!testStore(14,0) && !vshop::inspecting() && testStore(13,0)==0x100);
    openBay();tap(VK_RETURN);ui::pop();vshop::tick(t);
    assert(testStore(13,0)==0x200 && !testStore(14,0));
    ui::get(bay).rebuild=old;
    puts("PASS car workshop: focus, preview, refusal, revert, confirm and camera release");
    ui::pop();
    ui::push(mangoTarget(garage,"Favorite Vehicles"));
    vshop::tick(util::now()+2);
    auto changed=persisted();
    assert(changed.find("FDB508CB:200")!=std::string::npos);
    vshop::fit(Vehicle{101,0},0xFDB508CB,0x300,false);
    vshop::tick(util::now()+2);assert(persisted()==changed);
    vshop::fit(Vehicle{100,0},0xFDB508CB,0xBAD,false);
    vshop::tick(util::now()+3);vshop::tick(util::now()+4);assert(persisted()==changed);
    {
        const auto slots=util::dataDir()+L"vehicles_saved.ini";
        assert(util::writeFile(slots,"count=20\nslot.12="+changed+"\n"));
        vsaved::afterManager(true,false);
        assert(vsaved::usedText()=="1 / 20");
        vsaved::favoriteModel(key,"Studio car",0);
        ui::refresh();assert(builds()==2);
        assert(util::writeFile(slots,"count=20\n"));
        assert(util::writeFile(fav,"favorite.1="+changed+"\n"));
        vsaved::afterManager(true,true);
        ui::refresh();
        assert(vsaved::usedText().empty() && builds()==1 && hasRow("Remove Current Favorite"));
        assert(util::writeFile(fav,"# offline fixture\n"));
        vsaved::afterManager(false,true);
        vsaved::favoriteModel(key,"New car",0); // Same model, reused ID, no old autosave link.
        ui::refresh();
        assert(builds()==1 && hasRow("Favorite Current Vehicle"));
        assert(util::writeFile(slots,"# offline fixture\n"));
        vsaved::afterManager(true,false);
        puts("PASS Manager refresh preserves other favorite links, forgets reused IDs and refreshes slot counts");
    }
    auto remove=ui::get(ui::currentMenu()).items.back().onRight;assert(remove);remove();
    assert(persisted().empty());
    vsaved::favoriteModel(key,"Emerus",0);vsaved::favoriteModel(key,"Emerus",0);
    ui::refresh();assert(builds()==1);
    remove=ui::get(ui::currentMenu()).items.back().onRight;remove();
    assert(persisted().empty());
    testRim(0,0);vmods::simReset(false,0);vshop::forgetCar();
    ui::pop();
    {
        constexpr uint32_t engine=0x1324C9DAu,gear=0x03BC4FB4u,brakes=0x3A25339Au;
        constexpr uint32_t induction=0xDA2AA669u,intakes=0xBA5DEDEEu,filter=0x235E97C9u;
        constexpr uint32_t stage1=0x1D07C02Cu,stage3=0x04BF7D0Eu,stage4=0x05F7B77Fu;
        constexpr uint32_t level1=0xFB581211u,level2=0x31CA7EF5u,level3=0x20D4DD0Au;
        constexpr uint32_t turbo=0x03B0DBD7u,fullIntake=0x30BEC6CAu,performanceFilter=0x729E03C0u;
        testPerf(0,1,0);vmods::simReset(true,1);vshop::forgetCar();
        static int forced=0;
        vmods::simHooks([](uint64_t,uint32_t){++forced;},nullptr);
        auto mapItem=[](uint32_t slot,uint32_t id){testPerf(1,slot,id);};
        auto seed=[](uint32_t slot,uint32_t id){testPerf(2,slot,id);};
        auto read=[](uint32_t slot){return testPerf(3,slot,0);};
        auto count=[]{return testPerf(4,0,0);};
        // Every slot has another candidate, including both bumpers and all wheel,
        // suspension, preset, exhaust, engine bay and handling slots.
        auto slots=vshop::knownSlots();
        assert(slots.size()>=196);
        for(auto slot:slots){
            const auto prior=slot^0xC0000000u,other=slot^0x80000000u;
            mapItem(slot,prior);mapItem(slot,other);
            seed(slot,prior);vmods::simSlot(slot,{prior,other});
        }
        for(auto id:{stage1,stage3,stage4})mapItem(engine,id);
        for(auto id:{level1,level2,level3})mapItem(gear,id);
        mapItem(0xE7A4B1F5u,0x83FD8E1Au); // a stage-4 label but the native says bumper
        mapItem(brakes,0x17A094A5u); // Brake Preset 22 is not level 22
        mapItem(induction,turbo);mapItem(intakes,fullIntake);mapItem(filter,performanceFilter);
        seed(engine,stage1);seed(gear,level1);seed(induction,0);seed(filter,0);seed(intakes,0);
        vmods::simSlot(engine,{0,0x83FD8E1Au,stage1,stage4,stage4,stage3,UINT32_MAX});
        vmods::simSlot(gear,{level3,level1,level2});
        vmods::simSlot(brakes,{0x17A094A5u});
        vmods::simSlot(induction,{turbo});vmods::simSlot(intakes,{fullIntake});
        vmods::simSlot(filter,{performanceFilter});
        ui::push(garage);
        ui::push(mangoTarget(garage,"Modify"));ui::push(byName("Advanced").target);
        assert(!hasRow("Full Upgrade") && !hasRow("Full Perf Upgrade"));
        ui::pop();ui::pop();assert(ui::currentMenu()==garage);
        const auto button=byName("Full Perf Upgrade");
        assert(button.fn && button.label=="Full Perf Upgrade");
        auto settle=[]{vshop::tick(util::now()+2);vshop::tick(util::now()+3);};
        testPerf(8,1,0);button.fn();settle();assert(!count());
        testPerf(8,0,0);button.fn();button.fn();settle();
        assert(count()==5 && read(engine)==stage4 && read(gear)==level3);
        assert(read(induction)==turbo && read(filter)==performanceFilter && read(intakes)==fullIntake);
        const auto protectedParts=[&]{
            for(auto slot:slots){
                if(slot==engine || slot==gear || slot==induction || slot==intakes || slot==filter)continue;
                assert(read(slot)==(slot^0xC0000000u));
            }
            assert(!testPerf(5,0,0) && !testPerf(7,0,0) && !forced);
        };
        protectedParts();
        puts("PASS perf upgrade best stages, all other slots intact including wheels, bumpers and suspension");
        vmods::simSlot(engine,{stage1,stage3});
        vmods::simSlot(gear,{level1,level2});
        button.fn();settle();
        assert(count()==5 && read(engine)==stage4 && read(gear)==level3);
        seed(engine,stage1);
        testPerf(6,0,1);button.fn();settle();assert(count()==6 && read(engine)==stage1);
        testPerf(6,0,2);button.fn();settle();assert(count()==8 && read(engine)==stage1);
        seed(engine,0x83FD8E1Au);button.fn();settle();assert(count()==8);
        protectedParts();
        puts("PASS perf upgrade repeated input, no downgrade, slot mismatch, refused fit and restoration");
        ui::pop();testPerf(0,0,0);vmods::simReset(false,0);vshop::forgetCar();
    }
    testCar(0);testStore(2,0);
    puts("PASS favorite vehicle capture, confirmed edits, duplicate, other car, refusal and removal");
}
extern "C" __declspec(dllimport) int testRank(int player,int attr,int value);
extern "C" __declspec(dllimport) int testFocus(int cap,int value);
static void checkFocusMax(int advanced){
    const auto row=byName("Focus Max");
    assert(row.fn && row.onRight && row.value && !row.remember);
    auto& abilities=ui::get(mangoTarget(advanced,"Health & Abilities"));
    bool* shared=nullptr;
    for(const auto& item:abilities.items)if(item.key=="Unlimited Focus")shared=item.b;
    assert(shared==&player::state().focus && !*shared);
    testFocus(13,0);
    tap(VK_RETURN);
    assert(testFocus(-1,0)==13 && testFocus(-2,0)==3 && !*shared);
    assert(row.value()=="13.0");
    tap(VK_RETURN);assert(testFocus(-2,0)==4);
    testFocus(35,3);
    tap(VK_RIGHT);
    assert(*shared && testFocus(-1,0)==35 && row.value()=="35.0  /  Auto");
    capture(L"FocusMax");assert(testInBounds());
    testFocus(35,30);player::tick(t);
    assert(testFocus(-1,0)==35 && testFocus(-2,0)==1);
    player::tick(t+.1);assert(testFocus(-2,0)==1);
    testFocus(0,0);player::tick(t+.3);
    assert(!testFocus(-2,0));tap(VK_RIGHT);assert(!*shared);
    tap(VK_RETURN);tap(VK_RIGHT);
    assert(!*shared && !testFocus(-2,0) && row.value()=="Unavailable");
    testFocus(13,-1);tap(VK_RETURN);assert(!testFocus(-2,0));
    testFocus(13,1);player::tick(t+.5);assert(!testFocus(-2,0));
    puts("PASS Focus Max keyboard, variable capacity, shared Unlimited Focus, timer, locked and invalid meters");
}
static void checkCriminalProfile(){
    constexpr unsigned jason=0x257E5BACu,lucia=0x2FE5AF54u;
    auto score=[](unsigned who){return vh::invoke<float>(0xDBC5FD94E329B1B7ull,who);};
    auto condition=[](unsigned who){return vh::invoke<int>(0x8E7E5529D775CC9Full,who);};
    const int page=ui::currentMenu();
    auto& rows=ui::get(page).items;
    assert(rows.size()==8 && rows[1].i && rows[2].f && rows[3].b && rows[5].i);
    assert(ui::runRow(page,3) && *rows[3].b);
    tap(VK_DOWN);tap(VK_RIGHT);
    assert(score(jason)==-26.f && score(lucia)==0.f);
    ui::pop();ui::push(page);
    assert(*rows[1].i==1 && *rows[2].f==-26.f && *rows[3].b);
    vh::invoke<void>(0x4FA3A918D3A62600ull,jason,-85.f);
    t+=1.1;criminal::tick(t);
    assert(score(jason)==-26.f);
    assert(ui::runRow(page,3) && !*rows[3].b);
    for(int i=0;i<5;++i)tap(VK_DOWN);
    tap(VK_RIGHT);
    assert(score(lucia)==-26.f && score(jason)==-26.f);
    assert(ui::runRow(page,5) && score(lucia)==-56.f);
    tap(VK_RIGHT);tap(VK_RIGHT);
    assert(condition(lucia)==3 && score(lucia)==-85.f);
    tap(VK_DOWN);tap(VK_RIGHT);
    assert(!condition(lucia) && score(lucia)==-84.f && *rows[5].i==3);
    tap(VK_UP);tap(VK_LEFT);
    assert(score(lucia)==-56.f && score(jason)==-26.f);
    for(unsigned who:{jason,lucia})vh::invoke<void>(0x4FA3A918D3A62600ull,who,0.f);
    puts("PASS Criminal Profile arrows, lock, reopen, key binding and Irredeemable score edit");
}
static void checkPhysique(int player) {
    auto select=[](int who){bodyshape::simSet(true,who);testRank(who,-1,0);};
    auto rank=[](int who,int id){return testRank(who,id,-1);};
    auto real=[](const char* title,float value){
        auto row=byName(title);assert(row.f && row.fn && !row.remember);
        *row.f=value;row.fn();
    };
    auto integer=[](const char* title,int value){
        auto row=byName(title);assert(row.i && row.fn && !row.remember);
        *row.i=value;row.fn();
    };
    const int page=mangoTarget(player,"Physique");
    assert(page>=0 && !ui::get(page).remember);
    testRank(0,19,4);testRank(1,19,6);testRank(0,2,2);testRank(0,1,3);
    select(0);ui::push(page);
    assert(ui::get(page).title=="Physique / Jason");
    assert(*byName("Strength").i==4 && rank(0,-2)==0);
    tap(VK_RIGHT);assert(rank(0,19)==5 && rank(1,19)==6);
    integer("Melee Stamina",9);assert(*byName("Melee Stamina").i==2);
    integer("Stamina",7);assert(rank(0,1)==7);
    integer("Grit",7);assert(rank(0,20)==7);
    const int before=rank(0,-2);
    auto pick=byName("Apply Build");
    assert(pick.enter && pick.opts.size()==5);
    *pick.i=2;pick.enter();
    assert(*byName("Muscle").f==70 && *byName("Body Fat").f==-10);
    assert(rank(0,-2)==before);
    capture(L"Physique");
    ui::push(mangoTarget(page,"Fine Tune"));
    assert(ui::get(ui::currentMenu()).items.size()==12);
    real("Arms Muscle",90);real("Core Fat",5);
    assert(*byName("Legs Muscle").f==70 && *byName("Back Fat").f==-10);
    bodyshape::tick(util::now()+2);
    util::Ini file;const auto path=util::dataDir()+L"bodyshape.ini";
    assert(file.load(path) && file.getf("jason.body.biceps",0)==90);
    assert(file.getf("jason.body.belly_fat",0)==5 && file.getf("jason.body.calf_muscle",0)==70);
    select(1);bodyshape::tick(util::now()+3);
    assert(ui::get(ui::currentMenu()).title=="Fine Tune / Lucia");
    real("Chest Muscle",20);ui::pop();
    assert(*byName("Strength").i==6);
    integer("Strength",8);assert(rank(1,19)==8 && rank(0,19)==5);
    real("Body Fat",-25);bodyshape::tick(util::now()+4);
    assert(file.load(path) && file.getf("lucia.body.back_fat",0)==-25);
    assert(file.getf("lucia.body.chest_muscle",0)==20 && file.getf("jason.body.biceps",0)==90);
    auto stale=byName("Strength");select(0);*stale.i=10;stale.fn();
    assert(rank(0,19)==5 && rank(1,19)==8 && *byName("Strength").i==5);
    testRank(0,1,9); // progress since the edit must not be reverted
    byName("Restore Ranks").fn();
    assert(rank(0,19)==4 && rank(0,1)==9 && rank(0,20)==0 && rank(1,19)==8);
    byName("Reset Physique").fn();bodyshape::tick(util::now()+5);
    assert(file.load(path) && file.get("jason.body.biceps").empty() && file.getf("lucia.body.back_fat",0)==-25);
    select(1);bodyshape::tick(util::now()+6);
    byName("Restore Ranks").fn();byName("Reset Physique").fn();
    assert(rank(1,19)==6);
    select(-1);bodyshape::tick(util::now()+7);
    assert(ui::get(page).items.size()==1 && byName("Story character required").type==ui::Type::Info);
    assert(file.load(path) && file.get("lucia.body.back_fat").empty());
    ui::pop();bodyshape::simSet(false,0);
    puts("PASS Physique, independent story characters, build, regions, rank readback, rollback and stale controls");
}
static void checkLoadouts(){
    auto file=util::dataDir()+L"loadouts.txt";
    assert(util::writeFile(file,"Legacy|63701876,63701876\nBad kit|63701876|63701876|63701876:FFFFFFFF\n"));
    auto drain=[](){assert(jobs::queued());while(jobs::queued())jobs::runNext();};
    testStore(3,3);
    ui::push(mangoTarget(0,"Loadouts"));
    assert(byName("Cars").target>0);
    for(auto& row:ui::get(ui::currentMenu()).items)assert(row.key!="Outfit Studio");
    ui::push(byName("Guns").target);
    assert(byName("Legacy").value()=="1 weapon");
    byName("Legacy").onRight();drain();
    assert(testStore(4,0)==3 && byName("Last result").value()=="1/1 carried");
    byName("Bad kit").onRight();drain();
    assert(testStore(4,0)==3 && byName("Last result").value().find("Check parts")!=std::string::npos);
    byName("Save What I Carry...").fn();tap(VK_RETURN);drain();
    assert(testStore(6,0)==0x63701876);
    auto saved=byName("Loadout 3");
    assert(saved.studioParts.size()==2);
    testStore(9,0);testStore(5,1);testStore(9,0);
    saved.onRight();drain();
    assert(testStore(4,0)==3 && testStore(4,1)==16 && testStore(6,0)==0x63701876);
    assert(byName("Last result").value()=="2/2 carried");
    testStore(9,1); // The saved builder's explicit parts must win over this live change.
    saved.fn();ui::push(saved.target);
    auto edit=byName("Edit in Builder");edit.fn();ui::push(edit.target);
    byName("Save As Loadout...").fn();tap(VK_RETURN);drain();ui::pop();ui::pop();
    assert(byName("Loadout 4").studioParts.size()==2 && testStore(4,0)==1);
    testStore(9,0);byName("Loadout 4").onRight();drain();
    assert(testStore(4,0)==3);
    saved.fn();ui::push(saved.target);
    byName("Duke 1922").fn();
    assert(byName("Apply").studioParts.size()==2);
    tap(VK_UP);tap(VK_UP);assert(ui::focused()->applyPending);
    tap(VK_SPACE);assert(ui::focused()->key=="Update Loadout");
    tap(VK_BACK);
    byName("Part 00000002").fn();byName("Update Loadout").fn();
    assert(byName("Duke 1922").value()=="1 part" && testStore(4,0)==3);
    ui::pop();byName("Loadout 3").onRight();drain();
    assert(testStore(4,0)==1 && testStore(4,1)==16);
    auto lines=util::readLines(file);
    assert(std::any_of(lines.begin(),lines.end(),[](auto& line){
        return line.find("Loadout 3|")==0 && line.find("63701876:00000001")!=line.npos;
    }));
    saved.onRight();testStore(10,13);drain();
    assert(byName("Last result").value()=="Character changed");

    auto enter=[](const char* key){
        auto link=byName(key);link.fn();ui::push(link.target);
    };
    auto record=[&](const std::string& name){
        for(auto& line:util::readLines(file))if(line.find(name+"|")==0)return line;
        assert(false);return std::string{};
    };
    // A fresh builder must use this pistol's current mod, not the one
    // previously edited in Loadout 3 or the other pistol on the wheel.
    testStore(3,3);testStore(9,2);
    enter("Build a Loadout");byName("Clear Choices").fn();
    auto handgun=byName("Handgun 1");
    auto duke=std::find(handgun.opts.begin(),handgun.opts.end(),"Duke 1922");
    assert(duke!=handgun.opts.end());
    *handgun.i=int(duke-handgun.opts.begin());handgun.fn();
    byName("Save As Loadout...").fn();tap(VK_RETURN);
    byName("Clear Choices").fn(); // must not change the job already queued
    drain();ui::pop();
    assert(record("Loadout 5").find("|63701876|")!=std::string::npos);
    assert(record("Loadout 5").find("63701876:00000002")!=std::string::npos);
    assert(!testStore(11,0) && !testStore(22,0));
    testStore(9,1);
    enter("Loadout 5");byName("Equip").fn();drain();
    assert(testStore(4,0)==2 && testStore(4,1)==16);
    testStore(8,1);testStore(9,0);
    byName("Overwrite With What I Carry").fn();drain();
    assert(record("Loadout 5").find("63701876:-")!=std::string::npos);
    ui::pop();
    puts("PASS builder selected gun snapshot, independent queued choices, saved Equip and explicit empty");

    // No drawable object or catalog. This specific wheel copy owns three
    // upgrades under its base record. Reading it must not grant or fit items.
    testStore(3,1u<<6);testStore(1,0x5595784Fu);testStore(15,1);testStore(19,3);
    testStore(25,17);testStore(29,0xC0000004u);testStore(12,1);testStore(40,7);
    byName("Save What I Carry...").fn();tap(VK_RETURN);drain();
    enter("Build a Loadout");
    byName("Save As Loadout...").fn();tap(VK_RETURN);drain();ui::pop();
    for(auto name:{"Loadout 6","Loadout 7"}){
        auto line=record(name);
        assert(line.find("|78F78BAD|")!=std::string::npos && line.find("78F78BAD:")!=std::string::npos);
        for(auto mod:{"085E77E2","14F20FAC","D389CB9D"})assert(line.find(mod)!=std::string::npos);
    }
    assert(testStore(37,0) && !testStore(11,0) && !testStore(22,0) && !testStore(32,0) && !testStore(33,0));
    // A temporary inventory failure on overwrite must not turn a known
    // setup into an empty one or drop its record.
    auto preserved=record("Loadout 6");
    testStore(29,0);enter("Loadout 6");byName("Overwrite With What I Carry").fn();drain();
    assert(record("Loadout 6")==preserved);
    testStore(29,0xC0000004u);
    // Fail an atomic replacement of this test fixture so saveSaved reloads
    // the real file. Subsequent menu actions now exercise the parsed records.
    auto reloadFromDisk=[&]{
        HANDLE reading=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        assert(reading!=INVALID_HANDLE_VALUE);
        byName("Rename...").fn();tap('X');tap(VK_RETURN);
        CloseHandle(reading);ui::pop();
    };
    reloadFromDisk();
    for(auto name:{"Loadout 6","Loadout 7"}){
        testStore(40,0);
        const auto before=testStore(33,0);
        enter(name);assert(byName("AdB PD-90").value()=="3 parts");
        byName("Equip").fn();drain();ui::pop();
        assert(testStore(6,0)==0x5595784Fu && !testStore(11,0) && !testStore(22,0));
        assert(testStore(33,0)==before+3 && !testStore(32,0));
        for(auto mod:{0x085E77E2u,0x14F20FACu,0xD389CB9Du})assert(testStore(31,mod));
        assert(byName("Last result").value().find("Check parts")==std::string::npos);
    }
    // Owned and fitted are distinct. An overwrite must replace three known
    // parts with the single one now fitted, without reinstalling the others.
    testStore(40,1);enter("Loadout 7");byName("Overwrite With What I Carry").fn();drain();
    assert(byName("AdB PD-90").value()=="1 part");
    auto partial=record("Loadout 7");
    assert(partial.find("78F78BAD:085E77E2")!=partial.npos && partial.find("14F20FAC")==partial.npos && partial.find("D389CB9D")==partial.npos);
    assert(testStore(33,0)==6 && !testStore(32,0));
    testStore(40,7);byName("Equip").fn();drain();
    assert(testStore(31,0x085E77E2u) && !testStore(31,0x14F20FACu) && !testStore(31,0xD389CB9Du));
    assert(testStore(33,0)==8 && !testStore(32,0));
    testStore(40,0);byName("Overwrite With What I Carry").fn();drain();
    assert(record("Loadout 7").find("78F78BAD:-")!=std::string::npos);
    testStore(40,7);byName("Equip").fn();drain();
    for(auto mod:{0x085E77E2u,0x14F20FACu,0xD389CB9Du})assert(!testStore(31,mod));
    assert(testStore(33,0)==11 && !testStore(32,0));ui::pop();
    byName("Loadout 6").onRight();drain();
    for(auto mod:{0x085E77E2u,0x14F20FACu,0xD389CB9Du})assert(testStore(31,mod));
    assert(testStore(33,0)==14 && !testStore(32,0));
    puts("PASS holstered loadout swap: three, one, bare, restore without new grants");
    // A parsed '-' clears a readable pistol. A legacy row still leaves it alone.
    testStore(3,1);byName("Legacy").onRight();drain();assert(testStore(4,0)==3);
    byName("Loadout 5").onRight();drain();assert(!testStore(4,0));
    puts("PASS saved wheel-only PD-90, no duplicate grants, unreadable overwrite and loadouts.txt roundtrip");
    // The hand GUID is the only way to read this rifle. The native
    // part list is unavailable and the character locker is inaccessible.
    testStore(3,1u<<4);testStore(5,4);testStore(15,1);testStore(19,3);testStore(25,4);
    enter("Build a Loadout");byName("Save As Loadout...").fn();tap(VK_RETURN);drain();ui::pop();
    assert(record("Loadout 8").find("298D4E30:6C4A7835")!=std::string::npos);
    assert(!testStore(11,0) && !testStore(22,0) && !testStore(32,0) && !testStore(33,0));
    // A duplicate gun with no valid hand GUID must not erase the good record.
    auto rifle=record("Loadout 8");
    testStore(25,8);enter("Loadout 8");byName("Overwrite With What I Carry").fn();drain();
    assert(record("Loadout 8")==rifle);
    assert(!testStore(11,0) && !testStore(22,0) && !testStore(32,0) && !testStore(33,0));ui::pop();
    testStore(25,4);byName("Save What I Carry...").fn();tap(VK_RETURN);
    testStore(10,13);drain();
    for(auto& line:util::readLines(file))assert(line.find("Loadout 9|")!=0);
    puts("PASS drawn inventory GUID, ambiguous copy and character switch during save");
    // A readable list of choices doesn't mean the object reports the
    // actual fitted state. Ensure a bare build clears the hidden optic.
    testStore(10,12);testStore(19,0);testStore(41,0);
    byName("Save What I Carry...").fn();tap(VK_RETURN);drain();
    assert(record("Loadout 9").find("298D4E30:-")!=std::string::npos);
    testStore(41,1);
    byName("Save What I Carry...").fn();tap(VK_RETURN);drain();
    assert(record("Loadout 10").find("298D4E30:6C4A7835")!=std::string::npos);
    byName("Loadout 9").onRight();drain();
    assert(!testStore(31,0x6C4A7835u) && testStore(33,0)==1 && !testStore(32,0));
    assert(byName("Last result").value()=="1/1 carried");
    testStore(19,3);byName("Loadout 10").onRight();drain();
    assert(testStore(31,0x6C4A7835u) && testStore(33,0)==2 && !testStore(32,0));
    assert(byName("Last result").value()=="1/1 carried");
    puts("PASS hidden inventory optic cleared and restored on the drawn gun");

    // A legacy FRA record mixes seven slotted items with four drawable-only
    // IDs. Load the original ordering from the simulator's loadouts.txt.
    {
        std::ofstream fixture(file,std::ios::binary|std::ios::app);
        fixture<<"FRA archive|D20C3144|D20C3144|D20C3144:3ADA1B5B,7B031D14,805F48BB,B06BFBA8,"
                 "BEFBA407,C9D3CE77,D666D93D,E491431A,E9FA5AC4,EA7A6369,FB5EE0D6\n"
                 "FRA unknown|D20C3144|D20C3144|D20C3144:7B031D14,FFFFFFFF\n"
                 "FRA display only|D20C3144|D20C3144|D20C3144:805F48BB,B06BFBA8,E9FA5AC4,EA7A6369\n";
        assert(fixture.good());
    }
    enter("Legacy");reloadFromDisk();
    const uint32_t slotted[]={0x3ADA1B5Bu,0xC9D3CE77u,0xBEFBA407u,0xE491431Au,0xFB5EE0D6u,0xD666D93Du,0x7B031D14u};
    auto fra=[&](unsigned mode){
        testStore(3,mode==20?0:1u<<5);
        testStore(1,mode==21?0xD20C3144u:0x5595784Fu);
        testStore(15,1);testStore(19,3);testStore(25,mode);testStore(12,1);
        for(unsigned i=0;i<std::size(slotted);++i)assert(bool(testStore(31,slotted[i]))==(i<5));
    };
    auto checkFra=[&](unsigned mode){
        assert(testStore(6,0)==(mode==21?0xD20C3144u:0x5595784Fu));
        assert(!testStore(11,0) && testStore(22,0)==unsigned(mode==20));
        assert(testStore(32,0)==(mode==20?2u:0u) && testStore(33,0)==2 && !testStore(36,0));
        for(auto id:slotted)assert(testStore(31,id));
    };
    for(unsigned mode:{19u,20u,21u}){
        fra(mode);
        enter("FRA archive");byName("Equip").fn();drain();ui::pop();
        checkFra(mode);
        assert(byName("Last result").value().find("Check parts")==std::string::npos);
        byName("FRA archive").onRight();drain();
        checkFra(mode);
        assert(byName("Last result").value().find("Check parts")==std::string::npos);
        // Filtering a record to zero must never be treated as an explicit
        // clear. A truly unknown ID must also protect the other fitted part.
        byName("FRA unknown").onRight();drain();checkFra(mode);
        assert(byName("Last result").value().find("Check parts")!=std::string::npos);
        byName("FRA display only").onRight();drain();checkFra(mode);
    }
    puts("PASS FRA saved assembly, owned or fresh, drawn or holstered, repeat Equip and unsafe IDs");
    // All eleven IDs are in the native hand catalog. The object reports
    // fixed pieces and the stock, while the optic is inventory-only.
    testStore(42,1);
    assert(testStore(16,0x805F48BBu) && testStore(16,0x7B031D14u));
    assert(!testStore(16,0xD666D93Du) && testStore(31,0xD666D93Du));
    enter("Build a Loadout");byName("Save As Loadout...").fn();tap(VK_RETURN);drain();ui::pop();
    checkFra(21);
    auto built=util::readLines(file).back();
    auto fields=util::split(built,'|');
    assert(fields.size()==4 && fields[1]=="D20C3144" && fields[3].find("D20C3144:")==0);
    auto parts=util::split(fields[3].substr(9),',');
    assert(parts.size()==std::size(slotted));
    for(auto id:slotted)assert(std::find(parts.begin(),parts.end(),util::fmt("%08X",id))!=parts.end());
    enter("Legacy");reloadFromDisk();
    testStore(42,0); // stock removed, hidden optic still fitted
    assert(!testStore(16,0x7B031D14u) && !testStore(31,0x7B031D14u));
    byName(fields[0]).onRight();drain();
    assert(byName("Last result").value()=="1/1 carried" && testStore(33,0)==3);
    assert(!testStore(11,0) && !testStore(32,0) && !testStore(22,0));
    for(auto id:slotted)assert(testStore(31,id));
    for(auto id:{0x805F48BBu,0xB06BFBA8u,0xE9FA5AC4u,0xEA7A6369u})assert(testStore(16,id));
    puts("PASS native FRA hand catalog preserves fixed pieces and restores stock alongside hidden optic");
    fra(19);byName(fields[0]).onRight();drain();checkFra(19);
    puts("PASS FRA builder save and reload with exactly the seven fitted inventory IDs");
#include "loadout_secondary.inc"
    {
        byName("Save What I Carry...").fn();tap(VK_RETURN);
        assert(jobs::queued());
        assert(util::writeFile(file,"Legacy|63701876\n"));
        weapons::reloadSavedLoadouts();
        drain();ui::refresh();
        assert(byName("Legacy").value()=="1 weapon" && util::readLines(file).size()==1);
        for(const auto& row:ui::get(ui::currentMenu()).items)assert(row.key!="Half kit");
        puts("PASS Manager deletion refreshes saved guns and rejects stale queued saves");
    }
    testStore(3,0);testStore(1,0);ui::pop();ui::pop();
    assert(util::writeFile(file,"# offline fixture\n"));
    puts("PASS loadouts: legacy, incompatible parts, snapshot, wheel, builder, character switch");
}
#include "weapon_groups.inc"
#include "rocks.h"
extern "C" __declspec(dllimport) RockScene* testRocks();
extern "C" __declspec(dllimport) int testStreet(int,uint64_t=0);
#include "parody.inc"
#include "rapid_fire.inc"
static void checkFun() {
    checkMotion();
    assert(!jobs::busy());
    const auto key=util::modelKey("lazer");
    testStreet(0,key);
    enterRow(0,5);
    auto& menu=ui::get(ui::currentMenu());
    const bool cj=util::fileExists(util::dataDir()+L"characters\\cj.msk");
    assert(menu.image=="mango_fun" && !menu.remember && menu.items.size()==(cj?25:24));
    {
        const auto bots=byName("Nextbots");
        assert(bots.type==ui::Type::Link && bots.target>0);
        ui::push(bots.target);
        auto chase=byName("Start Chase");
        assert(chase.b && !*chase.b && chase.fn);
        auto style=byName("Voice Style");
        assert(style.i && *style.i==0 && style.opts.size()==7);
        assert(byName("Nextbot").opts.back()=="Mango");
        assert(byName("Pack Size").i && *byName("Pack Size").i==1);
        assert(byName("Test Voice").fn && byName("Open Nextbots Folder").fn);
        byName("Reload Nextbots").fn();
        assert(!*chase.b);
        testStreet(30,util::modelKey("a_m_y_aa_genpop_casual_mixed_mid_00"));
        *chase.b=true;
        chase.fn();
        assert(*chase.b && !ui::isOpen());
        ui::open();ui::pop();
        assert(byName("Stop All").value()=="1 active");
        byName("Stop All").fn();
        assert(!*chase.b);
        testStreet(30,0);
        puts("PASS Nextbots / profiles, voice settings, reload and cleanup");
    }
    assert(byName("Physgun").b && !*byName("Physgun").b && byName("Physgun").fn);
    {
        const auto tool=byName("Toolgun");
        assert(tool.type==ui::Type::Link && tool.target>0);
        ui::push(tool.target);
        auto equip=byName("Equip Toolgun");
        assert(equip.b && !*equip.b && equip.fn);
        const auto mode=byName("Tool");
        assert(mode.i && *mode.i==0 && mode.opts.size()==7 && mode.opts[1]=="Easy Weld");
        assert(byName("Auto Weld").b && *byName("Auto Weld").b);
        ui::push(byName("Spawn Menu").target);
        assert(byName("Search Props").fn);
        auto starters=byName("Starter Props");
        assert(starters.fn && starters.target>0);
        starters.fn();ui::push(starters.target);
        assert(ui::get(ui::currentMenu()).items.size()>=4);
        auto item=byName("Crate Wood 01a");
        item.fn();
        assert(*equip.b && !ui::isOpen());
        ui::open();ui::pop();ui::pop();ui::pop();
        assert(!*byName("Physgun").b && byName("Stop All").value()=="1 active");
        byName("Stop All").fn();
        assert(!*equip.b && byName("Stop All").value()=="0 active");
        puts("PASS Toolgun / catalog, placement selection, seven tools and cleanup");
    }
    assert(menu.items.front().key=="Playground" && menu.items.back().key=="Stop All");
    if(cj){
        auto item=byName("Become CJ");
        assert(item.b&&item.fn&&!*item.b);
        // The offline bridge includes the real ViceHook overlay. Its
        // portable path must now work without a custom scene host.
        SetEnvironmentVariableW(L"MANGO_CJ_SCENE",nullptr);
        auto hook=GetModuleHandleW(L"ViceHook.dll");
        assert(hook&&GetProcAddress(hook,"mangoSkinOverlayV1"));
        *item.b=true;item.fn();
        assert(*item.b && byName("Stop All").value()=="1 active");
        byName("Stop All").fn();
        assert(!*item.b && byName("Stop All").value()=="0 active");
        SetEnvironmentVariableW(L"MANGO_CJ_SCENE",L"1");
        *item.b=true;item.fn();
        assert(*item.b && byName("Stop All").value()=="1 active");
        byName("Stop All").fn();
        assert(!*item.b && byName("Stop All").value()=="0 active");
        SetEnvironmentVariableW(L"MANGO_CJ_SCENE",nullptr);
    }
    tap(VK_DOWN); // Become Atlas
    auto active=[] {return byName("Stop All").value();};
    assert(active()=="0 active");
    const auto before=player::state();
    tap(VK_RETURN);
    assert(byName("Become Atlas").value()=="ACTIVE" && byName("Become Ember").value().empty());
    for(int i=0;i<(cj?4:3);i++)tap(VK_DOWN);
    tap(VK_RETURN);tap(VK_DOWN);
    assert(ui::focused()->key=="Physgun");
    tap(VK_DOWN);
    assert(ui::focused()->key=="Toolgun");
    tap(VK_DOWN);tap(VK_RETURN);
    for(int i=0;i<(cj?7:6);i++)tap(VK_UP);
    assert(*byName("Meteor Shower").b && *byName("Jet Gun").b && byName("Become Atlas").value()=="ACTIVE");
    assert(active()=="3 active");
    capture(L"Fun");
    auto drain=[](){while(jobs::queued())jobs::runNext();};
    auto& rocks=*testRocks();
    const double now=util::now()+1.;
    fun::tick(now);drain();fun::tick(now+.01);
    assert(fun::colossus()==1 && fun::jumpHeight()==24 && fun::runSpeed()==2);
    assert(testStreet(6)>=2 && !testStreet(5));
    testStreet(9,1);
    fun::tick(now+.1);assert(testStreet(7)==1);
    fun::tick(now+.12);assert(testStreet(7)==1);
    testStreet(9,0);
    fun::tick(now+.97);assert(testStreet(5)==0);
    for(int frame=1;frame<=75;++frame){fun::tick(now+1.+frame*.1);drain();}
    assert(testStreet(5)>=1);
    tap(VK_DOWN);tap(VK_RETURN);assert(fun::colossus()==2 && fun::runSpeed()==3);
    fun::landed(game::vec(0,0,0));assert(testStreet(7)==2);
    fun::tick(util::now()+.31);assert(testStreet(7)==3);
    assert(!testStreet(8));
    tap(VK_UP);tap(VK_UP);tap(VK_UP);
    assert(ui::focused()->key=="Stop All");tap(VK_RETURN);
    assert(active()=="0 active" && !fun::jumpHeight() && fun::runSpeed()==1);
    assert(before.superJump==player::state().superJump && before.runSpeed==player::state().runSpeed &&
           before.jumpHeight==player::state().jumpHeight);
    auto toggle=[](const char* label){auto it=byName(label);*it.b=!*it.b;if(it.fn)it.fn();};
    auto stop=[](){byName("Stop All").fn();};
    const int rainHits=testStreet(5);
    toggle("Meteor Gun");testStreet(1,1);
    fun::tick(now+2);drain();testStreet(1,0);fun::tick(now+3);assert(testStreet(5)==rainHits);
    fun::tick(now+3.51);
    assert(testStreet(5)==rainHits+1);
    toggle("Meteor Shower");fun::tick(now+3.1);
    stop();drain();fun::tick(now+4.1);assert(testStreet(5)==rainHits+1 && !rocks.live);
    for(int i=1;i<=3;i++){
        auto traffic=byName("Traffic");*traffic.i=i;traffic.fn();
        const int count=testStreet(7);fun::tick(now+5+i);fun::tick(now+5.01+i);
        assert(testStreet(7)==count+1);
    }
    byName("Shockwave").fn();assert(testStreet(7)==7 && !testStreet(8));
    stop();toggle("Rocket Run");toggle("Quake Jump");
    fun::tick(now+9);assert(fun::runSpeed()==4 && fun::jumpHeight()==12);
    // Drive the real jump controller through lift, descent, landing and a second grounded frame.
    for(int h:{1,2,4,8,7,3,0,0}){
        testStreet(15,h);t+=.06;
        player::tick(t);
    }
    assert(testStreet(7)==8 && !testStreet(8));
    testStreet(10,1);fun::tick(now+10);player::tick(t+.06);assert(fun::runSpeed()==1 && !fun::jumpHeight());
    testStreet(10,0);stop();
    toggle("Jet Gun");testStreet(1,1);
    for(int i=0;i<12;++i)fun::tick(now+12+i*.1);
    assert(jobs::queued()==3);
    stop();toggle("Jet Gun");
    while(jobs::queued())jobs::runNext();
    assert(testStreet(2)==0);
    auto fire=[] {
        const double t=util::now();
        testStreet(1,0);fun::tick(t);
        testStreet(1,1);fun::tick(t+.001);
        assert(jobs::queued()==1);jobs::runNext();
    };
    // The test camera is offset one metre to the right in ADS.
    testStreet(0,key);  // Clear the earlier Meteor Gun ray count.
    Vector3 jet[4]{};
    auto measure=[&](){return testStreet(23,reinterpret_cast<uint64_t>(jet));};
    fire();
    assert(!measure() && !testStreet(24) && jet[0].x==0 && jet[0].y==16 && jet[0].z==3);
    assert(jet[1].x==0 && jet[1].y==110 && jet[1].z==-2);
    for(int view:{1,2}) {
        testStreet(22,view);fire();
        assert(measure()==view && testStreet(24)==view);
        assert(jet[0].x==1 && jet[0].y==16 && jet[0].z==2);
        float travel=(57-jet[0].y)/jet[1].y;
        assert(std::fabs(jet[0].z+jet[1].z*travel-4.905f*travel*travel-2)<.01f);
    }
    testStreet(22,3);fire();
    assert(measure()==3 && jet[1].z>0 && jet[2].x>0 && jet[0].x==1);
    testStreet(22,4);fire();
    assert(measure()==4 && jet[1].z<0 && jet[0].y<20 && jet[0].z>=1.55f);
    const float descent=(20-jet[0].y)/jet[1].y;
    assert(std::fabs(jet[0].z+jet[1].z*descent-4.905f*descent*descent)<.01f);
    stop();testStreet(0,key);toggle("Jet Gun");
    puts("PASS Jet Gun hip fire, shoulder offset, first person, free aim and misses");
    for(int i=0;i<7;++i)fire();
    assert(testStreet(2)==7 && testStreet(3)==5 && testStreet(4)==7 && !testStreet(8));
    testStreet(1,0);fun::tick(util::now()+5);
    assert(!testStreet(3) && testStreet(14)==7);
    testStreet(11,reinterpret_cast<uint64_t>(&fun::reset));fire();
    assert(!testStreet(3) && testStreet(14)==8 && testStreet(4)==7 && !testStreet(8));
    testStreet(0,key);toggle("Jet Gun");fire();testStreet(12,1);stop();
    assert(testStreet(3)==1 && !testStreet(8));
    testStreet(0,key);toggle("Jet Gun");fire();testStreet(13,1);stop();
    assert(testStreet(3)==1 && !testStreet(8));
    toggle("Disco Ride");fun::tick(util::now());assert(testStreet(6)==1);
    stop();testStreet(0,key);
    auto avatar=byName("Become Atlas").fn, ember=byName("Become Ember").fn;
    avatar();fun::tick(t);
    assert(fun::colossus()==1);
    avatar();fun::tick(t);assert(!fun::colossus());
    avatar();fun::tick(t);
    ui::push(mangoTarget(ui::currentMenu(),"Colossus Powers"));
    assert(byName("Form").value()=="Atlas" && byName("Charge").value()=="100 / 100");
    capture(L"Powers");
    auto grab=byName("Lift / Throw").fn, ultimate=byName("Rift / Flare").fn;
    auto clap=byName("Thunderclap").fn, rush=byName("Rush / Dive").fn;
    testStreet(18,1);grab();fun::tick(t);assert(!testStreet(16));
    testStreet(18,0);grab();fun::tick(util::now()+.5);assert(testStreet(16)==1);
    testStreet(18,1);fun::tick(t);testStreet(18,0);fun::tick(t);assert(testStreet(16)==1);
    grab();auto liftStart=util::now();
    fun::tick(liftStart+.48);assert(atlas::cue().action==atlas::Action::Hoist);
    fun::tick(liftStart+1.4);assert(atlas::cue().action==atlas::Action::Carry);
    grab();assert(!testStreet(17));
    fun::tick(liftStart+1.63);assert(atlas::cue().action==atlas::Action::Launch);
    fun::tick(liftStart+1.86);assert(testStreet(17)==1);
    int lifts=testStreet(16);
    grab();testStreet(12,1);fun::tick(t);testStreet(12,0);fun::tick(t);
    assert(testStreet(16)==lifts && !testStreet(8));
    grab();byName("Drop Car").fn();fun::tick(t);assert(testStreet(16)==lifts);
    grab();fun::tick(util::now()+1.5);
    byName("Drop Car").fn();
    const double lowering=util::now();
    fun::tick(lowering+.49);assert(atlas::cue().action==atlas::Action::Lower);
    fun::tick(lowering+1.4);assert(atlas::cue().action==atlas::Action::None);
    assert(testStreet(17)==1 && !testStreet(8));
    // Start the full charge move twice on the same frame. Only the first spends charge.
    auto start=util::now();
    ultimate();ultimate();assert(testStreet(7)==1 && byName("Charge").value()=="0 / 100");
    fun::tick(start+.6);assert(testStreet(7)==2);
    clap();clap();assert(testStreet(7)==2);
    fun::tick(util::now()+.38);assert(testStreet(7)==3);
    rush();rush();assert(testStreet(19)==1);
    // The real jump controller must switch from lift to dive and clear the move on landing.
    for(int h:{1,2,4,10}){
        testStreet(15,h);t+=.06;player::tick(t);
    }
    assert(player::canDive(game::me()));
    ember();rush();assert(fun::diving());
    t+=.06;player::tick(t);assert(testStreet(20)==1);
    testStreet(15,0);t+=.06;player::tick(t);assert(!fun::diving());
    assert(testStreet(21)>0);
    testStreet(0,key);start=util::now();
    ultimate();
    for(int i=1;i<=19;i++){fun::tick(start+.1*i);drain();}
    assert(testStreet(5)==6 && !testStreet(8) && rocks.made==6 && rocks.removed==6);
    avatar();ember();ultimate();avatar();
    for(int i=1;i<=19;i++){fun::tick(start+.1*i);drain();}
    assert(testStreet(5)==6);
    byName("Return to Normal").fn();fun::tick(t);player::tick(t);
    assert(!fun::colossus() && before.noRagdoll==player::state().noRagdoll &&
           before.stamina==player::state().stamina && before.regen==player::state().regen);
    ui::pop();
    avatar();fun::tick(t);
    auto keyInGame=[](int vk){
        ui::onKeyboard(vk,1,0,FALSE,FALSE,FALSE,FALSE);step();fun::tick(t);
        ui::onKeyboard(vk,1,0,FALSE,FALSE,TRUE,TRUE);step();fun::tick(t);
    };
    keyInGame('H');assert(!testStreet(16)); // never activates in menus
    tap(ui::hotkey(ui::Hotkey::Menu));assert(!ui::isOpen());
    keyInGame('H');t+=.51;fun::tick(t);assert(testStreet(16)>0);
    keyInGame('H');assert(!testStreet(17));
    t+=1.15;fun::tick(t);t+=.23;fun::tick(t);assert(testStreet(17)==1);
    tap(ui::hotkey(ui::Hotkey::Menu));assert(ui::isOpen());
    stop();testStreet(0,key);
    toggle("Meteor Gun");tap(ui::hotkey(ui::Hotkey::Menu));assert(!ui::isOpen());
    double skyStart=util::now()+1.;
    auto frameAt=[&](double dt){
        testBegin();fun::tick(skyStart+dt);
        assert(!testStreet(26)); // no overlay commands from simulation
        drain();
    };
    testStreet(1,1);frameAt(0);
    testStreet(1,0);
    const auto& rock=rocks.items[0];
    assert(rocks.live==1 && rock.visible && rock.frozen && !rock.solid && rock.burning);
    assert(rock.key==util::modelKey("rock_single_coast_lrg_01") ||
           rock.key==util::modelKey("rock_single_coast_lrg_02"));
    const auto high=rock.pos;
    frameAt(.1);frameAt(1.15);
    assert(rock.pos.z>1.f && rock.pos.z<high.z && rock.pos.y<high.y);
    assert(rocks.moves==2 && rocks.turns==2 && testStreet(6)>=3);
    frameAt(1.5);frameAt(1.6);
    assert(testStreet(5)==1 && rocks.removed==1 && !rocks.live && rocks.doused==1);
    assert(rocks.blast.y==30.f && rocks.blast.z==1.f);
    tap(ui::hotkey(ui::Hotkey::Menu));stop();testStreet(0,key);toggle("Meteor Shower");tap(ui::hotkey(ui::Hotkey::Menu));
    frameAt(2);
    assert(rocks.live==1 && rock.pos.y>180 && rock.pos.z>=110);
    const float top=rock.pos.z;
    frameAt(3.8);
    assert(!testStreet(5) && rock.pos.z<top && rock.pos.z>50);
    for(int frame=19;frame<78;++frame){
        frameAt(2+.1*frame);
        assert(rocks.live>0 && rocks.live<=8);
        if(frame<62)assert(testStreet(5)==0);
    }
    assert(testStreet(5)==1 && rocks.ignited>=3 && rocks.sweeps>0);
    tap(ui::hotkey(ui::Hotkey::Menu));assert(ui::isOpen());
    const int moves=rocks.moves;
    testBegin();ui::tick(skyStart+9.75,.05f);
    assert(rocks.moves==moves && testStreet(5)==1);
    frameAt(9.8);assert(rocks.moves>moves);
    stop();assert(!rocks.live && rocks.doused==rocks.ignited && !testStreet(8));

    // The sweep hits a roof first. A single blast belongs on the roof.
    testStreet(0,key);rocks.roof=20;rocks.refuse=2;
    toggle("Meteor Gun");testStreet(1,1);frameAt(10);testStreet(1,0);
    assert(rock.key==util::modelKey("rock_field_stone_single_01a_dyn"));
    for(int i=1;i<=16;++i)frameAt(10+.1*i);
    assert(!rocks.live && rocks.blast.z==20.f && testStreet(5)==1);

    // Reuse a slot before the worker runs. Never adopt the cancelled job.
    stop();testStreet(0,key);toggle("Meteor Shower");fun::tick(skyStart+12);
    toggle("Meteor Shower");toggle("Meteor Shower");fun::tick(skyStart+12.1);
    assert(jobs::queued()==2);drain();assert(rocks.made==1 && rocks.live==1);
    testStreet(10,1);frameAt(12.2);assert(!rocks.live && rocks.doused==1);
    stop();testStreet(0,key);toggle("Meteor Shower");
    testStreet(11,reinterpret_cast<uint64_t>(&fun::reset));frameAt(13);
    assert(rocks.made==1 && rocks.removed==1 && !rocks.ignited && !testStreet(8));
    testStreet(0,key);toggle("Meteor Gun");rocks.missing=true;
    testStreet(1,1);frameAt(14);testStreet(1,0);frameAt(15.5);
    assert(!rocks.made && !testStreet(5));
    rocks.missing=false;testStreet(1,1);frameAt(16);testStreet(1,0);
    assert(rocks.live==1);rocks.items[0].key=987; // handle now belongs to another object
    frameAt(16.2);frameAt(17.5);stop();
    assert(!rocks.removed && !rocks.doused && !rocks.moves && !testStreet(5));
    puts("PASS world meteors, roof impact, no overlay, model fallback and safe cancellation");
    stop();testStreet(0,key);checkParody();
    stop();testStreet(0,key);checkRapidFire();
    stop();testStreet(0,0);
    while(ui::currentMenu()!=0)ui::pop();
    puts("PASS Local colossi, toggle, controls, release, throw, charge, regen, dive and flare cancellation");
    assert(ui::currentMenu()==0 && !jobs::busy());
    puts("PASS FUN controls, powers, meteor timing, impacts, traffic, jet limits, cancellation and ownership");
}
#include "../src/mango_share.h"
#include "quick.inc"
#include "garage_recovery.inc"
#include "world_reset.inc"
#include "menu_pause.inc"
#include "navigation.inc"
#include "upstream_fixes.inc"
#include "ward_sync.inc"
#include "playground.inc"
#include "instance_coexistence.inc"
#include <mutex>
// The simulator links the plugin into an EXE. Its asynchronous INI writer
// cannot pin the EXE's globals past CRT shutdown as it does a loaded ASI.
namespace util { extern std::mutex g_wLock; extern bool g_wRunning; }
static void finishSettingsWrites() {
    const auto deadline=GetTickCount64()+10000;
    for(;;) {
        {
            std::lock_guard<std::mutex> lock(util::g_wLock);
            if(!util::g_wRunning)return;
        }
        assert(GetTickCount64()<deadline);
        Sleep(1);
    }
}

static void checkGameplayMessages() {
    // All settings, input and rendering here use the offline bridge and its temporary data folder.
    assert(!ui::isOpen() && !noclip::active());
    const int page = mangoTarget(0,"Settings");
    auto& pref = named(page,"On-screen Messages");
    assert(pref.type == ui::Type::List && pref.opts.size()==4 && pref.i==&ui::settings.messages);
    assert(*pref.i==ui::MessagesAll && pref.fn && !pref.remember);
    assert(ui::messageMode(-1)==ui::MessagesAll && ui::messageMode(4)==ui::MessagesAll);
    int hole=-1;
    for(int i=0;i<ui::menuCount();++i) if(ui::get(i).image=="sandbox_hole") hole=i;
    assert(hole>=0);
    auto& toggle = named(hole,"Black Hole");
    assert(toggle.b && !*toggle.b && &ui::get(hole).items.front()==&toggle);
    testToasts();
    testStartupState(StartupPhase::Ready,1500);
    noclip::setActive(true);
    noclip::tick(1.5,.016f);
    assert(noclip::active());
    testToasts();
    for(int mode : {ui::MessagesAll,ui::NotificationsOnly,ui::HintsOnly,ui::MessagesOff}){
        const bool notifications=mode==0 || mode==1, hints=mode==0 || mode==2;
        *pref.i=mode;
        pref.fn();
        *pref.i=-1;
        settingsm::load();
        assert(*pref.i==mode);
        testToasts();
        util::notify("Flight on");
        util::toast("Mango Menu loaded");
        assert(testToasts()==(notifications?2u:0u));
        assert(ui::runRow(hole,0) && *toggle.b);
        assert(ui::runRow(hole,0) && !*toggle.b);
        assert(testToasts()==(notifications?2u:0u));
        for(int frame=0;frame<120;++frame){
            testBegin();
            noclip::drawHud();
            assert(bool(testStartup(2.,nullptr))==!hints);
            assert(noclip::active());
        }
    }
    ui::Startup muted;
    testBegin(); muted.present(2.,true);
    assert(muted.done && testStartup(2.,nullptr));
    *pref.i=ui::MessagesAll;
    pref.fn();
    muted.present(6.,true);
    assert(testStartup(6.,nullptr));
    noclip::off();
    testStartupState(StartupPhase::Off,0);
    testToasts();
    puts("PASS persistent message modes, black hole actions, silent startup and 480 flight HUD frames");
}
static void checkStartup(){
    using P=StartupPhase;
    ui::Startup welcome;
    double now=2.;
    uint32_t ms=100;
    auto waiting=[&](P phase,bool visible=true,uint32_t step=100){
        now+=.1;
        ms+=step;
        testStartupState(phase,ms);
        testBegin();welcome.present(now,visible);
        assert(testStartup(now,nullptr) && !welcome.done && welcome.since<0);
    };
    // Nothing to draw (or play), even if the front end has a ped and camera.
    for(int i=0;i<120;++i)waiting(P::Loading);
    for(auto phase:{P::NoPed,P::Missing,P::Dead,P::Inactive,P::ScriptCam,P::Handoff,
                    P::Black,P::FadeIn,P::FadeOut,P::Switch,P::Teleport,P::Loading}){
        for(int i=0;i<7;++i)waiting(P::Ready);
        waiting(phase);
    }
    for(int i=0;i<7;++i)waiting(P::Ready);
    waiting(P::Ready,false);
    for(int i=0;i<7;++i)waiting(P::Ready);
    for(int i=0;i<7;++i)waiting(P::OtherPed);
    waiting(P::OtherPed,true,20000);
    for(int i=0;i<6;++i)waiting(P::OtherPed);
    for(int i=0;i<30;++i)waiting(P::OtherPed,true,0);
    now+=8.; // no callbacks during a stall
    for(int i=0;i<8;++i)waiting(P::OtherPed);
    now+=.1;
    testStartupState(P::OtherPed,ms+100);
    testBegin();welcome.present(now,true);
    assert(testStartup(now,L"") && welcome.since==now && testIntroY()<.80f);
    testBegin();welcome.present(now+1.7,true);
    assert(testStartup(now+1.7,L"") && welcome.since==now);
    assert(testSave(L"StartupGameplay.png",1920,1080));
    testBegin();welcome.present(now+4.3,true);
    assert(testStartup(now+4.3,nullptr) && welcome.done);
    testBegin();welcome.present(now+10.,true);
    assert(testStartup(now+10.,nullptr) && welcome.done);
    for(auto scene:{P::JasonShot,P::LuciaShot,P::StoryHandoff}){
        ui::Startup shot;
        auto frame=[&](P phase,bool visible=true,uint32_t step=100){
            now+=.1;ms+=step;
            testStartupState(phase,ms);
            testBegin();shot.present(now,visible);
        };
        for(auto before:{P::LoadingShot,P::InactiveShot,P::FadingShot,P::ScriptCam,P::Black})
            for(int i=0;i<15;++i){frame(before);assert(testStartup(now,nullptr));}
        for(int i=0;i<15;++i){frame(scene,false);assert(testStartup(now,nullptr));}
        for(int i=0;i<15;++i){frame(scene,true,0);assert(testStartup(now,nullptr));}
        frame(P::FadingShot);
        for(int i=0;i<3;++i){frame(scene);assert(testStartup(now,nullptr));}
        frame(scene);
        assert(testStartup(now,L"") && shot.since==now && testIntroY()>.90f);
        const auto started=now;
        for(int i=0;i<17;++i)frame(P::Ready);
        assert(testStartup(now,L"") && shot.since==started && testIntroY()>.90f);
        if(scene==P::JasonShot)assert(testSave(L"Startup.png",1920,1080));
        for(int i=0;i<36;++i)frame(P::Ready);
        assert(shot.done && testStartup(now,nullptr));
    }
    testStartupState(P::Off,0);
    ui::Startup hidden;
    ui::settings.cleanMode=true;
    testBegin();hidden.present(8.,true);
    ui::settings.cleanMode=false;
    hidden.present(9.,true);
    assert(testStartup(9.,nullptr) && hidden.done);
    puts("PASS lower-left startup at story shot or above radar in gameplay, fades, stable player, running clock, focus, sound, clean mode and expiry");
}

static void checkManagerAction(const ui::Item& row) {
    assert(row.key=="Mango Manager" && row.type==ui::Type::Action && row.fn && row.target==-1);
    assert(row.value && !row.value().empty());
    assert((row.value()=="Open")==(i18n::language()=="en-US"));
}

// Exercise the real key handling, settings writer and rendered strings, not just the INI keys.
static void checkMenuLanguage(const std::string& phase) {
    struct Sample { const char* code; const wchar_t *language, *roulette, *next; };
    static constexpr Sample samples[] = {
        {"en-US", L"Language", L"Chaos Roulette", L"Next Event"},
        {"zh-CN", L"语言", L"混乱轮盘", L"下一个事件"},
        {"fr-FR", L"Langue", L"Roulette du chaos", L"Événement suivant"},
        {"de-DE", L"Sprache", L"Chaos-Roulette", L"Nächstes Ereignis"},
        {"es-MX", L"Idioma", L"Ruleta del caos", L"Siguiente evento"},
        {"pt-BR", L"Idioma", L"Roleta do caos", L"Próximo evento"},
        {"ru-RU", L"Язык", L"Рулетка хаоса", L"Следующее событие"},
        {"tr-TR", L"Dil", L"Kaos Ruleti", L"Sonraki Etkinlik"}
    };
    assert(i18n::languages().size()==std::size(samples));
    const bool live=phase=="live";
    tap(ui::hotkey(ui::Hotkey::Menu));
    assert(ui::isOpen() && ui::currentMenu()==0);
    const int page=mangoTarget(0,"Settings");
    const int player=mangoTarget(0,"Player");
    const int appearance=mangoTarget(page,"Appearance");
    const int looks=mangoTarget(0,"Appearance");
    const int funPage=mangoTarget(0,"FUN");
    assert(mango_nav::modern() && looks>0 && player>0 && funPage>0);
    for(int id:{player,looks,funPage})ui::rebuildMenu(id);
    const int studio=mangoTarget(looks,"Outfit Studio");
    const int police=mangoTarget(player,"Police");
    assert(police>0 && mangoTarget(player,"Money")>0);
    const int chaos=mangoTarget(funPage,"Chaos Mode");
    assert(page>0 && player>0 && appearance>0 && studio>0 && chaos>0);
    auto focus=[](const char* key) {
        const auto count=ui::get(ui::currentMenu()).items.size();
        for(size_t i=0;i<count && ui::focused()->key!=key;++i)tap(VK_DOWN);
        assert(ui::focused()->key==key);
    };
    auto selectLanguage=[&] {
        ui::push(page);
        focus("Language");
        assert(!ui::focused()->remember);
    };
    auto check=[&](const Sample& sample) {
        const std::string code=sample.code;
        const bool french=code=="fr-FR", english=code=="en-US";
        printf("Checking %s %s\n",live?"live":"cold",sample.code);
        assert(i18n::language()==code && ui::settings.language==code);
        assert(ui::focused()->key=="Language" && ui::focused()->i && *ui::focused()->i==i18n::languageIndex(code));
        util::Ini file;
        assert(file.load(util::dataDir()+L"settings.ini") && file.get("language")==code);
        // Read through the settings writer's pending cache, even on a slow disk.
        if(live && !english)assert(file.save(util::toWide(code)+L".ini",nullptr));
        auto shown=[&](const char* source) {
            const auto translated=i18n::tr(source);
            if((!english && translated==source) || !testCopy(util::toWide(translated).c_str())) {
                fprintf(stderr,"Missing %s label on page %d: %s\n",sample.code,ui::currentMenu(),source);
                assert(false);
            }
        };
        // Formatted entries need the English reference even in the embedded-only run.
        const auto slots=i18n::tr("%d outfit slots");
        assert(slots.find("%d")!=std::string::npos && (english || slots!="%d outfit slots"));
        if(live && french)capture(L"Mango-FR-Settings");
        if(live && english)capture(L"Mango-EN-Settings");
        assert(testCopy(sample.language) && !testCopy(L"Restart to apply") && !testCopy(L"Kerosene"));
        shown("Appearance");
        if(french) {
            assert(testCopy(L"Français") && testCopy(L"Apparence") && testCopy(L"PARAMÈTRES"));
            assert(testCopy(L"Manette") && testCopy(L"Mises à jour") && testCopy(L"Fermer"));
        }
        if(english)assert(!testCopy(L"Apparence"));
        shown("On-screen Messages");
        focus("On-screen Messages");
        assert(ui::settings.messages==ui::MessagesAll && !ui::focused()->remember);
        for(int mode=3;mode>=0;--mode) {
            tap(VK_LEFT);
            assert(ui::settings.messages==mode && testInBounds());
            const auto value=i18n::tr(ui::focused()->opts.at(mode));
            assert(testCopy(util::toWide(value).c_str()));
            if(live && mode==ui::MessagesOff && (english || french))
                capture(french ? L"Mango-FR-Messages" : L"Mango-EN-Messages");
        }
        focus("Language");
        ui::push(appearance);step();
        shown("Previews");shown("3D Previews");
        ui::pop();ui::pop();
        if(live && french)checkConflictUi(page,true);
        if(live && french)capture(L"Mango-FR-Home");
        else if(live && english)capture(L"Mango-EN-Home");
        else step();
        shown("Player");shown("Vehicles");shown("Weapons");shown("Settings");
        assert(testInBounds());
        if(french) {
            assert(testCopy(L"Joueur") && testCopy(L"Véhicules") && testCopy(L"Armes") && testCopy(L"Paramètres"));
            assert(testCopy(L"Accès rapide") && !testCopy(L"Settings"));
        }
        ui::push(player);
        if(french) {
            if(live)capture(L"Mango-FR-Player");else step();
            assert(testCopy(L"Voler") && testCopy(L"Police") && testCopy(L"Endurance infinie"));
        }
        focus("Police");ui::push(police);step();
        assert(ui::focused()->key=="Clear Wanted Level" && testInBounds());
        assert(testCopy(util::toWide(i18n::tr("Lose Cops")).c_str()));
        if(live && french)capture(L"Mango-FR-Police");
        ui::pop();ui::pop();
        ui::push(looks);step();
        focus("Outfit Studio");
        shown("Outfit Studio");shown("Saved Looks");
        ui::push(studio);step();
        shown("Presets");
        ui::pop();ui::pop();
        if(french) {
            ui::push(mangoTarget(0,"Vehicles"));
            if(live)capture(L"Mango-FR-Vehicles");else step();
            assert(testCopy(L"Réparation instantanée") && testCopy(L"Performances maximales"));
            ui::pop();
        }
        focus("Mango Manager");step();
        checkManagerAction(*ui::focused());
        assert(testInBounds() && testCopy(util::toWide(ui::focused()->value()).c_str()));
        for(const auto* label:{"Physgun & Toolgun","EA Mod & Mobile Ads",
                "CJ replaces Atlas, Ember or the equipped tool. Turn off to restore your look."})
            assert(english || i18n::tr(label)!=label);
        assert(english || i18n::tr("Restore characters/cj.msk from Mango Menu, then enable CJ again.").find("Restore")==std::string::npos);
        ui::push(chaos);step();
        assert(testCopy(sample.roulette) && testCopy(sample.next) && testInBounds());
        ui::pop();
    };
    if(live) {
        assert(i18n::language()=="en-US");
        for(size_t i=1;i<=std::size(samples);++i) {
            selectLanguage();
            tap(VK_RIGHT);
            check(samples[i%std::size(samples)]);
        }
    } else {
        const auto& expected=samples[i18n::languageIndex(phase)];
        assert(phase==expected.code && i18n::language()==phase);
        selectLanguage();
        check(expected);
        if(phase=="en-US") {
            selectLanguage();
            tap(VK_LEFT);
            assert(i18n::language()=="tr-TR" && testCopy(L"Dil"));
            tap(VK_RIGHT);
            assert(i18n::language()=="en-US" && testCopy(L"Language"));
            ui::pop();
            assert(!i18n::setLanguage("invalid") && i18n::language()=="en-US");
            checkConflictUi(page,false);
        }
    }
    printf("PASS language %s redraw, stable row keys, persistence and menu brand\n",phase.c_str());
}

int main(){
    setbuf(stdout,nullptr); CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    g_module=GetModuleHandleW(nullptr);
    checkInstanceCoexistence();
    settingsm::load(); models::load(); buildMenus();
    if (const char* localeTest=std::getenv("MANGO_TEST_MENU_LANGUAGE")) {
        checkMenuLanguage(localeTest);
        finishSettingsWrites();
        return 0;
    }
    ui::rebuildMenu(0);
    checkManagerAction(named(0,"Mango Manager")); // Modern
    checkNavigation();
    checkHotkeyResolution();
    if (ui::underDarner()) {
        for (BOOL alt : {FALSE,TRUE}) {
            ui::onKeyboard(VK_F9,1,0,FALSE,alt,FALSE,FALSE); step();
            assert(ui::keyPressed(VK_F9));
            for (int i=0;i<int(ui::Hotkey::Count);++i) assert(!ui::hotkeyPressed(ui::Hotkey(i)));
            ui::onKeyboard(VK_F9,1,0,FALSE,alt,TRUE,TRUE); step();
        }
        puts("PASS Darner F9 input reaches no Mango hotkey");
    }
    checkStartup();
    checkGameplayMessages();
    printf("layer %s\n",ui::layerName());
    if (const char* expected = std::getenv("MANGO_EXPECT_PORT")) {
        if (!mango_ports::is(expected)) {
            fprintf(stderr, "Expected %s, detected %s\n", expected, mango_ports::current().id);
            return 1;
        }
        printf("PASS port %s\n",expected);
    }
    const bool shadder = mango_ports::is("shadder");
    const int menuKey = shadder ? VK_F4 : VK_F11;
    const int noclipKey = shadder ? VK_HOME : mango_ports::is("nerr") ? VK_F5 : VK_F4;
    assert(ui::hotkey(ui::Hotkey::Menu) == menuKey);
    assert(ui::hotkey(ui::Hotkey::Noclip) == noclipKey);
    bool taken[256] = {};
    for (int n=0; n<int(ui::Hotkey::Count); ++n) {
        auto h=ui::Hotkey(n);
        int key=ui::hotkey(h);
        if (!key) continue;
        assert(key>0 && key<256 && !taken[key]);
        assert(h==ui::Hotkey::ReloadPlugins || !ui::reservedKey(key,nullptr));
        taken[key]=true;
    }
    if (shadder) assert(ui::reservedKey(VK_F11,nullptr));
    if (mango_ports::is("ocean-drive")) assert(ui::reservedKey(VK_F1,nullptr));
    assert(!ui::hotkey(ui::Hotkey::FirstPerson));
    assert(i18n::language()=="en-US");
    assert(updates::enabled());
    assert(updates::status()=="Not checked");
    assert(ui::themeFile(ui::settings.accent)=="mango.ini");
    assert(!ui::isOpen());
    padTest::check();
    tap(ui::hotkey(ui::Hotkey::Menu));assert(ui::isOpen());assert(ui::currentMenu()==0);
    const int updatePage=mangoTarget(mangoTarget(0,"Settings"),"Updates");
    assert(updatePage>=0 && ui::get(updatePage).items.size()==4);
    auto& check=ui::get(updatePage).items[3];
    assert(check.b==&updates::enabled() && !check.remember && check.label=="Release Alerts");
    assert(ui::get(updatePage).items[2].label=="Check Now");
    auto& home=ui::get(0);
    assert(home.items.size()==10);
    assert(home.items.back().type==ui::Type::Link && home.items.back().label=="Made by Lorkydey");
    assert(std::size(mango::contacts)==5);
    assert(!ui::settings.fullHelp);
    const char* expected[]={"Player","Vehicles","Weapons","Loadouts","World","FUN","Settings","Quick Access"};
    for (size_t i=0;i<std::size(expected);++i){const auto& it=home.items.at(i);assert(it.target>0&&it.label==expected[i]);}
    checkManagerAction(home.items.at(std::size(expected))); // Classic
    for(int id=0;id<ui::menuCount();++id)assert(ui::get(id).image!="mx_manager");
    const int playerPage=home.items[0].target;
    auto& quick=ui::get(playerPage);
    const char* rows[]={"Fly","Invincible","Invisible","Infinite Ammo","Infinite Stamina","Focus Max","Heal","Give Armor","Lose Cops","Never Wanted","Money","Outfit Studio","Player Care","Physique","More"};
    assert(quick.items.size()==std::size(rows));
    for(size_t i=0;i<std::size(rows);++i){
        auto& it=quick.items.at(i);
        assert(it.badge!=ui::Badge::NA&&it.label==rows[i]&&it.desc.size()<=52);
        if(i<5) assert(it.type==ui::Type::Toggle && it.b);
        if(it.type==ui::Type::Link)assert(it.target>0);
    }
    const int inventory=home.items.at(2).target;
    assert(quick.items[3].b==ui::get(inventory).items[2].b);
    assert(quick.items[1].b==&player::state().god);
    checkFun();
    checkPlayground();
    checkStore(home.items.at(1).target,inventory);
    checkModAll(inventory);
    checkLoadouts();
    checkGarageRecovery();
    capture(L"Accueil");
    tap(VK_UP);assert(ui::currentMenu()==0);capture(L"Signature");
    tap(VK_RETURN);assert(ui::currentMenu()==home.items.back().target);
    const auto& credits=ui::get(ui::currentMenu());
    assert(credits.image=="mango_credits" && credits.items.size()==5);
    assert(releases::openedContacts.empty());
    const char* addresses[]={"heythomas.dev","github.com/lorkydey","@lorkydey"};
    for (int i=0;i<3;i++) {
        assert(credits.items[i].type==ui::Type::Info && credits.items[i].value()==addresses[i]);
        assert(home.items.back().desc.find(addresses[i])==std::string::npos);
    }
    capture(L"Lorkydey");
    assert(testInBounds() && testCopy(L"Donate") && testCopy(L"Join Discord"));
    const char* labels[]={"Donate","Join Discord"};
    const wchar_t* links[]={L"https://tipeee.com/mangomenu",L"https://discord.gg/SY2AdKmb6F"};
    for(size_t i=0;i<3;++i){
        tap(VK_RETURN);assert(releases::openedContacts.empty());
        tap(VK_DOWN);
    }
    for(size_t i=0;i<std::size(links);++i){
        const auto& row=credits.items.at(3+i);
        assert(row.type==ui::Type::Action && row.fn && row.label==labels[i]);
        assert(ui::focused()==&row && releases::openedContacts.size()==i);
        tap(VK_RETURN);
        assert(releases::openedContacts.size()==i+1 && releases::openedContacts.back()==links[i]);
        assert(ui::currentMenu()==home.items.back().target);
        if(i+1<std::size(links))tap(VK_DOWN);
    }
    tap(VK_BACK);assert(ui::currentMenu()==0);
    assert(releases::openedContacts.size()==2 && !releases::opens);
    tap(VK_DOWN);assert(ui::currentMenu()==0);
    puts("PASS credits, Donate and Join Discord destinations, offline activation and Back");
    tap(VK_RETURN);assert(ui::currentMenu()==playerPage);
    capture(L"Player");
    for(int i=0;i<3;i++)tap(VK_DOWN);
    bool before=*quick.items[3].b;
    tap(VK_RETURN);assert(*quick.items[3].b!=before);
    capture(L"Rapide");tap(VK_RETURN);assert(*quick.items[3].b==before);
    int advanced=quick.items.back().target;
    tap(VK_DOWN);tap(VK_DOWN);checkFocusMax(advanced);
    ui::push(mangoTarget(playerPage,"Outfits"));
    auto studioPage=ui::currentMenu();
    assert(ui::get(studioPage).title=="Outfit Studio");
    assert(byName("Hair & Beauty").target>0 && byName("Tattoos").target>0);
    capture(L"Outfits");checkUnlocks();
    ui::push(byName("Presets").target);
    auto& sets=ui::get(ui::currentMenu()).items;
    assert(sets.size()==8 && sets.front().key=="Restore Outfit");
    assert(sets[1].label=="Robbery" && sets[2].label=="Suit" && sets[3].label=="Vacation");
    for(const auto& row:sets) assert(row.badge!=ui::Badge::NA && row.fn);
    checkFitting();ui::pop();ui::pop();
    ui::push(mangoTarget(playerPage,"Player Care"));
    auto& care=ui::get(ui::currentMenu()).items;
    assert(care.size()==6 && care[5].b==quick.items[4].b);
    testCare();care[0].fn();assert(testCare()==63);
    for(int i=1;i<=5;i++){assert(care[i].b); *care[i].b=true;}
    // Continue the simulated clock after the menu tests, even when they
    // run past the old hard-coded 100 s mark.
    t+=1.;player::tick(t);assert(testCare()==63);
    t+=.1;player::tick(t);assert(testCare()==0);
    for(int i=1;i<=5;i++) *care[i].b=false;
    t+=.9;player::tick(t);assert(testCare()==0);
    capture(L"PlayerCare");ui::pop();
    printf("PASS seven pairs of outfits, instant cleanup, care timing, stamina sync\n");
    checkPhysique(playerPage);
    ui::push(advanced);
    int movement=mangoTarget(advanced,"Movement");assert(movement>0);
    assert(ui::get(movement).items[0].b==quick.items[0].b);
    ui::push(movement);capture(L"Vol");ui::pop();
    enterRow(advanced,0);capture(L"Profil");checkCriminalProfile();ui::pop();ui::pop();
    ui::push(mangoTarget(playerPage,"Money"));capture(L"Argent");ui::pop();
    tap(VK_BACK);assert(ui::currentMenu()==0);
    tap(VK_DOWN);tap(VK_RETURN);assert(ui::currentMenu()==home.items[1].target);
    checkCarHack();capture(L"Vehicles");tap(VK_DOWN);tap(VK_DOWN);tap(VK_RETURN);
    int sp=ui::currentMenu();int cat=-1;
    for(int i=0;i<ui::menuCount();i++)if(ui::get(i).image=="vehicle_category")cat=i;
    int groups=0;std::set<std::string> gallery;
    assert(ui::get(sp).items[0].key=="Search All Vehicles");
    enterRow(sp,0);
    const int allPage=ui::currentMenu();
    std::set<std::string> allImages;
    for(const auto& row:ui::get(allPage).items)if(!row.mangoImage.empty())allImages.insert(row.mangoImage);
    assert(allImages.size()==327);
    ui::get(allPage).filter="avion de chasse";ui::refresh();
    assert(ui::get(allPage).items.back().mangoImage=="cars/lazer");
    ui::pop();
    assert(ui::get(sp).items[1].key=="Aircraft");
    enterRow(sp,1);
    std::set<std::string> air;
    for(const auto& row:ui::get(ui::currentMenu()).items) air.insert(row.mangoImage);
    assert(air.size()==23 && air.count("cars/lazer") && air.count("cars/crake") && air.count("cars/valkyrie"));
    for (size_t i=0; i<air.size() && ui::get(ui::currentMenu()).items[i].mangoImage!="cars/lazer"; ++i) tap(VK_DOWN);
    capture(L"Aircraft");
    tap(VK_NEXT);tap(VK_NEXT);tap(VK_NEXT);capture(L"AircraftOrbit");
    tap(VK_TAB);capture(L"AircraftZoom");
    tap(VK_TAB);tap(VK_TAB);capture(L"AircraftCompare");tap(VK_TAB);
    for(size_t i=0;i+2<=air.size();++i) {
        auto& menu=ui::get(ui::currentMenu());
        tap(VK_UP);
        if(menu.items[air.size()-2-i].mangoImage=="cars/valkyrie") { capture(L"Helicopter");break; }
        if(i+2>=air.size()) break;
    }
    ui::pop();
    assert(ui::get(sp).items[2].key=="Special Builds");
    enterRow(sp,2);
    auto& builds=ui::get(ui::currentMenu()).items;
    printf("gallery %zu extra presets\n",builds.size());
    assert(builds.size()==60);
    for(const auto& row:builds)assert(row.galleryBase && row.fn && allImages.count(row.mangoImage));
    capture(L"SpecialBuilds");ui::pop();
    bool shared=false;
    for(const auto& row:ui::get(sp).items)if(row.key=="Car Hack") shared=row.b==&vnokey::enabled() && !row.remember;
    assert(shared);
    int j=0;
    for(const auto& it:ui::get(sp).items){
        if(it.type==ui::Type::Link&&it.target==cat) {
            enterRow(sp,j);
            if(!groups){tap(VK_DOWN);capture(L"Garage");}
            if(it.label=="Planes" || it.label=="Helicopters") {
                assert(it.galleryVehicle && it.mangoImage==ui::galleryGroup(it.label));
                bool found=false;
                for(const auto& row:ui::get(cat).items)
                    if(row.mangoImage==(it.label=="Planes"?"cars/lazer":"cars/polmav")) found=true;
                assert(found);
            }
            for(auto& row:ui::get(cat).items)if(row.mangoImage.size())gallery.insert(row.mangoImage);
            ui::pop();++groups;
        }++j;
    }
    printf("gallery %zu vehicles, %d groups\n",gallery.size(),groups);
    assert(gallery.size()==327&&groups==17);
    for (const auto& key : gallery) { assert(key.rfind("cars/",0)==0 && key.find("..")==std::string::npos); }
    ui::pop();ui::pop();enterRow(0,2);assert(ui::currentMenu()==inventory);enterRow(inventory,0);
    int offer=ui::currentMenu();
    checkWeaponGroups(inventory,offer);
    for(size_t i=0;i<ui::get(offer).items.size();i++)if(ui::get(offer).items[i].type==ui::Type::Link){enterRow(offer,(int)i);break;}
    assert(ui::currentMenu()!=offer);auto& catitems=ui::get(ui::currentMenu()).items;
    assert(catitems.size()==3);for(const auto& row:catitems)assert(row.mangoImage.size()==14);
    capture(L"Inventaire");
    tap(VK_PRIOR);tap(VK_PRIOR);tap(VK_PRIOR);capture(L"CounterOrbit");
    ui::pop();
    int melee=mangoTarget(offer,"Melee");
    assert(melee>=0);
    for(size_t i=0;i<ui::get(offer).items.size();i++) {
        const auto& row=ui::get(offer).items[i];
        if(row.key=="Melee"){
            assert(row.mangoImage=="groups/melee");
            enterRow(offer,int(i));break;
        }
    }
    assert(ui::currentMenu()==melee && ui::get(melee).items.size()==1);
    assert(ui::get(melee).items[0].mangoImage=="items/29E48687");
    capture(L"Melee");ui::pop();ui::pop();ui::pop();assert(ui::currentMenu()==0);
    enterRow(0,4);enterRow(ui::currentMenu(),0);capture(L"Meteo");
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
    ui::pop();ui::pop();enterRow(0,6);
    ui::push(updatePage); capture(L"Updates");ui::pop();
    *check.b=false;check.fn();
    settingsm::load();assert(!updates::enabled());
    *check.b=true;check.fn();
    settingsm::load();assert(updates::enabled());
    util::Ini savedUpdates;
    savedUpdates.load(util::dataDir()+L"settings.ini");
    assert(savedUpdates.geti("mango_auto_update",1)==0);
    puts("PASS release alerts only, saved opt-out and no install controls");
    vnokey::setEnabled(true);
    vnokey::watch(Vehicle{101,0});
    auto& storm=named(mangoTarget(0,"FUN"),"Meteor Shower");
    *storm.b=true;
    invoke("Turn Everything Off");assert(!vnokey::enabled() && !*storm.b);
    vnokey::tick(util::now()+10);assert(testCar(1)==0);testCar(0);
    printf("PASS master switch stops automatic car access\n");
    checkWorldReset();
    checkMenuPause();
    checkUpstreamFixes();
    testWardSync();
    checkLayout(); checkStudio(); checkOrbit(); checkStreaming();
    while (ui::currentMenu()!=0) ui::pop();
    tap(VK_UP); // Vehicles -> Player
    assert(!updates::hasAlert() && home.items.front().key=="Player");
    updates::openRelease();
    testToasts();
    updates::tick(0);
    for (int i=0; i<200 && !updates::hasAlert(); ++i) {
        updates::tick(6+i*.01);
        Sleep(5);
    }
    assert(updates::hasAlert() && home.items.size()==11);
    assert(testToasts()==0); // Keep the new version in F11 without a startup popup.
    assert(home.items.front().key=="New update available" && home.items.front().type==ui::Type::Action);
    assert(home.items.front().value()=="v1.1.0-beta.30" && home.items[1].key=="Player");
    assert(home.items.front().desc=="MangoMenu-1.1.0-beta.30-win64.zip  →  mods/MangoMenu.asi");
    assert(home.items.back().key==mango::byline);
    capture(L"ReleaseAvailable");
    tap(VK_RETURN);assert(ui::currentMenu()==playerPage); // async check did not steal selection
    tap(VK_BACK);tap(VK_UP);
    tap(ui::hotkey(ui::Hotkey::Menu));tap(ui::hotkey(ui::Hotkey::Menu));
    capture(L"ReleaseSelected");assert(testInBounds());
    assert(releases::opens==0);
    tap(VK_RETURN);
    assert(releases::opens==1 && releases::opened=="v1.1.0-beta.30");
    tap(VK_RETURN);assert(releases::opens==1);
    updates::enabled()=false;
    updates::tick(10);
    assert(!updates::hasAlert() && home.items.size()==10);
    tap(VK_RETURN);assert(ui::currentMenu()==playerPage);
    tap(VK_BACK);updates::enabled()=true;
    puts("PASS menu release link, focus, manual activation, duplicate guard and opt-out");
    tap(ui::hotkey(ui::Hotkey::Menu));assert(!ui::isOpen());
    checkMangoExpansion();
    {
        namespace store=mango_manager_store;
        const auto dir=util::dataDir();
        const auto page=mangoTarget(0,"FUN");
        assert(page>0 && util::fileExists(dir+L"manager.ini") && !mango_manager::overlayOpen());
        mango_studio::Request q;
        assert(mango_studio::parse("1 I 5",q) && q.part=='I' && q.idle==5);
        assert(mango_studio::parse("0 E 3 300",q) && q.part=='E' && q.mood==3 && q.seconds==300);
        assert(mango_studio::parse("1 A 4 5 1 300",q) && q.who==1 && q.idle==5 && q.mood==1 && q.seconds==300);
        assert(mango_studio::parse("0 F head_h=12 jaw_w=-3",q) && q.edits.at("face.jaw_w")==-3);
        assert(mango_studio::parse("0 B biceps=150",q) && q.edits.size()==1);
        assert(mango_studio::parse("1 W ABCD0123",q) && q.item==0xABCD0123u);
        for(auto bad:{"0 G 0","0 G 4","0 G 5","1 A 5 0 0 0","1 I 1 1","0 E 5 1","1 E 1 301","1 A -1 0 0 0","1 A 0 0 4 301","0 B biceps=-7 biceps=0","0 F ears=101",
                      "0 F","1 W 12345678X","1 W 00000000","0 B invalid=1!","0 A 1 6 3 2","2 A 0 0 0 0"})
            assert(!mango_studio::parse(bad,q));
        store::State defaults{}, parsed{};
        auto encoded=store::storage::encode(defaults), legacy=encoded;
        constexpr auto wheel=mango_manager::FavoritesWheel;
        for(auto key:{"super_speed=","dont_stop_driving="})
            for(size_t p;(p=legacy.find(key))!=legacy.npos;)legacy.erase(p,legacy.find('\n',p)-p+1);
        assert(store::storage::parse(legacy,parsed) && parsed.hasWheel);
        assert(!parsed.enabled[0][mango_manager::SuperSpeed] && !parsed.enabled[0][mango_manager::DontStopDriving]);
        assert(!store::storage::parse(legacy+"super_speed=1\r\n",parsed));
        for(size_t p;(p=legacy.find("favorites_wheel="))!=legacy.npos;)legacy.erase(p,legacy.find('\n',p)-p+1);
        assert(store::storage::parse(legacy,parsed) && !parsed.hasWheel);
        assert(store::storage::encode(parsed)==encoded);
        assert(!store::storage::parse(legacy+"favorites_wheel=1\r\n",parsed));
        store::storage::legacyWheel=true;
        assert(store::storage::parse(legacy,parsed) && parsed.enabled[0][wheel] && !parsed.enabled[1][wheel]);
        assert(store::storage::parse(encoded,parsed) && parsed.hasWheel && !parsed.enabled[0][wheel]);
        store::storage::legacyWheel=false;
        for(size_t p;(p=legacy.find("cj="))!=legacy.npos;)legacy.erase(p,6);
        assert(store::storage::parse(legacy,parsed));
        assert(store::storage::encode(parsed)==encoded);
        assert(!store::storage::parse(legacy+"cj=1\r\n",parsed));
        assert(!store::storage::parse(encoded+"cj=0\r\n",parsed));
        assert(!store::storage::parse(encoded.substr(0,encoded.size()-6),parsed));
        assert(!store::storage::parse(encoded+"invalid=1\r\n",parsed));
        assert(parsed.enabled[0][6] && !parsed.enabled[1][6] && parsed.enabled[2][6] && parsed.enabled[3][6]);
        if(!ui::isOpen())ui::open();
        while(ui::currentMenu()>0)ui::pop();
        // The offline host has no companion. Keep the player on the same row
        // instead of falling through to an embedded module list.
        for(size_t n=home.items.size();n && ui::focused()->key!="Mango Manager";--n)tap(VK_DOWN);
        checkManagerAction(*ui::focused());
        tap(VK_RETURN);
        double now=999900.;
        // A headless host has no foreground game window. Let its bounded
        // activation request expire before checking that controls are free.
        const auto deadline=GetTickCount64()+1500;
        while(mango_manager::overlayOpen() && GetTickCount64()<deadline){
            Sleep(20);
            mango_manager::tick(now+=.02);
        }
        assert(ui::isOpen() && ui::currentMenu()==0 && !mango_manager::overlayOpen());
        checkManagerAction(*ui::focused());
        // Exercise the same manager.ini handoff used by the desktop and overlay.
        auto moduleChange=[&](int profile,int module,bool enabled){
            assert(store::setModule(profile,module,enabled));
            mango_manager::tick(now+=2.);
            assert(store::load().enabled[profile][module]==enabled);
        };
        auto profileChange=[&](int profile){
            assert(store::setProfile(profile));
            mango_manager::tick(now+=2.);
            assert(store::load().profile==profile);
        };
        auto has=[&](const char* key){
            for(const auto& row:ui::get(page).items)if(row.key==key)return true;
            return false;
        };
        for(auto mod:{mango_manager::SuperSpeed,mango_manager::DontStopDriving}) {
            const char* title=mod==mango_manager::SuperSpeed?"Super Speed":"Don't Stop Driving";
            assert(!has(title) && !mango_manager::enabled(mod));
            moduleChange(0,mod,true);
            assert(has(title) && mango_manager::enabled(mod));
            mango_manager::inGameControls(mod);
            assert(ui::currentMenu()==mangoTarget(page,title));
            ui::pop();
            moduleChange(0,mod,false);
            assert(!has(title) && !mango_manager::enabled(mod));
        }
        const char* ids[]={"Nextbots","Physgun","Chaos Roulette","Playground","Become Atlas","EA Mod","Become CJ"};
        static_assert(std::size(ids)==mango_manager::FavoritesWheel);
        for(int i=0;i<int(std::size(ids));++i){
            auto module=mango_manager::Module(i);
            assert(has(ids[i]) && mango_manager::enabled(module));
            moduleChange(0,i,false);
            assert(!has(ids[i]) && !mango_manager::enabled(module));
            moduleChange(0,i,true);
            assert(has(ids[i]) && mango_manager::enabled(module));
        }
        assert(!mango_manager::enabled(wheel) && !has("Favorites Wheel"));
        moduleChange(0,wheel,true);
        assert(ui::settings.favoritesWheel && store::load().enabled[0][wheel]);
        settingsm::load();assert(ui::settings.favoritesWheel);
        mango_manager::inGameControls(wheel);
        const int wheelPage=ui::currentMenu();
        assert(wheelPage>0);
        assert(named(wheelPage,"Favorites").target==mangoTarget(mangoTarget(0,"Quick Access"),"Favorites"));
        assert(named(wheelPage,"Pin an Option").fn && named(wheelPage,"Hotkeys").fn);
        profileChange(1);
        assert(!ui::settings.favoritesWheel && !mango_manager::enabled(wheel));
        assert(store::load().enabled[0][wheel]);
        checkManagerAction(*ui::focused());
        ui::pop();
        profileChange(0);
        assert(ui::settings.favoritesWheel && mango_manager::enabled(wheel));
        HANDLE busy=CreateFileW((dir+L"manager.lock").c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,0,nullptr);
        assert(busy!=INVALID_HANDLE_VALUE);
        mango_manager::setWheelEnabled(false);
        assert(ui::settings.favoritesWheel && mango_manager::enabled(wheel));
        CloseHandle(busy);
        mango_manager::setWheelEnabled(false);
        assert(!ui::settings.favoritesWheel && !store::load().enabled[0][wheel]);
        const int cj=mango_manager::CJ;
        mango_manager::inGameControls(cj);
        assert(ui::currentMenu()>0);
        auto skin=byName("Become CJ");
        *skin.b=true;skin.fn();
        assert(*skin.b);
        named(page,"Become Atlas").fn();
        assert(!*skin.b && named(page,"Become Atlas").value()=="ACTIVE");
        *skin.b=true;skin.fn();
        assert(*skin.b && named(page,"Become Atlas").value().empty());
        auto chaos=named(page,"Chaos Roulette"),pay=named(page,"EA Mod");
        *chaos.b=true;chaos.fn();*pay.b=true;pay.fn();
        assert(*chaos.b && *pay.b);
        profileChange(1);
        assert(!store::setModule(0,0,false));
        for(auto id:ids)assert(!has(id));
        assert(!*skin.b && !*chaos.b && !*pay.b);
        checkManagerAction(*ui::focused());
        ui::pop();
        assert(has("Stop All") && has("Meteor Shower"));
        // Simulate an inaccessible resource without deleting or changing it.
        HANDLE held=CreateFileW((dir+L"characters\\cj.msk").c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
        assert(held!=INVALID_HANDLE_VALUE);
        assert(!has("Become CJ") && !store::load().enabled[1][cj]);
        const auto problem=fun::skinIssue();
        assert(problem && std::string(problem).find("cj.msk")!=std::string::npos);
        moduleChange(1,cj,true);
        assert(!has("Become CJ") && !mango_manager::enabled(mango_manager::CJ));
        mango_manager::inGameControls(cj);
        assert(ui::currentMenu()==0);
        CloseHandle(held);
        moduleChange(1,cj,false);
        moduleChange(1,cj,true);
        assert(has("Become CJ") && !*named(page,"Become CJ").b);
        moduleChange(1,cj,false);
        assert(!has("Become CJ") && !store::load().enabled[1][cj]);
        profileChange(2);
        assert(has("Nextbots")&&has("Toolgun")&&has("Playground")&&!has("Chaos Roulette"));
        profileChange(0);
        for(auto id:ids)assert(has(id));
        ui::close();
        puts("PASS Mango Manager / F11 action, eight live module gates, legacy settings, live stop, CJ conflict, missing asset guard and retry");
    }
    mango::Debit d;
    assert(!d.confirm(300,300,0,20000));assert(!d.confirm(300,0,0,20000));assert(!d.confirm(300,100,1,20000));
    assert(!d.confirm(300,100,6,20000));assert(!d.confirm(300,200,7,20000));
    assert(!d.confirm(200,100,8,20000));assert(d.confirm(200,100,9,20000));assert(!d.confirm(200,100,10,20000));
    printf("PASS menu open + close, Noclip, EN, 10 tabs, 15 player controls, ammo toggle, linked shortcuts, navigation, vehicle and item metadata, debit guard\n");
    finishSettingsWrites();
    return 0;
}
