// Story appearance only. Never hand control to an NPC, switch leads or
// alter either lead's inventory. The older free-roam model changer is separate.
namespace modelStudio {
int home=-1, list=-1, details=-1;
int selected=-1, owner=-1;
std::string group;
bool previewPage(int id){return id>=0 && (id==list || id==details);}
bool page(int id){return id>=0 && (id==home || previewPage(id));}

struct Choice { uint64_t key=0; int index=0; };
uint32_t token(int slot,int variation){
    // One byte per variant (the engine's look reader caps this at 128).
    if(slot<0 || slot>=0x00ffffff || variation<0 || variation>127)return 0;
    return (uint32_t(slot+1)<<8)|uint32_t(variation);
}
Choice choice(uint32_t row){
    const auto& all=models::list(models::PEDS);
    const auto slot=(row>>8)-1u;
    if(slot>=all.size() || (row&255)>127)return {};
    return {all[slot].key,int(row&255)};
}
bool fits(const models::Model& m,int w){
    if((w!=0 && w!=1) || m.state<0 || !m.key || m.category=="Player & Protagonists" ||
       m.category.rfind("Animals",0)==0)return false;
    return wearlook::bodyOf(m.key)==(w==1?'m':'f');
}
bool standing(const Ped& p,int w){
    return w>=0 && w==game::lead() && p==game::me() && p==game::basePed() && p==persPed() &&
           !game::transformed() && alive(p) && !game::vehicle().valid() && !g_keep &&
           !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() && !CAM::IS_SCREEN_FADED_OUT() &&
           !CAM::IS_SCREEN_FADING_OUT() && !CAM::IS_SCREEN_FADING_IN() &&
           !PED::IS_PED_RAGDOLL(p) && !PED::IS_PED_FALLING(p) && ENTITY::GET_ENTITY_SPEED(p)<=.35f &&
           !teleport::busy() && !spooner::active() && !freecam::active() && !noclip::active() &&
           !salon::running && !closet::order.running && !fun::colossus();
}
bool canUse(Ped p,Choice c){
    const auto* m=models::find(models::PEDS,c.key);
    return m && standing(p,owner) && fits(*m,owner) && game::modelIsPed(c.key) &&
           c.index>=0 && c.index<looks::countOf(p,c.key);
}
void note(const char* msg){util::notify("%s",i18n::tr(msg).c_str());}
std::string title(const models::Model& m){
    auto clean=m.name;
    if(clean.rfind("cs_",0)==0 || clean.rfind("ig_",0)==0)clean.erase(0,3);
    return i18n::name("ped",m.name,models::prettyName(clean));
}
void apply(uint32_t row){
    if(jobs::busy())return note("Finish the current action first.");
    const auto p=game::me();
    const auto look=choice(row);
    const int w=owner;
    if(!standing(p,w))return note("Stand still on foot as Jason or Lucia.");
    if(!canUse(p,look))return note("This model has no compatible look.");
    jobs::post(i18n::tr("Apply model").c_str(),[p,look,w]{
        if(owner!=w || !standing(p,w) || !canUse(p,look))return note("Stand still on foot as Jason or Lucia.");
        std::string why;
        const int done=wearlook::start(look.key,look.index,&why);
        if(done==0){
            util::log("3D Model: apply refused (%s)",why.c_str());
            note("Choose another model or try again on foot.");
        }
    });
}
void restore(){
    if(jobs::busy())return note("Finish the current action first.");
    if(!standing(game::me(),owner))return note("Stand still on foot as Jason or Lucia.");
    wearlook::revert();
}
void browse(const std::string& category){
    group=category;
    ui::get(list).filter.clear();
    ui::push(list);
}
void build(){
    if(home>=0)return;
    home=ui::create("3D Model","mx_story_model");
    list=ui::create("Compatible models","mx_story_catalog");
    details=ui::create("Variation","mx_story_variants");
    for(int id:{home,list,details})ui::get(id).remember=false;
    ui::get(home).rebuild=[](ui::Menu& m){
        g_who=0;
        owner=game::lead();
        if(owner<0 || game::transformed()){
            m.info("3D Model","Change back to your story character first.");
            return;
        }
        m.info("Current Model","Previews use a temporary double. Only Apply model changes your character.",wearlook::status);
        if(wearlook::active()){
            m.action("Original appearance","Restore this character's own face, hair and clothes.",restore);
            m.toggle("Keep It On",wearlook::keep(),"Return to your original appearance before saving a game if you want to keep your usual outfit.",wearlook::saveSettings).noSave();
        }
        if(!looks::supported()){
            m.info("Preview unavailable","This model has no compatible look.").na();
            return;
        }
        m.action("Browse models","Only models built for your character are shown.",[]{browse({});});
        for(const auto& cat:models::categories(models::PEDS)){
            if(cat.name=="Player & Protagonists" || cat.name.rfind("Animals",0)==0 ||
               cat.name==(owner?"Ambient Female":"Ambient Male"))continue;
            m.action(i18n::name("category",cat.name,cat.name),"Select a model to see its variations.",
                     [name=cat.name]{browse(name);});
        }
    };
    ui::get(list).rebuild=[](ui::Menu& m){
        m.title=group.empty()?i18n::tr("Compatible models"):i18n::name("category",group,group);
        if(owner<0 || owner!=game::lead()){
            m.info("3D Model","Change back to your story character first.");
            return;
        }
        m.action("Search","Search peds (part of a model name):",[]{
            ui::textInput("Search peds (part of a model name):",ui::get(list).filter,[](const std::string& query){
                ui::get(list).filter=util::trim(query);
                if(ui::currentMenu()==list)ui::refresh();
            });
        }).val([]{return ui::get(list).filter;});
        const auto f=util::lower(m.filter);
        if(!f.empty())m.action("Clear Search","Show the whole category.",[]{ui::get(list).filter.clear();ui::refresh();});
        const auto& all=models::list(models::PEDS);
        std::set<uint64_t> seen;
        const auto current=wearlook::model();
        for(int i=0;i<int(all.size());++i){
            const auto& model=all[i];
            if((!group.empty() && model.category!=group) || !fits(model,owner) || !seen.insert(model.key).second)continue;
            const auto name=title(model);
            if(!f.empty() && util::lower(name).find(f)==std::string::npos && util::lower(model.name).find(f)==std::string::npos)continue;
            const auto id=token(i,current==model.key?wearlook::look():0);
            m.action(name,"Select a model to see its variations.",[i]{
                selected=i;ui::push(details);
            });
            if(current==model.key)m.val([]{return i18n::tr("Current Model");});
            fitting::bind(m,id,true);
        }
        if(seen.empty() || !m.items.back().fittingId)m.info("3D Model","No compatible models found.");
    };
    ui::get(details).rebuild=[](ui::Menu& m){
        const auto& all=models::list(models::PEDS);
        m.title=i18n::tr("Variation");
        if(size_t(selected)>=all.size() || owner!=game::lead() || !fits(all[selected],owner)){
            m.info("3D Model","Change back to your story character first.");return;
        }
        const auto& model=all[selected];
        m.title=title(model);
        const int n=game::modelIsPed(model.key)?looks::countOf(game::me(),model.key):0;
        if(n<=0){
            m.info("Preview unavailable","This model has no compatible look.").na();return;
        }
        const int current=wearlook::model()==model.key?wearlook::look():-1;
        for(int i=0;i<n;++i){
            const auto id=token(selected,i);
            const auto name=i18n::tr("Apply model")+(n>1?util::fmt("  %02d / %02d",i+1,n):std::string());
            m.action(name,"Return to your original appearance before saving a game if you want to keep your usual outfit.",[id]{apply(id);});
            if(i==current)m.val([]{return i18n::tr("Current Model");});
            fitting::bind(m,id,true);
        }
    };
}
} // namespace modelStudio
// Resolving a Manager request never applies a look. The game retains the
// final say on compatibility, active lead and variant count.
bool studioModel(int who,const std::string& model,int variation){
    const int lead=who==0?1:0;
    using namespace modelStudio;
    if((who!=0&&who!=1)||lead!=game::lead()||modelStudio::home<0||jobs::busy()||jobs::queued()||
       !standing(game::me(),lead)||variation<0||variation>=128)return false;
    if(model.empty()){
        if(!wearlook::active())return false;
        ui::open();ui::pushAt(modelStudio::home,1);return true;
    }
    const auto& all=models::list(models::PEDS);
    if(!looks::supported())return false;
    for(int i=0;i<int(all.size());++i){
        auto& m=all[i];
        if(m.name!=model||!fits(m,lead)||!game::modelIsPed(m.key)||variation>=looks::countOf(game::me(),m.key))continue;
        ui::open();ui::push(modelStudio::home);
        modelStudio::selected=i;
        ui::pushAt(modelStudio::details,variation);
        return true;
    }
    return false;
}
