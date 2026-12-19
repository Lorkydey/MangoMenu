// Weapon shop. Uses ViceHook's script thread only. No fixed component list:
// compatibility and fitted state belong to this particular weapon and build.
namespace workbench {
using Parts=std::vector<uint32_t>;
constexpr uint64_t listMods=0xEA6BBD45D8A1E164ull, addMods=0x7EB4D8252084C7E1ull,
                   hasMod=0x0BBE7D0D80981DB3ull, removeMod=0x097C22FBD51D88D4ull,
                   heldId=0x650F4A03C4C6F56Cull;
constexpr size_t limit=40;
struct alignas(16) ScriptList {
    uint64_t reserved=0;
    uint32_t count=0,capacity=1024,step=8;
    uint32_t padding[5]{};
    uint64_t hashes[1024]{};
};
static_assert(offsetof(ScriptList,hashes)==0x28,"1.0.2.1 item array");
bool contains(const Parts& v,uint32_t h){return std::find(v.begin(),v.end(),h)!=v.end();}
bool supported() {
    return getGameVersion()==KEROSENE_GAME_BUILD && game::nativeOk(listMods) && game::nativeOk(heldId) &&
           game::nativeOk(hasMod) && game::nativeOk(addMods) && game::nativeOk(removeMod);
}
Parts catalog(uint32_t hash) {
    if(!hash || !find(hash) || !supported())return {};
    ScriptList storage;
    auto* out=&storage;
    if(!vh::invoke<BOOL>(listMods,uint64_t(hash),&out) || out!=&storage ||
       storage.count>std::size(storage.hashes) || storage.step!=8)return {};
    Parts items;
    for(uint32_t i=0;i<storage.count;i++){
        uint32_t id=uint32_t(storage.hashes[i]);
        if(id && id!=hash && !contains(items,id))items.push_back(id);
    }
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
    for(auto id:before)if(!contains(want,id) && !vh::invoke<BOOL>(removeMod,obj,uint64_t(id)))return false;
    ScriptList in;
    for(auto id:want)if(!contains(before,id))in.hashes[in.count++]=id;
    return !in.count || vh::invoke<BOOL>(addMods,obj,&in);
}
// Never trust a user-edited file as the source of compatible hashes. Read
// back every changed part. A refused mix gets a best-effort rollback.
bool fit(const Preset& p) {
    auto menu=catalog(p.weapon);
    if(!compatible(p,menu))return false;
    auto obj=held(p.weapon);
    if(!obj.valid())return false;
    auto before=readParts(obj,menu);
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
int bench=-1,saved=-1,stars=-1,choose=-1,editId=0;
Preset draft;
bool live=false,previewOnly=false;
Parts available;
namespace multi { bool locked(); void manualEdit(uint32_t hash); }
void apply(Preset p) {
    if(multi::locked())return;
    auto run=[p]{
        multi::manualEdit(p.weapon);
        util::notify(fit(p)?"Attachments fitted":"Setup refused. Check the equipped weapon.");
    };
    if(held(p.weapon).valid()){run();return;}
    if(!compatible(p,catalog(p.weapon)))return util::notify("Unavailable setup");
    jobs::post("Equipping weapon",[p,run]{
        auto ped=game::me();
        if(!game::exists(ped) || !give(ped,p.weapon,true))return util::notify("Equip the weapon first");
        for(int i=0;i<45 && !held(p.weapon).valid();++i)WAIT(0);
        run();
    });
}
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
// Archive models can be examined before a weapon is equipped. This list
// never authorizes a game write: fit() re-reads the live compatibility list.
Parts archiveChoices(const mango_native::Listing* model){
    Parts ids;
    if(!model || !model->count || model->similar)return ids;
    auto base=model->pieces[0];
    for(auto m=mango_native::firstMount(base);m!=std::end(mango_native::mounts) && m->base==base;++m)
        if(!contains(ids,m->id))ids.push_back(m->id);
    return ids;
}
std::string partTitle(uint32_t id,uint32_t weapon) {
    if(labels.count(id))return labels.at(id);
    if(auto p=mango_native::mountFor(listing(weapon),id))
        return util::fmt("%s %02u",p->label,p->number);
    return {};
}
std::string label(uint32_t id) {
    auto title=partTitle(id,draft.weapon);
    if(!title.empty())return title;
    if(labels.count(id))return labels.at(id);
    for(const auto& entry:kWeaponTable)if(entry.hash==id)return entry.name;
    return util::fmt("Part %08X",id);
}
void art(ui::Item& row,const Preset& p) {
    auto w=find(p.weapon);
    if(!w)return;
    row.mangoImage=artwork(p.weapon);
    row.mangoFamily=groupName(w->group);
    row.storeRow=true;
    row.studioTitle=shownName(p.weapon);
    // Only draw recognizable categories. Unnamed parts are shown by ID
    // and can be named by the player after inspecting the equipped weapon.
    for(auto id:p.parts) {
        auto title=partTitle(id,p.weapon);
        if(mango_native::mountFor(listing(p.weapon),id) && row.kit.size()<8*32)
            row.kit+=util::fmt("%08X",id);
        auto n=util::lower(title);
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

std::map<uint32_t,size_t> cursor;
int editingSet=-1;
std::string editingName;
void open(uint32_t hash,int id=0,int setIndex=-1) {
    cursor.clear();
    if(multi::locked())return;
    validate();reload();
    if(!find(hash)){
        auto ped=game::me();
        if(!hash || hash==kUnarmed || !game::exists(ped) || currentWeapon(ped)!=hash ||
           !WEAPON::IS_WEAPON_VALID(hash))return util::notify("Equip a weapon first");
        g_all.push_back({hash,util::fmt("Weapon %08X",hash),WEAPON::GET_WEAPONTYPE_GROUP(hash)});
    }
    auto obj=held(hash);
    resolveArtwork(hash,obj);
    available=catalog(hash);editId=id;live=false;
    draft={hash,shownName(hash),readParts(obj,available),false};
    previewOnly=available.empty();
    if(previewOnly)available=archiveChoices(listing(hash));
    if(id && library.count(id))draft=library.at(id);
    editingSet=setIndex;
    if(editingSet>=0 && editingSet<int(g_saved.size())){
        const auto& set=g_saved[editingSet];
        editingName=set.name;
        if(set.parts.count(hash))draft.parts=set.parts.at(hash);
    }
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
    if(!asset)m.title+="   /   Illustration";
    else if(asset->similar)m.title+="   /   Related model";
    if(previewOnly && !available.empty())m.title+="   /   Preview only";
    if(available.empty()){
        m.info("No accessories","No supported parts reported for this weapon.");
        if(editId)m.action("Delete Preset","Remove this unavailable build.",deletePreset);
        for(auto& row:m.items)art(row,draft);
        return;
    }
    if(previewOnly){
        m.action("Refresh from game","Equip the weapon first to check for compatible parts.",[]{
            auto allowed=catalog(draft.weapon);
            if(allowed.empty())return util::notify("Preview only. No compatible parts reported.");
            if(!compatible(draft,allowed))draft.parts=readParts(held(draft.weapon),allowed);
            previewOnly=false;available=std::move(allowed);cursor.clear();ui::refresh();
        });
        m.action("Reset preview","Return to the base model.",[]{draft.parts.clear();cursor.clear();ui::refresh();});
    }else{
        if(editingSet>=0)m.action("Update Loadout","Save these parts to "+editingName+".",[]{
            if(g_applying || multi::locked())return util::notify("Wait for the current loadout");
            if(editingSet<0 || editingSet>=int(g_saved.size()))return;
            auto& set=g_saved[editingSet];
            if(set.name!=editingName || !includes(set.weapons,draft.weapon))return util::notify("Reopen the loadout");
            if(!compatible(draft,catalog(draft.weapon)))return util::notify("Check incompatible parts first");
            set.parts[draft.weapon]=draft.parts;
            if(saveSaved()){util::notify("Updated %s",editingName.c_str());ui::pop();}
        });
        m.action("Apply & Inspect","Equip this build. May replace a carried weapon.",[]{apply(draft);})
            .val([]{return util::fmt("%zu selected",draft.parts.size());});
        m.items.back().applyBuild=true;
        m.link("Copy to All",multi::page,"Preview this setup across your weapons.",[]{multi::resetReview(true);});
        m.toggle("Live Inspect",&live,"Try each selection immediately on the equipped weapon.",[]{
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
            auto obj=held(draft.weapon);
            if(!obj.valid())return util::notify("Equip this weapon first");
            cursor.clear();draft.parts=readParts(obj,available);ui::refresh();
        });
        m.action("Clear Selection","Clear the draft. Live Inspect also removes fitted parts.",[]{
            auto p=draft;p.parts.clear();
            if(live && !fit(p))return util::notify("Could not clear parts");
            draft=p;ui::refresh();
        });
        if(editId)m.action("Delete Preset","Remove this saved setup.",deletePreset);
    }
    for(auto& row:m.items)art(row,draft);
    // One row per compatible slot. Arrows are temporary. Enter commits
    // to the draft only, unless Live Inspect was explicitly enabled.
    std::map<uint32_t,Parts> choices;
    std::vector<uint32_t> order;
    auto model=listing(draft.weapon);
    for(auto id:available) {
        auto mount=mango_native::mountFor(model,id);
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
        row.focusSlot=mango_native::mountFor(model,id)?slot:0;
        // Navigation only changes the local preview. Confirming a row
        // changes the draft and optional Live Inspect state.
        auto panel=std::make_shared<ui::Item::Socket>();
        auto mount=mango_native::mountFor(model,options.front());
        panel->name=mount?mount->label:label(options.front());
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
        for(auto h:otherParts)if(mango_native::mountFor(model,h) && base.size()<8*32)
            base+=util::fmt("%08X",h);
        panel->options.push_back({"None",base});
        for(auto h:options){
            std::string kit=base;
            if(mango_native::mountFor(model,h) && kit.size()<8*32)kit+=util::fmt("%08X",h);
            panel->options.push_back({label(h),std::move(kit)});
        }
        panel->staged=picked==options.end()?0:int(picked-options.begin())+1;
        panel->preview=int(pos)+1;
        panel->choose=[slot,options,otherParts](int choice){
            if(choice<0 || choice>int(options.size()))return;
            auto p=draft;p.parts=otherParts;
            if(choice)p.parts.push_back(options[choice-1]);
            if(p.parts.size()>limit)return util::notify("Selection full");
            if(live && !fit(p))return util::notify("Setup refused. Check the equipped weapon.");
            draft=std::move(p);
            cursor[slot]=choice?choice-1:0;
            ui::refresh();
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
           .val([p]{return util::fmt("%s%zu parts",p.favorite?"Fav  /  ":"",p.parts.size());});
        art(m.items.back(),p);
    }
    if(m.items.empty())m.info("No presets yet","Open Modify in Store and save an attachment setup.");
}
void setup() {
    bench=ui::create("Workbench","weapon_workbench");
    choose=ui::create("Modify in Store","weapon_store");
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
