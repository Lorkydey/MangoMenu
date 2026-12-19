// Offline substitute for the game-facing API. Real ViceHook Direct2D overlay.
#define wmain unused_overlaytest
#include "../third_party/vicehook/tests/overlaytest.cpp"
#undef wmain
#include <filesystem>
#include <set>
VH_API void scriptRegister(HMODULE,void(*)()){}
VH_API void scriptUnregister(HMODULE){}
static unsigned requests=0,releases=0,waits=0,checks=0;
static void advanceStore();
VH_API void scriptWait(DWORD ms){ if(ms==0){++waits;advanceStore();} }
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
VH_API BOOL getPadState(VhPad* p){*p={};return FALSE;}
VH_API uint32_t getGameVersion(){return 1794606036;}
VH_API uint32_t getHookVersion(){return 0x304;}
VH_API void logLine(const char* line){puts(line);}
VH_API void* getGameBase(){return nullptr;}
VH_API BOOL nativeExists(uint64_t){return TRUE;}
#include "rocks.h"
// A street, a mission car, one ambient car, and a tiny aircraft pool. Game-free.
struct Street {
    uint64_t key=0;
    int height=0, lifts=0, throws=0, dash=0, dive=0, regen=0;
    bool occupied=false;
    bool shooting=false, swing=false, lost=false, taken=false, useJet=false;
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
VH_API BOOL spawnPed(uint64_t,Vector3,float,Ped*){return FALSE;}
static uint64_t current=0,args[32]={}; static unsigned argcells=0;
VH_API void nativeInit(uint64_t id){ current=id; argcells=0; }
VH_API void nativePush64(uint64_t v){ if(argcells<32)args[argcells++]=v; }
static unsigned weatherHash=0, clockHour=99;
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
VH_API uint32_t testTime(int id) {return id==0?clockHour:weatherHash;}
static unsigned care=0;
VH_API unsigned testCare(){unsigned mask=care;care=0;return mask;}
// Model inventory and two independent copies of one vehicle for store tests.
// Exercise the same cell layout used by the public ViceHook API.
static bool bayCamera=false,mappedCatalog=false;
static uint32_t equipped=0, fitted=0, carPaint=0x100;
// Different catalogs, two local IDs for a suppressor, one partial match.
// A carried slot can become unavailable between preview and application.
static constexpr uint32_t wheel[]={0x63701876,0x29EB8AE0,0x362C337E,0x29E48687,0x298D4E30};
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
static uint32_t rejectedPart=0;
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
    return fitted;
}
static bool weaponCatalog(uint32_t hash,uint64_t** out){
    if(!out || (hash!=equipped && (heldCatalogOnly || !carriedMask || slot(hash)>=3)))return false;
    if(catalogMode==3)return false;
    if(catalogMode==4)return true; // valid empty list
    auto publish=[out](const auto& ids){
        if(catalogMode){
            // Some natives return their own list through the out parameter.
            // Leave caller storage empty to catch clients using the old list.
            struct alignas(16) PackedList {
                uint64_t reserved;
                uint32_t count,capacity,step,padding[5],hashes[11];
            };
            static_assert(offsetof(PackedList,hashes)==0x28);
            static PackedList packed{};
            if(std::size(ids)>std::size(packed.hashes))return false;
            packed.count=uint32_t(std::size(ids));
            packed.capacity=uint32_t(std::size(packed.hashes));
            packed.step=catalogMode==1?4:3;
            std::copy(std::begin(ids),std::end(ids),packed.hashes);
            *out=reinterpret_cast<uint64_t*>(&packed);
            return true;
        }
        auto list=*out;
        if(!list || (list[1]>>32)<std::size(ids) || list[2]!=8)return false;
        list[1]|=std::size(ids);
        std::copy(std::begin(ids),std::end(ids),list+5);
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
// An isolated story inventory with one shirt and a body item. Reuse the
// player handle on a character switch, as in the other story fixtures.
static int closetSex=-1;
static unsigned wardrobeWrites=0;
VH_API unsigned testCloset(int sex){
    if(sex!=-2)closetSex=sex;
    return wardrobeWrites;
}
static void closetCall(uint64_t* r){
    if(closetSex<0)return;
    const bool male=closetSex!=0;
    uint32_t owner=male?0x072B3FF4u:0xD058819Fu;
    if(current==0xCFF4391AEED220A9ull && args[0]==owner)r[0]=61;
    if(current==0x9351E011CE38F58Eull && args[0]==61)r[0]=42;
    if(current==0xE14D40F7F7B2B95Dull && args[0]==42)r[0]=owner;
    if(current==0x8B7745B99260A055ull && args[0]==42)r[0]=male;
    if(current==0x5C09919CEC2DCB5Dull && args[0]==42)r[0]=21;
    if(current==0x7AD89F2F8CBCEE1Dull || current==0xF6B90B9A3B4F8493ull)++wardrobeWrites;
    if(args[0]!=21)return;
    if(current==0xE7A37576779202C1ull && args[2]==0x350BCC77){
        *reinterpret_cast<uint64_t*>(args[4])=13;r[0]=1;
    }
    const bool child=current==0xD4C7C4BB3265B7A0ull;
    if(!child && current!=0x3B546F7668FF1710ull)return;
    uint64_t id=*reinterpret_cast<const uint64_t*>(args[1]);
    if(child){
        if(id==13 && closetSex==2 && args[2]==1)return;
        id+=1+args[2];
    }
    auto* out=reinterpret_cast<uint32_t*>(args[child?3:2]);
    out[0]=uint32_t(id);
    if(id>11)out[5]=uint32_t(id-1);
    if(id==11)out[14]=1;
    else if(id==12){out[4]=0x4F31C2D3;out[14]=1;}
    else if(id==13){out[4]=0x350BCC77;out[9]=0x3DABBFA7;out[14]=2;}
    else if(id==14)out[4]=male?0x28B9713F:0xF31883A7;
    else if(id==15){out[4]=male?0x5A25A67E:0xEE8FED89;out[10]=1;}
    else return;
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
VH_API uint64_t* nativeCall(){
    static uint64_t r[64]={};
    memset(r,0,sizeof(r));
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
        if(current==0xAB6883F352096D4Dull){
            ++draws;
            if(skippedDraws)--skippedDraws;
            else if(!blockDraw && (carriedMask&(1u<<slot(uint32_t(args[2])))))drawItem(uint32_t(args[2]));
        }
    }
    // A held rifle may expose its inventory compatibility without ever
    // publishing a complete item catalog. The two GUID words identify this copy.
    if(inventoryMode && equipped==wheel[4]){
        if(current==0x5C09919CEC2DCB5Dull && args[0]==42)r[0]=21;
        if(current==0xC498B5E24B6DE1D7ull && args[0]==42){
            assert(argcells==3 && args[2]);
            auto guid=reinterpret_cast<uint64_t*>(args[2]);
            guid[0]=weaponObject;
            guid[1]=inventoryMode==3?++guidReads:0xabcdef0123456789ull;
            r[0]=1;
        }
        if(current==0xD7FA81D97726E299ull){
            assert(argcells==3 && args[0]==21 && args[1]);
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
        if(current==0x650F4A03C4C6F56Cull && args[0]==42)r[0]=weaponObject;
        if(args[0]==weaponObject){
            if(current==0xD1F0E9882BD42914ull)r[0]=1;
            if(current==0x0BBE7D0D80981DB3ull && !hiddenFor)
                r[0]=mappedCatalog?mappedParts[slot(equipped)].count(uint32_t(args[2])):(fitted&args[2])!=0;
            if(current==0x097C22FBD51D88D4ull){writeComponent(uint32_t(args[2]),false);r[0]=1;}
            if(current==0x7EB4D8252084C7E1ull){
                auto list=reinterpret_cast<uint64_t*>(args[2]);
                if(!list || uint32_t(list[1])>40 || list[2]!=8)return r;
                for(uint32_t i=0;i<uint32_t(list[1]);i++){
                    if(list[i+5]==4 || list[i+5]==rejectedPart)return r; // Deliberate partial rejection
                    writeComponent(uint32_t(list[i+5]),true);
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
    if(current==0xF6740262543ACD06ull)r[0]=2;
    if(current==0x04D21127C5AD3A60ull)clockHour=(unsigned)args[0];
    if(current==0x01F6A4A5A6E8B0E5ull && args[1]==1 && args[2]==1)weatherHash=(unsigned)args[0];
    if(current==0x09D5557CAEFDE2C9ull || current==0x4358CD16B414BD51ull)r[0]=weatherHash;
    if(current==0xA30CCB4C6C838EE9ULL) r[0]=(args[0]==0x63701876||args[0]==0x298D4E30||args[0]==0x29EB8AE0||args[0]==0x362C337E||args[0]==0x29E48687);
    if(current==0xAE6600DA1235EB35ULL) r[0]=args[0]==0x29E48687 ? 0xD49321D4 : args[0]==0x298D4E30 ? 0x39D5C192 : 0x18D5FA97;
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
        if(current==0x465FE2ABC5781BB4ull && args[0]==42){
            *reinterpret_cast<uint64_t*>(args[2])=spoof.weapon;r[0]=1;
        }
        if(current==0xAE6600DA1235EB35ull)r[0]=spoof.group;
        if(current==0x2A060376D68F6D60ull)spoof.fire=args[1]!=0;
        if(current==0xF863094301664992ull)spoof.muted=unsigned(args[1]);
        if(current==0xE224B6D0A7FBE8EFull)r[0]=spoof.pressed && args[1]==spoof.pressed;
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
VH_API int testWorkshop(int field){
    int scenes=0,texts=0;
    for(const auto& item:g_building){
        if(item.kind==TEXT_)++texts;
        if(item.kind==RECT_ && item.w*item.h>.085f)return -1;
        if(!item.workshop)continue;
        if(field==4)return item.align;
        if(field==1)return int(item.workshop->socket);
        if(field==5)return int(item.workshop->panX*1000);
        if(field==6)return int(item.workshop->panY*1000);
        if(field==2)return int(item.workshop->scale*100+.5f);
        ++scenes;
    }
    return field==3?texts:scenes;
}
VH_API int testSave(const wchar_t* file, int w, int h){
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
    // Route a deterministic drag through the normal texture decoder and
    // pin renderer. No system input, game window or live navigation required.
    if(wcsstr(file,L"WorkbenchDrag")){
        for(auto& row:g_building)if(row.workshop && row.align>=0){
            auto path=g_textures.at(row.align).path;
            auto split=path.find(L'#');
            if(split==std::wstring::npos)return 0;
            mango_scene::Drag drag;
            drag.move(true,150,240,h);drag.move(true,299,347,h);drag.move(false,299,347,h);
            const int pose=drag.pose(0)+mango_scene::Turn::fine;
            row.align=int(g_textures.size());
            g_textures.push_back({std::to_wstring(pose)+path.substr(split)});
            auto bp=texture(rt,wic,row.align);
            if(!bp || bp->GetPixelSize().width!=1600 || g_textures[row.align].pins.empty())return 0;
        }
    }
    rt->BeginDraw(); paintArea(rt,dw,wic,g_building,nullptr,w,h,{0,0,float(w),float(h)});
    HRESULT hr=rt->EndDraw();
    IWICStream* stream=nullptr; IWICBitmapEncoder* enc=nullptr; IWICBitmapFrameEncode* frame=nullptr;
    const bool wide=wcsstr(file,L"Workbench")||wcsstr(file,L"VehicleShop")||wcsstr(file,L"Garage")||wcsstr(file,L"Inventaire")||wcsstr(file,L"Melee")||
                    wcsstr(file,L"Aircraft")||wcsstr(file,L"Counter")||wcsstr(file,L"Heli")||wcsstr(file,L"SpecialBuilds");
    WICRect area={26,33,wide ? 1230 : 550, wcsstr(file,L"Lorkydey") ? 405 : (wcsstr(file,L"Accueil")||wcsstr(file,L"Signature")) ? 622 : (wcsstr(file,L"Fun.") ? 795 : wcsstr(file,L"Powers.") ? 716 : 965)};
    if(wcsstr(file,L"Workbench")||wcsstr(file,L"Spoof"))area={0,0,w,h};
    if(wcsstr(file,L"VehicleShop"))area={26,33,1214,760};
    if(wcsstr(file,L"ModAll"))area={26,33,1214,637};
    if(wcsstr(file,L"ModAllParts"))area={26,33,1214,588};
    if (wcsstr(file,L"UnlockAll"))area={26,33,550,709};
    if (wcsstr(file,L"Physique")) area={26,33,550,748};
    if (wcsstr(file,L"Update")) area={26,33,550,590};
    if (wcsstr(file,L"Layout")) area={26,33,550,750};
    if (wcsstr(file,L"MaxSize")) area={0,0,w,h};
    bool ok=SUCCEEDED(hr)&&SUCCEEDED(wic->CreateStream(&stream))&&SUCCEEDED(stream->InitializeFromFilename(file,GENERIC_WRITE))&&
        SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc))&&SUCCEEDED(enc->Initialize(stream,WICBitmapEncoderNoCache))&&
        SUCCEEDED(enc->CreateNewFrame(&frame,nullptr))&&SUCCEEDED(frame->Initialize(nullptr))&&SUCCEEDED(frame->SetSize(area.Width,area.Height))&&SUCCEEDED(frame->WriteSource(target,&area))&&
        SUCCEEDED(frame->Commit())&&SUCCEEDED(enc->Commit());
    if(frame)frame->Release();if(enc)enc->Release();if(stream)stream->Release();

    return ok;
}
