// Included once by mango_physgun.cpp. Menu actions refer to model keys, never
// pointers into the reloadable Spooner catalog or a captured game entity.
namespace physgun {
bool toolOn=false;
namespace toolbox {
namespace props=spooner::tool;
enum Mode { Spawn, Easy, Weld, Copy, Freeze, Collision, Remove, Modes };
constexpr const char* labels[]={"Prop Spawner","Easy Weld","Weld","Duplicator","Freeze","Collision","Remover"};
constexpr const char* hints[]={
    "Place the selected prop. Aim at a vehicle to weld it directly.",
    "Select a prop, then aim at a surface to snap it into place.",
    "Select a prop, then a vehicle or prop. Keep the current offset.",
    "Pick a prop, then place copies wherever you aim.",
    "Toggle physics on a loose prop.",
    "Toggle collision on a placed prop.",
    "Delete one placed prop. This cannot be undone."
};
static_assert(std::size(labels)==Modes && std::size(hints)==Modes);
struct Mark {
    Entity entity{};
    uint64_t key=0;
    bool valid()const{return entity.valid() && props::owned(entity) && game::modelOf(entity)==key;}
};
struct Pick {uint64_t key=0;std::string label;};
struct Settings {
    int mode=Spawn;
    bool autoWeld=true,frozen=false,show=true;
    Pick pick;
    Mark first;
    bool copying=false;
    double clearUntil=0;
    std::vector<Pick> recent;
    void reset(){first={};copying=false;clearUntil=0;}
    void setMode(int n){mode=(n+Modes)%Modes;reset();}
    void choose(Pick p){
        recent.erase(std::remove_if(recent.begin(),recent.end(),[&](const Pick& other){return p.key==other.key;}),recent.end());
        recent.insert(recent.begin(),p);
        if(recent.size()>12)recent.resize(12);
        pick=std::move(p);
    }
} cfg;
int panel=-1,browser=-1,list=-1;
std::string category,query;
std::vector<props::Prop> models;
enum View { Category, Recent, Search, Starters };
View view=Category;
std::string friendly(std::string s){
    for(const char* prefix:{"prop_am_","prop_","v_res_","v_ind_"})
        if(s.find(prefix)==0){s.erase(0,std::strlen(prefix));break;}
    bool capital=true;
    for(char& c:s){
        if(c=='_')c=' ';
        if(capital && c>='a' && c<='z')c=char(c-'a'+'A');
        capital=c==' ';
    }
    return s;
}
void reload(){
    models=props::catalog();
    if(!cfg.pick.key && !models.empty()){
        const auto it=std::find_if(models.begin(),models.end(),[](const auto& p){return p.name=="prop_am_crate_wood_01a";});
        const auto& p=it==models.end()?models.front():*it;
        cfg.pick={p.key,friendly(p.name)};
    }
}
void transferPins();
void equip(){
    if(on){transferPins();off();}
    if(models.empty() || !cfg.pick.key)reload();
    toolOn=true;
}
void undo(){
    if(cfg.first.entity.valid() || cfg.copying){cfg.reset();return;}
    if(!props::undo())util::notify("Nothing to undo");
}
void select(Pick p){
    equip();
    cfg.setMode(Spawn);
    cfg.choose(std::move(p));
    ui::close();
}
void modelRows(ui::Menu& m){
    auto entry=[&](Pick p,const std::string& id){
        const auto key=p.key;
        m.action(p.label,id,[p]{select(p);}).val([key]{return cfg.pick.key==key?i18n::tr("Selected"):std::string();});
    };
    if(view==Recent){
        m.title="Recent Props";
        for(auto p:cfg.recent)entry(p,"Select a prop, then fire to place it.");
    } else {
        const auto q=util::lower(query);
        m.title=view==Search?"Search Props":view==Starters?"Starter Props":i18n::tr(category);
        for(const auto& p:models){
            if(view==Category && p.category!=category)continue;
            if(view==Starters){
                constexpr const char* starter[]={"prop_am_surfboard_01a","prop_am_parasol_beach_01a","prop_am_crate_wood_01a",
                    "prop_am_barrel_metal_01a","prop_am_bench_01a","prop_am_roadcone_02a","prop_am_roadcone_light_01a","prop_am_rub_sofa_02a"};
                if(std::find(std::begin(starter),std::end(starter),p.name)==std::end(starter))continue;
            }
            const auto pretty=friendly(p.name);
            if(view==Search && (util::lower(p.name).find(q)==std::string::npos && util::lower(pretty).find(q)==std::string::npos))continue;
            entry({p.key,pretty},p.name);
        }
    }
    if(m.items.empty())m.info("No matching props","Try another name.");
}
void catalog(ui::Menu& m){
    reload();
    m.action("Search Props","Search by name or model ID.",[]{
        ui::textInput("Search Props",query,[](const std::string& t){
            query=util::trim(t);
            if(query.empty())return;
            view=Search;ui::push(list);
        });
    });
    if(models.empty()){m.info("objects.txt is missing or empty","");return;}
    m.link("Starter Props",list,"Select a prop, then fire to place it.",[]{view=Starters;});
    if(!cfg.recent.empty())m.link("Recent Props",list,"Select a prop, then fire to place it.",[]{view=Recent;});
    std::vector<std::pair<std::string,size_t>> groups;
    for(const auto& p:models){
        auto it=std::find_if(groups.begin(),groups.end(),[&](const auto& g){return g.first==p.category;});
        if(it==groups.end())groups.emplace_back(p.category,1);
        else ++it->second;
    }
    for(const auto& group:groups)
        m.link(group.first,list,util::fmt("%zu props",group.second),[name=group.first]{view=Category;category=name;});
}
void controls(ui::Menu& m){
    if(models.empty() || !cfg.pick.key)reload();
    m.toggle("Equip Toolgun",&toolOn,"On foot only. Driving keeps your welds intact.",[]{
        if(toolOn)equip();else off();
    }).noSave();
    m.link("Spawn Menu",browser,"Select a prop, then fire to place it.");
    m.list("Tool",&cfg.mode,std::vector<std::string>(std::begin(labels),std::end(labels)),hints[cfg.mode],[]{
        cfg.reset();ui::refresh();
    }).onEnter([]{equip();ui::close();});
    m.action("Place Again","Equip the last prop.",[]{if(cfg.pick.key)select(cfg.pick);})
        .val([]{return cfg.pick.label;});
    m.toggle("Auto Weld",&cfg.autoWeld,"Stick props to vehicles and other placed props on contact.");
    m.toggle("Freeze on Spawn",&cfg.frozen,"Keep new loose props fixed in place.");
    m.toggle("Tool Hints",&cfg.show,"Show the current action and shortcuts.");
    m.action("Undo","Undo the last tool action.",undo);
    m.action("Clear Toolgun Props","Press twice to remove only props created by this tool.",[]{
        double now=util::now();
        if(cfg.clearUntil<=now){cfg.clearUntil=now+3.;return;}
        cfg.reset();props::clear();
    }).val([]{return cfg.clearUntil>util::now()?i18n::tr("Confirm"):util::fmt("%zu / 64",props::count());});
    m.info("Keyboard","Tab opens props. Wheel changes tools. R cancels or detaches. Ctrl+Z undoes.");
    m.info("Controller","D-pad up opens props, down undoes. RT uses the tool, LT switches tools and X detaches.");
}
void openBrowser(){
    if(browser<0 || ui::isOpen())return;
    ui::open();
    if(ui::currentMenu()==list)ui::pop();
    if(ui::currentMenu()==browser)return;
    if(ui::currentMenu()!=panel)ui::push(panel);
    ui::push(browser);
}
} // namespace toolbox
int buildTools(){
    using namespace toolbox;
    panel=ui::create("Toolgun","mx_toolgun");
    browser=ui::create("Spawn Menu","mx_tool_props");
    list=ui::create("Props","mx_tool_models");
    for(int id:{panel,browser,list})ui::get(id).remember=false;
    ui::get(panel).rebuild=toolbox::controls;
    ui::get(browser).rebuild=catalog;
    ui::get(list).rebuild=modelRows;
    return panel;
}
} // namespace physgun
