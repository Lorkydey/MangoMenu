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
struct Owner {
    Ped ped{};
    uint64_t model=0;
    int male=-1,inv=-1;
    alignas(16) uint64_t guid[4]{};
    bool active()const{
        if(male<0 || !game::exists(ped) || game::me()!=ped || game::basePed()!=ped ||
           game::modelOf(ped)!=model || inventoryOf(ped)!=inv)return false;
        auto pc=PERSCHAR::VI_GET_PERSISTENT_CHARACTER(male?kJason:kLucia);
        return PERSCHAR::_GET_PERSCHAR_PED_INDEX(pc)==ped;
    }
    bool check(Rec& root)const{
        return active() && get(inv,guid,&root) && root.item()==kWardrobeItem &&
               !memcmp(root.b,guid,16) && root.kids()<=8192;
    }
};
struct Scan {
    Owner owner;
    std::set<uint32_t> have;
    std::vector<uint32_t> candidates;
    int total[Count]{},native[Count]{},localCount=0,missing=0;
};
Queue progress;
Owner worker;
uint32_t countAtRead=0;
bool scan(Scan& s){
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
    if(!load(o.ped,&data,nullptr,o.male) || data.male!=o.male)return false;
    o.inv=data.inv;
    memcpy(o.guid,data.wardrobe,16);
    Rec root;
    if(!(o.guid[0]|o.guid[1]) || !o.check(root) || root.kids()!=data.items.size())return false;
    for(auto& item:data.items)s.have.insert(item.item);
    if(!s.have.count(o.male?kMale:kFemale) || s.have.count(o.male?kFemale:kMale))return false;
    auto body=metaped::bodyGender(o.ped);
    const int mask=scope?1<<(scope-1):all;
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
        // Mission items and shared components with no verified body stay
        // available through Mango. Never send them blindly to the save.
        if(!(item.flags&kFlagStory) && (item.gender || (body>=0 && versions(body))))
            (challenge(item)?priority:g==Tattoos?ink:s.candidates).push_back(item.id);
    }
    priority.insert(priority.end(),ink.begin(),ink.end());
    priority.insert(priority.end(),s.candidates.begin(),s.candidates.end());
    s.candidates.swap(priority);
    return true;
}
void refresh(){
    if(ui::isOpen() && ui::currentMenu()==page)ui::refresh();
}
void stop(const char* reason){
    progress.running=false;
    util::notify("%s. %zu confirmed in wardrobe.",reason,progress.confirmed);
    refresh();
}
// A failed grant can still return a completed task. Read only the target
// wardrobe, not the combined inventory that also contains the other lead.
bool verify(bool force){
    Rec root;
    if(!worker.check(root))return false;
    if(!force && root.kids()==countAtRead)return true;
    std::set<uint32_t> have;
    for(uint32_t i=0;i<root.kids();++i){
        if(i && i%128==0){
            WAIT(0);
            if(!worker.active())return false;
        }
        Rec item;
        if(!child(worker.inv,worker.guid,int(i),&item))return false;
        have.insert(item.item());
    }
    Rec check;
    if(!worker.check(check) || check.kids()!=root.kids() ||
       !have.count(worker.male?kMale:kFemale) || have.count(worker.male?kFemale:kMale))return false;
    countAtRead=root.kids();
    progress.verify(have);
    return true;
}
void block(){
    if(!verify(false))return stop("Wardrobe changed");
    using Result=Queue::Result;
    auto result=progress.step([]{
        Rec root;
        return worker.check(root) && root.kids()<8192;
    },[](uint32_t id){
        // Use the same wardrobe request as ensureOwned. Still require readback.
        std::string why;
        bool sent=vspawn::giveItem(worker.ped,id,1,&why);
        WAIT(0);
        if(why=="still running")return false;
        // A per-item refusal is not a failure of the grant service.
        return sent || why.rfind("status ",0)==0;
    });
    if(result==Result::Changed)return stop("Wardrobe changed");
    if(result==Result::Next)return;
    WAIT(100);
    if(!verify(true))return stop("Readback unavailable");
    stop(result==Result::Complete?"Finished":result==Result::Cancelled?"Stopped":"Game grants unavailable");
}
void tick(){
    if(!progress.running || jobs::busy())return;
    if(!progress.cancel && ui::isOpen() && ui::currentMenu()==rewards)return;
    if(progress.cancel && !progress.cursor)return stop("Stopped");
    if(!jobs::post("Adding wardrobe items",block))stop("Worker unavailable");
}
void start(Owner expected,int selected,int delivery){
    if(progress.running || scope!=selected || mode!=delivery || !expected.active())
        return util::notify("Refresh your character first");
    if(!delivery && jobs::busy())return util::notify("Wait for the current job");
    Scan s;
    if(!scan(s) || s.owner.male!=expected.male || s.owner.ped!=expected.ped ||
       s.owner.inv!=expected.inv || memcmp(expected.guid,s.owner.guid,16))
        return util::notify("Wardrobe changed. Reopen Unlock All.");
    auto male=s.owner.male;
    if(!writeFlags(male,flags[male]|(selected?1<<(selected-1):all)))return;
    if(delivery || s.candidates.empty()){
        util::notify("Mango access enabled for %s",male?"Jason":"Lucia");
    }else{
        worker=s.owner;
        progress.start(s.candidates,s.have);
        countAtRead=0; // verify again on the worker before any grant
    }
    refresh();
}
void cancel(){
    if(progress.running)progress.cancel=true;
}
std::string status(){
    return progress.running?util::fmt("%zu / %zu",progress.cursor,progress.pending.size()):"";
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
void review(ui::Menu& m){
    readFlags();
    m.title="Unlock All";
    if(progress.running){
        m.title+=worker.male?" / Jason":" / Lucia";
        m.info("Requests","Only items added by the game count as owned.",status);
        m.info("Confirmed","Last verified additions to your wardrobe.",[]{return std::to_string(progress.confirmed);});
        rewardLink(m,worker.male);
        if(progress.cancel)m.info("Stopping","Waiting for the current item.");
        else m.action("Stop","Keeps items already added and Mango access.",[]{cancel();refresh();});
        return;
    }
    Scan s;
    if(!scan(s)){
        m.info("Wardrobe unavailable","Switch to Jason or Lucia in story mode.");
        m.action("Refresh","Read your active wardrobe again.",refresh);return;
    }
    int male=s.owner.male;
    m.title+=male?" / Jason":" / Lucia";
    size_t count=mode?size_t(s.missing):s.candidates.size();
    if(count || s.missing)
        m.action(scope?"Unlock Selection":"Unlock All",mode?
                 "Instant Mango access. No inventory requests.":"May change your save. Back it up first.",
                 [target=s.owner,selected=scope,delivery=mode]{start(target,selected,delivery);})
          .val([count]()->std::string{
              if(!count)return "Mango only";
              if(mode)return util::fmt("%zu new",count);
              return count==1?"1 request":util::fmt("%zu requests",count);
          });
    else m.info("Already available","Everything in this selection is accessible.");
    m.list("Scope",&scope,{"Everything",names[0],names[1],names[2],names[3]},
           "Choose all items or one category.",refresh).noSave();
    m.list("Unlock In",&mode,{"Game + Mango","Mango Only"},mode?
           "Access pieces through Mango only.":"Try game storage. Keep rejected pieces in Mango.",refresh).noSave();
    for(int i=0;i<Count;++i){
        m.link(names[i],groups[i],"Browse items. The count shows in-game ownership.",[i]{
            g_who=0;
            if(i==Tattoos){g_cat=tattooCat;ui::get(g_catMenu).filter.clear();}
        })
            .val([own=s.native[i],n=s.total[i]]{return util::fmt("%d / %d",own,n);});
    }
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
    m.link("Unlock All",page,"Clothes, accessories, tattoos, hair and cosmetics.",[]{
        scope=mode=0;
    }).val(status);
}
} // namespace closet
