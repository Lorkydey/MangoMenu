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
struct Session {
    bool open=false, leaving=false;
    Ped ped{};
    int male=-1;
    Look original, shown;
    std::vector<uint32_t> ids;
    std::vector<std::string> names;
    Selection choice;
    std::string status;
} edit;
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
int lead(Ped p){
    if(game::me()!=p || !alive(p) || game::basePed()!=p || wearlook::active() ||
       STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || CAM::IS_SCREEN_FADED_OUT() ||
       CAM::IS_SCREEN_FADING_IN() || CAM::IS_SCREEN_FADING_OUT())return -1;
    for(int i:{0,1}){
        auto hash=i?kJason:kLucia;
        if(PERSCHAR::_GET_PERSCHAR_PED_INDEX(PERSCHAR::VI_GET_PERSISTENT_CHARACTER(hash))==p)
            return vh::invoke<int>(kGetOutfit,hash)?-1:i;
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

bool inMenu(){return ui::isOpen() && ui::currentMenu()==g_catMenu && g_cat>=0 && g_cat<kCatCount &&
                    !strcmp(kCats[g_cat].name,"Hairstyles");}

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
void step(){
    auto& e=edit;
    auto& choice=e.choice;
    const int row=choice.index;
    const uint32_t id=e.ids[row];
    choice.pending=false;
    auto current=[&]{return row==choice.index && (!row || (inMenu() && !e.leaving));};
    Look next;
    bool ok=false;
    if(!row)next=e.original;
    if(!row || target(e.ped,e.male,id,next)){
        Look shown;
        ok=swapHair(e.ped,e.male,e.shown,next,shown,current);
        if(ok)e.shown=shown;
    }
    if(!current())return;
    if(e.leaving){
        if(!ok)util::notify("Hairstyle changed during preview. Check your look.");
        edit={};
        return;
    }
    if(!ok){
        e.status="Unavailable";
        choice.apply=false;
        return;
    }
    e.status=row?"Preview":"Original";
    if(!choice.apply)return;
    choice.apply=false;
    if(!remember(e.male,id))return;
    markApplied(e.ped,id);
    edit={};
    if(inMenu())ui::pop();
}
bool menu(ui::Menu& m){
    if(strcmp(kCats[g_cat].name,"Hairstyles"))return false;
    readPins();
    const Ped p=game::me();
    if(lead(p)!=g_male || g_male<0 || g_male>1){
        m.info("Unavailable","Switch to this character in free roam.");return true;
    }
    auto& e=edit;
    if(e.open && (e.leaving || e.ped!=p || e.male!=g_male)){
        m.info("Finishing preview","Reopen Hairstyles in a moment.");return true;
    }
    if(!e.open){
        Look start;
        if(!metaped::canWear(nullptr) || !readLook(p,start) || !start.restorable){
            m.info("Preview unavailable","Cannot safely restore the current hair. Try again in free roam.");
        }else{
            e.open=true;
            e.ped=p;
            e.male=g_male;
            e.original=e.shown=start;
            e.names={"Original"};
            e.ids={0};
            e.status="Original";
            for(auto& c:kItems)if(style(c,g_male) && genderFits(c,g_male==1,g_storyKey) &&
                    (!g_ownedOnly || owned(c.id) || closet::local(c) || pins[g_male]==c.id)){
                e.ids.push_back(c.id);
                e.names.push_back(label(c));
            }
        }
    }
    if(e.open && e.ids.size()>1){
        m.list("Style",&e.choice.index,e.names,"Left / right to preview. Apply keeps this cut after outfit changes.",[]{
            if(edit.open && !edit.leaving){
                edit.choice.apply=false;
                edit.choice.change(util::now());
                edit.status="Loading";
            }
        }).noSave();
        m.action("Apply","Remember this cut for this character. Mission outfits take priority.",[]{
            if(!edit.open || edit.leaving)return;
            if(!edit.choice.index)return util::notify("Choose a hairstyle first");
            edit.choice.confirm();
        }).val([]{return edit.status;});
        m.action("Cancel","Restore the original hairstyle.",[]{ui::pop();});
    }else if(e.open)m.info("No styles","Use Unlock All or turn off Wardrobe Items Only.");
    if(pins[g_male])m.action("Follow game","Stop restoring this hairstyle on future outfit changes.",[male=g_male]{
        if(remember(male,0))ui::pop();
    }).val([male=g_male]{auto* c=catalog(pins[male]);return c?label(*c):std::string{};});
    return true;
}

void tick(double now){
    readPins();
    auto& e=edit;
    if(e.open){
        if(!inMenu() && !e.leaving){
            e.leaving=true;
            e.choice.cancel();
        }
        if(running || jobs::busy() || jobs::queued())return;
        if(e.leaving && e.shown.same(e.original)){edit={};return;}
        if(e.choice.ready(now)){
            running=jobs::post("Trying hairstyle",[]{step();running=false;});
        }
        return;
    }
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
        auto current=[&]{return !edit.open && pins[male]==id && CAM::IS_GAMEPLAY_CAM_RENDERING();};
        Look to,out;
        if(current() && lead(p)==male && target(p,male,id,to) && swapHair(p,male,from,to,out,current))
            markApplied(p,id);
        running=false;
    });
}
} // namespace salon
