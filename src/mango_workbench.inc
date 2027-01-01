// Weapon shop. Uses ViceHook's script thread only.
// compatibility and fitted state belong to this particular weapon and build.
namespace workbench {
using Parts=std::vector<uint32_t>;
constexpr uint64_t listMods=0xEA6BBD45D8A1E164ull, addMods=0x7EB4D8252084C7E1ull,
                   hasMod=0x0BBE7D0D80981DB3ull, removeMod=0x097C22FBD51D88D4ull,
                   heldId=0x650F4A03C4C6F56Cull;
constexpr size_t limit=40;
struct alignas(16) ScriptList {
    uint64_t reserved=0;
    uint32_t count=0,capacity=uint32_t(limit),step=sizeof(uint32_t);
    uint32_t padding[5]{};
    uint32_t hashes[limit]{};
};
static_assert(offsetof(ScriptList,hashes)==0x28,"1.0.2.1 item array");
bool contains(const Parts& v,uint32_t h){return std::find(v.begin(),v.end(),h)!=v.end();}
bool supported() {
    return getGameVersion()==KEROSENE_GAME_BUILD && game::nativeOk(heldId) &&
           game::nativeOk(hasMod) && game::nativeOk(addMods) && game::nativeOk(removeMod);
}
enum class ListState { Missing, Invalid, Ready };
Parts catalog(uint32_t hash,ListState* state=nullptr) {
    if(state)*state=ListState::Missing;
    if(!hash || !find(hash) || !supported() || !game::nativeOk(listMods))return {};
    // The engine owns the result. Supply an empty output cell, not a
    // pointer to a pretend managed array on our stack.
    alignas(16) uintptr_t out[2]{};
    if(!vh::invoke<BOOL>(listMods,uint64_t(hash),out) || !out[0])return {};
    constexpr size_t header=offsetof(ScriptList,hashes);
    constexpr size_t maxItems=1024;
    auto copy=[&](size_t offset,void* target,size_t bytes){
        SIZE_T read=0;
        return out[0]>=0x10000 && out[0]<=UINTPTR_MAX-offset-bytes &&
            ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(out[0]+offset),
                              target,bytes,&read) && read==bytes;
    };
    if(state)*state=ListState::Invalid;
    ScriptList storage;
    if(!copy(0,&storage,header))return {};
    if(!storage.count){if(state)*state=ListState::Missing;return {};}
    if(storage.count>storage.capacity || storage.count>maxItems ||
       (storage.step!=4 && storage.step!=8))return {};
    // Copy before another native call or yield can invalidate the array.
    uint32_t raw[maxItems*2];
    if(!copy(header,raw,storage.count*storage.step))return {};
    Parts items;
    for(uint32_t i=0;i<storage.count;i++){
        uint32_t id=raw[i*(storage.step/sizeof(uint32_t))];
        if(id && id!=hash && !contains(items,id))items.push_back(id);
    }
    if(state && !items.empty())*state=ListState::Ready;
    return items;
}
Entity held(uint32_t hash) {
    auto p=game::me();
    if(!supported() || !game::exists(p) || currentWeapon(p)!=hash)return {};
    auto obj=WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX(p,0);
    return game::exists(obj)?obj:Entity{};
}
Parts readParts(const Entity& obj,const Parts& menu) {
    Parts parts;
    if(obj.valid())for(auto id:menu)
        if(vh::invoke<BOOL>(hasMod,obj,uint64_t(id)))parts.push_back(id);
    return parts;
}
struct Preset {
    uint32_t weapon=0;
    std::string name;
    Parts parts;
    bool favorite=false;
};
bool compatible(const Preset& p,const Parts& menu) {
    if(!p.weapon || menu.empty() || p.parts.size()>limit)return false;
    for(auto id:p.parts)if(!contains(menu,id))return false;
    return true;
}
bool same(const Parts& a,const Parts& b) {
    return a.size()==b.size() && std::all_of(a.begin(),a.end(),[&](uint32_t k){return contains(b,k);});
}
bool change(const Entity& obj,const Parts& before,const Parts& want) {
    if(want.size()>limit || before.size()>limit)return false;
    for(auto id:before)if(!contains(want,id) && !vh::invoke<BOOL>(removeMod,obj,uint64_t(id)))return false;
    ScriptList in;
    for(auto id:want)if(!contains(before,id))in.hashes[in.count++]=id;
    return !in.count || vh::invoke<BOOL>(addMods,obj,&in);
}
Parts heldChoices(uint32_t weapon,const Entity& obj);
// Read back every changed part. A refused mix gets a best-effort rollback.
bool fitChecked(const Preset& p,const Entity& obj,const Parts& menu,const Parts& before) {
    if(!compatible(p,menu) || !obj.valid() || !(held(p.weapon)==obj))return false;
    if(before.size()>limit)return false;
    if(same(before,p.parts))return true;
    const bool ok=change(obj,before,p.parts);
    if(!(held(p.weapon)==obj))return false;
    auto after=readParts(obj,menu);
    if(ok && same(p.parts,after))return true;
    if(!same(before,after)) {
        change(obj,after,before);
        if(!same(before,readParts(obj,menu)))util::notify("Check weapon. Restore incomplete.");
    }
    return false;
}
bool fit(const Preset& p) {
    auto obj=held(p.weapon);
    if(!obj.valid())return false;
    auto menu=heldChoices(p.weapon,obj);
    return fitChecked(p,obj,menu,readParts(obj,menu));
}
int bench=-1,saved=-1,stars=-1,choose=-1,editId=0;
Preset draft;
bool live=false,previewOnly=false,mergeOnDraw=false;
Parts available;
namespace multi { bool locked(); void manualEdit(uint32_t hash); }
unsigned benchSession=0;
void apply(Preset p,bool fromBench=false);
std::wstring path(){return util::dataDir()+L"weapon_presets.ini";}
using Library=std::map<int,Preset>;
Library library;
std::map<uint32_t,std::string> labels;
std::string cleanName(std::string text) {
    for(char& c:text)if(c=='|' || c=='\r'||c=='\n'||c=='\t')c=' ';
    text=util::trim(text);
    if(text.size()>80){size_t n=80;while(n && (uint8_t(text[n])&192)==128)--n;text.resize(n);}
    return text;
}
uint32_t hex(const std::string& s){
    if(s.size()!=8 || s.find_first_not_of("0123456789abcdefABCDEF")!=s.npos)return 0;
    return uint32_t(strtoul(s.c_str(),nullptr,16));
}
std::string pack(const Preset& p) {
    auto s=util::fmt("%08X|%d|%s|",p.weapon,int(p.favorite),cleanName(p.name).c_str());
    if(p.parts.empty())s+="-";
    else for(auto id:p.parts)s+=util::fmt("%s%08X",s.back()=='|'?"":",",id);
    return s;
}
Preset unpack(const std::string& line) {
    auto f=util::split(line,'|');
    if(f.size()!=4 || (f[1]!="0" && f[1]!="1") || f[3].empty())return {};
    Preset p{hex(f[0]),cleanName(f[2]),{},f[1]=="1"};
    if(!p.weapon || p.name.empty())return {};
    if(f[3]!="-")for(auto& part:util::split(f[3],',')){
        uint32_t id=hex(part);
        if(!id || contains(p.parts,id) || p.parts.size()>=limit)return {};
        p.parts.push_back(id);
    }
    return p;
}
void reload() {
    library.clear();labels.clear();
    util::Ini file;
    file.load(path());
    for(const auto& row:file.kv){
        if(row.first.rfind("alias.",0)==0) {
            uint32_t id=hex(row.first.substr(6));
            auto label=cleanName(row.second);
            if(id && !label.empty())labels[id]=label;
        } else if(row.first.rfind("preset.",0)==0 && row.second.size()<512){
            int id=atoi(row.first.c_str()+7);
            auto p=unpack(row.second);
            if(id>0 && id<=200 && p.weapon)library[id]=p;
        }
    }
}
bool commit() {
    util::Ini file;
    for(auto& row:library)file.set(util::fmt("preset.%d",row.first),pack(row.second));
    for(auto& row:labels)file.set(util::fmt("alias.%08X",row.first),row.second);
    if(file.save(path(),"# Mango | weapon hash, star, name and component hashes\n"))return true;
    reload();util::notify("Can't save weapon presets");return false;
}
void writePreset(Preset p,int id) {
    if(!compatible(p,available))return util::notify("Unsupported parts in the selection");
    if(!id)for(id=1;library.count(id);++id){}
    if(id>200)return util::notify("Preset limit reached");
    library[id]=p;
    if(!commit())return;
    editId=id;draft=p;
    util::notify("Preset saved");
    ui::refresh();
}
std::map<uint32_t,std::string> identified;
std::string artwork(uint32_t hash){
    auto known=identified.find(hash);
    return known!=identified.end()?known->second:util::fmt("items/%08X",hash);
}
const mango_native::Listing* listing(uint32_t h) {
    return mango_native::find(util::toWide(artwork(h)));
}
void resolveArtwork(uint32_t hash,const Entity& object){
    auto known=mango_native::find(util::toWide(util::fmt("items/%08X",hash)));
    if(known && !known->similar)return;
    if(!object.valid())return;
    const auto model=game::modelOf(object);
    if(!model)return;
    identified.erase(hash);
    static const struct { const char *name,*image; } assets[]={
#include "mango_identify.inc"
    };
    for(auto& asset:assets){
        if(model!=util::modelKey(asset.name) && model!=util::joaat(asset.name))continue;
        identified[hash]=asset.image;
        return;
    }
}
// An archive drawable identifies a mesh, NOT an inventory modification.
// Store only the latter in drafts, saves and native requests. Convert to a
// model only at the preview boundary. The same mesh can have different mods
// on different weapons (or even multiple variants on one weapon).
struct Component { uint32_t weapon,mod,model; };
constexpr Component components[]={
#include "mango_components.inc"
};
auto firstComponent(uint32_t weapon){
    return std::lower_bound(std::begin(components),std::end(components),weapon,
        [](const Component& c,uint32_t h){return c.weapon<h;});
}
uint32_t previewModel(uint32_t weapon,uint32_t id){
    auto first=firstComponent(weapon);
    for(auto c=first;c!=std::end(components) && c->weapon==weapon && c->mod<=id;++c)
        if(c->mod==id)return c->model;
    return id;
}
const mango_native::Mount* partMount(uint32_t weapon,uint32_t id){
    return mango_native::mountFor(listing(weapon),previewModel(weapon,id));
}
Parts archiveChoices(uint32_t weapon){
    Parts ids;
    auto model=listing(weapon);
    if(!model || !model->count || model->similar)return ids;
    for(auto c=firstComponent(weapon);c!=std::end(components) && c->weapon==weapon;++c)
        if(mango_native::mountFor(model,c->model))ids.push_back(c->mod);
    return ids;
}
// Old setups can contain drawable IDs. Only migrate a unique choice for
// this exact weapon, never a guess based on an accessory's label or slot.
void migrate(Preset& p,const Parts& menu){
    for(auto& id:p.parts){
        if(contains(menu,id))continue;
        uint32_t found=0;
        for(auto candidate:menu)if(previewModel(p.weapon,candidate)==id){
            if(found){found=0;break;}
            found=candidate;
        }
        if(found && !contains(p.parts,found))id=found;
    }
}
constexpr uint64_t getInventory=0x5C09919CEC2DCB5Dull, getGuid=0xC498B5E24B6DE1D7ull;
enum class Query { Unavailable, Changed, Empty, FittedOnly, Ready };
// The item catalog may be absent or partial after a draw. Ask the game
// about the actual inventory copy, not the drawable. No yield or writes
// during discovery. Discard results if the instance changes under us.
Query inventoryChoices(uint32_t weapon,const Entity& obj,Parts& menu){
    constexpr uint64_t accepts=0xD7FA81D97726E299ull;
    if(!obj.valid() || !game::nativeOk(getInventory) || !game::nativeOk(getGuid) ||
       !game::nativeOk(accepts) || !(held(weapon)==obj))return Query::Unavailable;
    const auto ids=archiveChoices(weapon);
    if(ids.empty())return Query::Unavailable;
    auto ped=game::me();
    int inv=vh::invoke<int>(getInventory,ped);
    alignas(16) uint64_t guid[4]{},again[4]{};
    // Story inventories use high-bit IDs (0xC0000002/3). The signed
    // SDK represents both as negative. Only 0 and -1 are sentinels.
    if(inv==0 || inv==-1 || !vh::invoke<BOOL>(getGuid,ped,guid) || !(guid[0]|guid[1]))return Query::Unavailable;
    Parts extra;
    bool newOptions=false;
    for(auto id:ids)if(!contains(menu,id)){
        if(vh::invoke<BOOL>(hasMod,obj,uint64_t(id)))extra.push_back(id);
        else if(vh::invoke<BOOL>(accepts,inv,guid,uint64_t(id))){
            extra.push_back(id);
            newOptions=true;
        }
    }
    if(!(held(weapon)==obj) || !(ped==game::me()) || vh::invoke<int>(getInventory,ped)!=inv ||
       !vh::invoke<BOOL>(getGuid,ped,again) || guid[0]!=again[0] || guid[1]!=again[1])return Query::Changed;
    if(extra.empty())return Query::Empty;
    menu.insert(menu.end(),extra.begin(),extra.end());
    return newOptions?Query::Ready:Query::FittedOnly;
}
Parts heldChoices(uint32_t weapon,const Entity& obj){
    auto menu=catalog(weapon);
    if(obj.valid())inventoryChoices(weapon,obj,menu);
    return menu;
}
// Several short catalog names also occur in vehicle handling and menu settings.
// Give the weapon meanings their own translations, without changing the catalog.
const char* mountLabel(const mango_native::Mount& mount) {
    const std::string_view name=mount.label;
    if(name=="Stock")return "Shoulder stock";
    if(name=="Light")return "Weapon light";
    if(name=="Grip")return "Gun grip";
    if(name=="Slide")return "Pistol slide";
    if(name=="Scope")return "Telescopic sight";
    return mount.label;
}
std::string partTitle(uint32_t id,uint32_t weapon) {
    if(labels.count(id))return labels.at(id);
    if(auto p=partMount(weapon,id))
        return util::fmt("%s %02u",i18n::tr(mountLabel(*p)).c_str(),p->number);
    return {};
}
std::string label(uint32_t id) {
    auto title=partTitle(id,draft.weapon);
    if(!title.empty())return title;
    if(labels.count(id))return labels.at(id);
    for(const auto& entry:kWeaponTable)if(entry.hash==id)return i18n::nameHash("weapon",id,entry.name);
    return util::fmt("Part %08X",id);
}
void art(ui::Item& row,const Preset& p) {
    auto w=find(p.weapon);
    if(!w)return;
    row.mangoImage=artwork(p.weapon);
    row.mangoFamily=groups::names[w->family];
    row.storeRow=true;
    row.studioTitle=shownName(p.weapon);
    // Only draw recognizable categories. Unnamed parts are shown by ID
    // and can be named by the player after inspecting the equipped weapon.
    for(auto id:p.parts) {
        auto mount=partMount(p.weapon,id);
        if(mount && row.kit.size()<8*32)row.kit+=util::fmt("%08X",mount->id);
        // Classify the raw catalog label or player alias, independent of the UI language.
        auto n=util::lower(labels.count(id)?labels.at(id):mount?mount->label:"");
        auto has=[&](const char* q){return n.find(q)!=n.npos;};
        if(has("suppress")||has("silenc")||has("muzzle"))row.studioFlags|=1;
        if(has("scope")||has("sight")||has("optic")||has("reflex"))row.studioFlags|=2;
        if(has("mag")||has("clip")||has("chargeur"))row.studioFlags|=4;
        if(has("light")||has("laser")||has("grip")||has("lampe"))row.studioFlags|=8;
    }
    row.studioDemo=false;
    for(auto id:p.parts) {
        auto name=partTitle(id,p.weapon);
        row.studioParts.emplace_back(name.empty()?util::fmt("Part %08X",id):name,"Fitted");
    }
}
#include "mango_weapon_batch.inc"

// Worker only. A matching weapon hash can precede the actual hand object.
// Revalidate the actual mod IDs after drawing and after each object replacement.
enum class Result { Fitted, Changed, NotReady, Unsupported, TooMany, Refused, RestoreFailed };
#include "mango_weapon_inventory.inc"
Result equipParts(const Carrier& actor,Preset p,Parts& menu,Parts* fitted=nullptr,bool merge=false,bool exactLoadout=false){
    for(int attempt=0;attempt<2;++attempt){
        Entity obj{};
        int stable=0;
        bool usedInventory=false;
        menu.clear();
        for(int frame=0;frame<45;++frame){
            if(!actor.valid())return Result::Changed;
            auto current=held(p.weapon);
            if(current.valid() && current==obj){
                if(++stable>=2 && (stable==2 || stable%4==0)){
                    ListState state;
                    menu=catalog(p.weapon,&state);
                    if(state==ListState::Invalid){
                        util::log("Workbench %08X: invalid native item list",p.weapon);
                        return Result::Unsupported;
                    }
                    // An inventory instance can confirm parts missing from the item list.
                    // Probe only a few times while the pickup settles.
                    const bool probe=stable==2 || stable%12==0 || compatible(p,menu);
                    Query q=Query::Unavailable;
                    if(probe){
                        q=inventoryChoices(p.weapon,obj,menu);
                        if(q==Query::Changed)return Result::NotReady;
                        usedInventory=q==Query::Ready;
                    }
                    // Keep fixed assembly pieces out of the removal,
                    // verification and rollback reads of a loadout.
                    if(exactLoadout)rack::excludeFixed(p.weapon,menu);
                    if(probe && stable>=12 && !compatible(p,menu) &&
                       (exactLoadout || (state==ListState::Missing && q!=Query::Ready && !p.parts.empty()))){
                        util::log("Workbench %08X: checking owned inventory slots",p.weapon);
                        menu.clear(); // Preview IDs are never a live object catalog.
                        return rack::apply(actor,p,fitted,nullptr,exactLoadout);
                    }
                    auto resolved=p;
                    migrate(resolved,menu);
                    if(compatible(resolved,menu)){p.parts=std::move(resolved.parts);break;}
                }
            }else{
                stable=0;
                menu.clear();
                obj=current;
            }
            WAIT(0);
        }
        if(!actor.valid())return Result::Changed;
        if(!obj.valid() || !(held(p.weapon)==obj))return Result::NotReady;
        if(!compatible(p,menu)){
            auto bad=std::find_if(p.parts.begin(),p.parts.end(),[&](uint32_t id){return !contains(menu,id);});
            util::log("Workbench %08X: %zu options, unconfirmed mod %08X",p.weapon,menu.size(),
                      bad==p.parts.end()?0u:*bad);
            return Result::Unsupported;
        }
        auto before=readParts(obj,menu);
        if(exactLoadout){
            // A live catalog lists possible choices. The object can still
            // report no parts while the inventory has a fitted optic.
            // Verify hidden slots even if the request itself is empty.
            Parts inventory;
            if(rack::snapshot(actor,p.weapon,inventory) && std::any_of(inventory.begin(),inventory.end(),
                [&](uint32_t id){return !contains(before,id);})){
                for(auto id:before)if(!contains(inventory,id))return Result::NotReady;
                return rack::apply(actor,p,fitted,nullptr,true);
            }
        }
        // A preview opened before drawing has no snapshot of factory parts.
        // Leave other slots alone. Explicit saved builds and removals stay exact.
        auto want=p.parts;
        if(merge)for(auto old:before){
            auto installed=partMount(p.weapon,old);
            bool replacedSlot=installed && std::any_of(p.parts.begin(),p.parts.end(),[&](uint32_t id){
                auto next=partMount(p.weapon,id);
                return next && next->socket==installed->socket;
            });
            if(!replacedSlot && !contains(want,old))want.push_back(old);
        }
        if(before.size()>limit || want.size()>limit)return Result::TooMany;
        if(usedInventory)util::log("Workbench %08X: checked parts on the inventory weapon",p.weapon);
        bool accepted=same(before,want) || change(obj,before,want);
        bool replaced=false;
        int verified=0;
        Parts after;
        // A pickup can rebuild the object after a successful native call.
        // Confirm on consecutive frames. Never undo against a stale object.
        // A late match gets its full two confirmation frames.
        for(int frame=0;frame<10 || (verified && frame<12);++frame){
            WAIT(0);
            if(!actor.valid())return Result::Changed;
            if(!(held(p.weapon)==obj)){replaced=true;break;}
            after=readParts(obj,menu);
            if(same(after,want)){
                if(++verified==3){
                    if(fitted)*fitted=std::move(after);
                    return Result::Fitted;
                }
            }else{
                verified=0;
                if(!accepted)break;
            }
        }
        if(replaced)continue;
        if(accepted && same(before,after) && !attempt)continue;
        if(!same(before,after)){
            change(obj,after,before);
            WAIT(0);
            if(!actor.valid())return Result::Changed;
            if(!(held(p.weapon)==obj) || !same(before,readParts(obj,menu)))return Result::RestoreFailed;
        }
        return Result::Refused;
    }
    return Result::NotReady;
}

// Do not assume that issuing a selection means the game actually drew it.
// A weapon may be carried without a drawable hand object (e.g. holstered).
enum class Selection { Hand, Wheel, Unavailable };
Selection selectWeapon(rack::Session& wheel){
    const auto& actor=wheel.actor;
    const auto hash=wheel.weapon;
    if(!actor.valid() || !carried(actor.p,hash))return Selection::Unavailable;
    // Use the same order as Give Weapons. Infinite Ammo only services the
    // currently drawn weapon, which may still be a completely different gun.
    fillAmmo(actor.p,hash);
    const auto original=currentWeapon(actor.p);
    auto switched=[&](uint32_t cur){
        if(!cur || cur==kUnarmed || cur==original || cur==hash)return false;
        util::log("Workbench %08X: hand changed from %08X to %08X; stopping",hash,original,cur);
        return true;
    };
    bool drawn=actor.draw(hash,30);
    if(!actor.valid() || !carried(actor.p,hash))return Selection::Unavailable;
    if(!drawn){
        const auto now=currentWeapon(actor.p);
        if(switched(now))return Selection::Unavailable;
        wheel.inv=rack::storyInventory(actor);
        const bool sent=rack::selectCopy(wheel);
        util::log("Workbench %08X: hash draw pending, current %08X, wheel copy %d, GUID draw %d",
                  hash,now,wheel.gun!=rack::Guid{},sent);
        // Keep the original overall pickup budget. Do not restart the draw
        // animation while the GUID selection is still being processed.
        if(sent){
            for(int i=0;i<30 && actor.valid() && carried(actor.p,hash);++i){
                auto cur=currentWeapon(actor.p);
                if(cur==hash){drawn=true;break;}
                if(switched(cur))return Selection::Unavailable;
                WAIT(0);
            }
        }else drawn=actor.draw(hash,30);
    }
    for(int i=0;drawn && i<12 && actor.valid() && !held(hash).valid();++i)WAIT(0);
    if(!actor.valid() || !carried(actor.p,hash))return Selection::Unavailable;
    if(held(hash).valid()){
        if(wheel.gun!=rack::Guid{}){
            rack::Record exact;
            if(!wheel.resolve(exact))return Selection::Unavailable;
        }
        return Selection::Hand;
    }
    const auto current=currentWeapon(actor.p);
    if(switched(current))return Selection::Unavailable;
    if(!wheel.inv)wheel.inv=rack::storyInventory(actor);
    rack::Record exact;
    const bool pinned=wheel.inv && wheel.resolve(exact);
    util::log("Workbench %08X: carried without hand object, current %08X, unique wheel copy %d",
              hash,current,pinned);
    return pinned?Selection::Wheel:Selection::Unavailable;
}

std::map<uint32_t,size_t> cursor;
void apply(Preset p,bool fromBench) {
    if(multi::locked())return;
    if(jobs::busy())return util::notify("Wait for the current job");
    auto ped=game::me();
    if(!game::exists(ped))return util::notify("Character unavailable");
    Carrier actor{ped,game::modelOf(ped)};
    if(!actor.valid() || !supported() || !find(p.weapon))return util::notify("Unavailable setup");
    const auto allowed=catalog(p.weapon);
    migrate(p,allowed);
    const bool pending=!compatible(p,allowed);
    const bool merge=fromBench && mergeOnDraw;
    // An unrecognized preset must never trigger a give. Where the catalog
    // is only exposed on draw, require the exact model and a free slot.
    if(pending){
        auto candidates=archiveChoices(p.weapon);
        for(auto id:allowed)if(!contains(candidates,id))candidates.push_back(id);
        migrate(p,candidates);
        if(!compatible(p,candidates))return util::notify("Setup unavailable. Check your parts.");
    }
    const auto session=benchSession;
    g_applying=jobs::post("Applying weapon",[actor,p,pending,session,fromBench,merge]{
        ReleaseLoadout release;
        auto fail=[&](const char* reason){
            util::log("Workbench %08X (%zu parts): %s",p.weapon,p.parts.size(),reason);
            util::notify("%s",i18n::tr(reason).c_str());
        };
        if(!actor.valid())return fail("Character changed");
        if(!p.parts.empty()){
            std::string requested;
            for(auto id:p.parts)requested+=util::fmt(" %08X",id);
            util::log("Workbench %08X: requested%s",p.weapon,requested.c_str());
        }
        rack::Session wheel{actor,p.weapon,0};
        wheel.wheelOnly=true;
        auto target=Selection::Hand;
        if(!held(p.weapon).valid()){
            if(!actor.put(p.weapon,{p.weapon},!pending))
                return fail(!actor.valid()?"Character changed":pending?"Free a weapon slot and retry":"Could not give weapon");
            target=selectWeapon(wheel);
            if(!actor.valid())return fail("Character changed");
            if(target==Selection::Unavailable || (target==Selection::Wheel && p.parts.empty())){
                if(!carried(actor.p,p.weapon))return fail("Weapon left the wheel");
                if(p.parts.empty() && merge)return fail("Added to weapon wheel. Currently holstered.");
                return fail("Could not identify the weapon. No parts changed.");
            }
        }
        multi::manualEdit(p.weapon);
        // An untouched first preview requests the weapon alone. Do not
        // clear its factory parts or require an attachment list to draw it.
        if(merge && p.parts.empty()){
            util::notify("Equipped %s",shownName(p.weapon).c_str());
            return;
        }
        const bool holstered=target==Selection::Wheel;
        Parts menu,fitted;
        const auto result=holstered?rack::apply(actor,p,&fitted,&wheel):equipParts(actor,p,menu,&fitted,merge);
        switch(result){
            case Result::Changed:return fail("Character changed");
            case Result::NotReady:return fail("Weapon changed. Draw it and retry.");
            case Result::Unsupported:return fail(menu.empty()?"Weapon slots unavailable. See ViceHook.log.":"Incompatible part. Check your build.");
            case Result::TooMany:return fail("Too many parts on this weapon.");
            case Result::Refused:return fail(holstered?"On weapon wheel. Setup refused.":"Weapon equipped. Setup refused.");
            case Result::RestoreFailed:return fail("Check weapon. Restore incomplete.");
            case Result::Fitted:break;
        }
        if(fromBench && benchSession==session && draft.weapon==p.weapon && ui::currentMenu()==bench){
            draft.parts=std::move(fitted);
            mergeOnDraw=merge && menu.empty();
            if(!menu.empty() && (previewOnly || !same(available,menu))){
                previewOnly=false;available=std::move(menu);cursor.clear();
            }
            if(ui::isOpen())ui::refresh(); // F11 also refreshes this draft on reopen.
        }
        const bool inHand=held(p.weapon).valid();
        util::notify(inHand?"Equipped %s  /  %zu part%s":"Fitted %s in inventory  /  %zu part%s",
                     shownName(p.weapon).c_str(),p.parts.size(),i18n::plural(p.parts.size()));
    });
    // The worker owns a copy of the build. Leave presets and rejected requests open.
    if(g_applying && fromBench && ui::isOpen() && ui::currentMenu()==bench)ui::close();
}
int editingSet=-1;
std::string editingName;
void open(uint32_t hash,int id=0,int setIndex=-1) {
    if(multi::locked())return;
    ++benchSession;
    cursor.clear();
    validate();reload();
    if(!find(hash)){
        auto ped=game::me();
        if(!hash || hash==kUnarmed || !game::exists(ped) || currentWeapon(ped)!=hash ||
           !WEAPON::IS_WEAPON_VALID(hash))return util::notify("Equip a weapon first");
        g_all.push_back({hash,util::fmt("Weapon %08X",hash),WEAPON::GET_WEAPONTYPE_GROUP(hash)});
    }
    auto obj=held(hash);
    resolveArtwork(hash,obj);
    mergeOnDraw=!obj.valid() && !id && setIndex<0;
    available=catalog(hash);editId=id;live=false;
    bool noCatalog=available.empty();
    auto query=obj.valid()?inventoryChoices(hash,obj,available):Query::Unavailable;
    draft={hash,shownName(hash),readParts(obj,available),false};
    previewOnly=available.empty() || (noCatalog && query==Query::FittedOnly);
    if(previewOnly){
        // Some drawable meshes (e.g. the PD-90 receiver) have no
        // attachment slot. Only offer those if the game itself approves.
        auto archived=archiveChoices(hash);
        for(auto id:archived)if(rack::lookup(hash,id) && !contains(available,id))
            available.push_back(id);
    }
    if(id && library.count(id))draft=library.at(id);
    editingSet=setIndex;
    if(editingSet>=0 && editingSet<int(g_saved.size())){
        const auto& set=g_saved[editingSet];
        editingName=set.name;
        if(set.parts.count(hash))draft.parts=set.parts.at(hash);
    }
    migrate(draft,available);
    ui::push(bench);
}
void saveAs(){
    auto copy=draft;
    ui::textInput("Preset name",copy.name,[copy](const std::string& name){
        auto p=copy;p.name=cleanName(name);
        if(!p.name.empty())writePreset(p,0);
    });
}
void deletePreset() {
    library.erase(editId);
    if(commit()){editId=0;draft.favorite=false;ui::pop();}
}
void buildBench(ui::Menu& m) {
    if(multi::batch.running){
        m.info("Fitting weapons","Finish the batch before changing a part.");
        m.link("View Progress",multi::page,"View or cancel the current batch.");return;
    }
    m.title=shownName(draft.weapon);
    auto asset=listing(draft.weapon);
    if(!asset)m.title+="   /   "+i18n::tr("Illustration");
    else if(asset->similar)m.title+="   /   "+i18n::tr("Related model");
    if(previewOnly && !available.empty())m.title+="   /   "+i18n::tr("Check on equip");
    if(available.empty()){
        m.info("No accessories","No supported parts reported for this weapon.");
        if(editId)m.action("Delete Preset","Remove this unavailable build.",deletePreset);
        for(auto& row:m.items)art(row,draft);
        return;
    }
    if(!previewOnly && editingSet>=0){
        m.action("Update Loadout",util::fmt("Save these parts to %s.",editingName.c_str()),[]{
            if(g_applying || multi::locked())return util::notify("Wait for the current loadout");
            if(editingSet<0 || editingSet>=int(g_saved.size()))return;
            auto& set=g_saved[editingSet];
            if(set.name!=editingName || !includes(set.weapons,draft.weapon))return util::notify("Reopen the loadout");
            auto saved=draft;
            rack::excludeFixed(saved.weapon,saved.parts);
            if((!draft.parts.empty() && saved.parts.empty()) ||
               !compatible(saved,heldChoices(saved.weapon,held(saved.weapon))))
                return util::notify("Check incompatible parts first");
            set.parts[saved.weapon]=std::move(saved.parts);
            if(saveSaved()){util::notify("Updated %s",editingName.c_str());ui::pop();}
        });
    }
    if(supported()){
        m.action("Apply","Equip and close Mango. May replace a carried weapon.",[]{apply(draft,true);})
            .val([]{return g_applying?std::string("Applying..."):util::fmt("%zu selected",draft.parts.size());});
        m.items.back().applyPending=&g_applying;
    }
    if(previewOnly){
        m.action("Refresh from game","Equip the weapon first to check for compatible parts.",[]{
            if(multi::locked())return;
            auto allowed=heldChoices(draft.weapon,held(draft.weapon));
            if(allowed.empty())return util::notify("Preview only. No compatible parts reported.");
            auto obj=held(draft.weapon);
            if(!compatible(draft,allowed) || draft.parts.empty()){
                draft.parts=readParts(obj,allowed);
                mergeOnDraw=!obj.valid();
            }
            previewOnly=false;available=std::move(allowed);cursor.clear();ui::refresh();
        });
        m.action("Reset preview","Return to the base model.",[]{if(!multi::locked()){draft.parts.clear();cursor.clear();ui::refresh();}});
    }else{
        m.link("Copy to All",multi::page,"Preview this setup across your weapons.",[]{multi::resetReview(true);});
        m.toggle("Live Inspect",&live,"Try each selection immediately on the equipped weapon.",[]{
            if(live && multi::locked()){live=false;return;}
            if(live && (!held(draft.weapon).valid() || !fit(draft))){
                live=false;
                util::notify("Apply a compatible setup first");
            }
        }).noSave();
        if(editId)m.action("Update Preset","Replace this preset with the current selection.",[]{writePreset(draft,editId);});
        m.action("Save As...","Create a named copy.",saveAs);
        m.action(draft.favorite?"Remove from Favorites":"Add to Favorites","Save this setup in your preset library.",[]{
            auto p=draft;p.favorite=!p.favorite;
            if(editId)writePreset(p,editId);
            else ui::textInput("Favorite name",p.name,[p](const std::string& name){
                auto copy=p;copy.name=cleanName(name);if(!copy.name.empty())writePreset(copy,0);
            });
        });
        m.action("Read Equipped","Replace the draft with the parts fitted in game.",[]{
            if(multi::locked())return;
            auto obj=held(draft.weapon);
            if(!obj.valid())return util::notify("Equip this weapon first");
            cursor.clear();draft.parts=readParts(obj,available);mergeOnDraw=false;ui::refresh();
        });
        m.action("Clear Selection","Clear the draft. Live Inspect also removes fitted parts.",[]{
            if(multi::locked())return;
            auto p=draft;p.parts.clear();
            if(live && !fit(p))return util::notify("Could not clear parts");
            draft=p;mergeOnDraw=false;ui::refresh();
        });
        if(editId)m.action("Delete Preset","Remove this saved setup.",deletePreset);
    }
    for(auto& row:m.items)art(row,draft);
    // One row per compatible slot. Arrows are temporary. Enter commits
    // to the draft only, unless Live Inspect was explicitly enabled.
    std::map<uint32_t,Parts> choices;
    std::vector<uint32_t> order;
    for(auto id:available) {
        auto mount=partMount(draft.weapon,id);
        uint32_t slot=mount?mount->socket:id;
        if(!choices.count(slot))order.push_back(slot);
        choices[slot].push_back(id);
    }
    const size_t actions=m.items.size();
    for(auto slot:order) {
        auto options=choices.at(slot);
        auto picked=std::find_if(options.begin(),options.end(),[](auto id){return contains(draft.parts,id);});
        auto& pos=cursor.try_emplace(slot,picked==options.end()?0:size_t(picked-options.begin())).first->second;
        if(pos>=options.size())pos=0;
        auto id=options[pos];
        const bool selected=contains(draft.parts,id);
        auto next=draft;
        for(auto other:options)
            next.parts.erase(std::remove(next.parts.begin(),next.parts.end(),other),next.parts.end());
        if(!selected)next.parts.push_back(id);
        auto title=label(id);
        m.action(title,selected?"Enter removes this part.":"Enter stages this part.",[next]{
            if(multi::locked())return;
            if(next.parts.size()>limit)return util::notify("Selection full");
            if(live && !fit(next))return util::notify("Setup refused. Check the equipped weapon.");
            draft=next;
            ui::refresh();
        }).val([selected]{return selected?std::string("Selected"):std::string("Off");})
          .right([id]{
            ui::textInput("Accessory name",label(id),[id](const std::string& text){
                auto name=cleanName(text);
                if(name.empty())labels.erase(id);else labels[id]=name;
                if(commit())ui::refresh();
            });
        },"Name");
        auto& row=m.items.back();
        row.focusSlot=partMount(draft.weapon,id)?slot:0;
        // Navigation only changes the local preview. Confirming a row
        // changes the draft and optional Live Inspect state.
        auto panel=std::make_shared<ui::Item::Socket>();
        auto mount=partMount(draft.weapon,options.front());
        panel->name=mount?mountLabel(*mount):label(options.front());
        if(mount)switch(slot){
            case 0xE3B008EB:panel->name="Rear sight";break;
            case 0x1301CC6F: case 0x879E7EA8: case 0x6A758E81:
            case 0x39E4984E: case 0x8A34E978:panel->name="Optic";break;
            case 0x3AF92B85:panel->name="Muzzle";break;
            case 0x13F890A9:panel->name="Barrel";break;
            case 0x060DC09E: case 0xEC70EDE8: case 0xE7D3C572:panel->name="Foregrip";break;
            case 0xD9501B9F:panel->name="Rail";break;
        }
        auto otherParts=draft.parts;
        otherParts.erase(std::remove_if(otherParts.begin(),otherParts.end(),
            [&](auto h){return contains(options,h);}),otherParts.end());
        std::string base;
        for(auto h:otherParts)if(partMount(draft.weapon,h) && base.size()<8*32)
            base+=util::fmt("%08X",previewModel(draft.weapon,h));
        panel->options.push_back({"None",base});
        for(auto h:options){
            std::string kit=base;
            if(partMount(draft.weapon,h) && kit.size()<8*32)kit+=util::fmt("%08X",previewModel(draft.weapon,h));
            panel->options.push_back({label(h),std::move(kit)});
        }
        panel->staged=picked==options.end()?0:int(picked-options.begin())+1;
        panel->preview=int(pos)+1;
        panel->choose=[slot,options,otherParts](int choice,bool applying){
            if(choice<0 || choice>int(options.size()) || multi::locked())return false;
            auto p=draft;p.parts=otherParts;
            if(choice)p.parts.push_back(options[choice-1]);
            if(p.parts.size()>limit){util::notify("Selection full");return false;}
            if(live && !applying && !fit(p)){
                util::notify("Setup refused. Check the equipped weapon.");return false;
            }
            draft=std::move(p);
            cursor[slot]=choice?choice-1:0;
            ui::refresh();
            return true;
        };
        row.socket=std::move(panel);
        row.candidate=!selected;
        art(row,selected?draft:next);
        row.partChoice=id;
        row.socketName=options.size()>1?util::fmt("%zu / %zu",pos+1,options.size()):"";
        if(options.size()>1)row.browse=[slot,n=options.size()](int move) {
            cursor[slot]=(cursor[slot]+n+move)%n;
            ui::refresh();
        };
    }
    std::rotate(m.items.begin(),m.items.begin()+actions,m.items.end());
}
void buildList(ui::Menu& m,bool onlyStars){
    validate();reload();
    for(auto& row:library){
        int id=row.first;
        auto p=row.second;
        if((onlyStars && !p.favorite) || !find(p.weapon))continue;
        m.action(p.name,"Equip this setup. Right to edit or change its star.",[p]{apply(p);})
           .right([id,p]{open(p.weapon,id);},"Edit")
           .val([p]{return p.favorite?util::fmt("Fav  /  %zu part%s",p.parts.size(),i18n::plural(p.parts.size())):partCount(p.parts.size());});
        art(m.items.back(),p);
    }
    if(m.items.empty())m.info("No presets yet","Open Modify and save an attachment setup.");
}
void setup() {
    bench=ui::create("Workbench","weapon_workbench");
    choose=ui::create("Modify","weapon_store");
    saved=ui::create("Accessory Presets","weapon_presets");
    stars=ui::create("Favorite Presets","weapon_favorites");
    multi::page=ui::create("Mod All Weapons","weapon_all");
    ui::get(multi::page).rebuild=multi::build;
    multi::matchPage=ui::create("Match Parts","weapon_matches");
    ui::get(multi::matchPage).rebuild=multi::buildMatches;
    for(auto id:{bench,choose,saved,stars,multi::page,multi::matchPage})ui::get(id).remember=false;
    ui::get(bench).rebuild=buildBench;
    ui::get(saved).rebuild=[](ui::Menu& m){buildList(m,false);};
    ui::get(stars).rebuild=[](ui::Menu& m){buildList(m,true);};
    ui::get(choose).rebuild=[](ui::Menu& m){
        validate();
        m.action("Equipped Weapon","Read the weapon in your hands.",[]{open(currentWeapon(game::me()));});
        m.link("Accessory Presets",saved,"Equip a preset or edit it with Right.");
        for(auto& w:g_all){
            auto hash=w.hash;
            m.action(shownName(hash),"Open the workbench without equipping.",[hash]{open(hash);});
            art(m.items.back(),Preset{hash});
        }
    };
}
} // namespace workbench
