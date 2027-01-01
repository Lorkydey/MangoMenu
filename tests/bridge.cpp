// Offline substitute for the game-facing API. Real ViceHook Direct2D overlay.
#define wmain unused_overlaytest
#define gameInView overlayRealGameInView
#include "../third_party/vicehook/tests/overlaytest.cpp"
#undef gameInView
#undef wmain
#include <filesystem>
#include <map>
#include <set>
#include "startup_fixture.h"
VH_API void scriptRegister(HMODULE,void(*)()){}
VH_API void scriptUnregister(HMODULE){}
static unsigned requests=0,releases=0,waits=0,checks=0;
static void advanceStore();
static void advanceShop();
VH_API void scriptWait(DWORD ms){ if(ms==0){++waits;advanceStore();advanceShop();} }
VH_API unsigned testStream(unsigned counter){
    if (counter==4) requests=releases=waits=checks=0;
    return counter==0 ? requests : counter==1 ? releases : counter==2 ? waits : checks;
}
VH_API int testInBounds(){
    if (g_building.empty()) return 0;
    for (auto& obj : g_building) {
        if (obj.x < -.002f || obj.y < -.002f || obj.x+obj.w > 1.002f || obj.y+obj.h > 1.002f) return 0;
    }
    return 1;
}
VH_API void keyboardHandlerRegister(KeyboardHandler){}
VH_API void keyboardHandlerUnregister(KeyboardHandler){}
VH_API void blockGameInput(uint32_t){}
// 0 restores the regular offline fixture, 1 simulates a connected pad in
// focus, 2 unplugs it without making the game lose focus.
static int padFixtureMode=0;
static VhPad padFixture{};
VH_API void testPad(int mode, WORD buttons, SHORT lx, SHORT ly, SHORT rx, SHORT ry, BYTE lt, BYTE rt){
    padFixtureMode=mode;
    padFixture={buttons,lt,rt,lx,ly,rx,ry};
}
VH_API BOOL getPadState(VhPad* p){
    *p=padFixtureMode==1 ? padFixture : VhPad{};
    return padFixtureMode==1;
}
VH_API uint32_t getGameVersion(){return 1794606036;}
VH_API uint32_t getHookVersion(){return 0x304;}
VH_API void logLine(const char* line){puts(line);}
VH_API void* getGameBase(){return nullptr;}
VH_API BOOL nativeExists(uint64_t){return TRUE;}
#include "rocks.h"
// A street, a mission car, one ambient car, and a tiny aircraft pool. Game-free.
struct Street {
    uint64_t key=0;
    uint64_t nextbotModel=0;
    int height=0, lifts=0, throws=0, dash=0, dive=0, regen=0;
    bool occupied=false;
    bool shooting=false, swing=false, lost=false, taken=false, useJet=false;
    bool infiniteClip=false;
    int extraShots=0, refills=0;
    int made=0, live=0, launches=0, blasts=0, lights=0, pushes=0, wrong=0, deleted=0;
    RockScene rocks{};
    bool planes[32]={};
    int aiming=0,probes=0,turns=0;
    Vector3 origin{},velocity{},rotation{},light{};
    void (*duringCreate)()=nullptr;
} street;
VH_API RockScene* testRocks(){return &street.rocks;}
VH_API BOOL spawnObject(uint64_t key,Vector3 pos,Object* out) {
    auto& scene=street.rocks;
    if(scene.refuse>0){--scene.refuse;return FALSE;}
    for(unsigned i=0;i<32;++i)if(!scene.items[i].key) {
        scene.items[i]={key,pos};
        *out=Object{700+i,0};
        ++scene.made;
        ++scene.live;
        if(street.duringCreate)street.duringCreate();
        return TRUE;
    }
    return FALSE;
}
VH_API int testStreet(int op,uint64_t value){
    auto& s=street;
    switch(op){
    case 0: s=Street{};s.key=value;break;
    case 1: s.shooting=value!=0;break;
    case 2: return s.made;
    case 3: return s.live;
    case 4: return s.launches;
    case 5: return s.blasts;
    case 6: return s.lights;
    case 7: return s.pushes;
    case 8: return s.wrong;
    case 9: s.swing=value!=0;break;
    case 10: s.lost=value!=0;break;
    case 11: s.duringCreate=reinterpret_cast<void(*)()>(value);break;
    case 12: s.taken=value!=0;break;
    case 13: s.useJet=value!=0;break;
    case 14: return s.deleted;
    case 15: s.height=int(value);break;
    case 16: return s.lifts;
    case 17: return s.throws;
    case 18: s.occupied=value!=0;break;
    case 19: return s.dash;
    case 20: return s.dive;
    case 21: return s.regen;
    case 22: s.aiming=int(value);break;
    case 23: {
        Vector3 info[]={s.origin,s.velocity,s.rotation,s.light};
        memcpy(reinterpret_cast<void*>(value),info,sizeof info);
        return s.turns;
    }
    case 24:return s.probes;
    case 26:return int(g_building.size());
    case 27:return s.extraShots;
    case 28:return s.infiniteClip;
    case 29:return s.refills;
    case 30: s.nextbotModel=value;break;
    }
    return 0;
}
VH_API BOOL spawnVehicle(uint64_t key,Vector3 pos,float,Vehicle* out){
    auto& s=street;
    if(!s.key || key!=s.key || s.made>=32)return FALSE;
    if((!s.aiming && (pos.y<13.f || pos.z<1.f)) || s.live>=5)++s.wrong;
    s.origin=pos;
    *out=Vehicle{500u+unsigned(s.made),0};
    s.planes[s.made++]=true;++s.live;
    if(s.duringCreate)s.duringCreate();
    return TRUE;
}
static BOOL fittingPed(uint64_t,Vector3,Ped*);
VH_API BOOL spawnPed(uint64_t model,Vector3 pos,float,Ped* out){return fittingPed(model,pos,out);}
static uint64_t current=0,args[32]={}; static unsigned argcells=0;
static struct SeaProbe {
    bool on=false;
    unsigned clock=0,sets=0;
    float offset=0;
    int scale=-1;
    float calm=1.f;
    bool dry=false;
    unsigned foam=0;
    float minY=1000000,maxY=-1000000;
} sea;
VH_API float testTide(int op,unsigned arg){
    if(op==0){sea={};sea.on=arg!=0;}
    if(op==1)sea.clock+=arg;
    if(op==2)return float(sea.scale);
    if(op==3)return float(sea.sets);
    if(op==4)return sea.calm;
    if(op==5)return float(sea.foam);
    if(op==6)sea.dry=arg!=0;
    if(op==7)return sea.maxY-sea.minY;
    return sea.offset;
}
VH_API void nativeInit(uint64_t id){ current=id; argcells=0; }
VH_API void nativePush64(uint64_t v){ if(argcells<32)args[argcells++]=v; }
static unsigned weatherHash=0, clockHour=99,clockPaused=0;
static float timeScale=1.f;
// No chapter or unlock flags are supplied. Simulate an entry animation followed
// by the driver's seat, a passenger, a deleted car and a separate spawned car.
static unsigned carPhase=0, doorCalls=0, startA=0, startB=0;
static unsigned repairMask=0;
static float garageFX[]={1,0,0,1,1,1};
VH_API float testGarageFX(int i,float health){
    if(i==0)garageFX[0]=health;
    return garageFX[i];
}
VH_API unsigned testRepair(){unsigned mask=repairMask;repairMask=0;return mask;}
VH_API unsigned testCar(unsigned phase) {
    if (phase==0) doorCalls=startA=startB=0;
    carPhase=phase;
    return doorCalls==startA && startA==startB ? doorCalls : ~0u;
}
VH_API uint32_t testTime(int id) {return id==0?clockHour:id==2?clockPaused:id==3?uint32_t(timeScale*100+.5f):weatherHash;}
static unsigned care=0;
VH_API unsigned testCare(){unsigned mask=care;care=0;return mask;}
// Model inventory and two independent copies of one vehicle for store tests.
// Exercise the same cell layout used by the public ViceHook API.
static bool bayCamera=false,mappedCatalog=false;
static uint32_t equipped=0, fitted=0, carPaint=0x100;
// Opt-in performance kit for vehicle 100. A missing item-slot lookup can
// be simulated independently of the game's ability to fit a known part.
static struct PerfFixture {
    bool enabled=false,disableLookup=false;
    std::map<uint32_t,uint32_t> itemSlots,installed;
    uint32_t fits=0,removes=0,nextFit=0,unknown=0;
} perfKit;
VH_API uint32_t testPerf(unsigned op,uint32_t slot,uint32_t value){
    auto& p=perfKit;
    switch(op){
    case 0:p={};p.enabled=slot!=0;break;
    case 1:p.itemSlots[value]=slot;break;
    case 2:p.installed[slot]=value;break;
    case 3:return p.installed.count(slot)?p.installed.at(slot):0;
    case 4:return p.fits;
    case 5:return p.removes;
    case 6:p.nextFit=value;break; // next fit only: 1 refuses, 2 empties
    case 7:return p.unknown;
    case 8:p.disableLookup=slot!=0;break;
    }
    return 0;
}
static bool perfCall(uint64_t* result){
    auto& p=perfKit;
    if(current==0xAC7E989CA0303B7Aull && argcells==1){
        const auto it=p.itemSlots.find(uint32_t(args[0]));
        result[0]=!p.disableLookup && it!=p.itemSlots.end()?it->second:0;
        return true;
    }
    if(argcells<3 || args[0]!=100)return false;
    const uint32_t id=uint32_t(args[2]);
    if(current==0x5F92584040AFFA8Bull){
        result[0]=p.installed.count(id)?p.installed.at(id):0;
        return true;
    }
    if(current==0xBAF45734DD937C4Eull){
        ++p.removes;
        for(auto& entry:p.installed)if(id && entry.second==id){
            entry.second=0;
            return true;
        }
        if(!id || !p.itemSlots.count(id))++p.unknown;
        return true;
    }
    if(current==0xF8D9720AB9633C40ull){
        ++p.fits;
        const auto behavior=p.nextFit;
        p.nextFit=0;
        const auto it=p.itemSlots.find(id);
        if(!id || it==p.itemSlots.end() || !it->second)++p.unknown;
        else if(behavior!=1)p.installed[it->second]=behavior==2?0:id;
        return true;
    }
    return false;
}
// Real Emerus kit entries, a catalog-only wheel, and an unnamed reference.
// Opt in separately from the legacy paint fixture. Vehicles 100 and 101
// have independent installed parts even when they share the same model.
static constexpr uint32_t rimSlot=0x975AC445u, stockRim=0x143472DBu, catalogRim=0x008DAB45u;
static struct RimFixture {
    bool enabled=false;
    uint32_t installed[2]={stockRim,stockRim};
    uint32_t removes=0,fits=0,nextFit=0,lastFit=0;
    uint32_t deferred=0,deferredCar=0;
} rims;
VH_API uint32_t testRim(unsigned op,uint32_t value){
    switch(op){
    case 0:rims={};rims.enabled=value!=0;break;
    case 1:return rims.installed[0];
    case 2:return rims.removes;
    case 3:return rims.fits;
    case 4:rims.nextFit=value;break; // next fit only: 1 refuses, 2 empties, 3 defers
    case 5:rims.installed[0]=value;break; // 0 empty, slot hash unreadable
    case 8:return rims.lastFit;
    case 9:return rims.installed[1];
    case 10:
        if(!rims.deferred)return 0;
        rims.installed[rims.deferredCar]=rims.deferred;
        rims.deferred=0;
        return 1;
    }
    return 0;
}
static uint32_t rimItemSlot(uint32_t item){
    switch(item){
    case stockRim:case catalogRim:case 0xFC2E2BCAu:case 0x1864F386u:case 0x1234FACEu:
    case 0x7AA9E314u:case 0x94B4B4BCu:case 0x74B1193Bu:
    case 0x6E1DFE0Fu:case 0xC1E02592u:case 0x79E4159Bu:return rimSlot;
    case 0x1771567Au:case 0x13DFA405u:return 0x9377C44Bu; // Factory Rims
    case 0x0236E661u:return 0x90C4FF07u; // tire preset, not a rim
    default:return 0;
    }
}
static bool rimCall(uint64_t* result){
    if(current==0xAC7E989CA0303B7Aull){
        result[0]=rimItemSlot(uint32_t(args[0]));
        return true;
    }
    if(argcells<3 || (args[0]!=100 && args[0]!=101))return false;
    auto& installed=rims.installed[args[0]-100];
    const uint32_t id=uint32_t(args[2]);
    if(current==0x5F92584040AFFA8Bull && id==rimSlot){
        result[0]=installed;
        return true;
    }
    if(rimItemSlot(id)!=rimSlot && (!id || id!=installed))return false;
    if(current==0xBAF45734DD937C4Eull){
        ++rims.removes;
        if(id==installed)installed=0;
        return true;
    }
    if(current==0xF8D9720AB9633C40ull){
        ++rims.fits;
        rims.lastFit=id;
        if(rims.nextFit==3){
            rims.deferred=id;
            rims.deferredCar=uint32_t(args[0]-100);
        }else if(rims.nextFit==2)installed=0;
        else if(!rims.nextFit)installed=id;
        rims.nextFit=0;
        return true;
    }
    return false;
}
// Different catalogs, two local IDs for a suppressor, one partial match.
// A carried slot can become unavailable between preview and application.
static constexpr uint32_t wheel[]={0x63701876,0x29EB8AE0,0x362C337E,0x29E48687,0x298D4E30,0xD20C3144,0x78F78BAD};
static unsigned fraAmmo=0,guidDraws=0;
static constexpr uint32_t fraAssembly[]={
    0x3ADA1B5Bu,0x7B031D14u,0x805F48BBu,0xB06BFBA8u,0xBEFBA407u,0xC9D3CE77u,
    0xD666D93Du,0xE491431Au,0xE9FA5AC4u,0xEA7A6369u,0xFB5EE0D6u
};
static unsigned slot(uint32_t hash){
    for(unsigned i=0;i<std::size(wheel);i++)if(wheel[i]==hash)return i;
    return unsigned(std::size(wheel));
}
// Keep a spare slot for an unarmed ped. Real component hashes can share
// bits, so only the small synthetic catalogs use the legacy bit masks.
static uint32_t arms[std::size(wheel)+1]={}, carriedMask=0, draws=0, writes=0, character=12;
static std::set<uint32_t> mappedParts[std::size(arms)];
static bool blockDraw=false, heldCatalogOnly=false, replaceOnWrite=false;
static unsigned skippedDraws=0, gives=0, catalogMode=0, weaponObject=333;
static unsigned partialLists=0,delayOnWrite=0,hiddenFor=0;
static unsigned inventoryMode=0,guidReads=0,checksByGuid=0;
// In modes 4-9 the object exposes no component list. The story inventory
// has a separate owned / fitted state, observable only through its records.
struct SlotInventory {
    static constexpr uint32_t original=0x6C4A7835u,replacement=0xC46E2FAEu;
    static constexpr uint64_t high=0xabcdef0123456789ull;
    uint32_t optic=original;
    bool published=false;
    unsigned adds=0,equips=0,alternates=0,wardrobeReads=0;
    // The pistol stays in hand in these modes. Mode 15 replays the
    // AdB FRA pickup, stock Apply and a second Apply with an optic.
    // 19: holstered FRA with owned upgrades. 20: a fresh pickup with just
    // the factory parts. 21: drawn FRA whose fitted parts are inventory-only.
    bool savedFra() const {return inventoryMode>=19 && inventoryMode<=21;}
    bool fra() const {return inventoryMode==15 || savedFra();}
    struct FraPart {uint32_t item,slot;bool owned=true,fitted=true;};
    FraPart fraParts[7]={
        {0x3ADA1B5Bu,0x866A777Au},{0xC9D3CE77u,0x4469D777u},{0xBEFBA407u,0x101FE2BEu},
        {0xE491431Au,0xC61BF458u},{0xFB5EE0D6u,0x8F2BFA46u},
        {0xD666D93Du,0xB610AD61u,true,false},{0x7B031D14u,0xD7E3F96Bu,true,false}
    };
    // A three-part PD-90 pickup can stay holstered while unarmed is current.
    bool pd90() const {return inventoryMode==17 || inventoryMode==18;}
    unsigned target() const {return pd90()?6:fra()?5:4;}
    static constexpr uint32_t pdParts[]={0x085E77E2u,0x14F20FACu,0xD389CB9Du};
    std::set<uint32_t> pdOwned,pdFitted;
    uint32_t wanted() const {return fra()?0x725DF018u:replacement;}
    bool holstered() const {return inventoryMode>=10 && inventoryMode<=21 && (carriedMask&(1u<<target()));}
    bool active() const {return holstered() || (inventoryMode>=4 && inventoryMode<=9 && equipped==wheel[4]);}
    bool noGuid() const {return inventoryMode==7 || inventoryMode==8 || holstered();}
    bool add(uint64_t item){
        ++adds;
        if(savedFra()){
            for(auto& part:fraParts)if(part.item==item){
                assert(active() && inventoryMode==20 && !part.owned);
                part.owned=true;
                return true;
            }
            assert(false);return false;
        }
        if(pd90())return active() && pdOwned.insert(uint32_t(item)).second;
        if(!active() || inventoryMode==6 || inventoryMode==8 || inventoryMode==9 ||
           item!=wanted() || published)return false;
        published=true;
        return true;
    }
    bool addAt(uint64_t item){
        ++alternates;
        if(!active() || inventoryMode!=9 || adds!=1 || item!=replacement || published)return false;
        published=true;
        return true;
    }
    // INVENTORY_GET_INVENTORY_ITEM and GET_CHILD share wardrobe::Rec.
    bool record(bool child,uint64_t id,uint64_t index,void* out) const {
        struct Row {uint64_t guid,parent;uint32_t item,slot;bool fitted,present=true;};
        const bool duplicate=inventoryMode==8 || inventoryMode==12 || inventoryMode==16;
        const bool worn=inventoryMode!=14 && inventoryMode!=16 && !pd90() && (!savedFra() || inventoryMode==21);
        const uint32_t carried=savedFra()?0x1D2757A5u:inventoryMode==17?0x2AE8F328u:0x7A78C04Du;
        auto fraRow=[&](unsigned index){
            const auto& part=fraParts[index];
            return Row{343u+index,335,part.item,part.slot,part.fitted,savedFra() && part.owned};
        };
        const Row rows[]={
            // wardrobe::load climbs from 330 to the root, then identifies Jason
            // by the male body. The wardrobe and locker are siblings.
            {328,0,0x48C58E62,0,true},
            {329,328,0x4F31C2D3,0xD07C7F8D,true},
            {330,329,0x350BCC77,0x3DABBFA7,true},
            {331,330,0x28B9713F,0,true},
            {332,329,0x7A2BBA25,0x5FF915FB,true},
            {333,332,wheel[target()],(inventoryMode==6 || inventoryMode==13)?0xDEADBEEFu:carried,worn},
            {334,332,wheel[4],0x7A78C04D,worn,duplicate},
            {339,334,0xCA5732BE,0x57D30765,true,duplicate},
            // The marked variant does not own the optic slot in mode 9.
            {338,333,0x1234ABCD,0x57D30765,true,inventoryMode==9},
            {335,333,pd90()?0xBD4CC99Du:fra()?0x6B9F99FBu:0xCA5732BEu,
                     pd90()?0x240E43D6u:fra()?0xCE7B3DBBu:0x57D30765u,inventoryMode!=9},
            {336,335,original,0xA801CF6D,optic==original,!fra() && !pd90()},
            {337,335,wanted(),fra()?0xB610AD61u:0xA801CF6Du,optic==wanted(),published},
            {340,335,pdParts[0],0x11DF8310u,pdFitted.count(pdParts[0])!=0,pdOwned.count(pdParts[0])!=0},
            {341,335,pdParts[1],0x2B99CEE9u,pdFitted.count(pdParts[1])!=0,pdOwned.count(pdParts[1])!=0},
            {342,335,pdParts[2],0x611CBAF9u,pdFitted.count(pdParts[2])!=0,pdOwned.count(pdParts[2])!=0},
            fraRow(0),fraRow(1),fraRow(2),fraRow(3),fraRow(4),fraRow(5),fraRow(6)
        };
        for(const auto& row:rows){
            if(!row.present)continue;
            if(child){
                if(row.parent!=id)continue;
                if(index){--index;continue;}
            }else if(row.guid!=id)continue;
            uint32_t rec[16]{};
            const uint64_t guid[]={row.guid,high},parent[]={row.parent,row.parent?high:0};
            memcpy(rec,guid,sizeof guid);
            rec[4]=row.item;
            memcpy(rec+5,parent,sizeof parent);
            rec[9]=row.slot;
            rec[10]=row.fitted;
            rec[12]=1;
            for(const auto& entry:rows)
                if(entry.present && entry.parent==row.guid)++rec[14];
            memcpy(out,rec,sizeof rec);
            return true;
        }
        return false;
    }
    bool equip(uint64_t id,bool on){
        ++equips;
        if(savedFra()){
            assert((id==348 || id==349) && on);
            auto& part=fraParts[id-343];
            assert(part.owned && !part.fitted);
            part.fitted=true;
            return true;
        }
        if(pd90()){
            assert(id>=340 && id<=342);
            const auto part=pdParts[id-340];
            assert(pdOwned.count(part));
            if(on)pdFitted.insert(part);else pdFitted.erase(part);
            return true;
        }
        assert(id==336 || (id==337 && published));
        if(inventoryMode==6 || inventoryMode==8 || (inventoryMode==5 && (id==337 || !on)))return false;
        const auto item=id==336?original:wanted();
        if(on)optic=item;
        else if(optic==item)optic=0;
        return true;
    }
};
static SlotInventory slotInventory;
static uint32_t rejectedPart=0;
// The story inventory lives in the high-bit domain. Both valid identifiers
// are negative when returned through the SDK's signed int ABI.
static uint32_t storyInventory=0xC0000003u;
static struct {
    uint32_t hash=0,mask=0;
    std::set<uint32_t> parts;
} pendingSwap;
static void writeComponent(uint32_t id,bool add){
    auto& parts=mappedParts[slot(equipped)];
    if(replaceOnWrite){
        replaceOnWrite=false;
        pendingSwap={equipped,fitted,parts};
    }
    ++writes;
    hiddenFor=delayOnWrite;
    if(mappedCatalog){
        if(add)parts.insert(id);else parts.erase(id);
    }else if(add)fitted|=id;
    else fitted&=~id;
}
static void advanceStore(){
    if(hiddenFor)--hiddenFor;
    // The pickup object can accept a write and report success, then be
    // replaced on the next frame by the inventory copy without that edit.
    if(!pendingSwap.hash)return;
    auto i=slot(pendingSwap.hash);
    arms[i]=pendingSwap.mask;
    mappedParts[i].swap(pendingSwap.parts);
    if(equipped==pendingSwap.hash){++weaponObject;fitted=arms[i];}
    pendingSwap={};
}
static void drawItem(uint32_t hash){
    arms[slot(equipped)]=fitted;
    equipped=hash;fitted=arms[slot(hash)];
}
static uint64_t testModel=0;
VH_API uint32_t testStore(unsigned op,uint64_t value){
    if(op==1){equipped=uint32_t(value);fitted=0;mappedParts[slot(equipped)].clear();}
    if(op==2){testModel=value;carPaint=0x100;}
    if(op==3){
        carriedMask=uint32_t(value);draws=writes=0;blockDraw=false;character=12;
        mappedCatalog=heldCatalogOnly=replaceOnWrite=false;
        partialLists=delayOnWrite=hiddenFor=0;
        inventoryMode=guidReads=checksByGuid=rejectedPart=0;
        fraAmmo=guidDraws=0;
        storyInventory=0xC0000003u;
        skippedDraws=gives=catalogMode=0;weaponObject=333;pendingSwap={};
        for(auto& parts:mappedParts)parts.clear();
        std::fill(std::begin(arms),std::end(arms),0u);
        arms[0]=3;arms[1]=16;equipped=wheel[0];fitted=arms[0];
    }
    if(op==4 && value<std::size(wheel))return equipped==wheel[value]?fitted:arms[value];
    if(op==5 && value<std::size(wheel))drawItem(wheel[value]);
    if(op==6)return equipped;
    if(op==7)return draws;
    if(op==8)carriedMask=uint32_t(value);
    if(op==9)fitted=uint32_t(value);
    if(op==10)character=uint32_t(value);
    if(op==11)return writes;
    if(op==12)blockDraw=value!=0;
    if(op==13)return carPaint;
    if(op==14)return bayCamera;
    if(op==15)mappedCatalog=value!=0;
    if(op==16)return uint32_t(mappedParts[slot(equipped)].count(uint32_t(value)));
    if(op==17)skippedDraws=unsigned(value);
    if(op==18)replaceOnWrite=value!=0;
    if(op==19)catalogMode=unsigned(value);
    if(op==20)heldCatalogOnly=value!=0;
    if(op==21){
        const auto i=slot(uint32_t(value));
        if(i>=std::size(wheel))return 0;
        ++gives;
        if(carriedMask&(1u<<i))return 0;
        carriedMask|=1u<<i;
        arms[i]=0;
        mappedParts[i].clear();
        return 1;
    }
    if(op==22)return gives;
    if(op==23)partialLists=unsigned(value);
    if(op==24)delayOnWrite=unsigned(value);
    if(op==25)inventoryMode=unsigned(value);
    if(op==26)rejectedPart=uint32_t(value);
    if(op==27)return checksByGuid;
    if(op==28)mappedParts[4].insert(uint32_t(value));
    if(op==29)storyInventory=uint32_t(value);
    if(op==3 || op==25)slotInventory={};
    if(op==25 && inventoryMode==20)
        for(auto& part:slotInventory.fraParts)part.owned=part.fitted;
    if(op==30)return slotInventory.add(value);
    if(op==31 && slotInventory.savedFra()){
        for(auto& part:slotInventory.fraParts)if(part.item==value)return part.owned && part.fitted;
        return 0;
    }
    if(op==31)return slotInventory.pd90()?uint32_t(slotInventory.pdFitted.count(uint32_t(value))):value && slotInventory.optic==value;
    if(op==32)return slotInventory.adds;
    if(op==33)return slotInventory.equips;
    if(op==34)return slotInventory.active()?inventoryMode:0;
    if(op==35)return slotInventory.addAt(value);
    if(op==36)return slotInventory.alternates;
    if(op==37)return slotInventory.wardrobeReads;
    if(op==38)return fraAmmo;
    if(op==39)return guidDraws;
    if(op==40){
        // The player owns all three items. Only the marked ones are fitted.
        assert(slotInventory.pd90() && value<8);
        slotInventory.pdFitted.clear();
        for(unsigned i=0;i<std::size(SlotInventory::pdParts);++i){
            auto item=SlotInventory::pdParts[i];
            slotInventory.pdOwned.insert(item);
            if(value&(1u<<i))slotInventory.pdFitted.insert(item);
        }
    }
    if(op==41){
        assert(inventoryMode==4);
        slotInventory.optic=value?SlotInventory::original:0;
    }
    if(op==42){
        // The entity shows the assembly including the bolt, but its fitted
        // optic exists only in inventory. Simulate a manual stock change.
        assert(inventoryMode==21 && equipped==wheel[5] && slotInventory.fraParts[5].fitted);
        catalogMode=1;
        slotInventory.fraParts[6].fitted=value!=0;
        auto& visible=mappedParts[5];
        visible.clear();
        for(auto id:fraAssembly)
            if(id!=0xD666D93Du && (value || id!=0x7B031D14u))visible.insert(id);
    }
    return fitted;
}
static bool weaponCatalog(uint32_t hash,uint64_t** out){
    assert(out && *out==nullptr);
    if(hash!=equipped && (heldCatalogOnly || !carriedMask || slot(hash)>=3))return false;
    if(catalogMode==3)return false;
    auto publish=[out](const auto& ids){
        if(catalogMode){
            // Return packed u32 entries, malformed stride or a valid empty array.
            struct alignas(16) PackedList {
                uint64_t reserved;
                uint32_t count,capacity,step,padding[5],hashes[11];
            };
            static_assert(offsetof(PackedList,hashes)==0x28);
            static PackedList packed{};
            if(std::size(ids)>std::size(packed.hashes))return false;
            packed.count=catalogMode==4?0:uint32_t(std::size(ids));
            packed.capacity=uint32_t(std::size(packed.hashes));
            packed.step=catalogMode==2?3:4;
            std::copy(std::begin(ids),std::end(ids),packed.hashes);
            *out=reinterpret_cast<uint64_t*>(&packed);
            return true;
        }
        // The native owns the output even when each entry occupies a full cell.
        alignas(16) static uint64_t list[5+11]{};
        assert(std::size(ids)<=std::size(list)-5);
        list[1]=(uint64_t(std::size(list)-5)<<32)|std::size(ids);
        list[2]=8;
        std::copy(std::begin(ids),std::end(ids),list+5);
        *out=list;
        return true;
    };
    // Game modification hashes, never the mesh IDs used by the renderer.
    constexpr uint32_t rifle[]={0x6C4A7835,0x276D19EB,0x4482F9B0,0xC0256DEE,0x456F700D,
        0x4FE8C0F5,0xCE3D33A1,0xD56C1F76,0x0C05C5C7,0xD102823E,0xE353389D};
    constexpr uint32_t pistol[]={0x5BEE4058,0x4EB1A5DF,0x68553697,0x895DF602,0x669A40E5,0x6F27DDD5};
    if(mappedCatalog && hash==wheel[4] && partialLists){
        --partialLists;
        constexpr uint32_t baseOnly[]={0x276D19EB};
        return publish(baseOnly);
    }
    if(mappedCatalog && hash==wheel[5]){
        if(inventoryMode==21)return publish(fraAssembly);
        constexpr uint32_t fra[]={0x725DF018};
        return publish(fra);
    }
    if(mappedCatalog)return hash==wheel[4]?publish(rifle):publish(pistol);
    constexpr uint32_t ordinary[]={1,2,4}, alternate[]={8,2,16}, partial[]={1};
    if(carriedMask && hash==wheel[1])return publish(alternate);
    if(carriedMask && hash==wheel[2])return publish(partial);
    return publish(ordinary);
}
// Distinct protagonist ranks behind one shared handle. The game can reuse
// that handle, so tests must catch callbacks that still point at an old row.
static int story=-1, ranks[2][21]{};
static unsigned rankWrites=0;
VH_API int testRank(int player,int attr,int value) {
    if(attr==-1){story=player;return 0;}
    if(attr==-2)return int(rankWrites);
    if(player<0 || player>1 || attr<0 || attr>20)return -1;
    if(value>=0)ranks[player][attr]=value;
    return ranks[player][attr];
}
// The same ped handle may point to two different persistent inventories.
// GUIDs deliberately share their low words between the characters.
static int closetSex=-1;
static unsigned wardrobeWrites=0;
namespace shop {
#include "../src/weapons_default.inc"
bool weapon(uint32_t item){
    if(item==0x57DF654Fu || item==0xCD41EFD4u)return true;
    for(auto& gun:kWeaponTable)if(gun.hash==item)return true;
    return false;
}
constexpr uint32_t gunSlot=0x7A78C04Du,clothesSlot=0x50000001u;
constexpr uint32_t inventoryId(bool male){return male?0xC0000003u:0xC0000002u;}
struct Row {
    uint32_t item,slot;
    uint64_t parent;
    bool worn;
    std::vector<uint64_t> children;
};
struct Inventory {
    uint64_t high=0;
    std::vector<Row> rows;
    std::map<uint32_t,uint64_t> ids;
    void insert(uint64_t parent,uint32_t item,uint32_t slot,bool worn=false){
        const uint64_t id=11+rows.size();
        assert(!ids.count(item));
        rows.push_back({item,slot,parent,worn,{}});
        ids[item]=id;
        if(parent)rows[parent-11].children.push_back(id);
    }
    void init(bool male){
        if(high)return;
        high=male?0xA1B2C3D400000003ull:0xA1B2C3D400000002ull;
        insert(0,0x48C58E62,0);
        insert(11,0x4F31C2D3,male?0xD07C7F8Du:0xDEA71BFAu);
        insert(12,0x350BCC77,0x3DABBFA7);
        insert(13,male?0x28B9713Fu:0xF31883A7u,0x50000002,true);
        insert(13,male?0x5A25A67Eu:0xEE8FED89u,clothesSlot,true);
        insert(12,0x7A2BBA25,0x5FF915FB);
        insert(16,0x63701876,gunSlot,true);
    }
};
struct Pending {bool male;uint64_t parent;uint32_t item,slot;};
static Inventory characters[2];
static Pending pending{};
static int mode=0,calls=0;
static bool busy=false,missing=false;
Inventory& inventory(bool male){
    auto& inv=characters[male];
    inv.init(male);
    return inv;
}
} // namespace shop
static void advanceShop(){
    const auto p=shop::pending;
    if(!p.item)return;
    shop::pending={};
    if(shop::mode==7)closetSex=!p.male; // Same ped handle, different inventory on resume.
    shop::inventory(p.male).insert(p.parent,p.item,p.slot);
}
VH_API int testShop(int op,int param){
    using namespace shop;
    switch(op){
    case 0:
        for(auto& inv:characters)inv={};
        assert(!pending.item);mode=calls=0;busy=missing=false;wardrobeWrites=0;
        break;
    case 1:assert(param>=0 && param<=7);mode=param;busy=param==4;break;
    case 2:return int(inventory(closetSex!=0).rows[2].children.size())-2;
    case 3:return int(inventory(closetSex!=0).rows[5].children.size())-1;
    case 4:return calls;
    case 5:missing=param!=0;break;
    case 6:{ // Snapshot one pre-existing salon item: absent, owned, or currently applied.
        const auto& inv=inventory(closetSex!=0);
        const auto it=inv.ids.find(uint32_t(param));
        if(it==inv.ids.end())return 0;
        return inv.rows.at(size_t(it->second-11)).worn?2:1;
    }
    case 7:inventory(closetSex!=0).insert(13,uint32_t(param),0x50000003u,true);break;
    default:assert(false);
    }
    return 0;
}
VH_API int testPurchase(int invId,const uint64_t parent[2],uint32_t item,uint32_t* slot){
    using namespace shop;
    assert(closetSex==0 || closetSex==1);
    assert(parent && item && slot && !pending.item);
    assert(uint32_t(invId)==inventoryId(closetSex!=0));
    auto& inv=inventory(closetSex!=0);
    const bool locker=parent[0]==16;
    assert(parent[1]==inv.high && (locker?!missing:parent[0]==13));
    assert(weapon(item)==locker && !inv.ids.count(item));
    *slot=0;
    ++calls;
    if(mode==1 && calls==1)return 3;
    if(mode==3)return -1;
    if(mode==6)return 4;
    if(busy){busy=false;return 1;}
    *slot=locker?gunSlot:clothesSlot;
    if(mode==5 || mode==7)pending={closetSex!=0,parent[0],item,*slot};
    else if(mode!=2)inv.insert(parent[0],item,*slot);
    return 0;
}
VH_API unsigned testCloset(int sex){
    if(sex!=-2)closetSex=sex;
    return wardrobeWrites;
}
// A ped index (42) is not a persistent character handle (61).
static void storyPedCall(uint64_t* r,uint32_t owner,bool direct=true){
    if(current==0xCFF4391AEED220A9ull && args[0]==owner)r[0]=61;
    if(direct && current==0x9351E011CE38F58Eull && args[0]==61)r[0]=42;
    if(current==0xC2AFEF69CD5E1C47ull && args[0]==42)r[0]=61;
    if(current==0xE14D40F7F7B2B95Dull && args[0]==61)r[0]=owner;
}
static void closetCall(uint64_t* r){
    if(closetSex<0)return;
    const bool male=closetSex!=0;
    storyPedCall(r,male?0x072B3FF4u:0xD058819Fu);
    if(current==0x8B7745B99260A055ull && args[0]==42)r[0]=male;
    const uint32_t inventoryId=shop::inventoryId(male);
    if(current==0x5C09919CEC2DCB5Dull && args[0]==42)r[0]=inventoryId;
    if(current==0x7AD89F2F8CBCEE1Dull || current==0xF6B90B9A3B4F8493ull)++wardrobeWrites;
    if(args[0]!=inventoryId)return;
    auto& inv=shop::inventory(male);
    auto valid=[&](uint64_t low,uint64_t high){
        return high==inv.high && low>=11 && low-11<inv.rows.size() &&
               !(shop::missing && (low==16 || inv.rows[low-11].parent==16));
    };
    if(current==0xE7A37576779202C1ull){
        assert(argcells==5 && args[1] && args[4]);
        const auto parent=reinterpret_cast<const uint64_t*>(args[1]);
        auto found=inv.ids.find(uint32_t(args[2]));
        if(found==inv.ids.end() || !valid(found->second,inv.high))return;
        const auto& row=inv.rows[found->second-11];
        if((parent[0] || parent[1]) && (!valid(parent[0],parent[1]) || row.parent!=parent[0]))return;
        if(args[3] && args[3]!=row.slot)return;
        auto guid=reinterpret_cast<uint64_t*>(args[4]);
        guid[0]=found->second;guid[1]=inv.high;r[0]=1;
        return;
    }
    const bool child=current==0xD4C7C4BB3265B7A0ull;
    if(!child && current!=0x3B546F7668FF1710ull)return;
    assert(argcells==4 && args[1] && args[child?3:2]);
    const auto guid=reinterpret_cast<const uint64_t*>(args[1]);
    uint64_t id=guid[0];
    if(!valid(id,guid[1]))return;
    if(child){
        if(id==13 && closetSex==2 && args[2]==1)return;
        const auto& kids=inv.rows[id-11].children;
        if(args[2]>=kids.size())return;
        id=kids[args[2]];
        if(!valid(id,inv.high))return;
    }
    const auto& row=inv.rows[id-11];
    const uint64_t self[]={id,inv.high},parent[]={row.parent,row.parent?inv.high:0};
    uint32_t rec[16]{};
    memcpy(rec,self,sizeof self);
    rec[4]=row.item;
    memcpy(rec+5,parent,sizeof parent);
    rec[9]=row.slot;rec[10]=row.worn;rec[12]=1;
    rec[14]=uint32_t(row.children.size())-unsigned(shop::missing && id==12);
    memcpy(reinterpret_cast<void*>(args[child?3:2]),rec,sizeof rec);
    r[0]=1;
}
// The story ability accepts only capped charges. Capacity changes by rank.
static int focusCap=13, focusValue=4, focusCalls=0;
VH_API int testFocus(int cap,int value){
    if(cap>=0){focusCap=cap;focusValue=value;focusCalls=0;}
    return cap==-2?focusCalls:focusValue;
}
#include "parody.h"
static SpoofGame spoof{};
VH_API SpoofGame* testSpoof(){return &spoof;}
VH_API BOOL gameInView(){return padFixtureMode ? TRUE : spoof.active ? !spoof.background : overlayRealGameInView();}
VH_API bool testCopy(const wchar_t* text){
    for(auto& obj:g_building)if(obj.kind==TEXT_ && obj.str.find(text)!=std::wstring::npos)return true;
    return false;
}
VH_API int testBanner(){
    if(!testCopy(L"SPOOF") || !testCopy(L"AD"))return 0;
    bool top=true,bottom=true,left=true,right=true;
    for(const auto& item:g_building){
        top &= item.y+item.h<.16f;
        bottom &= item.y>.84f;
        left &= item.x+item.w<.2f;
        right &= item.x>.8f;
    }
    return top?1:bottom?2:left?3:right?4:0;
}
// Contact sheet of 16 real overlay frames, only in the offline test DLL.
VH_API int testAdSheet(int i){
    static std::vector<Item> sheet;
    static std::vector<std::wstring> brands;
    if(i==16){
        if(brands.size()!=16)return 0;
        g_building.swap(sheet);return 1;
    }
    if(!i){sheet.clear();brands.clear();}
    if(g_building.size()<8 || !testBanner())return 0;
    const auto& origin=g_building.at(1);
    const int n=i/2;
    const bool tall=(i%2)!=0;
    const float x=(tall?21+240*(n%8):72+960*(n%2))/1920.f;
    const float y=(tall?48:490+138*(n/2))/1080.f;
    bool found=false;
    for(auto obj:g_building){
        if(!found && obj.kind==TEXT_ && obj.str!=L"AD"){
            if(std::find(brands.begin(),brands.end(),obj.str)!=brands.end())return 0;
            brands.push_back(obj.str);found=true;
        }
        obj.x+=x-origin.x; obj.y+=y-origin.y;
        sheet.push_back(std::move(obj));
    }
    return found;
}
// Scoped wanted/native fixture. Other scenarios keep their original two stars.
static int storyStars=-1;
VH_API void testPursuit(int stars){storyStars=stars;}
static StartupPhase introPhase=StartupPhase::Off;
static uint32_t introTime=0;
VH_API void testStartupState(StartupPhase phase,uint32_t ms){
    introPhase=phase;
    introTime=ms;
}
// The scripted lens and the asynchronous clothing calls, scoped to testFitting.
static struct FittingFixture {
    bool allowCut=false;
    unsigned cut=0;
    bool on=false,render=false,other=false,inCar=false;
    unsigned stored=0;
    bool noLens=false;
    bool visible=true,failSpawn=false,inside=false;
    bool alive[2]{},shown[2]{};
    Vector3 eye{},aim{},from{},to{};
    float wall=10;
    unsigned made=0,destroyed=0,released=0,spawns=0;
} fitting;
static BOOL fittingPed(uint64_t model,Vector3 pos,Ped* out){
    auto& f=fitting;
    if(!f.on || f.failSpawn)return FALSE;
    assert(pos.z<-20 && model==uint64_t(6100+closetSex));
    for(unsigned i=0;i<2;++i)if(!f.alive[i]){
        *out=Ped{560+i,0};f.alive[i]=true;++f.spawns;return TRUE;
    }
    assert(false && "more than two fitting helpers");return FALSE;
}
VH_API unsigned testFitting(int op, Vector3* v) {
    auto& f=fitting;
    switch(op){
        case 0:assert(f.visible && !f.alive[0] && !f.alive[1]);f={};break;
        case 1:
            assert(f.visible && !f.alive[0] && !f.alive[1]);
            f={};f.on=true;
            // Both active free-roam saves have a persistent outfit id.
            f.stored=closetSex?0xFB36335Bu:0x196F5A4Fu;
            break;
        case 2:*v=f.eye;return f.made;
        case 3:*v=f.aim;return f.render;
        case 4:return f.destroyed;
        case 5:return f.released;
        case 6:f.inCar=true;break;
        case 7:f.inCar=false;break;
        case 8:f.other=true;f.render=false;break;
        case 9:return f.visible;
        case 10:f.wall=.24f;break;
        case 11:f.stored=0;break;
        case 12:f.noLens=true;break;
        case 13:return f.stored;
        case 14:return f.shown[0]?560:f.shown[1]?561:0;
        case 15:return unsigned(f.alive[0])+unsigned(f.alive[1]);
        case 16:f.inside=true;break;
        case 17:f.inside=false;f.wall=10;break;
        case 18:f.failSpawn=!f.failSpawn;break;
        case 19:return f.spawns;
        case 20:f.stored+=1;break;
        case 21:f.visible=!f.visible;break;
        case 22:f.wall=1.48f;f.inside=true;break;
        case 31:f.allowCut=true;break;
        case 32:return f.cut;
        case 33:f.stored=0xFFFFFFFFu;break;
    }
    return 0;
}
#include "traffic_bridge.inc"
VH_API uint64_t* nativeCall(){
    static uint64_t r[64]={};
    memset(r,0,sizeof(r));
    if(argcells && (args[0]==0x257E5BACu || args[0]==0x2FE5AF54u)){
        static struct {float score; int condition;} temperament[2]{};
        auto& character=temperament[args[0]==0x2FE5AF54u];
        auto& score=character.score;
        switch(current){
            case 0xDBC5FD94E329B1B7ull:memcpy(r,&score,sizeof(score));return r;
            case 0x4FA3A918D3A62600ull:memcpy(&score,args+1,sizeof(score));return r;
            case 0x6FD083FFCF8D1155ull:r[0]=score>-11?7:score>-41?5:score>-71?4:2;return r;
            case 0x8E7E5529D775CC9Full:r[0]=character.condition;return r;
            case 0xB99BA0E3611EFFBBull:character.condition=int(args[1]);return r;
        }
    }
    if(trafficScene.active){trafficNative(r);return r;}
    if(fitting.on){
        auto& f=fitting;
        const auto h=args[0];
        const bool helper=h==560 || h==561;
        const auto i=h-560;
        switch(current) {
            case 0x6DEF2C9A2589560Cull:if(h==42 || helper){r[0]=6100+closetSex;return r;}break;
            case 0x622A2E49ED7C4747ull:r[0]=1;return r;
            case 0xD1F0E9882BD42914ull:if(helper){r[0]=f.alive[i];return r;}break;
            case 0xD225B15A307E896Eull:if(helper){r[0]=1;return r;}break;
            case 0x066C9A3A33F10EBFull:{
                auto& ped=*reinterpret_cast<Ped*>(h);
                assert(ped.a>=560 && ped.a<=561 && !f.shown[ped.a-560]);
                f.alive[ped.a-560]=false;ped={};return r;
            }
            case 0x805BFB3500369134ull:r[0]=helper?f.shown[i]:h==42 && f.visible;return r;
            case 0x37B27ED0E86B4B03ull:
                if(helper){assert(f.alive[i]);f.shown[i]=args[2]!=0;}
                else {assert(h==42);f.visible=args[2]!=0;}
                return r;
            case 0xB7CB1BED799F158Eull:r[0]=!f.render && !f.other;return r;
            case 0x8213FCAC2369AA2Bull:r[0]=f.stored;return r;
            case 0x12E2F421D207632Dull:assert(false && "hover wrote a story outfit");return r;
            case 0x15B993B9A8320786ull:r[0]=f.noLens?~uint64_t(0):73;++f.made;return r;
            case 0x611B6219061182BEull:memcpy(&f.eye,args+1,sizeof(Vector3));return r;
            case 0xE3C5BF3D6B74C6CBull:memcpy(&f.aim,args+1,sizeof(Vector3));return r;
            case 0x1B6BD1B0CCD7EE98ull:f.render=args[0]!=0;if(!f.render)++f.released;return r;
            case 0x3AC92C60BBEA0759ull:r[0]=f.render && args[0]==73;return r;
            case 0x2802AEBAB1981F49ull:assert(args[0]==73);++f.destroyed;return r;
            case 0xBA3B9AE430D463F9ull:case 0x53E25C7ADC65CCAEull:case 0x294E68AB82610485ull:
            case 0xF6BAC47309907DF6ull:case 0x3BD903475A3C78C9ull:
                assert(helper && "fitting touched the player transform or physics");return r;
            case 0xE5D157829F6B52FEull:r[0]=f.inCar?100:0;return r;
            case 0x33E80177B03DA5B6ull:
                assert(f.allowCut && h==42 && args[2] && "unsolicited wear on hover");
                f.allowCut=false;
                f.stored=f.cut=uint32_t(args[2]); // last worn piece becomes GET_OUTFIT
                r[0]=1;return r;
            case 0x5CE1AA79C886F927ull:
                assert(args[4]==83 && args[5]==42 && args[7]==4);
                memcpy(&f.from,args,sizeof(Vector3));memcpy(&f.to,args+2,sizeof(Vector3));r[0]=91;return r;
            case 0xAEF704E212175383ull:
                if(args[0]==91){
                    const auto a=f.from,b=f.to;
                    const float end=f.inside?std::hypot(b.x,b.y):b.y;
                    if(end>=f.wall){
                        *reinterpret_cast<uint64_t*>(args[1])=1;
                        const float t=f.wall/end;
                        const Vector3 wall{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t,0};
                        memcpy(reinterpret_cast<void*>(args[2]),&wall,sizeof(wall));
                    }
                    r[0]=2;
                }
                return r;
        }
    }
    if(sea.on){
        if(current==0x582C0998B0981713ull){r[0]=sea.clock;return r;}
        if(current==0x0E6AB09603F21411ull){
            assert(argcells==1);
            memcpy(&sea.offset,args,sizeof(float));
            assert(sea.offset>=-9 && sea.offset<=180);
            ++sea.sets;return r;
        }
        if(current==0x077EC09603F21411ull){
            assert(argcells==2);sea.scale=int(args[0]);
            assert(sea.scale>=-1&&sea.scale<=12 && int(args[1])==(sea.scale>=0));
            return r;
        }
        if(current==0x72311B09CC69CACFull){
            assert(argcells==1);
            memcpy(&sea.calm,args,sizeof(float));
            assert(sea.calm>=1 && sea.calm<=2.701f);
            return r;
        }
        if(current==0x6EC70A299A448D0Dull){r[0]=1;return r;}
        if(current==0xAEF262DAD70A4BA1ull){
            assert(argcells==11 && !sea.dry && args[0]);
            Vector3 at{}; memcpy(&at,&args[1],sizeof(at));
            // The crest must track the simulated choppy surface, not the mean.
            assert(std::abs(at.z-sea.offset-1.12f)<.01f);
            sea.minY=std::min(sea.minY,at.y);sea.maxY=std::max(sea.maxY,at.y);
            ++sea.foam;return r;
        }
        if(current==0x5D9D3FC0230C96F5ull || current==0xD77EC09603574DC0ull){
            assert(argcells==3 && args[2]);
            if(sea.dry)return r;
            *reinterpret_cast<float*>(args[2])=sea.offset+(current==0xD77EC09603574DC0ull?1.f:0.f);
            r[0]=1;return r;
        }
    }
    if(introPhase!=StartupPhase::Off){
        using P=StartupPhase;
        const auto p=introPhase;
        const bool scene=p==P::JasonShot || p==P::LuciaShot || p==P::StoryHandoff ||
            p==P::InactiveShot || p==P::LoadingShot || p==P::FadingShot;
        switch(current){
            case 0x582C0998B0981713ull: r[0]=introTime;return r;
            case 0x6F9A64F38E2B40A7ull: r[0]=p==P::Loading || p==P::LoadingShot;return r;
            case 0x6471F11FF69D8A77ull: r[0]=p==P::NoPed ? 0 : p==P::OtherPed ? 43 : 42;return r;
            case 0xD1F0E9882BD42914ull: r[0]=p!=P::Missing;return r;
            case 0x18AFB44582A4E077ull: r[0]=p==P::Dead;return r;
            case 0x93551A734004CA67ull: r[0]=p!=P::Inactive && p!=P::InactiveShot;return r;
            case 0x6BB683FC651CCE47ull: r[0]=scene?(p==P::LuciaShot?0xD058819Fu:0x072B3FF4u):0;return r;
            case 0xCE552407408387F8ull: r[0]=p==P::LuciaShot;return r;
            case 0xB7CB1BED799F158Eull: r[0]=p!=P::ScriptCam && (!scene || p==P::LuciaShot || p==P::StoryHandoff);return r;
            case 0x138F8EF9DAEDBE35ull: r[0]=p==P::Handoff || p==P::StoryHandoff;return r;
            case 0x0430B50DC8065BD9ull: r[0]=p!=P::Black;return r;
            case 0x005D10DBF313339Cull: r[0]=p==P::FadeIn || p==P::FadingShot;return r;
            case 0x184772FFFD0C6410ull: r[0]=p==P::FadeOut;return r;
            case 0xAD6886E212DF34E0ull: r[0]=p==P::Switch;return r;
            case 0x787C014AF7A11514ull: r[0]=p==P::Teleport;return r;
        }
    }
    if(perfKit.enabled && perfCall(r))return r;
    if(rims.enabled && rimCall(r))return r;
    closetCall(r);
    if(current==0x817D5675EEA93911ull)garageFX[4]=float(args[0]);
    if(current==0xB1C924780BB2BB92ull)garageFX[5]=float(args[0]);
    if(args[0]==100){
      if(current==0x81CC3E91BDEEC47Aull||current==0xBC4DDF7E6F240053ull||current==0x92AF6741E1A564CAull)memcpy(r,garageFX,4);
      if(current==0xAD41E5E73182066Bull)memcpy(garageFX+1,args+2,4);
      if(current==0x8B353295CA526C73ull)memcpy(garageFX+2,args+2,4);
      if(current==0x4B9B99EE3A1262A6ull)garageFX[3]=float(args[2]);
    }
    if(args[0]==42 && args[2]==0){
        if(current==0xA062B76B21937A68ull)r[0]=focusCap>0;
        if(current==0xCB46515410D66217ull){
            float value=float(focusValue);memcpy(r,&value,sizeof(value));
        }
        if(current==0x8C63A2329E25363Cull){
            ++focusCalls;
            float amount=0;memcpy(&amount,&args[3],sizeof(amount));
            if(focusCap>0 && amount==100.f && args[4]==1 && !args[5] && focusValue>=0)
                focusValue=std::min(focusCap,focusValue+7);
        }
    }
    if(current==0x6471F11FF69D8A77ull)r[0]=42;
    if(story>=0 && story<=1 && args[0]==42 && args[2]<=20) {
        if(current==0xD6FBF21F5B371DC1ull)r[0]=ranks[story][args[2]];
        if(current==0xA2B82B1AA25ED1FDull) {
            ++rankWrites;
            if(args[3]<=10 && args[2]!=2)ranks[story][args[2]]=int(args[3]);
        }
    }
    if(current==0xB7CB1BED799F158Eull)r[0]=1;
    if(current==0x292E82253C0F6216ull && street.nextbotModel && args[0]==street.nextbotModel)r[0]=1;
    if(args[0]==42) {
        if(current==0x597BAD5A9A7A26AAull) care|=1;
        if(current==0x5A5BA7E8701DD98Aull) care|=2;
        if(current==0xA69C82E0D84FBFA0ull && args[1]==0) care|=4;
        if(current==0x255BC181638DF889ull) care|=8;
        if(current==0xE114E7D08D9DA933ull) care|=16;
        if(current==0x76405DE098A97F2Full) care|=32;
    }
    if(current==0xD21824F5CAB09D98ull)r[0]=(args[0]==1234 || args[0]==5678);
    if(current==0x9DB903CF05D701C5ull)++requests;
    if(current==0xD742B065B5269106ull)++releases;
    if(current==0x622A2E49ED7C4747ull)r[0]=++checks>=2;
    if(current==0xD1F0E9882BD42914ull)
        r[0]=args[0]==42 || (args[0]==100 && carPhase && carPhase!=4) || args[0]==101;
    if(current==0xA8DDB87144F9D4D4ull)r[0]=(carPhase==1);
    if(testModel && current==0x15B993B9A8320786ull)r[0]=63;
    if(testModel && current==0x1B6BD1B0CCD7EE98ull)bayCamera=args[0]!=0;
    if(testModel && current==0x3AC92C60BBEA0759ull && args[0]==63)r[0]=bayCamera;
    if(testModel && (args[0]==100 || args[0]==101)){
        if(current==0xBAF45734DD937C4Eull && args[2]==carPaint)carPaint=0;
        if(current==0x6DEF2C9A2589560Cull)r[0]=testModel;
        if(current==0x5F92584040AFFA8Bull)r[0]=args[2]==0xFDB508CB?carPaint:0;
        if(current==0xF8D9720AB9633C40ull && args[2]!=0xBAD)carPaint=uint32_t(args[2]);
    }
    if(current==0xCC9674C536710C5Cull && args[0]==0x100){
        *reinterpret_cast<int*>(args[1])=230;
        *reinterpret_cast<int*>(args[2])=73;
        *reinterpret_cast<int*>(args[3])=26;r[0]=1;
    }
    if((carriedMask || equipped || mappedCatalog) && args[0]==42){
        if(current==0x6DEF2C9A2589560Cull)r[0]=character;
        if(current==0x2BD74AAD0D65E791ull)r[0]=(carriedMask>>slot(uint32_t(args[2])))&1;
        // A newly given AdB FRA cannot be drawn until its ammo type is filled.
        constexpr uint32_t fraType=0x22CDA91D;
        if(current==0xCD94608B80152C74ull && args[2]==wheel[5])r[0]=fraType;
        if(current==0x85DF36CC23E9EDD3ull && args[3]==wheel[5]){
            assert(args[2]);*reinterpret_cast<int*>(args[2])=180;r[0]=1;
        }
        if(current==0xEE189281A02E1E0Full && args[2]==fraType){
            assert((carriedMask&(1u<<5)) && args[3]==180);
            fraAmmo=unsigned(args[3]);
        }
        if(current==0xAB6883F352096D4Dull){
            ++draws;
            if(args[2]==wheel[5] && !fraAmmo)return r;
            if(skippedDraws)--skippedDraws;
            else if(!blockDraw && (carriedMask&(1u<<slot(uint32_t(args[2])))))drawItem(uint32_t(args[2]));
        }
        if(current==0xC2A86DC7ED046A01ull){
            assert(slotInventory.holstered() && draws && blockDraw && argcells==8 && args[2] && args[3]);
            auto guid=reinterpret_cast<const uint64_t*>(args[2]);
            assert(!(args[2]&15) && guid[0]==333 && guid[1]==SlotInventory::high && !guid[2] && !guid[3]);
            ++guidDraws;
            if(inventoryMode==10)drawItem(wheel[4]);
            if(inventoryMode==18 && slotInventory.pdFitted.size()==3)drawItem(wheel[6]);
        }
    }
    if(slotInventory.active()){
        if(slotInventory.savedFra())assert(current!=0x097C22FBD51D88D4ull && current!=0x7EB4D8252084C7E1ull);
        storyPedCall(r,0x072B3FF4u,!slotInventory.pd90());
        if(current==0x5C09919CEC2DCB5Dull && args[0]==42)r[0]=storyInventory;
        if(slotInventory.noGuid()){
            if(current==0xC498B5E24B6DE1D7ull && args[0]==42){
                assert(argcells==3 && args[2]);
                return r;
            }
            if(current==0x8B7745B99260A055ull && args[0]==42)r[0]=1;
            if(current==0xE7A37576779202C1ull && args[2]==0x350BCC77){
                assert(argcells==5 && args[0]==storyInventory && args[1] && args[3]==0x3DABBFA7 && args[4]);
                auto parent=reinterpret_cast<const uint64_t*>(args[1]);
                assert(!parent[0] && !parent[1]);
                auto guid=reinterpret_cast<uint64_t*>(args[4]);
                guid[0]=330;guid[1]=SlotInventory::high;
                ++slotInventory.wardrobeReads;
                r[0]=1;
                return r;
            }
        }
        if(current==0xD7FA81D97726E299ull){
            assert(argcells==3 && args[0]==storyInventory && args[1]);
            auto guid=reinterpret_cast<const uint64_t*>(args[1]);
            assert(guid[0]==333 && guid[1]==SlotInventory::high);
            ++checksByGuid;
            return r; // The weapon compatibility native confirms no mods.
        }
        const bool child=current==0xD4C7C4BB3265B7A0ull;
        const bool equip=current==0x7AD89F2F8CBCEE1Dull;
        if(child || equip || current==0x3B546F7668FF1710ull){
            assert(argcells==4 && args[0]==storyInventory && args[1]);
            auto guid=reinterpret_cast<const uint64_t*>(args[1]);
            assert(guid[1]==SlotInventory::high);
            if(equip){
                assert(args[2]<=1);
                r[0]=slotInventory.equip(guid[0],args[2]!=0);
            }else{
                assert(child || !args[3]);
                auto out=reinterpret_cast<void*>(args[child?3:2]);
                assert(out);
                r[0]=slotInventory.record(child,guid[0],args[2],out);
            }
            return r;
        }
    }
    // A held rifle may expose its inventory compatibility without ever
    // publishing a complete item catalog. The two GUID words identify this copy.
    if(inventoryMode && equipped==wheel[4]){
        if(current==0x5C09919CEC2DCB5Dull && args[0]==42)r[0]=storyInventory;
        if(current==0xC498B5E24B6DE1D7ull && args[0]==42){
            assert(argcells==3 && args[2]);
            auto guid=reinterpret_cast<uint64_t*>(args[2]);
            guid[0]=weaponObject;
            guid[1]=inventoryMode==3?++guidReads:0xabcdef0123456789ull;
            r[0]=1;
        }
        if(current==0xD7FA81D97726E299ull){
            assert(argcells==3 && args[0]==storyInventory && args[1]);
            auto guid=reinterpret_cast<const uint64_t*>(args[1]);
            assert(guid[0]==weaponObject && (inventoryMode==3 || guid[1]==0xabcdef0123456789ull));
            ++checksByGuid;
            assert(args[2]!=0x2336101C && args[2]!=0xB305AFAD && args[2]!=0xD153FD0F);
            auto id=uint32_t(args[2]);
            r[0]=id==0xC46E2FAE || id==0x6C4A7835 || (id==0x4482F9B0 && inventoryMode!=2);
        }
    }
    if(current==0xEA6BBD45D8A1E164ull)
        r[0]=weaponCatalog(uint32_t(args[0]),reinterpret_cast<uint64_t**>(args[1]));
    if(equipped){
        if(current==0x465FE2ABC5781BB4ull && args[0]==42){*reinterpret_cast<uint64_t*>(args[2])=equipped;r[0]=1;}
        if(current==0x650F4A03C4C6F56Cull && args[0]==42 && equipped!=0x5595784Fu)r[0]=weaponObject;
        if(args[0]==weaponObject){
            if(current==0xD1F0E9882BD42914ull)r[0]=1;
            if(current==0x0BBE7D0D80981DB3ull && !hiddenFor)
                r[0]=mappedCatalog?mappedParts[slot(equipped)].count(uint32_t(args[2])):(fitted&args[2])!=0;
            if(current==0x097C22FBD51D88D4ull){writeComponent(uint32_t(args[2]),false);r[0]=1;}
            if(current==0x7EB4D8252084C7E1ull){
                assert(argcells==3 && args[2]);
                auto words=reinterpret_cast<const uint32_t*>(args[2]);
                const uint32_t count=words[2],capacity=words[3];
                assert(count && count<=40 && count<=capacity && words[4]==4);
                for(uint32_t i=0;i<count;i++){
                    const auto id=words[i+10];
                    if(id==4 || id==rejectedPart)return r; // Deliberate partial rejection
                    writeComponent(id,true);
                }
                r[0]=1;
            }
        }
    }
    if(args[0]==100){
        if(current==0x562E51A9867EED7Dull)repairMask|=1;
        if(current==0x74B9AB107423A466ull)repairMask|=2;
        if(current==0x0D73985FAA33551Bull)repairMask|=4;
        if(current==0x1C4136B3954D6E71ull)repairMask|=8;
        if(current==0x116EA2F58A73CB9Full)repairMask|=16;
    }
    if(current==0x27C85A0306D96E51ull && carPhase==1)r[0]=100;
    if(current==0xE5D157829F6B52FEull && carPhase>=2 && carPhase<=4)r[0]=100;
    if(current==0x8F49AC9944BF22DDull && args[0]==100)r[0]=carPhase==2 ? 42 : 43;
    if (args[0]==100 || args[0]==101) {
        if(current==0xF8A2AA2669087595ull && args[2]==1)++doorCalls;
        if(current==0xE0EF4FFB6A7C23C7ull && !args[2])++startA;
        if(current==0xEF7185CF3B34C7C6ull && !args[2])++startB;
    }
    if(current==0x158C3F087DC97878ull)r[0]=86;
    if(current==0x92E8F3C3EA28A89Full)r[0]=100;
    if(current==0x8A0D044446E8FB87ull){float f=55.f;memcpy(r,&f,sizeof(f));}
    if(current==0x9B2B5774602469A3ull){float f=100.f;memcpy(r,&f,sizeof(f));}
    if(storyStars>=0 && args[0]==42){
        if(current==0x6D738559B1B46693ull)storyStars=0;
        if(current==0x88C97E5E37D82C5Full)storyStars=int(args[2]);
    }
    if(current==0xF6740262543ACD06ull)r[0]=args[0]==42?(storyStars<0?2:storyStars):0;
    if(current==0x04D21127C5AD3A60ull)clockHour=(unsigned)args[0];
    if(current==0xAF7AB7A9697D509Full)memcpy(&timeScale,args,sizeof(float));
    if(current==0x6D40C881B2E5A6F3ull)clockPaused=(unsigned)args[0];
    if(current==0x01F6A4A5A6E8B0E5ull && args[1]==1 && args[2]==1)weatherHash=(unsigned)args[0];
    if(current==0x09D5557CAEFDE2C9ull || current==0x4358CD16B414BD51ull)r[0]=weatherHash;
    if(current==0xA30CCB4C6C838EE9ULL) r[0]=slot(uint32_t(args[0]))<std::size(wheel);
    if(current==0xAE6600DA1235EB35ULL) r[0]=args[0]==wheel[3] ? 0xD49321D4 : args[0]==wheel[6] ? 0xC6E9A5C5 : (args[0]==wheel[4] || args[0]==wheel[5]) ? 0x39D5C192 : 0x18D5FA97;
    if(street.key){
        auto& s=street;
        const auto id=args[0];
        const bool plane=id>=500 && id<532 && s.planes[id-500];
        if(current==0xD21824F5CAB09D98ull && id==s.key)r[0]=1;
        if(current==0x622A2E49ED7C4747ull && id==s.key)r[0]=1;
        if(current==0x32F80E5ECB9E97D7ull)r[0]=s.shooting;
        if(current==0x46F61F889670BA90ull)r[0]=s.aiming==1;
        if(current==0xB4913DED09CECB3Aull)r[0]=s.aiming==2;
        if(current==0xB41E31626C906982ull)r[0]=s.aiming>=3;
        if(current==0x13D4BE90ACAD1FDAull && s.aiming){
            Vector3 eye{1,-3,2,0};memcpy(r,&eye,sizeof eye);
        }
        if(current==0x7A22D9359FD97A42ull && s.aiming>=3){
            Vector3 rot{s.aiming==3?15.f:-5.f,0,0,0};memcpy(r,&rot,sizeof rot);
        }
        if(current==0x0121BBE16337CEB2ull && plane){
            memcpy(&s.rotation,&args[2],sizeof(Vector3));++s.turns;
        }
        if(current==0x72CA8A3B6BECD283ull)r[0]=s.swing;
        if(current==0x8F49AC9944BF22DDull && id==401 && s.occupied) r[0]=99;
        if(current==0x742054EA53D89812ull && id==42 && args[2]>86 && args[2]<=100) ++s.regen;
        if(current==0x4C80A64DFE011982ull)r[0]=1;
        if(id==42 && (current==0xFF5F4068312543A6ull || current==0xB68DFF497791C813ull))r[0]=s.height>0;
        if(id==42 && current==0x6C660BB25792A0F9ull){
            Vector3 at{0,0,float(s.height),0};memcpy(r,&at,sizeof(at));
        }
        if(current==0xB7CB1BED799F158Eull)r[0]=!s.lost;
        if(current==0xE5D157829F6B52FEull && s.useJet)r[0]=500;
        if(current==0xF206D80B2D261FB3ull){++s.lights;memcpy(&s.light,args,sizeof(Vector3));}
        auto& rocks=s.rocks;
        if(current==0x6256DACF8290A709ull){++s.blasts;memcpy(&rocks.blast,args,sizeof(Vector3));}
        if(current==0xF848F103C6D37271ull)r[0]=!rocks.missing;
        if(id>=700 && id<732 && rocks.items[id-700].key) {
            auto& rock=rocks.items[id-700];
            if(current==0xD1F0E9882BD42914ull || current==0x5C8A0210F5D85AB9ull)r[0]=1;
            if(current==0x6DEF2C9A2589560Cull)r[0]=rock.key;
            if(current==0x53E25C7ADC65CCAEull){++rocks.moves;memcpy(&rock.pos,args+2,sizeof(Vector3));}
            if(current==0x0121BBE16337CEB2ull)++rocks.turns;
            if(current==0x37B27ED0E86B4B03ull)rock.visible=args[2]!=0;
            if(current==0x294E68AB82610485ull)rock.frozen=args[2]!=0;
            if(current==0xF6BAC47309907DF6ull)rock.solid=args[2]!=0;
            if(current==0x5BB297DD3B238BE7ull){rock.burning=true;++rocks.ignited;}
            if(current==0x3BF3E1677C6F8AE2ull){rock.burning=false;++rocks.doused;}
        }
        if(current==0x42E65B68B32C7387ull) {
            auto obj=reinterpret_cast<Object*>(id);
            if(obj->a>=700 && obj->a<732 && rocks.items[obj->a-700].key) {
                auto& rock=rocks.items[obj->a-700];
                if(rock.burning)++s.wrong;
                rock={};*obj={};++rocks.removed;--rocks.live;
            }else ++s.wrong;
        }
        if(current==0x5CE1AA79C886F927ull && args[4]==1) {
            memcpy(&rocks.from,args,sizeof(Vector3));
            memcpy(&rocks.to,args+2,sizeof(Vector3));
            ++rocks.sweeps;
            r[0]=79;
        }
        if(current==0xAEF704E212175383ull && id==79) {
            const auto a=rocks.from,b=rocks.to;
            const bool hit=rocks.roof>0 && a.z>rocks.roof && b.z<=rocks.roof;
            *reinterpret_cast<uint64_t*>(args[1])=hit;
            if(hit) {
                const float f=(a.z-rocks.roof)/(a.z-b.z);
                *reinterpret_cast<Vector3*>(args[2])=Vector3{a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,rocks.roof,0};
            }
            r[0]=2;
            return r;
        }
        if(current==0x9CE61954D5D63565ull){
            *reinterpret_cast<float*>(args[2])=0.f;r[0]=1;
        }
        if(current==0xAEF704E212175383ull){
            ++s.probes;
            *reinterpret_cast<uint64_t*>(args[1])=s.aiming!=3;
            *reinterpret_cast<Vector3*>(args[2])=s.aiming==4?Vector3{1,20,0,0}:
                s.aiming?Vector3{1,57,2,0}:Vector3{0,30,1,0};r[0]=2;
        }
        if(current==0x05DEF27D30079634ull){
            static uint64_t nearby[10]={0,0,2,0,0,401,0,402,0,0};
            *reinterpret_cast<uint64_t*>(args[2])=reinterpret_cast<uint64_t>(nearby);
        }
        if(plane || id==401 || id==402){
            if(current==0xD1F0E9882BD42914ull || current==0xA03313B33C26950Bull)r[0]=1;
            if(current==0x6C660BB25792A0F9ull){Vector3 at{0,3,0,0};memcpy(r,&at,sizeof(at));}
            if(current==0x492847A4521D779Dull && id==402)r[0]=7;
            if(current==0x6DEF2C9A2589560Cull)r[0]=s.taken ? 987 : s.key;
        }
        if(current==0xCCC0F63B0EA170A2ull){if(id==401)++s.pushes;else if(id!=42)++s.wrong;}
        if(current==0x91692E90E3664484ull){
            Vector3 v{};memcpy(&v,&args[2],sizeof(v));
            if(plane && (s.aiming || v.y>=100.f)){++s.launches;s.velocity=v;}
            else if(id==401 && !s.occupied && !s.taken){
                if(v.y>50.f)++s.throws;
                else if(v.z>0.f && v.z<=24.01f)++s.lifts;
                else ++s.wrong;
            }else if(id==42){
                if(v.y>20.f)++s.dash;
                if(v.z<=-20.f)++s.dive;
            }else ++s.wrong;
        }
        if(current==0x73B58F071DF56F62ull){
            const auto v=reinterpret_cast<Vehicle*>(args[0])->a;
            if(v>=500 && v<532 && s.planes[v-500] && !s.taken && !(s.useJet && v==500)){
                s.planes[v-500]=false;--s.live;++s.deleted;
            }else ++s.wrong;
        }
    }
    if(spoof.active){
        if(current==0x93551A734004CA67ull)r[0]=!spoof.inactive;
        if(current==0x582C0998B0981713ull)r[0]=spoof.gameMs;
        if(current==0xE2DA35F466854298ull && args[0]==42)r[0]=spoof.seated;
        if(current==0x0D0D98B647F35D6Bull && args[0]==42)r[0]=spoof.ready;
        if(current==0x543FAA0BF5D54848ull && args[0]==42){
            assert(street.refills>0);
            ++spoof.primed;
        }
        if(current==0x465FE2ABC5781BB4ull && args[0]==42){
            *reinterpret_cast<uint64_t*>(args[2])=spoof.weapon;r[0]=1;
        }
        if(current==0xAE6600DA1235EB35ull)r[0]=spoof.group;
        if(current==0x2A060376D68F6D60ull)spoof.fire=args[1]!=0;
        if(current==0xF863094301664992ull)spoof.muted=unsigned(args[1]);
        if(current==0xE224B6D0A7FBE8EFull)r[0]=spoof.pressed && args[1]==spoof.pressed;
        if(current==0x6A8DA5B50C5DE432ull)r[0]=spoof.pressed && args[1]==spoof.pressed;
        if(current==0x389F90D37989AB34ull){
            // Two vectors, damage, flag, weapon, two-cell shooter and three trailing arguments.
            assert(argcells==12 && spoof.weapon && args[6]==spoof.weapon && args[7]==42 && args[8]==0);
            ++street.extraShots;
        }
        if(current==0x494358BE0455E1F9ull && args[0]==42)street.infiniteClip=args[2]!=0;
        constexpr unsigned ammoType=1234;
        if(current==0xCD94608B80152C74ull && args[0]==42 && args[2]==spoof.weapon)r[0]=ammoType;
        if(current==0x85DF36CC23E9EDD3ull && args[0]==42 && args[3]==spoof.weapon){
            *reinterpret_cast<int*>(args[2])=200;r[0]=1;
        }
        if(current==0xEE189281A02E1E0Full && args[0]==42 && args[2]==ammoType){
            assert(args[3]==200);++street.refills;
        }
        if(current==0xE2049E25B51B006Eull)r[0]=spoof.jacking;
        if(current==0x14E9193CDDCCA2CFull)r[0]=spoof.stolen;
        if(current==0x5ACC207E04945AEFull)memcpy(r,&spoof.speed,sizeof(float));
    }
    return r;
}
static mango_inspect::Pointer simulated{960,540,1920,1080};
VH_API HWND mangoInspectPointer(mango_inspect::Pointer* sample,unsigned size){
    if(!sample || size!=sizeof(*sample))return nullptr;
    *sample=simulated;simulated.wheel=0;
    return reinterpret_cast<HWND>(intptr_t(-1));
}
VH_API void testPoint(int x,int y,int wheel,int press){
    simulated={x,y,1920,1080,wheel,unsigned(press==2),unsigned(press==3)};
}
VH_API void testBegin(){overlayBeginFrame();}
VH_API unsigned testToasts(){
    auto n=unsigned(g_toasts.size());
    g_toasts.clear();
    return n;
}
VH_API float testIntroY(){
    return g_building.size()==1 && g_building[0].kind==MANGO_STARTUP_?g_building[0].y:0;
}
VH_API int testStartup(double now,const wchar_t* expected){
    if(!expected)return g_building.empty() && g_toasts.empty();
    if(g_building.size()!=1 || !g_toasts.empty())return 0;
    Item& it=g_building.front();
    if(it.kind!=MANGO_STARTUP_ || it.str!=expected || it.align<0)return 0;
    // testSave captures a still, independently of the clock exercises below.
    it.x=float(std::clamp(now-it.introStart,0.,mango_startup::duration));
    for(auto res:{std::pair{1280,720},std::pair{1920,1080},std::pair{3440,1440},std::pair{3840,2160}}){
        auto b=intro::box(it,res.first,res.second);
        if(b.l<0 || b.t<res.second*.64f || b.r>res.first*.45f || b.b>res.second)return 0;
    }
    auto frames=g_building;
    const auto at=it.introStart*1000;
    intro::Clock shown;
    if(shown.presented(at))return 0;
    // Cold start and a failed first draw. No animation time or sound is
    // consumed before the first successful layered-window presentation.
    shown.advance(frames,true,at+12);
    shown.advance(frames,true,at+310);
    if(frames[0].x!=0 || !shown.priming)return 0;
    const double base=at+425;
    if(!shown.presented(base) || shown.presented(base+5))return 0;
    if(mango_startup::expired(it.introStart+4.3,it.introStart,base*.001) ||
       !mango_startup::expired(it.introStart+4.7,it.introStart,base*.001))return 0;
    if(!shown.advance(frames,false,base+16) || std::abs(frames[0].x-.016f)>.0001f)return 0;
    const float prior=frames[0].x;
    const double deadline=shown.next;
    frames[0].x=0;
    shown.advance(frames,true,base+18);
    if(frames[0].x!=prior || shown.next!=deadline || shown.presented(base+19))return 0;
    if(!shown.advance(frames,false,base+390) || frames[0].x-prior>.034f)return 0;
    for(int ms=410;ms<=2400;ms+=16){
        float before=frames[0].x;
        shown.advance(frames,false,base+ms);
        if(frames[0].x<before || frames[0].x-before>.034f || shown.presented(base+ms))return 0;
    }
    if(frames[0].x!=float(mango_startup::settled) || shown.advance(frames,false,base+2850))return 0;
    shown.next=0; // Return from Alt+Tab with the same published list.
    shown.advance(frames,true,base+3000);
    if(shown.presented(base+3000) || std::abs(shown.next-(base+3480))>.01)return 0;
    if(!shown.advance(frames,false,base+3600) || !shown.advance(frames,false,base+4300) || shown.next!=0)return 0;
    shown.advance(frames,true,base+4800);
    if(shown.presented(base+4800) || frames[0].x!=float(mango_startup::duration))return 0;
    intro::Clock missed;
    missed.advance(frames,true,at+3500);
    if(missed.presented(at+3500) || missed.next!=0)return 0;
    intro::Clock cancelled;
    cancelled.advance(frames,true,at);
    frames.clear();
    cancelled.advance(frames,true,at+8);
    if(cancelled.next!=0 || cancelled.presented(at+10))return 0;
    if(!FindResourceW(reinterpret_cast<HMODULE>(&__ImageBase),MAKEINTRESOURCEW(103),L"WAVE"))return 0;
    return 1;
}
VH_API int testWorkshop(int field){
    int scenes=0,texts=0;
    for(const auto& item:g_building){
        if(item.kind==TEXT_)++texts;
        if(item.kind==RECT_ && item.w*item.h>.085f)return -1;
        if(!item.workshop)continue;
        if(field==4)return item.align;
        if(field==7)return item.motion?int(item.motion->yaw*1000):0;
        if(field==8)return item.motion?int(item.motion->vx*1000):0;
        if(field==1)return int(item.workshop->socket);
        if(field==5)return int(item.workshop->panX*1000);
        if(field==6)return int(item.workshop->panY*1000);
        if(field==2)return int(item.workshop->scale*100+.5f);
        ++scenes;
    }
    return field==3?texts:scenes;
}
VH_API int testSave(const wchar_t* file, int w, int h){
    if(const auto dir=_wgetenv(L"MANGO_TEST_PREVIEW_DIR");dir && !mango_native::previewGeneration.load()){
        preview_cache::Job job;
        job.dir=dir;
        if(!job.load(mango_native::root()) || !job.install())return 0;
    }
    static ID2D1Factory* d2d=nullptr;
    static IDWriteFactory* dw=nullptr;
    static IWICImagingFactory* wic=nullptr;
    static IWICBitmap* target=nullptr;
    static ID2D1RenderTarget* rt=nullptr;
    if(!rt && (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&d2d))||
       FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(&dw)))||
       FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)))||
       FAILED(wic->CreateBitmap(w,h,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&target))||
       FAILED(d2d->CreateWicBitmapRenderTarget(target,D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                     D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&rt))))return 0;
    if (wcsstr(file,L"Aircraft")) {
        const auto& compactBay=flightStudio(wic,false);
        const auto& commercialBay=flightStudio(wic,true);
        if(compactBay.size()!=mango_scene::N || commercialBay.size()!=mango_scene::N ||
           !std::memcmp(compactBay.data(),commercialBay.data(),mango_scene::N*sizeof(mango_studio::Pixel)))return 0;
    }
    if (wcsstr(file,L"Layout")) {
        if(_wgetenv(L"MANGO_TEST_VEHICLE_VIEWS")){
            // Exercise the real cache dispatcher and first drag, without
            // starting an overlay window or using any game-facing APIs.
            constexpr auto root="C:\\mods\\MangoMenu\\gallery\\3d\\@game\\cars\\";
            const auto emerus=std::string(root)+"emerus\\00_7C69B4_88939F_00_0.m3d";
            auto first=createTexture((emerus+"#0").c_str());
            auto rotated=createTexture((emerus+"#4").c_str());
            auto painted=createTexture((std::string(root)+"emerus\\00_FFFFFF_88939F_00_0.m3d#0").c_str());
            if(first<0 || rotated<0 || painted<0 || !mangoViewReady(first) ||
               mangoViewReady(rotated) || mangoViewReady(painted) || mangoViewReady(-1))return 0;
            auto key=wide(emerus.c_str());
            auto& views=mango_views::local();
            const auto* entry=views.match(key,0);
            if(!entry)return 0;
            auto& plate=flightStudio(wic,entry->wide!=0);
            std::vector<mango_scene::Pixel> expected,pixels;
            if(!views.read(*entry,plate,pixels))return 0;
            auto bad=*entry;
            bad.checksum^=1;
            if(views.read(bad,plate,expected) || !expected.empty())return 0;
            VehicleStandby standby;
            standby.select(wide((std::string(root)+"bison\\02_FFA329_88939F_00_0.m3d").c_str()));
            standby.select(key);
            if(!texture(rt,wic,first))return 0;
            mango_scene::Model prepared;
            for(int i=0;i<500 && !standby.take(key,prepared);++i)Sleep(10);
            if(prepared.key!=key || !prepared.highDetail || !prepared.project(0,expected,&plate) ||
               expected.size()!=pixels.size() || memcmp(pixels.data(),expected.data(),pixels.size()*sizeof(pixels[0])))return 0;
            if(!texture(rt,wic,rotated) || !mangoViewReady(rotated) || !texture(rt,wic,painted))return 0;
            puts("PASS native vehicle cache matches 3D pixels, latest selection warmup, orbit, custom paint and corruption");
        }
        // Decode the same local fixture with distinct IDs to exercise the real
        // overlay eviction path. No game files or downloaded pictures needed.
        namespace fs = std::filesystem;
        const auto dir = fs::absolute("fixtures/MangoMenu/gallery/hd");
        fs::create_directories(dir);
        const auto sample = dir/"sample.png";
        fs::copy_file("MangoMenu/themes/coast.png",sample,fs::copy_options::overwrite_existing);
        int first = -1;
        for (int i=0;i<22;i++) {
            int id=createTexture(sample.u8string().c_str());
            if (!i) first=id;
            if (id<0 || !texture(rt,wic,id)) return 0;
        }
        if (g_textures[first].bitmap || !texture(rt,wic,first)) return 0;
        size_t bytes=0;
        for (auto& tex:g_textures) if (tex.galleryUse && tex.bitmap) {
            auto sz=tex.bitmap->GetPixelSize();
            bytes+=size_t(sz.width)*sz.height*4u;
        }
        if (!bytes || bytes>24u*1024u*1024u) return 0;
        puts("PASS gallery bitmap budget and reload by ID");
    }
    // Exercise the same live D2D surface as the game, including updates at
    // the same resolution and the high-resolution pass after release.
    for(auto& row:g_building)if(row.motion){
        row.orbit={row.motion->yaw,row.motion->pitch,!row.motion->dragging};
        if(wcsstr(file,L"WorkbenchDrag")){
            WorkshopSurface test;
            const size_t count=g_textures.size();
            row.orbit={38.25f,14.f,false};
            auto first=test.render(rt,row);
            if(!first || first->GetPixelSize().width!=800 || test.pins.empty())return 0;
            row.orbit.yaw+=.34f;
            if(test.render(rt,row)!=first || test.pose.yaw!=row.orbit.yaw)return 0;
            row.orbit.fine=true;
            auto fine=test.render(rt,row);
            if(!fine || fine->GetPixelSize().width!=1600 || test.pins.empty() || count!=g_textures.size())return 0;
            puts("PASS D2D continuous orbit, reused bitmap and high-resolution finish");
        }
    }
    rt->BeginDraw(); paintArea(rt,dw,wic,g_building,nullptr,w,h,{0,0,float(w),float(h)});
    HRESULT hr=rt->EndDraw();
    IWICStream* stream=nullptr; IWICBitmapEncoder* enc=nullptr; IWICBitmapFrameEncode* frame=nullptr;
    const bool wide=wcsstr(file,L"Workbench")||wcsstr(file,L"VehicleShop")||wcsstr(file,L"Garage")||wcsstr(file,L"Inventaire")||wcsstr(file,L"Melee")||
                    wcsstr(file,L"Aircraft")||wcsstr(file,L"Counter")||wcsstr(file,L"Heli")||wcsstr(file,L"SpecialBuilds");
    WICRect area={26,33,wide ? 1230 : 550, wcsstr(file,L"Lorkydey") ? 478 : (wcsstr(file,L"Accueil")||wcsstr(file,L"Signature")) ? 622 : (wcsstr(file,L"Fun.") ? 795 : wcsstr(file,L"Powers.") ? 716 : 965)};
    if(wcsstr(file,L"Workbench")||wcsstr(file,L"Spoof")||wcsstr(file,L"PadKeyboard"))area={0,0,w,h};
    if(wcsstr(file,L"VehicleShop"))area={26,33,1214,760};
    if(wcsstr(file,L"ModAll"))area={26,33,1214,637};
    if(wcsstr(file,L"ModAllParts"))area={26,33,1214,588};
    if (wcsstr(file,L"UnlockAll"))area={26,33,550,709};
    if (wcsstr(file,L"Physique")) area={26,33,550,748};
    if (wcsstr(file,L"Update")) area={26,33,550,590};
    if (wcsstr(file,L"Layout")) area={26,33,550,750};
    if (wcsstr(file,L"MaxSize")) area={0,0,w,h};
    if (wcsstr(file,L"Startup")) area={0,h-360,520,360};
    bool ok=SUCCEEDED(hr)&&SUCCEEDED(wic->CreateStream(&stream))&&SUCCEEDED(stream->InitializeFromFilename(file,GENERIC_WRITE))&&
        SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc))&&SUCCEEDED(enc->Initialize(stream,WICBitmapEncoderNoCache))&&
        SUCCEEDED(enc->CreateNewFrame(&frame,nullptr))&&SUCCEEDED(frame->Initialize(nullptr))&&SUCCEEDED(frame->SetSize(area.Width,area.Height))&&SUCCEEDED(frame->WriteSource(target,&area))&&
        SUCCEEDED(frame->Commit())&&SUCCEEDED(enc->Commit());
    if(frame)frame->Release();if(enc)enc->Release();if(stream)stream->Release();

    return ok;
}
