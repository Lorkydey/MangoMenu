// An unlock is never an equip operation. Native ownership and local access
// are distinct, including when a native request completes without adding an item.
namespace closet {
enum Group { Clothing, Accessories, Tattoos, Beauty, Count };
const char* const names[]={"Clothing","Accessories","Tattoos","Hair & Beauty"};
int page=-1,rewards=-1,groups[Count]{},scope=0,mode=0,tattooCat=-1;
int flags[2]{};
constexpr int all=(1<<Count)-1;
const char* key(int male){return male?"jason":"lucia";}
std::wstring path(){return util::dataDir()+L"wardrobe_unlocks.ini";}
void readFlags(){
    util::Ini ini;
    ini.load(path());
    for(int i:{0,1}){
        auto mask=ini.geti(key(i),0);
        flags[i]=mask>=0 && mask<=all?mask:0;
    }
}
bool writeFlags(int male,int mask){
    util::Ini file;
    file.load(path());
    file.seti(key(male),mask);
    if(!file.save(path(),"# Mango wardrobe access | clothing 1, accessories 2, tattoos 4, hair and beauty 8\n")){
        util::notify("Cannot save wardrobe access");return false;
    }
    flags[male]=mask;
    return true;
}
Group group(int cat){
    const auto& c=kCats[cat];
    if(!strcmp(c.name,"Tattoos"))return Tattoos;
    if(!strcmp(c.name,"Piercings & Earrings") || !strcmp(c.name,"Grills"))return Accessories;
    if(c.group)return Beauty;
    static const char* const accessories[]={"Hats & Caps","Helmets","Masks","Glasses",
        "Headphones & Earbuds","Necklaces & Chains","Watches","Bracelets","Rings","Gloves","Bags","Body Armor"};
    for(auto name:accessories)if(!strcmp(name,c.name))return Accessories;
    return Clothing;
}
bool wearable(const CatItem& c){
    return c.id && !isBody(c.id) && c.cat<kCatCount && c.parts<kCatCount && !(c.flags & kFlagNever);
}
bool challenge(const CatItem& c){
    return wearable(c) && group(c.cat)==Tattoos && (c.flags&(kFlagLocked|kFlagAward));
}
bool local(const CatItem& c){
    return g_male>=0 && g_male<2 && wearable(c) && (flags[g_male]&(1<<group(c.cat))) &&
           genderFits(c,g_male==1,g_storyKey);
}
constexpr int weaponsOnly=Count+1,clothesOnly=Count+2;
constexpr uint32_t lockerItem=0x7A2BBA25,lockerSlot=0x5FF915FB;
using Guid=std::array<uint64_t,2>;
Guid recordId(const Rec& r,int off=0){
    Guid g;
    memcpy(g.data(),r.b+off,16);
    return g;
}
int maskFor(int selection){
    if(selection==weaponsOnly)return 0;
    return selection>=1 && selection<=Count?1<<(selection-1):all;
}
bool includeGuns(int selection){return !selection || selection==weaponsOnly;}
struct Owner {
    Ped ped{};
    uint64_t model=0;
    int male=-1,inv=-1;
    alignas(16) Guid guid{},character{},locker{};
    bool active()const{
        if(male<0 || !game::exists(ped) || game::me()!=ped || game::basePed()!=ped ||
           game::modelOf(ped)!=model || inventoryOf(ped)!=inv)return false;
        auto pc=PERSCHAR::VI_GET_PERSISTENT_CHARACTER(male?kJason:kLucia);
        return PERSCHAR::_GET_PERSCHAR_PED_INDEX(pc)==ped;
    }
    const Guid& container(bool guns)const{return guns?locker:guid;}
    bool check(bool guns,Rec& root)const{
        const auto& id=container(guns);
        return active() && id!=Guid{} && get(inv,id.data(),&root) &&
               root.item()==(guns?lockerItem:kWardrobeItem) && recordId(root)==id &&
               recordId(root,0x14)==character && root.kids()<=8192 &&
               (!guns || root.slot()==lockerSlot);
    }
    bool same(const Owner& o)const{
        return o.ped==ped && o.model==model && o.male==male && o.inv==inv &&
               o.character==character && o.guid==guid && o.locker==locker;
    }
    bool readLocker(std::set<uint32_t>& have,uint32_t& count){
        Rec parent;
        if(!get(inv,character.data(),&parent) || recordId(parent)!=character ||
           parent.item()!=kCharacterItem || parent.kids()>256)return false;
        for(uint32_t i=0;i<parent.kids();++i){
            Rec row;
            if(!child(inv,character.data(),int(i),&row))return false;
            if(row.item()!=lockerItem || row.slot()!=lockerSlot)continue;
            if(locker!=Guid{} || recordId(row,0x14)!=character)return false;
            locker=recordId(row);
        }
        Rec root;
        if(!check(true,root))return false;
        count=root.kids();
        for(uint32_t i=0;i<count;++i){
            Rec row;
            if(!child(inv,locker.data(),int(i),&row) || recordId(row,0x14)!=locker)return false;
            have.insert(row.item());
        }
        return check(true,root) && root.kids()==count;
    }
};
struct Scan {
    Owner owner;
    std::set<uint32_t> have,stored;
    std::vector<uint32_t> candidates,weapons;
    uint32_t wardrobeSize=0,lockerSize=0;
    int total[Count]{},native[Count]{},localCount=0,missing=0;
    size_t weaponCount()const{
        return std::count_if(weapons.begin(),weapons.end(),[&](uint32_t id){return stored.count(id)!=0;});
    }
    bool hasLocker()const{return owner.locker!=Guid{} && !weapons.empty();}
    size_t gunRequests(int selected)const{
        return hasLocker() && includeGuns(selected)?weapons.size()-weaponCount():0;
    }
};
struct Purchase {
    Owner owner;
    Queue clothing,weapons;
    bool running=false,cancel=false,unavailableLocker=false;
    size_t rejected=0;
    std::string result;
    size_t total()const{return clothing.pending.size()+weapons.pending.size();}
    size_t cursor()const{return clothing.cursor+weapons.cursor;}
    size_t confirmed()const{return clothing.confirmed+weapons.confirmed;}
};
Purchase order;
int studio=-1,lockerPage=-1;
bool scan(Scan& s,int selection){
    auto& o=s.owner;
    o.ped=game::me();
    if(getGameVersion()!=KEROSENE_GAME_BUILD || !game::exists(o.ped) || o.ped!=game::basePed())return false;
    for(int sex:{1,0}){
        auto pc=PERSCHAR::VI_GET_PERSISTENT_CHARACTER(sex?kJason:kLucia);
        if(PERSCHAR::_GET_PERSCHAR_PED_INDEX(pc)==o.ped){o.male=sex;break;}
    }
    if(o.male<0)return false;
    o.model=game::modelOf(o.ped);
    Contents data;
    if(!load(o.ped,&data,nullptr,o.male) || data.male!=o.male || !data.inv || data.inv==-1)return false;
    o.inv=data.inv;
    o.guid={data.wardrobe[0],data.wardrobe[1]};
    Rec root;
    if(o.guid==Guid{} || !get(o.inv,o.guid.data(),&root))return false;
    o.character=recordId(root,0x14);
    if(o.character==Guid{} || !o.check(false,root) || root.kids()!=data.items.size())return false;
    s.wardrobeSize=root.kids();
    for(auto& item:data.items)s.have.insert(item.item);
    if(!s.have.count(o.male?kMale:kFemale) || s.have.count(o.male?kFemale:kMale))return false;
    if(!o.readLocker(s.stored,s.lockerSize)){o.locker={};s.stored.clear();s.lockerSize=0;}
    s.weapons=weapons::lockerCatalog();
    auto body=metaped::bodyGender(o.ped);
    const int mask=maskFor(selection);
    std::set<uint32_t> seen;
    std::vector<uint32_t> priority,ink;
    for(const auto& item:kItems){
        if(!wearable(item) || !genderFits(item,o.male==1,body) || !seen.insert(item.id).second)continue;
        int g=group(item.cat);
        ++s.total[g];
        if(s.have.count(item.id)){++s.native[g];continue;}
        if(flags[o.male]&(1<<g))++s.localCount;
        if(!(mask&(1<<g)))continue;
        if(!(flags[o.male]&(1<<g)))++s.missing;
        // Never submit a story-only piece or an unverified body variant.
        if(!(item.flags&kFlagStory) && (item.gender || (body>=0 && versions(body))))
            (challenge(item)?priority:g==Tattoos?ink:s.candidates).push_back(item.id);
    }
    priority.insert(priority.end(),ink.begin(),ink.end());
    priority.insert(priority.end(),s.candidates.begin(),s.candidates.end());
    s.candidates.swap(priority);
    return true;
}
void refresh(){
    if(ui::isOpen() && (ui::currentMenu()==page || ui::currentMenu()==lockerPage))ui::refresh();
}
void stop(const char* reason){
    order.running=false;
    order.result=reason;
    util::log("Unlock All %s: %s, wardrobe %zu/%zu, locker %zu/%zu, %zu without a slot",
        key(order.owner.male),reason,order.clothing.confirmed,order.clothing.cursor,
        order.weapons.confirmed,order.weapons.cursor,order.rejected);
    util::notify("%s. Wardrobe +%zu / Weapons +%zu",reason,order.clothing.confirmed,order.weapons.confirmed);
    refresh();
}
// Full read at the end and whenever the container changed unexpectedly.
// Yield during large inventories, and reject partial snapshots.
bool audit(Queue& q,bool guns){
    const auto& o=order.owner;
    for(int attempt=0;attempt<3;++attempt){
        Rec root;
        if(!o.check(guns,root))return false;
        std::set<uint32_t> seen;
        for(uint32_t i=0;i<root.kids();++i){
            if(i && !(i%128)){WAIT(0);if(!o.active())return false;}
            Rec r;
            if(!child(o.inv,o.container(guns).data(),int(i),&r) ||
               recordId(r,0x14)!=o.container(guns))return false;
            seen.insert(r.item());
        }
        Rec after;
        if(!o.check(guns,after))return false;
        if(after.kids()!=root.kids()){WAIT(0);continue;}
        if(!guns && (!seen.count(o.male?kMale:kFemale) || seen.count(o.male?kFemale:kMale)))return false;
        q.verify(seen,root.kids());
        return true;
    }
    return false;
}
bool arrived(bool guns,uint32_t id,uint32_t slot){
    const auto& o=order.owner;
    const auto& parent=o.container(guns);
    alignas(16) uint64_t guid[4]{};
    Rec row;
    return vh::invoke<BOOL>(kGuidFromItem,o.inv,parent.data(),id,slot,guid) &&
        (guid[0]|guid[1]) && get(o.inv,guid,&row) && row.item()==id && row.slot()==slot &&
        recordId(row)==Guid{guid[0],guid[1]} && recordId(row,0x14)==parent;
}
void finish(){
    if((order.weapons.cursor && !audit(order.weapons,true)) ||
       (order.clothing.cursor && !audit(order.clothing,false)))return stop("Readback unavailable");
    if(order.cancel)return stop("Stopped");
    if(order.unavailableLocker)return stop("Locker unavailable");
    if(order.rejected && order.rejected==order.cursor())return stop("No eligible storage slots");
    if(order.cursor()!=order.confirmed())return stop(order.confirmed()?"Partially added":"No additions verified");
    stop("Added to inventory");
}
void block(){
    if(!order.running)return;
    const auto& o=order.owner;
    if(!o.active())return stop("Character changed");
    if(order.cancel || order.cursor()==order.total())return finish();
    bool guns=!order.weapons.done();
    auto& q=guns?order.weapons:order.clothing;
    Rec root;
    if(!o.check(guns,root))return stop("Storage changed");
    if(root.kids()!=q.children && !audit(q,guns))return stop("Readback unavailable");
    if(order.cancel)return finish();
    auto ids=q.next();
    if(ids.empty()){q.advance();return;}
    if(q.children+ids.size()>8192)return stop("Storage limit");
    uint32_t slots[Queue::batch]{};
    int result=1;
    // Only "inventory not ready" is safe to retry. Never resubmit a
    // transaction just because its changes have not appeared yet.
    for(int attempt=0;attempt<12 && result==1;++attempt){
        if(attempt)WAIT(100);
        if(order.cancel)return finish();
        if(!o.check(guns,root) || root.kids()!=q.children)return stop("Storage changed");
        result=wallet::addItemsTo(o.ped,o.container(guns).data(),ids.data(),int(ids.size()),slots);
    }
    if(result!=0 && result!=3){
        util::log("Unlock All: transaction for %s returned %d",guns?"locker":"wardrobe",result);
        return stop(result==1?"Inventory busy":"Transactions unavailable");
    }
    q.advance();
    size_t expected=0;
    for(size_t i=0;i<ids.size();++i)if(slots[i])++expected;
    order.rejected+=ids.size()-expected;
    if(!expected && q.cursor<=Queue::batch)
        util::log("Unlock All: no eligible %s slots for first batch (%zu items, status %d)",
                  guns?"locker":"wardrobe",ids.size(),result);
    if(expected){
        // Confirm only the requested item in its actual slot. No repeated
        // full wardrobe scan on the fast path (several thousand pieces).
        size_t found=0;
        for(int pass=0;pass<14;++pass){
            WAIT(pass<3?0:100);
            if(!o.check(guns,root))return stop("Storage changed");
            for(size_t i=0;i<ids.size();++i)if(slots[i] && arrived(guns,ids[i],slots[i])){
                slots[i]=0;
                if(q.owned.insert(ids[i]).second){++q.confirmed;++found;}
            }
            if(found==expected || root.kids()>=q.children+expected || order.cancel)break;
        }
        if(found==expected && root.kids()==q.children+expected)q.children=root.kids();
        else if(!audit(q,guns))return stop("Readback unavailable");
    }
    if(order.cancel || order.cursor()==order.total())return finish();
}
void tick(){
    if(!order.running || jobs::busy())return;
    if(!order.cancel && ui::isOpen() && ui::currentMenu()==rewards)return;
    if(order.cancel && !order.cursor())return stop("Stopped");
    if(!jobs::post("Adding inventory items",block))stop("Worker unavailable");
}
void start(Owner expected,int selected,int delivery,bool fromLocker=false){
    if(order.running || (!fromLocker && (scope!=selected || mode!=delivery)) || !expected.active())
        return util::notify("Refresh your character first");
    if(!delivery && jobs::busy())return util::notify("Wait for the current job");
    Scan s;
    if(!scan(s,selected) || !expected.same(s.owner))
        return util::notify("Storage changed. Reopen Unlock All.");
    auto male=s.owner.male;
    const int mask=maskFor(selected);
    if(mask && (flags[male]&mask)!=mask){
        const bool ok=writeFlags(male,flags[male]|mask);
        if(!ok && (delivery || (s.candidates.empty() && !s.gunRequests(selected))))return;
    }
    if(delivery || (s.candidates.empty() && !s.gunRequests(selected))){
        util::notify(!mask?"No locker requests":"Mango access enabled for %s",male?"Jason":"Lucia");
    }else{
        order={};
        order.owner=s.owner;
        order.unavailableLocker=includeGuns(selected) && !s.hasLocker();
        order.clothing.start(s.candidates,s.have,s.wardrobeSize);
        if(includeGuns(selected) && s.hasLocker())order.weapons.start(s.weapons,s.stored,s.lockerSize);
        order.running=order.total()>0;
        util::log("Unlock All %s: starting %zu wardrobe items and %zu weapons",
                  key(male),order.clothing.pending.size(),order.weapons.pending.size());
    }
    refresh();
}
void cancel(){
    if(order.running)order.cancel=true;
}
std::string status(){
    return order.running?util::fmt("%zu / %zu",order.cursor(),order.total()):"";
}
// Read the active ped's live pieces separately from the shop award record.
// Browsing pauses the grant queue between batches so an outfit cannot race it.
void rewardList(ui::Menu& m){
    g_who=0;
    if(!reload() || persPed()!=game::me() || game::basePed()!=game::me()){
        m.info("Unavailable","Switch to your active story character.");return;
    }
    m.action("Search","Find a tattoo.",[]{search(rewards);});
    if(!m.filter.empty())m.action("Clear Search","Show all.",[]{ui::get(rewards).filter.clear();ui::refresh();});
    const auto filter=util::lower(m.filter);
    const auto live=storyLivePieces();
    const auto p=game::me();
    const auto model=game::modelOf(p);
    for(auto& c:kItems){
        if(!challenge(c) || !genderFits(c,g_male==1,g_storyKey))continue;
        auto id=c.id;
        const auto text=label(c);
        if(!filter.empty() && util::lower(text).find(filter)==std::string::npos)continue;
        auto it=std::find_if(live.begin(),live.end(),[id](auto q){return q.first==id;});
        const auto o=owned(id);
        if(it!=live.end()){
            m.action(text,"Remove this tattoo.",[=,cat=it->second]{
                if(p==game::me() && p==persPed() && model==game::modelOf(p))storyLiveOff(id,cat,text);
            }).val([]{return "Wearing";});
        }else if(o && o->worn)m.info(text,"Already equipped.",[]{return "Wearing";});
        else if(local(c)){
            m.action(text,"Wear on this character. Shop challenges stay unchanged.",[=]{
                if(jobs::busy())return util::notify("Wait for this batch to finish");
                jobs::post("Applying tattoo",[=]{
                    if(game::me()!=p || !alive(p) || game::modelOf(p)!=model || !reload() ||
                       persPed()!=p || !catalog(id) || !local(*catalog(id)))return util::notify("Character changed");
                    if(!wearOnPed(p,whoLabel(),id,text))return;
                    ui::refresh();
                });
            }).val([stored=bool(o)]{return stored?"Owned":"Wear";});
        }else if(o)m.action(text,"Equip this tattoo.",[=]{if(p==game::me() && persPed()==p)setPiece(id,text,true);}).val([]{return "Owned";});
        else m.info(text,"Enable Unlock All for tattoos first.",[]{return "Locked";});
    }
}
void rewardLink(ui::Menu& m,int male){
    if(male<0 || male>1 || !(flags[male]&(1<<Tattoos)))return;
    m.link("Reward Tattoos",rewards,"Wear challenge tattoos here. Shop requirements stay unchanged.",[]{
        g_who=0;ui::get(rewards).filter.clear();
    });
}
void groupsMenu(ui::Menu& m,const Scan& s){
    for(int i=0;i<Count;++i){
        m.link(names[i],groups[i],"Pick a piece to wear. Counts reflect your game wardrobe.",[i]{
            g_who=0;
            if(i==Tattoos){g_cat=tattooCat;ui::get(g_catMenu).filter.clear();}
        }).val([own=s.native[i],n=s.total[i]]{return util::fmt("%d / %d",own,n);});
    }
}
void progressRows(ui::Menu& m){
    m.info("Requests","Items processed in this run.",status);
    m.info("Confirmed","Verified in the correct storage.",[]{return std::to_string(order.confirmed());});
    if(!order.weapons.pending.empty())m.info("Weapon Locker","New weapons stored.",[]{
        return util::fmt("%zu / %zu",order.weapons.confirmed,order.weapons.pending.size());
    });
    if(!order.clothing.pending.empty())m.info("Wardrobe","New pieces stored.",[]{
        return util::fmt("%zu / %zu",order.clothing.confirmed,order.clothing.pending.size());
    });
    if(order.cancel)m.info("Stopping","Finishing the current transaction.");
    else m.action("Stop","Keeps items already stored.",[]{cancel();refresh();});
}
void receipt(ui::Menu& m,const Scan& s){
    if(order.result.empty() || !order.owner.same(s.owner))return;
    m.info("Last run",order.result,[]{
        return util::fmt("+%zu pieces / +%zu weapons",order.clothing.confirmed,order.weapons.confirmed);
    });
    if(order.rejected)m.info("No storage slot","No compatible space offered by the game.",
                               []{return std::to_string(order.rejected);});
    if(order.confirmed()<order.cursor())
        m.info("Not confirmed","Missing items can be retried. Shop challenges stay unchanged.",
               []{return std::to_string(order.cursor()-order.confirmed());});
}
void lockerMenu(ui::Menu& m){
    m.title="Weapon Locker";
    if(order.running){progressRows(m);return;}
    Scan s;
    if(!scan(s,weaponsOnly) || !s.hasLocker()){
        m.info("Locker unavailable","Switch to your active story character and load the locker.");
        m.action("Refresh","Check storage.",refresh);
        return;
    }
    m.title+=s.owner.male?" / Jason":" / Lucia";
    auto count=s.gunRequests(weaponsOnly);
    if(count){
        m.action("Store All Weapons","Add missing weapons to this locker. Back up your save first.",[target=s.owner]{
            start(target,weaponsOnly,0,true);
        }).val([count]{return util::fmt("%zu missing",count);});
    }else m.info("Locker complete","All supported weapons are stored.");
    m.info("Weapons owned","One entry per weapon model.",[n=s.weaponCount(),total=s.weapons.size()]{
        return util::fmt("%zu / %zu",n,total);
    });
    receipt(m,s);
    m.action("Refresh","Read the locker again.",refresh);
    for(auto id:s.weapons){
        const bool present=s.stored.count(id)!=0;
        m.info(weapons::lockerLabel(id),present?"In your character's locker.":"Missing from this locker.",
            [present]{return present?"Owned":"Missing";});
    }
}
void review(ui::Menu& m){
    readFlags();
    m.title="Unlock All";
    if(order.running){
        m.title+=order.owner.male?" / Jason":" / Lucia";
        progressRows(m);
        rewardLink(m,order.owner.male);
        return;
    }
    Scan s;
    if(!scan(s,scope)){
        m.info("Wardrobe unavailable","Switch to Jason or Lucia in story mode.");
        m.action("Refresh","Read your active wardrobe again.",refresh);return;
    }
    int male=s.owner.male;
    m.title+=male?" / Jason":" / Lucia";
    size_t count=mode?size_t(s.missing):s.candidates.size()+s.gunRequests(scope);
    if(count || s.missing)
        m.action(scope?"Unlock Selection":"Unlock All",mode?
                 "Cosmetics in Mango only. No inventory requests.":
                 "Add missing items to game storage. No cash charge. Back up your save.",
                 [target=s.owner,selected=scope,delivery=mode]{start(target,selected,delivery);})
          .val([count]()->std::string{
              if(!count)return "Mango only";
              if(mode)return util::fmt("%zu new",count);
              return util::fmt("%zu missing",count);
          });
    else if(!mode && includeGuns(scope) && !s.hasLocker())m.info("Locker unavailable","Refresh in free roam.");
    else m.info("Already available","No missing items eligible for this selection.");
    m.list("Scope",&scope,{"Everything",names[0],names[1],names[2],names[3],"Weapons","All Cosmetics"},
           "Choose both containers or a single group.",[]{
               if(scope==weaponsOnly)mode=0;
               refresh();
           }).noSave();
    if(scope!=weaponsOnly)m.list("Unlock In",&mode,{"Game + Mango","Mango Only"},mode?
           "Cosmetics only. Weapons require game storage.":"Store items in the game and keep local cosmetic access.",refresh).noSave();
    receipt(m,s);
    m.link("Weapon Locker",lockerPage,"See stored and missing weapons.",[]{}).val(
        [ok=s.hasLocker(),own=s.weaponCount(),n=s.weapons.size()]{
            return ok?util::fmt("%zu / %zu",own,n):std::string("Unavailable");
        });
    if(studio>=0)m.link("Outfit Studio",studio,"Mix pieces, turn and save a look.",[]{g_who=0;});
    groupsMenu(m,s);
    rewardLink(m,male);
    m.info("Mango Only","Extra items accessible through Mango on this PC.",
           [n=s.localCount]{return std::to_string(n);});
    if(flags[male])m.action("Reset Mango Access","Keep game items. Clear local access for this character.",
       [target=s.owner]{if(target.active() && writeFlags(target.male,0))refresh();});
    m.action("Refresh","Check ownership again.",refresh);
}
void setup(){
    readFlags();
    page=ui::create("Unlock All","wardrobe_unlocks");
    ui::get(page).remember=false;
    ui::get(page).rebuild=review;
    lockerPage=ui::create("Weapon Locker","mango_weapon_locker");
    ui::get(lockerPage).remember=false;
    ui::get(lockerPage).rebuild=lockerMenu;
    rewards=ui::create("Reward Tattoos","wardrobe_reward_tattoos");
    ui::get(rewards).remember=false;
    ui::get(rewards).rebuild=rewardList;
    for(int i=0;i<Count;++i){
        if(i==Tattoos){
            for(int cat=0;cat<kCatCount;++cat)if(group(cat)==Tattoos)tattooCat=cat;
            groups[i]=g_catMenu;
            continue;
        }
        groups[i]=ui::create(names[i],("wardrobe_unlocked_"+std::to_string(i)).c_str());
        ui::get(groups[i]).remember=false;
        ui::get(groups[i]).rebuild=[i](ui::Menu& m){
            if(!reload() || persPed()!=game::me()){m.info("Unavailable","Open your current wardrobe.");return;}
            for(int cat=0;cat<kCatCount;++cat){
                if(group(cat)!=i)continue;
                int total=0,available=0;
                for(auto& c:kItems)if(c.cat==cat && wearable(c) && genderFits(c,g_male==1,g_storyKey)){
                    ++total;
                    if(owned(c.id)||local(c))++available;
                }
                if(!total || (g_ownedOnly && !available))continue;
                m.link(catTitle(cat,g_male==1),g_catMenu,"Game and Mango access.",[cat]{
                    g_cat=cat;ui::get(g_catMenu).filter.clear();
                }).val([total,available]{return util::fmt("%d / %d",available,total);});
            }
        };
    }
}
void shortcut(ui::Menu& m){
    m.link("Unlock All",page,"Store cosmetics and weapons for this character.",[]{
        scope=mode=0;
    }).val(status);
}
} // namespace closet
int lockerMenuId(){return closet::lockerPage;}
