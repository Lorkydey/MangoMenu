// Mango shortcuts. Store semantic names, never callbacks or row indices.
#include "kerosene.h"
#include "mango_manager.h"
#include "mango_share.h"
#include <algorithm>
#include <deque>
#include "mango_smart.h"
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
bool historyChanged=false,smartChanged=false;
int quick=-1,star=-1,history=-1,results=-1,live=-1,profile=-1,smart=-1,source=-1,look=0;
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
 // A binding or the wheel can run a row while another page is open or the menu is closed.
 for(int id=0;id<quick;++id){
  if(id==j||(id!=0&&get(id).rebuild))continue;
  for(const auto& row:get(id).items)if(&row==&it)return id;
 }
 return -1;
}
Ref refOf(const Item& it){
 if(!runnable(it)||it.badge==Badge::NA||it.key.empty()||it.socket||it.candidate)return {};
 int j=owner(it);
 if(j==10006)return quickPackName(it.key)?Ref{"@kit",it.key}:Ref{};
 if(j>=10000)return {"@"+std::to_string(j-10000),it.label};
 if(j<0||j>=quick)return {};
 auto& m=get(j);
 if(it.mangoImage.rfind("cars/",0)==0 && it.vehiclePreview && !it.storeRow)return {"@2",it.label};
 if(m.image=="weapon_category")return {"@3",it.label};
 if((m.image=="anim_group"||m.image=="anim_search")&&it.value&&it.key!="Search...")return {"@5",it.label};
 if(j!=0&&m.rebuild)return {}; // transient rows can refer to an old selection
 int matches=0;for(auto& row:m.items)matches+=row.key==it.key;
 if(matches!=1)return {};
 return {pageName(j==mango_nav::legacyHome()||j==mango_nav::playerLinks()?0:j),it.key};
}
std::pair<int,int> locate(const Ref& ref){
 if(ref.page.empty())return {-1,-1};
 int begin=0,end=quick;
 if(ref.page.size()==2&&ref.page[0]=='@'&&ref.page[1]>='2'&&ref.page[1]<='5'){
  auto& m=get(source);m.items.clear();catalog(m,ref.page[1]-'0',util::lower(ref.key));
  for(int k=0;k<int(m.items.size());++k)if(m.items[k].label==ref.key&&m.items[k].badge!=Badge::NA){m.items[k].quickOrigin=10000+ref.page[1]-'0';return {source,k};}
  return {-1,-1};
 }
 // Resolve visible home links first. The original home supplies only keys
 // missing in the current layout, including old Loadouts favorites.
 const int fallback=ref.page==pageName(0)?mango_nav::legacyHome():-1;
 for(int j=begin;j<end;++j){
  if(j!=fallback && !(fallback>=0&&j==mango_nav::playerLinks()) && pageName(j)!=ref.page)continue;
  auto& m=get(j);if(m.rebuild&&j!=0)continue;
  if(m.items.empty()&&m.rebuild)rebuildMenu(j);
  for(int k=0;k<int(m.items.size());++k){
   const auto& row=m.items[k];
   if(row.key==ref.key&&runnable(row)&&row.badge!=Badge::NA&&!row.socket&&!row.candidate)return {j,k};
  }
 }
 return {-1,-1};
}
void savePins(){
 util::Ini ini;
 for(size_t i=0;i<pins.size();++i){auto s=std::to_string(i);ini.set("page"+s,pins[i].page);ini.set("row"+s,pins[i].key);}
 ini.saveSoon(util::dataDir()+L"quick.ini","# Mango | first eight favorites appear on the quick wheel\n");
}
void pin(Ref r){
 if(r.page=="@kit"){pinQuickPack(r.key,!quickPackPinned(r.key));return;}
 if(r.page.empty())return util::notify("Pin a named option or a Search All result");
 auto it=std::find(pins.begin(),pins.end(),r);
 if(it==pins.end()){
  if(pins.size()>=48)return util::notify("48 favorites saved");
  pins.push_back(r);util::notify("Pinned %s",i18n::tr(r.key).c_str());
 }else{pins.erase(it);util::notify("Unpinned %s",i18n::tr(r.key).c_str());}
 savePins();
 if(currentMenu()==star||currentMenu()==smart)refresh();
}
mango_smart::Ranking<Ref> learned;
void saveSmart(){
 util::Ini file;
 file.seti("enabled",learned.enabled?1:0);
 for(size_t i=0;i<learned.rows.size();++i){
  auto& v=learned.rows[i];auto k=std::to_string(i);
  file.set("page"+k,v.ref.page);file.set("row"+k,v.ref.key);file.seti("score"+k,v.score);
 }
 file.saveSoon(util::dataDir()+L"smart_favorites.ini","# Mango | local suggestions. Manual pins are stored in quick.ini\n");
}
void loadSmart(){
 learned={};util::Ini file;
 if(!file.load(util::dataDir()+L"smart_favorites.ini"))return;
 learned.enabled=file.geti("enabled",1)!=0;
 if(!learned.enabled)return;
 for(int i=0;i<learned.limit;++i){
  auto k=std::to_string(i);Ref r{file.get("page"+k),file.get("row"+k)};
  if(r.page.empty()||r.page.size()>192||r.key.empty()||r.key.size()>256)continue;
  if(r.page=="@kit"){if(!quickPackName(r.key))continue;}
  else keybinds::migrateShortcut(r.page,r.key);
  learned.restore(r,file.geti("score"+k,0));
 }
}
void recordUse(Ref ref){
 if(!ref.page.empty() && ref.key.size()<=256 && learned.use(ref,util::now()))saveSmart();
 if(ref.page.empty()||(!recent.empty()&&recent.front()==ref))return;
 recent.erase(std::remove(recent.begin(),recent.end(),ref),recent.end());
 recent.insert(recent.begin(),std::move(ref));
 if(recent.size()>10)recent.pop_back();
 // Don't replace a row while the UI still needs it to finish this action.
 if(currentMenu()==history)historyChanged=true;
}
void use(Ref r){
 if(r.page=="@kit"){if(quickEquip(r.key))recordUse(r);return;}
 auto [p,i]=locate(r);if(p<0)return util::notify("Unavailable here");
 runRow(p,i);
}
void undoOne(){
 while(!undo.empty()){
  auto change=undo.back();undo.pop_back();
  auto [p,i]=locate(change.ref);
  if(p<0)continue;
  replay=true;auto ok=remember::setValue(get(p).items[i],change.before);replay=false;
  if(ok){util::notify("Restored %s",i18n::tr(change.ref.key).c_str());return;}
 }
 util::notify("No earlier change");
}
void fill(Menu& m,std::vector<Ref> entries,bool favorite){
 if(entries.empty())m.info("Nothing here yet",favorite?"Press Ctrl+P on a menu row to pin it.":"Use an action to see it here.");
 for(auto r:entries){
  if(r.page=="@kit"){
   const auto title=quickPackTitle(r.key);
   if(!title.empty())m.action(title,favorite?"Ctrl+P remove  /  Shift + Ctrl+P move to top.":"Equip pack",[r]{quickEquip(r.key);});
   else if(favorite)m.action("Missing pack","Unavailable. Select to remove.",[r]{pinQuickPack(r.key,false);});
   else m.info("Missing pack","Unavailable.");
   m.saveAs(r.key);m.items.back().quickOrigin=10006;
   continue;
  }
  auto [p,i]=locate(r);
  if(p<0 && mango_manager::addDisabledShortcut(m,r.page,r.key))continue;
  if(p<0){if(favorite)m.action(r.key,"Unavailable. Select to remove.",[r]{pin(r);});else m.info(r.key,"Unavailable.");}
  else{
   Item copy=get(p).items[i];if(copy.quickOrigin<0)copy.quickOrigin=p;
   if(favorite)copy.desc=i18n::tr("Ctrl+P remove  /  Shift + Ctrl+P move to top.")+" "+i18n::tr(copy.desc);
   m.items.push_back(std::move(copy));
  }
 }
}
void buildSmart(Menu& m){
 if(learned.enabled){
  auto entries=learned.top([](const Ref& r){
   if(std::find(pins.begin(),pins.end(),r)!=pins.end())return false;
   if(r.page=="@kit")return quickPackName(r.key)&&!quickPackTitle(r.key).empty();
   const auto at=locate(r);
   if(at.first<0)return false;
   auto& row=get(at.first).items[at.second];
   return row.type!=Type::Link && (row.badge!=Badge::Exp||settings.experimental);
  });
  if(entries.empty())m.info("Nothing here yet","Use an action twice to see it here. Ctrl+P to pin.");
  else fill(m,entries,false);
 }
 m.toggle("Smart Favorites",&learned.enabled,"Local only. Turning this off clears suggestions. Your pins stay in place.",[]{
     if(!learned.enabled)learned.rows.clear();
     saveSmart();smartChanged=true;
 }).noSave();
 if(!learned.rows.empty())m.action("Clear suggestions","Your pinned favorites will stay in place.",[]{
     learned.rows.clear();saveSmart();smartChanged=true;
 });
}
void searchPrompt(bool all){
 // Ctrl+F starts a fresh search. Cancelling leaves the previous query and filter intact.
 textInput("Search Mango",all?std::string():query,[all](const std::string& q){
  if(all)look=0;
  query=q.substr(0,70);
  refresh();
 });
}
// Search-only spelling. The on-screen keyboard and many game hosts supply
// ASCII input, even when the displayed option is "Réparation instantanée".
// Keep the original label, saved key, aliases and callbacks on every result.
std::string searchKey(const std::string& text){
 if(std::none_of(text.begin(),text.end(),[](unsigned char c){return c>=128;}))return util::lower(text);
 const auto in=util::toWide(text);
 if(in.empty())return util::lower(text);
 std::wstring plain(in.size()*3,L'\0');
 const int n=FoldStringW(MAP_COMPOSITE,in.data(),int(in.size()),plain.data(),int(plain.size()));
 if(n<=0)return util::lower(text);
 plain.resize(n);
 CharLowerBuffW(plain.data(),DWORD(plain.size()));
 std::wstring folded;
 folded.reserve(plain.size());
 for(wchar_t c:plain){
  if(c>=0x0300 && c<=0x036f && !folded.empty() && folded.back()>=L'a' && folded.back()<=L'z')continue;
  if(c==L'ß')folded+=L"ss";
  else if(c==L'œ')folded+=L"oe";
  else if(c==L'æ')folded+=L"ae";
  else folded+=c==L'ı'?L'i':c;
 }
 return util::toUtf8(folded);
}
void menuMatches(Menu& out,const std::string& raw){
 // Never build transient pages here. Their callbacks can depend on equipment
 // or a particular selected NPC.
 if(get(0).items.empty())rebuildMenu(0);
 const auto q=searchKey(raw);
 if(q.empty())return;
 const auto terms=util::split(q,' ');
 const bool localizedSearch=i18n::language()!="en-US";
 auto translation=[&](const std::string& text){
  return localizedSearch?searchKey(i18n::tr(text)):std::string();
 };
 // Prefer exact names, then phrases, then names containing every word in
 // any order. Keep incidental mentions in descriptions after related pages.
 auto containsWords=[&](const std::string& name){
  return terms.size()>1 && std::all_of(terms.begin(),terms.end(),[&](const auto& word){
   return name.find(word)!=std::string::npos;
  });
 };
 std::vector<std::pair<int,int>> matches[4];
 std::set<int> related;
 const int legacy=mango_nav::legacyHome();
 std::set<std::string> homeKeys;
 for(const auto& item:get(0).items)homeKeys.insert(item.key);
 for(int id=0;id<=quick;++id){
  const auto& page=get(id);
  if(id!=0&&page.rebuild)continue;
  if(q.size()>=3 && (searchKey(page.title).find(q)!=q.npos || translation(page.title).find(q)!=q.npos))related.insert(id);
  for(int index=0;index<int(page.items.size());++index){
   const auto& row=page.items[index];
   if(id==legacy&&homeKeys.count(row.key))continue;
   if(!runnable(row)||row.socket||row.candidate||row.badge==Badge::NA||row.key.empty()||row.target==results)continue;
   const auto label=searchKey(row.label),translated=translation(row.label),key=searchKey(row.key);
   const auto* alias=mango_nav::alias(id,row.key);
   const std::string alt=alias?searchKey(*alias):std::string();
   const std::string localized=alias?translation(*alias):std::string();
   const bool exact=label==q||translated==q||key==q||alt==q||localized==q;
   if(exact&&row.type==Type::Link)related.insert(row.target); // e.g. Money opens Cash & Bank
   if(exact||label.find(q)!=std::string::npos||translated.find(q)!=std::string::npos||key.find(q)!=std::string::npos||
      alt.find(q)!=std::string::npos||localized.find(q)!=std::string::npos)
    matches[exact?0:1].emplace_back(id,index);
   else if(containsWords(label)||containsWords(translated)||containsWords(key)||containsWords(alt)||containsWords(localized))
    matches[2].emplace_back(id,index);
   else if(q.size()>=3)matches[3].emplace_back(id,index);
  }
 }
 std::set<std::pair<int,std::string>> seen;
 std::set<int> links;
 int count=0;
 // Related controls precede incidental mentions in descriptions.
 for(int rank=0;rank<5;++rank)for(auto [id,index]:matches[std::min(rank,3)]){
  if(rank==3&&!related.count(id))continue;
  if(rank==4&&related.count(id))continue;
  const auto& page=get(id);
  const auto& row=page.items[index];
  if(rank==4&&searchKey(row.desc).find(q)==q.npos&&translation(row.desc).find(q)==q.npos)continue;
  const int origin=row.quickOrigin<0?id:row.quickOrigin;
  if(!seen.emplace(origin,row.key).second)continue;
  if(row.type==Type::Link&&!row.fn&&!links.insert(row.target).second)continue;
  if(++count>100){out.info("More matches","Narrow your search.");return;}
  Item copy=row;copy.quickOrigin=origin;
  if(const auto* alias=mango_nav::alias(origin,row.key)){
   const auto alt=searchKey(*alias),localized=translation(*alias);
   const bool matchedAlias=alt.find(q)!=q.npos || localized.find(q)!=q.npos || containsWords(alt) || containsWords(localized);
   if(matchedAlias)copy.label=*alias;
  }
  copy.desc=i18n::tr(page.title)+" / "+i18n::tr(row.desc);
  out.items.push_back(std::move(copy));
 }
}
void searchMenu(Menu& m){
 m.action("Search All","Type a part of the name.",[]{searchPrompt(false);}).val([]{return query;});
 m.list("Look In",&look,{std::begin(kinds),std::end(kinds)},"Filter results.",[]{refresh();});
 if(query.empty())return;
 const auto q=util::lower(query);
 if(look<2)menuMatches(m,q);
 for(int kind=2;kind<=5;++kind)if(look==0||look==kind){
  Menu tmp;catalog(tmp,kind,q);int count=0;
  for(auto& row:tmp.items)if(runnable(row)&&row.badge!=Badge::NA){
   if(++count>(look==0?30:300)){m.info("More matches","Narrow your search.");break;}
   row.quickOrigin=10000+kind;row.desc=i18n::tr(kinds[kind])+" / "+i18n::tr(row.desc);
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
 for(auto r:active()){
  const auto [page,index]=locate(r);
  if(page<0)continue;
  m.action(get(page).items[index].label,i18n::tr(get(page).title)+i18n::tr(" / Switch off"),[r]{
   auto [p,i]=locate(r);if(p>=0){auto& row=get(p).items[i];if(row.b&&*row.b)runRow(p,i);}
   refresh();
  }).saveAs(r.key);
 }
 if(m.items.empty())m.info("No switches on","");
 for(int j=1;j<quick;++j)for(auto& it:get(j).items)if(it.key=="Turn Everything Off"){
  m.action("Turn Everything Off","Reset gameplay effects. Keep preferences.",[fn=it.fn]{if(fn)fn();refresh();});return;
 }
}
void buildProfiles(Menu& m){
 for(int i=1;i<=6;++i){
  auto path=util::dataDir()+L"profile_"+std::to_wstring(i)+L".ini";util::Ini f;bool used=f.load(path);
  std::string name=f.get("mango_title",util::fmt("Slot %d",i));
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
 static std::string labels[8];
 if(!mango_manager::enabled(mango_manager::FavoritesWheel)||mango_manager::overlayOpen()||isOpen()||pins.empty()||textInputActive()||hidden()||!game::me().valid()||spooner::active()){
  ring=false;chosen=-1;return;
 }
 const int combo=padCombo(Hotkey::FavoritesWheel);
 const int key=hotkey(Hotkey::FavoritesWheel);
 const bool altX=(modsNow()&kModAlt)&&keyDown('X');
 if(!ring){
  usingPad=combo && padComboPressed(combo);
  if(!usingPad && !(altX&&(keyPressed('X')||keyPressed(VK_MENU))) && !keyPressed(key))return;
  ring=true;chosen=-1;
  // Resolve a pack only when the wheel opens. Its contents are validated
  // again on release, even if it was replaced while the wheel was visible.
  for(size_t k=0;k<8&&k<pins.size();++k){
   labels[k]=pins[k].page=="@kit"?quickPackTitle(pins[k].key):i18n::tr(pins[k].key);
   if(labels[k].empty())labels[k]=i18n::tr("Missing pack");
  }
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
  text(k<int(pins.size())?fitText(labels[k],.115f,.0145f):"-",cx,cy,.0145f,0xFFFFFFFF,1);
 }
 if(chosen>=0&&size_t(chosen)<pins.size()&&pins[chosen].page=="@kit")
  text(i18n::tr("Quick Equip"),.5f,.475f,.0145f,accent(),1);
 const std::string hint=usingPad?i18n::tr("R-stick   Select     /     ")+padButtonName(0x2000)+"   "+i18n::tr("Cancel"):i18n::tr("Ctrl+P to pin   /   Arrows to select");
 text(chosen>=0&&size_t(chosen)<pins.size()?i18n::tr("Release to use"):hint,.5f,.5f,.016f,0xFFFFFFFF,1);
}
}
void cancelWheel(){ring=false;chosen=-1;}
int quickPackSlot(const std::string& filename){
 const auto it=std::find(pins.begin(),pins.end(),Ref{"@kit",filename});
 return it==pins.end()?0:int(it-pins.begin())+1;
}
bool quickPackPinned(const std::string& filename){return quickPackSlot(filename)>0;}
bool pinQuickPack(const std::string& filename,bool pinned){
 if(!quickPackName(filename))return false;
 const Ref ref{"@kit",filename};
 const int slot=quickPackSlot(filename);
 if(!pinned&&!slot)return true;
 const auto title=quickPackTitle(filename);
 if(pinned){
  if(title.empty()){util::notify("Pack missing or changed. Reinstall it in Mango Manager.");return false;}
  if(slot&&slot<=8)return true;
  if(slot)std::rotate(pins.begin()+7,pins.begin()+slot-1,pins.begin()+slot);
  else{
   if(pins.size()>=48){util::notify("48 favorites saved");return false;}
   // Move the previous eighth favorite into overflow without losing it.
   pins.insert(pins.begin()+std::min<size_t>(7,pins.size()),ref);
  }
 }else pins.erase(pins.begin()+slot-1);
 cancelWheel();
 savePins();
 util::notify(pinned?"Pinned %s":"Unpinned %s",title.empty()?i18n::tr("Missing pack").c_str():title.c_str());
 if(ui::isOpen())ui::refresh();
 return true;
}
void refreshModuleShortcuts(){
 int id=currentMenu();
 if(id>=0 && (id==star||id==smart||id==history||id==results||id==live))replaceModuleRows(id,{});
}
void logUse(const ui::Item& row){
 if(replay||quick<0||row.type==ui::Type::Link||(row.badge==ui::Badge::Exp&&!ui::settings.experimental))return;
 recordUse(refOf(row));
}
void capture(const ui::Item& row){
 if(replay||quick<0||!row.adjustable())return;
 int context=owner(row);if(context<0||context>=quick||!get(context).remember)return;
 auto ref=refOf(row);if(ref.page.empty())return;
 // Display aliases opt out of duplicate settings entries. Undo follows the
 // original option's policy, regardless of which layout displayed the copy.
 const auto& items=get(context).items;
 auto original=std::find_if(items.begin(),items.end(),[&](const Item& it){return it.key==row.key;});
 if(original==items.end()||original->type!=row.type||!original->remember||original->quiet||original->badge==Badge::NA)return;
 double t=util::now();
 if(!undo.empty()&&row.type!=ui::Type::Toggle&&undo.back().ref==ref&&t-undo.back().when<.5){undo.back().when=t;return;}
 undo.push_back({ref,remember::value(*original),t});if(undo.size()>50)undo.pop_front();
}
int quickMenu(){
 quick=create("Quick Access","mx_shortcuts");
 star=create("Favorites");history=create("Recent");results=create("Search All");live=create("Active Switches");profile=create("Profiles");smart=create("Smart Favorites");source=create("Lookup");
 loadSmart();get(smart).rebuild=buildSmart;
 for(int n=quick;n<=source;n++)get(n).remember=false;
 get(star).rebuild=[](Menu& m){fill(m,pins,true);};
 get(history).rebuild=[](Menu& m){fill(m,recent,false);historyChanged=false;};
 get(live).rebuild=activeMenu;get(results).rebuild=searchMenu;get(profile).rebuild=buildProfiles;
 get(quick).link("Search All",results,"Options, vehicles, weapons, peds and animations.",[]{searchPrompt(true);})
 .link("Favorites",star,"Ctrl+P pins a row. Open this page to use it.").val([]{return std::to_string(pins.size());})
 .link("Recent",history,"Last 10 actions.").val([]{return std::to_string(recent.size());})
 .link("Smart Favorites",smart,"Your most used actions. Ctrl+P to pin.")
 .link("Quick Equip",quickEquipMenu(),"Equip a pack or pin it to the wheel.")
 .toggle("Favorites Wheel",&settings.favoritesWheel,"Off by default. Hold Alt+X or your pair from Hotkeys, aim, then release to use.",[]{mango_manager::setWheelEnabled(settings.favoritesWheel);}).noSave()
 .action("Pin an Option","Select a row with Enter or A.",[]{pickRow([](int j,int i){auto row=get(j).items.at(i);if(row.quickOrigin<0)row.quickOrigin=j;pin(refOf(row));});})
 .action("Undo","Last reversible option change.",undoOne).val([]{return undo.empty()?std::string():undo.back().ref.key;})
 .link("Active Mods",live,"Review switches or turn effects off.")
 .link("Profiles",profile,"Six sets of remembered options.");
 util::Ini in;pins.clear();
 if(in.load(util::dataDir()+L"quick.ini"))for(int i=0;i<48;i++){
  auto page=in.get("page"+std::to_string(i)),key=in.get("row"+std::to_string(i));
  if(page=="@kit"){if(!quickPackName(key)||quickPackPinned(key))continue;}
  else keybinds::migrateShortcut(page,key);
  if(page.empty()||key.empty())continue;
  Ref ref{page,key};
  // Older saves can name a shortcut's page instead of the original option.
  // Keep unavailable entries in place so their module can be re-enabled.
  if(page.front()!='@'){
   auto [id,index]=locate(ref);
   if(id>=0&&get(id).items[index].quickOrigin>=0){
    auto original=refOf(get(id).items[index]);
    if(!original.page.empty())ref=std::move(original);
   }
  }
  if(std::find(pins.begin(),pins.end(),ref)==pins.end())pins.push_back(std::move(ref));
 }
 return quick;
}
void tick(double now){
 if(quick<0)return;
 if(smartChanged){smartChanged=false;if(isOpen()&&currentMenu()==smart)refresh();}
 if(historyChanged&&isOpen()&&currentMenu()==history)replaceModuleRows(history,{});
 if(isOpen()&&!textInputActive()&&!capturingKey()&&!pickingRow()&&!editingLayout()){
  if(keyPressed('P')&&(keyMods('P')&kModCtrl)&&focused()){
   auto r=refOf(*focused());
   // A disabled module still occupies its original favorite slot.
   if(currentMenu()==star){
    auto index=size_t(focused()-get(star).items.data());
    if(index<pins.size())r=pins[index];
   }
   auto it=std::find(pins.begin(),pins.end(),r);
   if((keyMods('P')&kModShift)&&it!=pins.end()){std::rotate(pins.begin(),it,it+1);savePins();refresh();}
   else pin(r);
  }else if(keyPressed('F')&&(keyMods('F')&kModCtrl)){
   if(currentMenu()!=results)push(results);
   searchPrompt(true);
  }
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
