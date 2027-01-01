// Optional, read-only catalog. Same data-only format for every entry, never executable downloads.
#include "mango_share.h"
#include "mango_world.h"
#include "mango_manager.h"
#include "release_feed.h"
#include <set>
#include <algorithm>
#include <winhttp.h>
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
#pragma comment(lib,"winhttp.lib")
namespace mx {
namespace {
int shop=-1,detail=-1,challengePage=-1,localPage=-1;
int category=0,sortMode=0;
const char* tags[]={"","car","guns","look","form","scene","challenge","chaos","theme"};
const char* types[]={"All","Cars","Guns","Outfits","Transformations","Scenes","Challenges","Chaos","Themes"};
std::string query,creator="Local";
bool pickedLocal=false;
std::vector<File> catalog;
File picked;
std::string status="Offline",reply;
HANDLE job=nullptr;
double next=0;
std::wstring folder(){return util::dataDir()+L"Workshop\\";}
std::wstring nextFile(){
 auto dir=folder();CreateDirectoryW(dir.c_str(),nullptr);
 for(int i=1;i<=200;++i){
  auto path=dir+L"build_"+std::to_wstring(i)+L".mango";
  if(!util::fileExists(path))return path;
 }
 return {};
}
bool valid(const File& f){
 auto t=f.get("type");
 if(f.get("format")!="MANGO1" || !safeName(f.get("title")) || !safeName(f.get("author")) ||
    f.get("description").size()>168 || f.kv.size()>4096)return false;
 for(auto& e:f.kv)if(e.first.empty() || e.first.size()>48 ||
    e.first.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ._0123456789")!=std::string::npos ||
    e.second.size()>60000 || e.second.find_first_of("\r\n\0",0,3)!=std::string::npos)return false;
 if(t=="chaos")return chaosPreset(f);
 if(t=="car")return !f.get("build").empty();
 if(t=="guns")return !f.get("guns").empty();
 if(t=="look")return !f.get("look").empty();
 if(t=="form"){
  auto model=f.get("model");
  return !model.empty() && model.size()<=64 &&
    model.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789")==model.npos;
 }
 if(t=="scene")return !f.get("object.0").empty();
 if(t=="theme"){
  for(auto a:{f.get("accent"),f.get("accent2")})if(a.size()!=8||a.find_first_not_of("1234567890abcdefABCDEF")!=a.npos)return false;
  return true;
 }
 if(t=="challenge")return challengePreset(f);
 return false;
}
#include "mango_gamekit.inc"
int kitPage=-1,quickPage=-1;
GameKit selectedKit;
std::string selectedFile;

// Re-read a pin at activation. Never retain a copy of the user's outfit or
// turn a local file reference into an overlay request. Manager kit names are
// content IDs. Verify the very bytes read and parsed under the same handle.
bool readLocalKit(const std::string& filename,GameKit& kit,bool* collection=nullptr){
 if(!quickPackName(filename))return false;
 const auto leaf=util::toWide(filename);
 if(leaf.empty() || leaf.size()>255 || util::toUtf8(leaf)!=filename)return false;
 const auto path=folder()+leaf;
 const auto name=util::lower(filename);
 if(name.substr(name.size()-4)!=".kit")return readKit(path,kit,false,collection);
 if(name.size()!=72 || name.find_first_not_of("0123456789abcdef",4)!=68)return false;
 std::string body;
 if(!readKit(path,kit,false,nullptr,&body))return false;
 BYTE digest[32];
 if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,reinterpret_cast<PUCHAR>(body.data()),
               ULONG(body.size()),digest,sizeof(digest))<0)return false;
 static const char hex[]="0123456789abcdef";
 for(int i=0;i<32;++i)if(name[4+2*i]!=hex[digest[i]>>4] || name[5+2*i]!=hex[digest[i]&15])return false;
 return true;
}
std::string pinLabel(const std::string& file){
 int slot=quickPackSlot(file);
 return i18n::tr(!slot?"Pin to wheel":slot>8?"Move to wheel":"Unpin from wheel");
}
void changePin(std::string file){
 const int slot=quickPackSlot(file);
 pinQuickPack(file,!slot||slot>8);
}
std::string quickLabel(const std::string& file,const std::string& fallback){
 const int slot=quickPackSlot(file);
 return slot && slot<=8?util::fmt(i18n::tr("Wheel %d").c_str(),slot):fallback;
}
std::string kitActor(const GameKit& kit){
 auto who=util::lower(kit.look.get("look"));
 who.resize(std::min(who.size(),who.find('|')));
 if(who=="lucia" || who=="player_lucia" || who=="player_story000_00" || who=="0x6b13b6b43f959856")return "Lucia";
 if(who=="jason" || who=="player_jason" || who=="player_story000_01" || who=="0xfbf1dae41545b75d")return "Jason";
 return {};
}
std::string kitSummary(const GameKit& kit){
 auto line=kitActor(kit);
 for(auto file:{&kit.look,&kit.guns,&kit.car})if(!file->kv.empty()){
  if(!line.empty())line+="  /  ";
  line+=file->get("title");
 }
 return line;
}
void art(ui::Item& row,const File& f){
 if(f.get("type")=="car"){
  auto fields=util::split(f.get("build"),'|');if(fields.size()<3)return;
  auto k=strtoull(fields[2].c_str(),nullptr,16);if(!models::find(models::VEHICLES,k))return;
  std::vector<std::pair<uint32_t,uint32_t>> parts;
  if(fields.size()>6)for(auto x:util::split(fields[6],',')){
   unsigned a,b;if(sscanf(x.c_str(),"%x:%x",&a,&b)==2&&parts.size()<256)parts.push_back({a,b});
  }
  row.storeRow=true;vshop::studio(row,k,parts);
 }
 if(f.get("type")=="guns"){
  auto first=strtoul(f.get("guns").c_str(),nullptr,16);if(first)row.mangoImage=weapons::cover(first);
 }
}
bool apply(const File& f){
 if(!valid(f))return false;
 auto t=f.get("type");
 if(t=="scene")return spooner::importScene(f);
 if(t=="chaos")return loadChaos(f);
 if(t=="look")return wardrobe::importLook(f);
 if(t=="form")return mango_manager::require(mango_manager::Playground) && castmode::tryForm(f.get("model"));
 if(t=="car")return vsaved::importCar(f);
 if(t=="guns")return weapons::importSet(f);
 if(t=="challenge")return loadChallenge(f);
 if(t=="theme"){
  auto a=f.get("accent"),b=f.get("accent2");for(auto& x:{a,b})if(x.size()!=8||x.find_first_not_of("1234567890abcdefABCDEF")!=x.npos)return false;
  CreateDirectoryW((util::dataDir()+L"themes").c_str(),nullptr);
  auto name="shared_"+a+"_"+b+".ini";auto path=util::dataDir()+L"themes\\"+util::toWide(name);
  if(!util::fileExists(path)){File palette;palette.set("name",f.get("title"));palette.set("accent","#"+a);palette.set("accent2","#"+b);if(!palette.save(path,"# Mango palette\n"))return false;}
  ui::reloadThemes();int id=ui::themeByFile(name);if(id<0)return false;ui::settings.accent=id;settingsm::save();return true;
 }
 return false;
}
int votes(const File& f){
 auto value=f.get("votes");
 if(value.empty()||value.size()>8||value.find_first_not_of("0123456789")!=value.npos)return -1;
 return std::atoi(value.c_str());
}
void card(ui::Menu& m,File f,bool fromLocal=false){
 if(!valid(f))return;
 auto title=f.get("title");auto tag=f.get("type");
 if(!fromLocal && category && tag!=tags[category])return;
 if(!fromLocal && !query.empty() && util::lower(title+" "+f.get("author")+" "+tag).find(util::lower(query))==std::string::npos)return;
 m.link(title,detail,tag+"  /  "+f.get("description"),[f,fromLocal]{picked=f;pickedLocal=fromLocal;}).val([f,fromLocal]{
  return !fromLocal && sortMode && votes(f)>=0 ? std::to_string(votes(f))+" votes" : f.get("author");});
 art(m.items.back(),f);
}
// Inspect up to 200 directory entries while Local Packs is visible. Only
// reopen pack files and rebuild previews after an add, update or removal.
struct PackStamp {
 std::wstring name;
 DWORD size,low,high;
 bool operator==(const PackStamp& b)const{
  return name==b.name && size==b.size && low==b.low && high==b.high;
 }
};
std::vector<PackStamp> shown,shownQuick;
double nextLocal=0;
std::vector<PackStamp> scanLocal(){
 std::vector<PackStamp> files;
 WIN32_FIND_DATAW data{};auto dir=folder();
 const auto attr=GetFileAttributesW(dir.c_str());
 if(attr==INVALID_FILE_ATTRIBUTES || (attr&FILE_ATTRIBUTE_REPARSE_POINT))return files;
 for(auto pattern:{L"kit_*.kit",L"*.mango"}){
 HANDLE h=FindFirstFileW((dir+pattern).c_str(),&data);
 if(h!=INVALID_HANDLE_VALUE){
  int count=0;do{
   if(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)||data.nFileSizeHigh||data.nFileSizeLow>131072)continue;
   files.push_back({data.cFileName,data.nFileSizeLow,data.ftLastWriteTime.dwLowDateTime,data.ftLastWriteTime.dwHighDateTime});
  }while(++count<200&&FindNextFileW(h,&data));FindClose(h);
 }
 }
 return files;
}
void quickRows(ui::Menu& m){
 shownQuick=scanLocal();
 if(canUndoEquippedKit())m.action("Undo equipped pack","",[]{undoEquippedKit();});
 int count=0;
 for(const auto& item:shownQuick){
  const auto file=util::toUtf8(item.name);
  GameKit kit;
  if(!readLocalKit(file,kit))continue;
  const auto who=kitActor(kit);
  m.action(kit.title,kitSummary(kit),[file]{quickEquip(file);})
   .val([file,tag=who.empty()?kit.author:who]{return quickLabel(file,tag);})
   .right([file]{changePin(file);},pinLabel(file)).saveAs(file);
  m.items.back().quickOrigin=10006;
  ++count;
 }
 if(!count)m.info("No packs yet","Install a pack with at least two categories in Mango Manager.");
 if(!mango_manager::enabled(mango_manager::FavoritesWheel))
  m.info("Favorites Wheel","Turn it on in Quick Access to use your pinned packs.");
}
void local(ui::Menu& m){
 const auto dir=folder();CreateDirectoryW(dir.c_str(),nullptr);
 shown=scanLocal();
 for(const auto& item:shown){
  const auto file=util::toUtf8(item.name);
  GameKit kit;
  const bool grouped=file.size()>=4&&util::lower(file.substr(file.size()-4))==".kit";
  bool collection=false;
  if(readLocalKit(file,kit,&collection)){
   m.link(kit.title,kitPage,kitSummary(kit),[kit,file]{selectedKit=kit;selectedFile=file;})
    .val([file]{return quickLabel(file,i18n::tr("Equip pack"));}).saveAs(file);
   if(kit.hasCar())art(m.items.back(),kit.car);
   else if(kit.hasGuns())art(m.items.back(),kit.guns);
   m.items.back().quickOrigin=10006;
  }else if(!grouped&&!collection){
   File f;if(f.load(dir+item.name))card(m,f,true);
  }
 }
 if(m.items.empty())m.info("No shared builds","Place .mango files in MangoMenu / Workshop.");
}
struct Internet{HINTERNET h;~Internet(){if(h)WinHttpCloseHandle(h);}};
std::string fetch(){
 Internet sess{WinHttpOpen(L"MangoWorkshop/1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0)};
 if(!sess.h)return {};WinHttpSetTimeouts(sess.h,3000,3500,4000,5000);
 Internet host{WinHttpConnect(sess.h,L"raw.githubusercontent.com",INTERNET_DEFAULT_HTTPS_PORT,0)};
 if(!host.h)return {};
 Internet req{WinHttpOpenRequest(host.h,L"GET",L"/Lorkydey/MangoMenu/main/workshop/catalog.txt",nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE)};
 DWORD flags=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES;
 if(!req.h||!WinHttpSetOption(req.h,WINHTTP_OPTION_DISABLE_FEATURE,&flags,sizeof(flags))||
    !WinHttpSendRequest(req.h,nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponse(req.h,nullptr))return {};
 DWORD code=0,len=sizeof(code);
 if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&len,nullptr)||code!=200)return {};
 std::string body;
 for(;;){
  char buf[8192];DWORD n=0;if(!WinHttpReadData(req.h,buf,sizeof(buf),&n))return {};
  if(!n)return body;if(body.size()+n>262144)return {};body.append(buf,n);
 }
}
DWORD WINAPI worker(void* host){
 try{reply=fetch();}catch(...){reply.clear();}
 FreeLibraryAndExitThread(static_cast<HMODULE>(host),0);return 0;
}
void refreshCatalog(){
 if(job||util::now()<next)return;next=util::now()+15;
 HMODULE module=nullptr;
 if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&worker),&module)){
  job=CreateThread(nullptr,0,worker,module,0,nullptr);
  if(!job)FreeLibrary(module);
 }
 status=job?"Checking":"Unavailable";
}
bool parse(const std::string& raw){
 std::vector<File> incoming;
 if(raw.empty()||raw.size()>262144)return false;
 File f;std::set<std::string> seen;
 auto commit=[&]{
  if(f.kv.empty())return true;
  if(f.get("type")=="fusion"){f={};seen.clear();return true;}
  if(!valid(f)||incoming.size()>=80)return false;
  incoming.push_back(std::move(f));f={};seen.clear();return true;
 };
 for(auto line:util::split(raw,'\n')){
  if(line.size()>60000||line.find('\0')!=line.npos)return false;
  line=util::trim(line);if(line.empty()||line[0]=='#')continue;
  if(line=="---"){
   if(!commit())return false;
   continue;
  }
  auto eq=line.find('=');if(eq==line.npos||eq>48||f.kv.size()>=4096)return false;
  auto key=line.substr(0,eq);
  if(key.empty()||key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ._0123456789")!=key.npos||!seen.insert(util::lower(key)).second)return false;
  f.kv.emplace_back(key,line.substr(eq+1));
 }
 if(!commit()||incoming.empty())return false;
 catalog=std::move(incoming);return true;
}
#include "mango_community.inc"
}
int quickEquipMenu(){return quickPage;}
bool canUndoEquippedKit(){return rollbackReady();}
bool undoEquippedKit(){return rollbackKit();}
std::string quickPackTitle(const std::string& filename){
 GameKit kit;
 return readLocalKit(filename,kit)?kit.title:std::string();
}
bool quickEquip(const std::string& filename){
 if(task.part!=Part::Done || jobs::busy() || jobs::queued() || mango_manager::overlayOpen() ||
    wardrobe::packState()==1 || weapons::packState()==1 || vsaved::packState()==1){
  util::notify("Wait for the current action to finish");return false;
 }
 GameKit kit;
 if(!readLocalKit(filename,kit)){
  util::notify("Pack missing or changed. Reinstall it in Mango Manager.");return false;
 }
 startKit(kit);
 return task.part!=Part::Done;
}
void playOverlayKit(DWORD processId){
 GameKit kit;
 if(!processId||!readKit(folder()+L"play_"+std::to_wstring(processId)+L".request",kit,true))
  return util::notify("Reopen the pack in Mango Manager");
 startKit(kit);
}
void workshopTick(double now){
 tickKit(now);
 const auto page=ui::currentMenu();
 if(ui::isOpen() && page>=0 && (page==localPage||page==quickPage) && now>=nextLocal){
  nextLocal=now+0.75;
  if(scanLocal()!=(page==localPage?shown:shownQuick))ui::replaceModuleRows(page,{});
 }
 if(!job||WaitForSingleObject(job,0)!=WAIT_OBJECT_0)return;
 CloseHandle(job);job=nullptr;
 if(parse(reply)){
  status=util::fmt("%zu packs",catalog.size());
  util::writeFileSoon(util::dataDir()+L"community_cache.txt",reply);
 }else status=catalog.empty()?"Unavailable":"Using cache";
 reply.clear();
 if(ui::isOpen()&&ui::currentMenu()==shop)ui::refresh();
}
void pack(File f,std::string type,std::string name){
 if(!safeName(name))return util::notify("Rename this build first");
 f.set("format","MANGO1");f.set("title",name);f.set("type",type);
 if(f.get("author").empty())f.set("author",creator);
 auto dest=nextFile();
 if(dest.empty()||!valid(f)||!f.save(dest,"# Mango preset\n"))return util::notify("Could not save pack");
 util::notify("Workshop / %s",util::toUtf8(dest.substr(folder().size())).c_str());
}
int workshop(){
 shop=ui::create("Mango Community","mx_workshop");detail=ui::create("Build Details");
 localPage=ui::create("Local Packs");
 kitPage=ui::create("Equip pack");
 quickPage=ui::create("Quick Equip","mx_quick_equip");
 ui::get(quickPage).rebuild=quickRows;
 int exports=ui::create("Share Preset");
 int submitPage=ui::create("Submit Creation");
 ui::get(submitPage).rebuild=submit;
 File prefs;prefs.load(util::dataDir()+L"community.ini");
 if(safeName(prefs.get("author")))creator=prefs.get("author");
 int cars=ui::create("Share Car"),guns=ui::create("Share Guns"),looks=ui::create("Share Look"),scenes=ui::create("Share Scene");
 for(int j=shop;j<=scenes;j++)ui::get(j).remember=false;
 for(int i=0;i<shop;++i)if(ui::get(i).image=="mx_challenges")challengePage=i;
 ui::get(cars).rebuild=vsaved::exportRows;ui::get(guns).rebuild=weapons::exportRows;
 ui::get(looks).rebuild=wardrobe::exportRows;ui::get(scenes).rebuild=spooner::exportRows;
 ui::get(exports).action("Creator Name","Public name for new exports.",[]{
  ui::textInput("Creator name",creator,[](const std::string& name){
   if(!safeName(name))return util::notify("Invalid name");
   creator=name;File f;f.set("author",name);f.saveSoon(util::dataDir()+L"community.ini","# Mango creator\n");
  });
 }).val([]{return creator;})
  .link("Cars",cars,"Garage favorites.").link("Guns",guns,"Saved loadouts and attachments.")
  .link("Outfits",looks,"Saved outfit slots.")
  .action("Current Transformation","Save your current supported NPC or animal model.",[]{
   const auto model=castmode::currentForm();
   if(model.empty())return util::notify("Take a supported NPC form first");
   File f;f.set("model",model);pack(f,"form",model);
  }).link("Scenes",scenes,"Placed builds.")
  .action("Current Palette","Export both accent colors.",[]{
   File f;f.set("accent",util::fmt("%08X",ui::accent()));f.set("accent2",util::fmt("%08X",ui::accent2()));pack(f,"theme","My palette");
  });
 exportChaos(ui::get(exports));
 ui::get(exports).link("Custom Challenge",challengeEditor(),"Choose a timer and extra hazards.");
 for(int i=0;i<4;i++){
  auto title=ui::get(challengePage).items[i].key;
  ui::get(exports).action(title,"Export challenge.",[title]{File f;f.set("event",title);pack(f,"challenge",title);});
 }
 ui::get(localPage).rebuild=local;
 ui::get(kitPage).rebuild=[](ui::Menu& m){
  const auto file=selectedFile;
  m.action("Equip pack",selectedKit.title,[file]{quickEquip(file);});
  m.items.back().quickOrigin=10006;
  m.items.back().key=file;
  m.action(pinLabel(file),selectedKit.title,[file]{changePin(file);})
   .val([file]{return quickLabel(file,{});}).saveAs("Pin to wheel");
  for(auto item:{&selectedKit.look,&selectedKit.guns,&selectedKit.car}){
   if(item->kv.empty())continue;
   m.info(item->get("title"),item->get("description"));art(m.items.back(),*item);
  }
 };
 ui::get(detail).rebuild=[submitPage](ui::Menu& m){
  auto f=picked;if(!valid(f))return;
  m.info(f.get("title"),f.get("description"),[f]{return f.get("type");});art(m.items.back(),f);
  m.info("Creator","",[f]{return f.get("author");});
  preview(m,f);
  if(!pickedLocal && votes(f)>=0)m.info("Votes","GitHub reactions at the last catalog update.",[f]{return std::to_string(votes(f));});
  auto count=f.get("downloads");
  if(!count.empty()&&count.size()<=10&&count.find_first_not_of("0123456789")==count.npos)
   m.info("Downloads","Count supplied by the catalog.",[count]{return count;});
  const bool play=f.get("type")=="challenge"||f.get("type")=="chaos";
  const bool form=f.get("type")=="form";
  if(form&&!castmode::validForm(f.get("model")))m.info("Unavailable","This model is unavailable on your build.");
  else m.action(form?"Try Form":play?"Play":"Import",form?"Use NPC Possession > Return to Player to restore.":play?"Start now. Use Stop All to finish.":"Check the build and import to a local slot.",[f]{
   if(f.get("type")=="challenge"){loadChallenge(f);return;}
   if(!apply(f))return util::notify("Incompatible build, unavailable item or no free slot");
   if(f.get("type")=="chaos"||f.get("type")=="form")ui::close();
   else if(f.get("type")!="challenge")util::notify("Imported %s",f.get("title").c_str());
  });
  if(pickedLocal)m.link("Submit Creation",submitPage,"Review the data and open a GitHub draft.");
  else m.action("Save Offline","Save a copy in MangoMenu / Workshop.",[f]{pack(f,f.get("type"),f.get("title"));});
 };
 ui::get(shop).rebuild=[=](ui::Menu& m){
  loadCache();
  m.link("Local Packs",localPage,"Open a .mango preset.").link("Share Preset",exports,"Create a file, nothing uploaded.")
   .action("Refresh GitHub","Request the public catalog from GitHub.",refreshCatalog).val([]{return status;});
  m.list("Category",&category,std::vector<std::string>(std::begin(types),std::end(types)),"Filter creations.",[]{ui::refresh();}).noSave()
   .list("Order",&sortMode,{"Featured","Popular"},"Popular sorts by GitHub votes. Unranked builds come last.",[]{ui::refresh();}).noSave()
   .action("Search","Find a title, type or author. Right clears.",[]{
    ui::textInput("Search creations",query,[](auto q){query=q;ui::refresh();});
   }).val([]{return query;}).right([]{query.clear();ui::refresh();},"Clear");
  const auto head=m.items.size();
  std::vector<const File*> order;
  for(auto& f:catalog)order.push_back(&f);
  if(sortMode)std::stable_sort(order.begin(),order.end(),[](auto a,auto b){return votes(*a)>votes(*b);});
  for(auto f:order)card(m,*f);
  File f;f.set("format","MANGO1");f.set("author","Lorkydey");f.set("type","theme");f.set("title","Miami Sunset");
  f.set("description","Warm orange and magenta.");f.set("accent","FF9933FF");f.set("accent2","E72B86FF");card(m,f);
  f.kv.resize(2);f.set("type","guns");f.set("title","Street Kit");f.set("description","Carbine, sidearm and knife.");f.set("guns","298D4E30,5875B5DC,4969611C");card(m,f);
  f.kv.resize(2);f.set("type","challenge");f.set("title","Hot Feet");f.set("description","Survive 60 seconds.");f.set("event","Hot Feet");card(m,f);
  f.kv.resize(2);f.set("type","chaos");f.set("title","Rush Hour");f.set("description","Angry drivers and car swaps.");f.set("switches","10010");f.set("interval","15");card(m,f);
  if(head==m.items.size())m.info("No matches","Try All categories or clear Search.");
 };
 return shop;
}
}
