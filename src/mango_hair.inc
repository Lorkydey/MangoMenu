// Included from wardrobe.cpp. Changes only the active lead's live hair.
// No inventory grants, story outfit clears or full-body rebuilds during try-on.
namespace salon {
using Key=metaped::PieceKey;
struct Look {
    uint64_t outfit=1469598103934665603ull, hair=1469598103934665603ull;
    std::vector<Key> keys;
    bool restorable=true;
    bool has(uint32_t id) const {
        for(auto& k:keys)if(uint32_t(k.lo)==id)return true;
        return false;
    }
    bool same(const Look& other) const {return outfit==other.outfit && hair==other.hair;}
};
bool running=false, loaded=false;
uint32_t pins[2]{};
Watch watches[2];
Ped previous{};
double nextCheck=0;

bool style(const CatItem& c,int male){
    return closet::wearable(c) && !strcmp(kCats[c.cat].name,"Hairstyles") &&
           !strcmp(kCats[c.parts].name,"Hairstyles") && fitsLead(c.gender,male);
}
std::wstring hairPath(){return util::dataDir()+L"hair.ini";}
void readPins(){
    if(loaded)return;
    util::Ini file;
    file.load(hairPath());
    for(int i:{0,1}){
        auto id=parseStyle(file.get(closet::key(i)));
        auto* c=catalog(id);
        pins[i]=c && style(*c,i)?id:0;
    }
    loaded=true;
}
bool remember(int male,uint32_t id){
    util::Ini file;
    file.load(hairPath());
    file.set(closet::key(male),util::fmt("%08X",id));
    if(!file.save(hairPath(),"# Mango hairstyle overrides by character. 00000000 follows the game.\n")){
        util::notify("Could not save hairstyle");
        return false;
    }
    pins[male]=id;
    watches[male]=Watch{};
    return true;
}
// GET_OUTFIT can report the last individual garment (even a shirt or a
// pair of glasses). Keep story sets and unknown overrides protected. This
// classification is local to hair and never clears the story outfit slot.
bool permitsHair(uint32_t id,int male){
    if(!id || salonItem(id))return true;
    auto* c=catalog(id);
    if(!c || !closet::wearable(*c) || !fitsLead(c->gender,male))return false;
    for(auto slot:{c->cat,c->parts}){
        const auto name=kCats[slot].name;
        if(!strcmp(name,"Other") || !strcmp(name,"Outfits & Uniforms"))return false;
    }
    return true;
}
int lead(Ped p){
    if(game::me()!=p || !alive(p) || game::basePed()!=p || wearlook::active() ||
       STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || CAM::IS_SCREEN_FADED_OUT() ||
       CAM::IS_SCREEN_FADING_IN() || CAM::IS_SCREEN_FADING_OUT())return -1;
    for(int i:{0,1}){
        auto hash=i?kJason:kLucia;
        if(PERSCHAR::_GET_PERSCHAR_PED_INDEX(PERSCHAR::VI_GET_PERSISTENT_CHARACTER(hash))==p)
            return permitsHair(uint32_t(vh::invoke<int>(kGetOutfit,hash)),i)?i:-1;
    }
    return -1;
}
bool readLook(Ped p,Look& result){
    std::vector<metaped::Worn> worn;
    if(!metaped::worn(p,&worn,nullptr) || worn.empty())return false;
    Look now;
    std::vector<uint64_t> garments;
    for(auto& x:worn){
        if(!hairSlot(x.cat)){
            if(x.item && metaped::covers(x.cat))garments.push_back(uint64_t(x.cat)<<32 | x.item);
            continue;
        }
        if(!x.item){now.restorable=false;continue;}
        if(now.has(x.item))continue;
        Key k=x.key;
        if(x.keyAt<0 || uint32_t(k.lo)!=x.item){
            if(!metaped::pieceKey(p,x.item,&k,nullptr) && !extraKey(p,x.item,0,&k)){
                now.restorable=false;
                k.lo=x.item;
            }
        }
        now.keys.push_back(allLods(k));
    }
    std::sort(garments.begin(),garments.end());
    for(auto id:garments)now.outfit=(now.outfit^id)*1099511628211ull;
    std::sort(now.keys.begin(),now.keys.end(),[](auto& a,auto& b){return a.lo<b.lo;});
    for(auto& k:now.keys)now.hair=(now.hair^uint32_t(k.lo))*1099511628211ull;
    result=std::move(now);
    return true;
}

// Streaming is cancellable before the first write. Once it starts, finish
// the transaction before processing any newer selection or cancellation.
bool swapHair(Ped p,int male,const Look& from,const Look& to,Look& out,const std::function<bool()>& current){
    if(!from.restorable || !to.restorable || !metaped::canWear(nullptr))return false;
    std::vector<Key> needed=to.keys;
    for(auto& k:from.keys)if(!to.has(uint32_t(k.lo)))needed.push_back(k);
    double deadline=util::now()+kLoadWait, ask=0;
    for(;;){
        if(!current() || lead(p)!=male)return false;
        bool ready=true;
        const double now=util::now();
        for(auto& k:needed)if(metaped::pieceLoaded(k)!=1){
            ready=false;
            if(now>=ask && !metaped::requestPiece(k,nullptr))return false;
        }
        if(ready)break;
        if(now>=deadline)return false;
        if(now>=ask)ask=now+.35;
        WAIT(40);
    }
    Look check;
    if(!readLook(p,check) || !check.same(from) || !check.restorable)return false;
    snapshot(p);
    auto apply=[&](const Look& src,const Look& dst){
        // Ask for replacements before retiring old pieces. A rejected request
        // cannot leave an otherwise healthy character bald.
        for(auto& k:dst.keys)if(!src.has(uint32_t(k.lo)) && !metaped::wearPiece(p,k))return false;
        auto waitUntil=[&](bool exact){
            int stable=0;
            const double until=util::now()+1.3;
            do {
                WAIT(0);
                if(lead(p)!=male)return false;
                if(!readLook(p,check)){stable=0;continue;}
                if(check.outfit!=from.outfit)return false;
                for(auto& k:check.keys)if(!src.has(uint32_t(k.lo)) && !dst.has(uint32_t(k.lo)))return false;
                bool ok=check.restorable && (!exact || check.keys.size()==dst.keys.size());
                for(auto& k:dst.keys)ok=ok && check.has(uint32_t(k.lo));
                stable=ok?stable+1:0;
                if(stable>=3)return true;
            }while(util::now()<until);
            return false;
        };
        if(!waitUntil(false))return false;
        for(auto& k:src.keys){
            auto id=uint32_t(k.lo);
            if(!dst.has(id) && check.has(id) && !metaped::removeItem(p,id,nullptr))return false;
        }
        return waitUntil(true);
    };
    if(apply(from,to)){out=check;return true;}
    // A native can partially succeed. Never roll back across a character,
    // mission or outfit change, nor remove hair supplied by another script.
    if(lead(p)==male && readLook(p,check) && check.outfit==from.outfit){
        for(auto& k:check.keys)if(!from.has(uint32_t(k.lo)) && !to.has(uint32_t(k.lo)))return false;
        if(!check.same(from)){
            const Look partial=check;
            if(!apply(partial,from))util::notify("Hair changed during try-on. Check your hairstyle.");
        }
    }
    return false;
}
bool target(Ped p,int male,uint32_t id,Look& result){
    Key k;
    auto* c=catalog(id);
    if(!c || !style(*c,male) || !metaped::pieceKey(p,id,&k,nullptr) || uint32_t(k.lo)!=id)return false;
    result.keys.push_back(allLods(k));
    return true;
}
void markApplied(Ped p,uint32_t id){
    auto& mine=addedOn(p);
    mine.erase(std::remove_if(mine.begin(),mine.end(),[](uint32_t old){
        auto* c=catalog(old);
        return c && !strcmp(kCats[c->cat].name,"Hairstyles");
    }),mine.end());
    mine.push_back(id);
}
bool applyCut(Ped p,int male,uint32_t id){
    if(running || jobs::busy() || jobs::queued()){util::notify("Wait for the current change");return false;}
    if(wearingLook())return false;
    if(lead(p)!=male){
        util::log("Studio: hair blocked for lead %d, outfit %08X",male,outfitOverride(male?kJason:kLucia));
        util::notify("Switch to this character in free roam.");
        return false;
    }
    const auto outfit=outfitOverride(male?kJason:kLucia);
    running=jobs::post("Applying hairstyle",[p,male,id,outfit]{
        Look from,to,shown;
        auto current=[=]{return lead(p)==male && !closet::order.running;};
        // The cut itself may change GET_OUTFIT. Check the original
        // identifier only until the first write, then verify the mesh.
        auto unchanged=[&]{return current() && outfitOverride(male?kJason:kLucia)==outfit;};
        bool ok=unchanged() && readLook(p,from) && from.restorable &&
            (from.has(id) || (target(p,male,id,to) && swapHair(p,male,from,to,shown,unchanged)));
        if(ok && current()){
            markApplied(p,id);
            remember(male,id);
        }else{
            util::log("Studio: could not verify hair %08X, lead %d, outfit %08X",id,lead(p),storyOutfit());
            util::notify("Hairstyle unavailable");
        }
        running=false;
        if(ui::isOpen())ui::refresh();
    });
    return running;
}
// All browsing uses the studio stand-in. Only an explicit selection is
// allowed to stream a change to the player or to touch hair.ini.
bool menu(ui::Menu& m){
    if(strcmp(kCats[g_cat].name,"Hairstyles"))return false;
    readPins();
    const Ped p=game::me();
    const int male=g_male;
    if(male<0 || male>1 || p!=persPed() || game::basePed()!=p){
        m.info("Unavailable","Switch to this character in free roam.");return true;
    }
    m.action("Search","Find a hairstyle.",[]{search(g_catMenu);});
    if(!m.filter.empty())m.action("Clear Search","Show all.",[]{ui::get(g_catMenu).filter.clear();ui::refresh();});
    // Keep this row even before the first pin. Inserting a row above the
    // selected cut during refresh used to preview its neighbour immediately.
    m.action("Follow game","Stop restoring this hairstyle after outfit changes.",[male,p]{
        if(!pins[male])return;
        if(!running && game::me()==p && whoMale()==male && remember(male,0))ui::refresh();
    }).val([male]{auto* c=catalog(pins[male]);return c?label(*c):i18n::tr("On");});
    static int length[2]{};
    m.list("Hair Length",&length[male],{"All","Buzz Cut","Short","Medium","Long","Tied or braided"},
           "Browse cuts by length. Select a style to wear it.",[]{ui::refresh();}).noSave();
    Look now;readLook(p,now);
    auto filter=util::lower(m.filter);
    bool listed=false;
    for(const auto& c:kItems){
        if(!style(c,male) || !genderFits(c,male==1,g_storyKey) ||
           (g_ownedOnly && !owned(c.id) && !closet::local(c) && pins[male]!=c.id))continue;
        if(length[male] && lengthGroup(kStr[c.name])!=length[male])continue;
        auto name=label(c);
        if(!filter.empty() && util::lower(name).find(filter)==std::string::npos)continue;
        const auto id=c.id;
        listed=true;
        m.action(name,"Select to wear and remember this cut.",[p,male,id]{
            applyCut(p,male,id);
        }).val([on=now.has(id)]{return on?i18n::tr("Wearing"):std::string{};});
        fitting::bind(m,id,true);
    }
    if(!listed)m.info("No styles","Clear search or turn off Wardrobe Items Only.");
    return true;
}

void tick(double now){
    readPins();
    if(ui::isOpen() && ui::currentMenu()==g_catMenu)return;
    if(running || (!pins[0] && !pins[1]) || now<nextCheck || jobs::busy() || jobs::queued())return;
    nextCheck=now+.55;
    const Ped p=game::me();
    const int male=lead(p);
    if(male<0){previous={};return;}
    if(!pins[male] || !CAM::IS_GAMEPLAY_CAM_RENDERING() || closet::order.running)return;
    auto& watch=watches[male];
    static double wardrobeBuild=0;
    if(previous!=p || wardrobeBuild!=g_dressAt){
        watch.interrupt();
        previous=p;
        wardrobeBuild=g_dressAt;
    }
    const auto id=pins[male];
    Look from;
    if(!readLook(p,from) || !from.restorable || !watch.observe(now,from.outfit,from.hair,from.has(id)))return;
    running=jobs::post("Restoring hairstyle",[p,male,id,from]{
        auto current=[&]{return pins[male]==id && CAM::IS_GAMEPLAY_CAM_RENDERING();};
        Look to,out;
        if(current() && lead(p)==male && target(p,male,id,to) && swapHair(p,male,from,to,out,current))
            markApplied(p,id);
        running=false;
    });
}
} // namespace salon
