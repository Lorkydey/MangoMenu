// Mango shortcuts. Store semantic names, never callbacks or row indices.
#include "kerosene.h"
#include <algorithm>
#include <deque>
#include <set>
#include <cmath>
namespace mx {
namespace {
using namespace ui;
struct Ref {std::string page,key;
 bool operator==(const Ref& b)const{return page==b.page&&key==b.key;}
};
struct Edit {Ref ref;std::string before;double when;};
std::deque<Edit> undo;
std::vector<Ref> pins,recent;
int quick=-1,star=-1,history=-1,results=-1,live=-1,profile=-1,source=-1,look=0;
std::string query;
bool replay=false,ring=false;int chosen=-1;
const char* kinds[]={"All","Menu","Vehicles","Weapons","People","Animations"};
void catalog(Menu& page,int kind,const std::string& q){
 if(kind==2)vehicles::matching(page,q);
 if(kind==3)weapons::matching(page,q);
 if(kind==4)peds::matching(page,q);
 if(kind==5)anims::matching(page,q);
}
int owner(const Item& it){
 if(it.quickOrigin>=0)return it.quickOrigin;
 int j=currentMenu();
 if(j>=0)for(auto& x:get(j).items)if(&x==&it)return j;
 return -1;
}
Ref refOf(const Item& it){
 int j=owner(it);
 if(j>=10000)return {"@"+std::to_string(j-10000),it.label};
 if(j<0||j>=quick||!runnable(it)||it.badge==Badge::NA||it.key.empty()||it.socket||it.candidate)return {};
 auto& m=get(j);
 if(it.mangoImage.rfind("cars/",0)==0 && it.vehiclePreview && !it.storeRow)return {"@2",it.label};
 if(m.image=="weapon_category")return {"@3",it.label};
 if(m.image=="anim_group")return {"@5",it.label};
 if(j!=0&&m.rebuild)return {}; // transient rows can refer to an old selection
 int matches=0;for(auto& row:m.items)matches+=row.key==it.key;
 if(matches!=1)return {};
 return {pageName(j),it.key};
}
std::pair<int,int> locate(const Ref& ref){
 if(ref.page.empty())return {-1,-1};
 int begin=0,end=quick;
 if(ref.page.size()==2&&ref.page[0]=='@'&&ref.page[1]>='2'&&ref.page[1]<='5'){
  auto& m=get(source);m.items.clear();catalog(m,ref.page[1]-'0',util::lower(ref.key));
  for(int k=0;k<int(m.items.size());++k)if(m.items[k].label==ref.key){m.items[k].quickOrigin=10000+ref.page[1]-'0';return {source,k};}
  return {-1,-1};
 }
 for(int j=begin;j<end;++j){
  if(pageName(j)!=ref.page)continue;
  auto& m=get(j);if(m.rebuild&&j!=0)continue;
  if(m.items.empty()&&m.rebuild)rebuildMenu(j);
  for(int k=0;k<int(m.items.size());++k)if(m.items[k].key==ref.key&&m.items[k].badge!=Badge::NA)return {j,k};
 }
 return {-1,-1};
}
void savePins(){
 util::Ini ini;
 for(size_t i=0;i<pins.size();++i){auto s=std::to_string(i);ini.set("page"+s,pins[i].page);ini.set("row"+s,pins[i].key);}
 ini.saveSoon(util::dataDir()+L"quick.ini","# Mango | first eight favorites appear on the quick wheel\n");
}
void pin(Ref r){
 if(r.page.empty())return util::notify("Pin a named option or a Search All result");
 auto it=std::find(pins.begin(),pins.end(),r);
 if(it==pins.end()){
  if(pins.size()>=48)return util::notify("48 favorites saved");
  pins.push_back(r);util::notify("Pinned %s",r.key.c_str());
 }else{pins.erase(it);util::notify("Unpinned %s",r.key.c_str());}
 savePins();
 if(currentMenu()==star)refresh();
}
void use(Ref r){
 auto [p,i]=locate(r);if(p<0)return util::notify("Unavailable here");
 runRow(p,i);
}
void undoOne(){
 while(!undo.empty()){
  auto change=undo.back();undo.pop_back();
  auto [p,i]=locate(change.ref);
  if(p<0)continue;
  replay=true;auto ok=remember::setValue(get(p).items[i],change.before);replay=false;
  if(ok){util::notify("Restored %s",change.ref.key.c_str());return;}
 }
 util::notify("No earlier change");
}
void fill(Menu& m,std::vector<Ref> entries,bool favorite){
 if(entries.empty())m.info("Nothing here yet","Press Ctrl+P on a menu row to pin it.");
 for(auto r:entries){
  auto [p,i]=locate(r);
  if(p<0){if(favorite)m.action(r.key,"Unavailable. Select to remove.",[r]{pin(r);});else m.info(r.key,"Unavailable.");}
  else{
   Item copy=get(p).items[i];if(p!=source)copy.quickOrigin=p;
   if(favorite)copy.desc=i18n::tr("Ctrl+P remove  /  Shift + Ctrl+P move to top.")+" "+i18n::tr(copy.desc);
   m.items.push_back(std::move(copy));
  }
 }
}
void searchMenu(Menu& m){
 m.action("Search All","Type a part of the name.",[]{textInput("Search Mango",query,[](auto q){query=q.substr(0,70);refresh();});}).val([]{return query;});
 m.list("Look In",&look,{std::begin(kinds),std::end(kinds)},"Filter results.",[]{refresh();});
 if(query.empty())return;
 auto q=util::lower(query);std::set<std::string> seen;
 if(look<2)for(int j=0;j<quick;++j){
  auto& page=get(j);
  if(j!=0&&page.rebuild)continue;
  for(auto& row:page.items){
   if(!runnable(row)||row.socket||row.candidate||row.badge==Badge::NA||row.key.empty()||row.target==quick||
      util::lower(i18n::tr(row.label)+" "+row.label+" "+row.key).find(q)==std::string::npos||!seen.insert(pageName(j)+row.key).second)continue;
   Item copy=row;copy.quickOrigin=j;copy.desc=i18n::tr(page.title)+" / "+i18n::tr(row.desc);
   m.items.push_back(std::move(copy));if(m.items.size()>=102)break;
  }
  if(m.items.size()>=102)break;
 }
 for(int kind=2;kind<=5;++kind)if(look==0||look==kind){
  Menu tmp;catalog(tmp,kind,q);int count=0;
  for(auto& row:tmp.items)if(runnable(row)){
   if(++count>(look==0?30:300)){m.info("More matches","Narrow your search.");break;}
   row.quickOrigin=10000+kind;row.desc=std::string(kinds[kind])+" / "+row.desc;
   m.items.push_back(std::move(row));
  }
 }
 if(m.items.size()==2)m.info("No matches","Try a shorter name.");
}
std::vector<Ref> active(){
 std::vector<Ref> a;std::set<bool*> seen;
 for(int j=1;j<quick;++j){
  const auto& page=get(j);
  if(page.rebuild||page.image.find("settings")!=std::string::npos||page.image.find("addon")!=std::string::npos||page.title=="Settings"||page.title=="Profiles"||page.title=="Updates"||page.title=="Appearance"||page.title=="Controls")continue;
  for(auto& it:get(j).items)if(it.type==Type::Toggle&&it.b&&*it.b&&it.badge!=Badge::NA&&seen.insert(it.b).second)
   a.push_back({pageName(j),it.key});
 }
 return a;
}
void activeMenu(Menu& m){
 for(auto r:active())m.action(r.key,r.page+" / Switch off",[r]{
  auto [p,i]=locate(r);if(p>=0){auto& row=get(p).items[i];if(row.b&&*row.b)runRow(p,i);}
  refresh();
 });
 if(m.items.empty())m.info("No switches on","");
 for(int j=1;j<quick;++j)for(auto& it:get(j).items)if(it.key=="Turn Everything Off"){
  m.action("Turn Everything Off","Reset gameplay effects. Keep preferences.",[fn=it.fn]{if(fn)fn();refresh();});return;
 }
}
void buildProfiles(Menu& m){
 for(int i=1;i<=6;++i){
  auto path=util::dataDir()+L"profile_"+std::to_wstring(i)+L".ini";util::Ini f;bool used=f.load(path);
  std::string name=f.get("mango_title","Slot "+std::to_string(i));
  auto save=[path,name]{textInput("Save current settings as",name,[path](auto label){
   if(label.empty())return;
   auto f=remember::snapshot();f.set("mango_title",label.substr(0,40));
   if(f.save(path,"# Mango settings profile\n")){util::notify("Profile saved");refresh();}
   else util::notify("Save failed");
  });};
  if(!used)m.action(name,"Save current options.",save).val([]{return std::string("Empty");});
  else m.action(name,"Enter loads. Space replaces after naming.",[path]{
   util::Ini f;if(!f.load(path))return;
   if(!remember::snapshot().save(util::dataDir()+L"profile_previous.ini","# Before loading\n"))return util::notify("Backup failed");
   util::notify("%d changes",remember::applyProfile(f));
  }).right(save,"Replace");
 }
 m.action("Undo Profile","Before the last profile switch.",[]{util::Ini f;if(f.load(util::dataDir()+L"profile_previous.ini"))util::notify("%d changes",remember::applyProfile(f));});
}
void wheel(){
 // Only the input that opened the wheel may steer it or confirm a selection.
 static bool usingPad=false;
 if(!settings.favoritesWheel||isOpen()||pins.empty()||textInputActive()||hidden()||!game::me().valid()||spooner::active()){
  ring=false;chosen=-1;return;
 }
 const int combo=padCombo(Hotkey::FavoritesWheel);
 const int key=hotkey(Hotkey::FavoritesWheel);
 const bool altX=(modsNow()&kModAlt)&&keyDown('X');
 if(!ring){
  usingPad=combo && padComboPressed(combo);
  if(!usingPad && !(altX&&(keyPressed('X')||keyPressed(VK_MENU))) && !keyPressed(key))return;
  ring=true;
 }
 util::Pad p{};
 if(keyDown(VK_ESCAPE) || (usingPad && (!padReachesMenu() || !util::padState(&p) || (p.buttons&0x2000)))){
  ring=false;chosen=-1;return;
 }
 const bool held=usingPad ? padComboHeld(combo) : altX||keyDown(key);
 if(!held){
  int k=chosen;chosen=-1;ring=false;
  if(k>=0&&size_t(k)<pins.size())use(pins[k]);
  return;
 }
 if(usingPad)pads::keepCameraPad(true);
 const int x=usingPad?int(p.rx):int(keyDown(VK_RIGHT))-int(keyDown(VK_LEFT));
 const int y=usingPad?int(p.ry):int(keyDown(VK_UP))-int(keyDown(VK_DOWN));
 const int deadzone=usingPad?14000:0;
 if(std::abs(x)>deadzone||std::abs(y)>deadzone){
  float a=atan2f(float(x),float(y));
  chosen=(int(std::lround(a/.78539816f))+8)%8;
 }
 for(int k=0;k<8;++k){
  float a=k*.78539816f,cx=.5f+.203f*sinf(a),cy=.5f-.215f*cosf(a);
  bool picked=k==chosen&&k<int(pins.size());
  rect(cx-.062f,cy-.021f,.124f,.042f,picked?accent():0x0C0916E8);
  text(k<int(pins.size())?fitText(pins[k].key,.115f,.0145f):"-",cx,cy,.0145f,0xFFFFFFFF,1);
 }
 const std::string hint=usingPad?"R-stick   Select     /     "+padButtonName(0x2000)+"   Cancel":"Ctrl+P to pin   /   Arrows to select";
 text(chosen>=0&&size_t(chosen)<pins.size()?"Release to use":hint,.5f,.5f,.016f,0xFFFFFFFF,1);
}
}
void logUse(const ui::Item& row){
 if(replay||quick<0)return;
 Ref ref=refOf(row);if(ref.page.empty())return;
 recent.erase(std::remove(recent.begin(),recent.end(),ref),recent.end());recent.insert(recent.begin(),ref);if(recent.size()>16)recent.pop_back();
}
void capture(const ui::Item& row){
 if(replay||quick<0||!row.adjustable()||row.quiet||!row.remember)return;
 int context=owner(row);if(context<0||context>=quick||!get(context).remember)return;
 auto ref=refOf(row);if(ref.page.empty())return;
 double t=util::now();
 if(!undo.empty()&&row.type!=ui::Type::Toggle&&undo.back().ref==ref&&t-undo.back().when<.5){undo.back().when=t;return;}
 undo.push_back({ref,remember::value(row),t});if(undo.size()>50)undo.pop_front();
}
int quickMenu(){
 quick=create("Quick Access","mx_shortcuts");
 star=create("Favorites");history=create("Recent");results=create("Search All");live=create("Active Switches");profile=create("Profiles");source=create("Lookup");
 for(int n=quick;n<=source;n++)get(n).remember=false;
 get(star).rebuild=[](Menu& m){fill(m,pins,true);};
 get(history).rebuild=[](Menu& m){fill(m,recent,false);};
 get(live).rebuild=activeMenu;get(results).rebuild=searchMenu;get(profile).rebuild=buildProfiles;
 get(quick).link("Search All",results,"Options, vehicles, weapons, peds and animations.")
 .link("Favorites",star,"Ctrl+P pins a row. Open this page to use it.").val([]{return std::to_string(pins.size());})
 .toggle("Favorites Wheel",&settings.favoritesWheel,"Off by default. Hold Alt+X or your pair from Hotkeys, aim, then release to use.",[]{settingsm::save();}).noSave()
 .action("Pin an Option","Select a row with Enter or A.",[]{pickRow([](int j,int i){auto row=get(j).items.at(i);if(row.quickOrigin<0)row.quickOrigin=j;pin(refOf(row));});})
 .link("Recent",history,"Last 16 commands.")
 .action("Undo","Last reversible option change.",undoOne).val([]{return undo.empty()?std::string():undo.back().ref.key;})
 .link("Active Mods",live,"Review switches or turn effects off.")
 .link("Profiles",profile,"Six sets of remembered options.");
 util::Ini in;pins.clear();
 if(in.load(util::dataDir()+L"quick.ini"))for(int i=0;i<48;i++){
  auto page=in.get("page"+std::to_string(i)),key=in.get("row"+std::to_string(i));
  keybinds::migrateShortcut(page,key);
  if(!page.empty()&&!key.empty())pins.push_back({page,key});
 }
 return quick;
}
void tick(double now){
 if(quick<0)return;
 if(isOpen()&&!textInputActive()&&!capturingKey()&&!pickingRow()){
  if((modsNow()&kModCtrl)&&keyPressed('P')&&focused()){
   auto r=refOf(*focused());auto it=std::find(pins.begin(),pins.end(),r);
   if(keyDown(VK_SHIFT)&&it!=pins.end()){std::rotate(pins.begin(),it,it+1);savePins();refresh();}
   else pin(r);
  }else if(keyPressed('F')&&(modsNow()&kModCtrl)&&currentMenu()!=results)push(results);
 }
 wheel();
 vengine::tick();vwindows::tick();driveTick(now);funTick(now);crewTick(now);vsaved::serviceTick(now);spooner::sceneTick(now);freecam::trackTick(now);workshopTick(now);
}
void reset(){
 undo.clear();ring=false;chosen=-1;
 vengine::reset();vwindows::reset();driveReset();funReset();crewReset();vsaved::serviceReset();spooner::sceneStop();freecam::trackStop();
 spooner::off();
}
}
