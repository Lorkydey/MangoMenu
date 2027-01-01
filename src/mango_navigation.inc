// Mango navigation. Both layouts share the original menu instances. A custom
// group stores only stable catalog IDs, never code, raw binds or game state.
#include <set>
#include <sstream>
namespace mango_nav {
namespace {
using Strings = std::vector<std::string>;
// Keep the full set of v1 IDs for imported layouts. Money and Police are
// children of Player, so only their visibility (not their old rank) matters.
const Strings homeOrder={"player","police","money","vehicles","weapons","appearance","world","fun","quick","manager","settings"};
const Strings previousOrder={"quick","player","police","vehicles","weapons","money","appearance","world","fun","manager","settings"};
struct Group { std::string title; Strings items; };
struct Layout {
    int mode=1;
    Strings order=homeOrder;
    std::set<std::string> hidden;
    std::map<std::string,Group> groups;
};
struct Row {std::string category,id,label,source,key;};
struct Page {int id=-1; std::string label,help;};
std::map<std::string,Page> pages;
std::map<std::string,int> sources;
std::vector<Row> catalog;
std::map<int,std::map<std::string,std::string>> aliases;
Layout state;
int original=-1, looks=-1, nested=-1;
std::string loaded;
bool valid=true;
double nextPoll=0;
unsigned activeModules=0;
constexpr size_t limitBytes=16384;
const char* const data=
#include "mango_layout_catalog.inc"
;
Strings split(const std::string& value,char sep=','){
    Strings fields;
    if(value.empty())return fields;
    size_t i=0;
    for(;;){
        auto n=value.find(sep,i);
        fields.emplace_back(value.substr(i,n-i));
        if(n==std::string::npos)break;
        i=n+1;
    }
    return fields;
}
const Row* findRow(const std::string& id){
    auto r=std::find_if(catalog.begin(),catalog.end(),[&](const Row& x){return x.id==id;});
    return r==catalog.end()?nullptr:&*r;
}
bool basePage(const std::string& id){
    return std::find(homeOrder.begin(),homeOrder.end(),id)!=homeOrder.end();
}
bool custom(const std::string& id){
    return id.size()==7&&id.compare(0,6,"custom")==0&&id[6]>='1'&&id[6]<='8';
}
bool parse(const std::string& raw,Layout& result){
    if(raw.size()>limitBytes||raw.find('\0')!=raw.npos)return false;
    auto lines=split(raw,'\n');
    if(!lines.empty()&&lines.back().empty())lines.pop_back();
    for(auto& line:lines)if(!line.empty()&&line.back()=='\r')line.pop_back();
    if(lines.size()<4||lines.size()>12||lines[0]!="MANGO-LAYOUT/1"||
        (lines[1]!="mode=classic"&&lines[1]!="mode=modern")||
        lines[2].find("order=")!=0||lines[3].find("hidden=")!=0)return false;
    Layout next;
    next.mode=lines[1]=="mode=modern";
    for(size_t n=4;n<lines.size();++n){
        auto& line=lines[n];auto eq=line.find('=');auto tab=line.find('\t');
        if(eq==line.npos||tab==line.npos||tab<=eq+1)return false;
        auto id=line.substr(0,eq),title=line.substr(eq+1,tab-eq-1);
        auto wide=util::toWide(title);
        if(!custom(id)||next.groups.count(id)||wide.empty()||wide.size()>32||util::toUtf8(wide)!=title||
            title.find_first_not_of(' ')==title.npos||title.find_first_of("<>")!=title.npos||
            std::any_of(wide.begin(),wide.end(),[](wchar_t c){return c<32||(c>=127&&c<=159);}))return false;
        Group g{title,split(line.substr(tab+1))};
        if(g.items.size()>30)return false;
        std::set<std::string> seen;
        for(auto& item:g.items)if(!findRow(item)||!seen.insert(item).second)return false;
        next.groups.emplace(id,std::move(g));
    }
    next.order=split(lines[2].substr(6));
    if(next.order.size()!=homeOrder.size()+next.groups.size())return false;
    std::set<std::string> unique;
    for(auto& id:next.order)if((!basePage(id)&&!next.groups.count(id))||!unique.insert(id).second)return false;
    for(auto& id:split(lines[3].substr(7))){
        if(id=="settings"||(!unique.count(id)&&!findRow(id))||!next.hidden.insert(id).second)return false;
    }
    if(next.order==previousOrder)next.order=homeOrder;
    result=std::move(next);
    return true;
}
std::string encode(const Layout& cfg){
    auto csv=[](const auto& items){
        std::string out;
        for(auto& item:items){if(!out.empty())out+=',';out+=item;}
        return out;
    };
    std::string text="MANGO-LAYOUT/1\n";
    text+=cfg.mode?"mode=modern\n":"mode=classic\n";
    text+="order="+csv(cfg.order)+"\nhidden="+csv(cfg.hidden)+"\n";
    for(auto& pair:cfg.groups)text+=pair.first+"="+pair.second.title+"\t"+csv(pair.second.items)+"\n";
    return text;
}

struct File {
    HANDLE value;
    ~File(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    bool regular()const{
        BY_HANDLE_FILE_INFORMATION info{};
        return value!=INVALID_HANDLE_VALUE&&GetFileType(value)==FILE_TYPE_DISK&&
            GetFileInformationByHandle(value,&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
    }
};
std::wstring path(){return util::dataDir()+L"layout.mango";}
bool read(std::string& raw){
    raw.clear();
    File file{CreateFileW(path().c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                         OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    if(file.value==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND;
    LARGE_INTEGER size{};
    if(!file.regular()||!GetFileSizeEx(file.value,&size)||size.QuadPart<=0||size.QuadPart>limitBytes)return false;
    raw.resize(size_t(size.QuadPart));
    DWORD got=0;
    return ReadFile(file.value,raw.data(),DWORD(raw.size()),&got,nullptr)&&got==raw.size();
}
bool write(const std::string& bytes){
    auto final=path(),tmp=final+L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64())+L".tmp";
    bool ok=false;
    {
        File f{CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
        if(f.value==INVALID_HANDLE_VALUE)return false;
        DWORD done=0;
        ok=WriteFile(f.value,bytes.data(),DWORD(bytes.size()),&done,nullptr)&&done==bytes.size()&&FlushFileBuffers(f.value);
    }
    if(ok&&MoveFileExW(tmp.c_str(),final.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    DeleteFileW(tmp.c_str());
    return false;
}
unsigned modules(){
    unsigned bits=0;
    for(int i=0;i<mango_manager::Count;++i)
        if(mango_manager::enabled(mango_manager::Module(i)))bits|=1u<<i;
    return bits;
}
// Preserve keyboard/controller focus by action key when an external edit reorders the page.
void redraw(){
    for(auto& pair:pages){
        auto& p=pair.second;
        if(custom(pair.first)){
            auto i=state.groups.find(pair.first);
            p.label=i==state.groups.end()?"Menu Layout":i->second.title;
            ui::get(p.id).title=p.label;
        }
        if(p.id>0 && ui::get(p.id).rebuild && pair.first!="manager" && !ui::get(p.id).items.empty())
            ui::replaceModuleRows(p.id,{});
    }
    if(!ui::get(0).items.empty())ui::replaceModuleRows(0,{});
    mx::refreshModuleShortcuts();
}
void reload(bool first){
    std::string raw;
    Layout next;
    if(!read(raw)||(!first&&valid&&raw==loaded))return;
    if(!raw.empty()&&!parse(raw,next)){
        if(valid)util::log("Mango: invalid layout.mango, keeping last working layout");
        valid=false;return;
    }
    valid=true;
    loaded=std::move(raw);
    state=std::move(next);
    if(!first)redraw();
    else for(const auto& group:state.groups){
        auto& p=pages.at(group.first);
        p.label=group.second.title;
        ui::get(p.id).title=p.label;
    }
}
void change(){
    const int choice=state.mode;
    state.mode=!choice; // rollback by default, including stale desktop revisions
    File lock{CreateFileW((util::dataDir()+L"layout.lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,
                          nullptr,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    std::string current;
    if(!valid||!lock.regular()||!read(current))return util::notify("Layout could not be saved.");
    if(current!=loaded){reload(false);return util::notify("Layout changed. Try again.");}
    Layout next=state;
    next.mode=choice;
    auto bytes=encode(next);
    if(bytes.size()>limitBytes||!write(bytes))return util::notify("Layout could not be saved.");
    state.mode=choice;
    loaded=std::move(bytes);
    redraw();
}
void append(ui::Menu& out,const Row& row){
    int id=sources.at(row.source);
    if(id<0)return;
    for(auto& src:ui::get(id).items){
        if(src.key!=row.key)continue;
        auto item=src;
        if(item.quickOrigin<0)item.quickOrigin=id;
        item.label=row.label;
        if(row.id=="heal"||row.id=="focus"||row.id=="armor"||row.id=="lose"){
            auto why=item.desc;
            item.desc=i18n::tr("Quick Actions")+"  /  "+i18n::tr(why);
        }
        if((row.category=="player"||row.category=="police")&&item.b)
            item.desc=i18n::tr("Toggles")+"  /  "+i18n::tr(item.desc);
        out.items.push_back(std::move(item));return;
    }
    // A module currently disabled in Mango Manager has no rows. Never cache or run its old callback.
}
void populate(const std::string& id,ui::Menu& m){
    auto group=state.groups.find(id);
    if(group!=state.groups.end()){
        for(auto& item:group->second.items)if(auto* row=findRow(item)){
            auto before=m.items.size();
            append(m,*row);
            if(m.items.size()!=before && row->label=="Modify")
                m.items.back().label=i18n::tr(row->label)+"  /  "+i18n::tr(pages.at(row->category).label);
        }
    }else{
        for(auto& row:catalog){
            if(row.category!=id)continue;
            if(!state.hidden.count(row.id))append(m,row);
            if(id=="player" && row.id=="heal"){
                for(auto& link:ui::get(nested).items){
                    if(state.hidden.count(link.key=="Police"?"police":"money"))continue;
                    m.items.push_back(link);
                    m.items.back().quickOrigin=nested;
                }
            }
        }
    }
    if(m.items.empty())m.info("All actions in this category are hidden or unavailable.","Edit this layout in Mango Manager.");
}
void page(const std::string& id,const std::string& name,const std::string& help){
    int index=ui::create(name.c_str(),("mx_layout_"+id).c_str());
    pages[id]={index,name,help};
    auto& p=ui::get(index);
    p.remember=false;
    p.rebuild=[id](ui::Menu& m){populate(id,m);};
}
} // namespace
bool modern(){return state.mode==1;}
int legacyHome(){return original;}
int playerLinks(){return nested;}
const std::string* alias(int source,const std::string& key){
    auto page=aliases.find(source);
    if(page==aliases.end())return nullptr;
    auto name=page->second.find(key);
    return name==page->second.end()?nullptr:&name->second;
}
void prepare(int wardrobeId,int studio){
    original=ui::create("Main Menu","mx_original_home");
    ui::get(original).remember=false;
    int saved=-1;
    for(int i=0;i<ui::menuCount();++i)if(ui::get(i).image=="wardrobe_outfits")saved=i;
    nested=ui::create("Player","mx_player_links");
    ui::get(nested).remember=false;
    looks=ui::create("Appearance","mx_layout_styles");
    ui::get(looks).link("Saved Looks",saved,"Save, rename and wear looks.",wardrobe::chooseSelf)
        .link("Outfit Studio",studio,"Preview outfits, hair, nails and tattoos.",wardrobe::chooseSelf)
        .link("Wardrobe",wardrobeId,"Clothing, accessories and saved outfits.",wardrobe::chooseSelf);
}
void build(int player,int more,int police,int veh,int weapons,int cash,
           int worldId,int fun,int settings,int quick){
    catalog.clear();pages.clear();
    std::istringstream input(data);
    for(std::string line;std::getline(input,line);){
        if(line.empty())continue;
        auto fields=split(line,'\t');
        if(fields.size()==5)catalog.push_back({fields[0],fields[1],fields[2],fields[3],fields[4]});
    }
    sources={{"player",player},{"more",more},{"police",police},{"vehicles",veh},{"weapons",weapons},
        {"money",cash},{"looks",looks},{"world",worldId},{"fun",fun}};
    aliases.clear();
    for(const auto& row:catalog)if(row.label!=row.key)
        aliases[sources.at(row.source)][row.key]=row.label;
    pages["quick"]={quick,"Quick Access","Ctrl+F search  /  Ctrl+P pin."};
    pages["settings"]={settings,"Settings","Controls and appearance."};
    pages["manager"]={-1,"Mango Manager",""};
    page("player","Player","Health, abilities, police and money.");
    page("police","Police","Crime, wanted stars and police response.");
    page("vehicles","Vehicles","Spawn, unlock and customize.");
    page("weapons","Weapons","Inventory and attachments.");
    page("money","Money","Cash & Bank");
    // Stable sources also let old favorites and keyboard bindings resolve.
    for(const auto* name:{"police","money"}){
        auto& dst=pages.at(name);
        auto& links=ui::get(nested);
        links.link(dst.label,dst.id,dst.help);
        for(auto& row:ui::get(sources.at(name)).items)
            if(row.key==(dst.label=="Police"?"Wanted Level":"Cash")){links.val(row.value);break;}
    }
    page("appearance","Appearance","Clothing, accessories and saved outfits.");
    page("world","World","Time, weather and teleport.");
    page("fun","FUN","Playground, powers and community creations.");
    for(int i=1;i<=8;++i)page("custom"+std::to_string(i),"Menu Layout","Edit this layout in Mango Manager.");
    reload(true);
    activeModules=modules();
    auto& s=ui::get(settings);
    s.list("Menu Layout",&state.mode,{"Classic","Modern"},"Switch between the original menu and your Mango Manager layout.",change).noSave();
    world::addMenuPause(s);
    std::rotate(s.items.begin()+4,s.items.end()-2,s.items.end());
}
void home(ui::Menu& m){
    for(auto& id:state.order){
        if(id=="police"||id=="money"||state.hidden.count(id))continue;
        if(id=="manager"){mango_manager::addHomeLink(m);continue;}
        auto& p=pages.at(id);
        m.link(p.label,p.id,p.help);
        if(custom(id)){
            m.items.back().key="mx_layout_"+id;
            m.items.back().value=[id]{auto it=state.groups.find(id);return it==state.groups.end()?std::string():std::to_string(it->second.items.size());};
        }
    }
}
void tick(double now){
    const auto mask=modules();
    if(mask!=activeModules){activeModules=mask;redraw();}
    if(now<nextPoll)return;
    nextPoll=now+.65;
    reload(false);
}
} // namespace mango_nav
