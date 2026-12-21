// Standalone MSVC test for Mango's vehicle tracker logic. The SDK and engine are offline stubs.
// Always include the live implementation and real production headers + generated preset table.
#include "../src/trackers.cpp"
#include <stdexcept>

namespace sim {
constexpr uint64_t removeNative=0xBAF45734DD937C4Eull;
constexpr uint32_t slot=0x8C570222u, unknown=0xDEADC0DEu, unrelated=0x4711ACEDu;
constexpr uint32_t known[]={0x8BC8BE8Du,0x3A402C7Eu,0xBCD8A25Fu,0x6CFDDD3Eu,0x2147F71Cu};
constexpr uint32_t trackedPreset=0x003B3671u, cleanPreset=0x00122244u;
bool allowed(uint64_t id) { return id==slot || std::find(std::begin(known),std::end(known),id)!=std::end(known); }
#define CHECK(condition) do { if(!(condition)) throw std::runtime_error(std::string(#condition)+" (line "+std::to_string(__LINE__)+")"); } while(0)
struct Car {
    bool live=true, spawned=true, loaded=true, readable=true, fallback=false, viaParts=false, viaItems=false;
    bool refuses=false, staleEmpty=false;
    uint32_t item=0;
    int cleared=0, swaps=0, calls=0;
    std::vector<uint32_t> presets;
};
std::map<uint64_t, Car> cars;
Vehicle current={};
double timeNow=0;
bool native=true;
int alerts=0;
std::vector<uint64_t> badIds;
uint64_t id=0;
Vehicle add(uint32_t item,bool spawned=true) {
    Vehicle v{++id,1};
    auto& c=cars[v.a]; c.item=item; c.spawned=spawned; return v;
}
Car& car(Vehicle v) { CHECK(v.valid() && cars.count(v.a) && cars.at(v.a).live && v.b==1); return cars.at(v.a); }
void advance(double seconds) {
    int frames=int(std::round(seconds*50));
    for (int i=0;i<frames;++i) {
        timeNow+=.02;
        vtrackers::tick(timeNow);
    }
}
void reset() {
    current={}; cars.clear(); vtrackers::enabled()=false;
    advance(.1); // expire all destroyed vehicles
    vtrackers::enabled()=true; native=true; alerts=0; badIds.clear();
}
}
namespace game {
Vehicle vehicle(){return sim::current;}
bool exists(const Entity& v) { return v.valid() && v.b==1 && sim::cars.count(v.a) && sim::cars.at(v.a).live; }
uint64_t modelOf(const Entity& v){ return exists(v) ? 301 : 0; }
bool spawnedByKerosene(const Entity& v){return exists(v) && sim::car(v).spawned;}
bool nativeOk(uint64_t id){ return sim::native && id==sim::removeNative; }
}
namespace vh {
void remove(uint64_t native, Vehicle v, uint64_t item) {
    CHECK(native==sim::removeNative && sim::native);
    auto& c=sim::car(v); ++c.calls;
    if(!sim::allowed(item)) {sim::badIds.push_back(item); return;}
    if(c.loaded && c.item!=0 && !c.refuses && item==c.item) { c.item=0; ++c.cleared; }
}
}
namespace vmods {
bool inspect(const Entity& v, Info* out) {
    if(!game::exists(v) || !sim::car(v).loaded) return false;
    *out={}; out->entity=v.a; out->vehicle=v.a; out->comp=v.a; return true;
}
bool slot(const Info& info, uint32_t hash, uint32_t* out) {
    CHECK(hash==sim::slot);
    auto& c=sim::car({info.vehicle,1});
    if(!c.readable || !c.loaded) return false;
    *out=c.staleEmpty ? 0u : c.item; return true;
}
bool parts(const Info& info, std::vector<Part>* out) {
    auto& c=sim::car({info.vehicle,1}); out->clear();
    if(!c.loaded || !c.viaParts) return false;
    out->push_back({91,sim::unrelated});
    if(c.item) out->push_back({92,c.item}); return true;
}
}
namespace vshop {
int64_t readSlot(const Vehicle& v, uint32_t hash) {
    CHECK(hash==sim::slot);
    vmods::Info info; uint32_t item=0;
    if(vmods::inspect(v,&info) && vmods::slot(info,hash,&item)) return item;
    auto& c=sim::car(v);
    if(!c.loaded || !c.fallback || c.item==hash || c.item==UINT32_MAX) return -1;
    return int64_t(c.item);
}
}
namespace vpresets {
std::vector<uint32_t> possible(const Vehicle& v) {
    auto& c=sim::car(v); return c.loaded?c.presets:std::vector<uint32_t>{};
}
std::vector<uint32_t> items(const Vehicle& v) {
    auto& c=sim::car(v);
    if(!c.loaded || !c.viaItems) return {};
    return c.item ? std::vector<uint32_t>{sim::unrelated,c.item} : std::vector<uint32_t>{sim::unrelated};
}
bool bodyless(uint32_t){return false;}
bool apply(const Vehicle& v,uint32_t preset) {
    auto& c=sim::car(v); ++c.swaps; CHECK(preset==sim::cleanPreset); c.item=0; return true;
}
}
namespace models {
const Model* find(Kind, uint64_t){return nullptr;}
std::string vehicleName(const Model&){return "fixture";}
}
namespace i18n { std::string tr(std::string_view s){return std::string(s);} }
namespace util {
double now(){return sim::timeNow;}
uint32_t joaat(const char*){return 0;}
std::string fmt(const char* f,...) {
    char buf[1024]{}; va_list a; va_start(a,f); vsnprintf(buf,sizeof(buf),f,a); va_end(a);
    return buf;
}
void log(const char*,...) {}
void notify(const char*,...){ ++sim::alerts; }
}
int main() {
    using namespace sim;
    int passed=0,failed=0;
    auto test=[&](const char* name, auto run) {
        try {
            reset(); run();
            if(!badIds.empty()) throw std::runtime_error(util::fmt("remove called with unrecognized 0x%08llX",badIds.front()));
            ++passed; printf("PASS %s\n",name);
        } catch(const std::exception& e){++failed; printf("FAIL %s -- %s\n",name,e.what());}
    };
    test("preset fixture is real",[]{
        CHECK(vtrackers::presetHasTracker(trackedPreset));
        CHECK(!vtrackers::presetHasTracker(cleanPreset));
    });
    test("tracker item and slot classification",[]{
        for (auto k:known) CHECK(vtrackers::isTrackerPart(0,k));
        CHECK(vtrackers::isTrackerPart(slot,unknown));
        CHECK(!vtrackers::isTrackerPart(unrelated,unknown));
        CHECK(!vtrackers::isTrackerPart(0,0));
    });
    test("known IDs, five distinct watched vehicles",[]{
        for (auto k:known) {
            Vehicle v=add(k);
            CHECK(vtrackers::status(v)=="Fitted");
            vtrackers::watch(v,false);
        }
        advance(6);
        for (auto& pair:cars) {auto& c=pair.second; CHECK(c.item==0 && c.cleared==1 && c.swaps==0);}
    });
    test("spawn without readable kit or slot until +0.9s",[]{
        auto v=add(known[0]); auto& c=car(v); c.loaded=false;
        vtrackers::watch(v,false); advance(.9);
        CHECK(c.cleared==0); c.loaded=true; advance(6);
        CHECK(c.cleared==1 && c.swaps==0 && vtrackers::status(v)=="None");
    });
    test("initially empty, fitted later at +3s",[]{
        auto v=add(0); auto& c=car(v);
        vtrackers::watch(v,false); advance(3); c.item=known[2]; advance(5);
        CHECK(c.cleared==1);
    });
    test("part list is the only evidence",[]{
        auto v=add(known[1]); auto& c=car(v); c.readable=false; c.viaParts=true;
        CHECK(vtrackers::look(v).item==known[1]);
        vtrackers::watch(v,true); advance(6); CHECK(c.cleared==1);
    });
    test("preset mod items are the only evidence",[]{
        auto v=add(known[2]); auto& c=car(v); c.readable=false; c.viaItems=true;
        CHECK(vtrackers::look(v).item==known[2]);
        vtrackers::watch(v,true); advance(6); CHECK(c.cleared==1);
    });
    test("shop fallback is the only evidence",[]{
        auto v=add(known[3]); auto& c=car(v); c.readable=false; c.fallback=true;
        CHECK(vtrackers::look(v).item==known[3]);
        vtrackers::watch(v,true); advance(6); CHECK(c.cleared==1);
    });
    test("unknown slot value never forwarded to native",[]{
        auto v=add(unknown); auto& c=car(v);
        vtrackers::watch(v,true); advance(8); CHECK(c.item==unknown && c.swaps==0);
    });
    test("unreadable sentinel never forwarded to native",[]{
        auto v=add(UINT32_MAX); vtrackers::watch(v,true); advance(8);
    });
    test("unrelated street car, no automatic changes",[]{
        auto target=add(known[0]); auto other=add(known[1],false); current=other;
        vtrackers::watch(target,true); advance(15);
        CHECK(car(target).cleared==1);
        CHECK(car(other).calls==0 && car(other).swaps==0);
    });
    test("fixed saved version resists removal, keeps preset",[]{
        auto v=add(known[2]); auto& c=car(v); c.refuses=true; c.presets={trackedPreset,cleanPreset};
        vtrackers::watch(v,true,"Saved"); advance(15);
        CHECK(c.calls>0 && c.item==known[2] && c.swaps==0);
    });
    test("plain car, tracker survives removal and clean preset is available",[]{
        auto v=add(known[2]); auto& c=car(v); c.refuses=true; c.presets={trackedPreset,cleanPreset};
        vtrackers::watch(v,false); advance(10);
        CHECK(c.calls>0 && c.item==0 && c.swaps==1);
    });
    test("persistent re-fit cannot replace a previously clean kit",[]{
        auto v=add(0); auto& c=car(v); c.presets={trackedPreset,cleanPreset};
        vtrackers::watch(v,false); advance(1);
        CHECK(c.calls==0 && vtrackers::status(v)=="None");
        c.item=known[2]; c.refuses=true; advance(15);
        CHECK(c.calls>0 && c.swaps==0 && c.item==known[2]);
    });
    test("four refusals stop automatic retries on an occupied car",[]{
        auto v=add(known[2]); auto& c=car(v); c.refuses=true; current=v;
        vtrackers::watch(v,true); advance(3);
        CHECK(c.calls==4*int(std::size(known)+1) && c.swaps==0);
        const int before=c.calls;
        c.readable=false; advance(5); c.readable=true; advance(60);
        CHECK(c.calls==before && c.item==known[2]);
        // A new manual request must work even when the last automatic one failed.
        c.refuses=false; vtrackers::watch(v,true,"Manual",true); advance(3);
        CHECK(c.cleared==1 && alerts==1);
    });
    test("a clean read rearms automatic checks after four refusals",[]{
        auto v=add(known[1]); auto& c=car(v); c.refuses=true; current=v;
        vtrackers::watch(v,true); advance(8);
        CHECK(c.calls==4*int(std::size(known)+1));
        c.item=0; advance(4); c.refuses=false; c.item=known[1]; advance(4);
        CHECK(c.cleared==1 && c.swaps==0);
    });
    test("a new tracker on the same ride can still be removed",[]{
        auto v=add(known[1]); auto& c=car(v); c.refuses=true; current=v;
        vtrackers::watch(v,true); advance(8);
        CHECK(c.calls==4*int(std::size(known)+1));
        c.refuses=false; c.item=known[3]; advance(4);
        CHECK(c.cleared==1 && c.swaps==0);
    });
    test("a refusal does not block the next ride or a later re-entry",[]{
        auto first=add(known[0]); auto& c=car(first); c.refuses=true; current=first;
        vtrackers::watch(first,true); advance(8);
        CHECK(c.calls==4*int(std::size(known)+1));
        current=add(known[0]); advance(4);
        CHECK(car(current).cleared==1);
        current=first; c.refuses=false; advance(4);
        CHECK(c.cleared==1 && c.swaps==0);
    });
    test("plain car, unconfirmed slot cannot trigger a swap",[]{
        auto v=add(unknown); auto& c=car(v); c.presets={trackedPreset,cleanPreset};
        vtrackers::watch(v,false); advance(20);
        CHECK(c.item==unknown && c.swaps==0 && vtrackers::status(v)=="?");
    });
    test("plain car, first positive read after unreadable slot",[]{
        auto v=add(0); auto& c=car(v); c.readable=false; c.presets={trackedPreset,cleanPreset};
        vtrackers::watch(v,false); advance(2);
        // Initial streamed kit may have prompted blind calls but never had a tracker.
        CHECK(c.swaps==0);
        c.readable=true; c.item=known[2]; advance(8);
        CHECK(c.cleared==1 && c.swaps==0);
    });
    test("stale empty slot, fitted parts show tracker",[]{
        auto v=add(known[3]); auto& c=car(v); c.staleEmpty=true; c.viaParts=true;
        vtrackers::watch(v,true); advance(4);
        CHECK(c.cleared==1 && c.swaps==0);
    });
    test("unrelated car erroneously queued for automatic treatment",[]{
        auto v=add(known[1],false); current=v;
        vtrackers::watch(v,false); advance(15);
        CHECK(car(v).calls==0 && car(v).swaps==0);
    });
    test("spawn identity lost while queued",[]{
        auto v=add(known[1]); current=v;
        vtrackers::watch(v,false); car(v).spawned=false; advance(15);
        CHECK(car(v).calls==0 && car(v).swaps==0);
    });
    test("many jobs, bounded native calls and no starvation",[]{
        for(unsigned n=0;n<40;++n) vtrackers::watch(add(known[n%5]),true);
        advance(.08); int total=0;
        for(int i=0;i<50;++i) {
            advance(.02); int removed=0;
            for(const auto& p:cars) removed+=p.second.cleared;
            CHECK(removed-total<=2); total=removed;
        }
        CHECK(total==40);
    });
    test("disabled before watch",[]{
        auto v=add(known[1]); current=v; vtrackers::enabled()=false;
        vtrackers::watch(v,false); advance(12);
        CHECK(car(v).calls==0 && car(v).swaps==0);
    });
    test("disabled after queuing, before first tick",[]{
        auto v=add(known[2]); vtrackers::watch(v,false); vtrackers::enabled()=false; advance(6);
        CHECK(car(v).calls==0 && car(v).swaps==0);
        vtrackers::enabled()=true; advance(6); CHECK(car(v).calls==0);
    });
    test("disabled after initial removal, auto recheck cancelled",[]{
        auto v=add(known[3]); auto& c=car(v); vtrackers::watch(v,true); advance(1); CHECK(c.cleared==1);
        int n=c.calls; vtrackers::enabled()=false; c.item=known[3]; advance(12); CHECK(c.calls==n);
    });
    test("manual street car, automatic setting off",[]{
        auto v=add(known[0],false); current=v; vtrackers::enabled()=false;
        vtrackers::watch(v,true,"Manual",true); advance(6);
        CHECK(car(v).cleared==1 && car(v).swaps==0 && alerts>0);
    });
    test("re-fit on manually treated street car at +1s",[]{
        auto v=add(known[2],false); current=v;
        vtrackers::watch(v,true,"Manual",true); advance(1); CHECK(car(v).cleared==1);
        car(v).item=known[1]; advance(5); CHECK(car(v).cleared==2 && car(v).swaps==0);
    });
    test("late re-fit on occupied spawned car at +10s",[]{
        auto v=add(known[1]); current=v;
        vtrackers::watch(v,true); advance(10); CHECK(car(v).cleared==1);
        car(v).item=known[3]; advance(6); CHECK(car(v).cleared==2 && car(v).swaps==0);
    });
    test("re-entry after 90s, another car in use meanwhile",[]{
        auto v=add(known[1]); current=v;
        vtrackers::watch(v,true); advance(10); CHECK(car(v).cleared==1);
        auto other=add(known[0],false); current=other; advance(90);
        car(v).item=known[2]; current=v; advance(6);
        CHECK(car(v).cleared==2 && car(v).swaps==0);
        CHECK(car(other).calls==0 && car(other).swaps==0);
    });
    test("continuously occupied spawn, re-fit at +60s",[]{
        auto v=add(known[2]); auto& c=car(v); current=v;
        vtrackers::watch(v,true); advance(60); CHECK(c.cleared==1);
        c.item=known[1]; advance(4); CHECK(c.cleared==2 && c.swaps==0);
    });
    test("invalid from start, destroyed while queued",[]{
        auto v=add(known[1]); auto& c=car(v);
        vtrackers::watch({},false); vtrackers::watch(v,false); c.live=false;
        advance(8); CHECK(c.calls==0 && c.swaps==0 && vtrackers::status(v).empty());
        c.live=true; advance(6); CHECK(c.calls==0);
    });
    test("unavailable remove native on fixed version",[]{
        auto v=add(known[2]); native=false;
        vtrackers::watch(v,true); advance(10);
        CHECK(car(v).calls==0 && car(v).swaps==0);
    });
    printf("%d passed, %d failed\n",passed,failed);
    return failed?1:0;
}
