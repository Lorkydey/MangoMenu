// Optional, read-only catalog. Same data-only format for every entry, never executable downloads.
#include "mango_share.h"
#include <algorithm>
#include <winhttp.h>
#pragma comment(lib,"winhttp.lib")
namespace mx {
namespace {
int shop=-1,detail=-1,challengePage=-1;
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
 return f.get("format")=="MANGO1"&&safeName(f.get("title"))&&safeName(f.get("author"))&&f.get("description").size()<=168&&
  (t=="car"||t=="guns"||t=="look"||t=="scene"||t=="theme"||t=="challenge");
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
 if(t=="look")return wardrobe::importLook(f);
 if(t=="car")return vsaved::importCar(f);
 if(t=="guns")return weapons::importSet(f);
 if(t=="challenge"){
  auto& m=ui::get(challengePage);for(int i=0;i<4;i++)if(m.items[i].key==f.get("event"))return ui::runRow(challengePage,i);
 }
 if(t=="theme"){
  auto a=f.get("accent"),b=f.get("accent2");for(auto& x:{a,b})if(x.size()!=8||x.find_first_not_of("1234567890abcdefABCDEF")!=x.npos)return false;
  CreateDirectoryW((util::dataDir()+L"themes").c_str(),nullptr);
  auto name="shared_"+a+"_"+b+".ini";auto path=util::dataDir()+L"themes\\"+util::toWide(name);
  if(!util::fileExists(path)){File palette;palette.set("name",f.get("title"));palette.set("accent","#"+a);palette.set("accent2","#"+b);if(!palette.save(path,"# Mango palette\n"))return false;}
  ui::reloadThemes();int id=ui::themeByFile(name);if(id<0)return false;ui::settings.accent=id;settingsm::save();return true;
 }
 return false;
}
void card(ui::Menu& m,File f){
 if(!valid(f))return;
 auto title=f.get("title");auto tag=f.get("type");
 m.link(title,detail,tag+"  /  "+f.get("description"),[f]{picked=f;}).val([f]{return f.get("author");});
 art(m.items.back(),f);
}
void local(ui::Menu& m){
 WIN32_FIND_DATAW data{};auto dir=folder();CreateDirectoryW(dir.c_str(),nullptr);
 HANDLE h=FindFirstFileW((dir+L"*.mango").c_str(),&data);
 if(h!=INVALID_HANDLE_VALUE){
  int count=0;do{
   if(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)||data.nFileSizeHigh||data.nFileSizeLow>131072)continue;
   File f;if(f.load(dir+data.cFileName))card(m,f);
  }while(++count<200&&FindNextFileW(h,&data));FindClose(h);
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
void parse(const std::string& raw){
 catalog.clear();File f;
 for(auto line:util::split(raw,'\n')){
  if(line.size()>60000||line.find('\0')!=line.npos){catalog.clear();return;}
  line=util::trim(line);if(line.empty()||line[0]=='#')continue;
  if(line=="---"){
   if(valid(f)&&catalog.size()<80)catalog.push_back(f);
   f.kv.clear();continue;
  }
  auto eq=line.find('=');if(eq==line.npos||eq>48||f.kv.size()>4096){catalog.clear();return;}
  auto key=line.substr(0,eq);
  if(key.empty()||key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ._0123456789")!=key.npos){catalog.clear();return;}
  f.kv.emplace_back(key,line.substr(eq+1));
 }
 if(valid(f)&&catalog.size()<80)catalog.push_back(f);
}
}
void workshopTick(double){
 if(!job||WaitForSingleObject(job,0)!=WAIT_OBJECT_0)return;
 CloseHandle(job);job=nullptr;
 parse(reply);reply.clear();status=catalog.empty()?"Unavailable":util::fmt("%zu packs",catalog.size());
 if(ui::isOpen()&&ui::currentMenu()==shop)ui::refresh();
}
void pack(File f,std::string type,std::string name){
 if(!safeName(name))return util::notify("Rename this build first");
 f.set("format","MANGO1");f.set("title",name);f.set("type",type);
 if(f.get("author").empty())f.set("author","Local");
 auto dest=nextFile();
 if(dest.empty()||!valid(f)||!f.save(dest,"# Mango preset\n"))return util::notify("Could not save pack");
 util::notify("Workshop / %s",util::toUtf8(dest.substr(folder().size())).c_str());
}
int workshop(){
 shop=ui::create("Mango Workshop","mx_workshop");detail=ui::create("Build Details");
 int localPage=ui::create("Local Packs"),exports=ui::create("Share Preset");
 int cars=ui::create("Share Car"),guns=ui::create("Share Guns"),looks=ui::create("Share Look"),scenes=ui::create("Share Scene");
 for(int j=shop;j<=scenes;j++)ui::get(j).remember=false;
 for(int i=0;i<shop;++i)if(ui::get(i).image=="mx_challenges")challengePage=i;
 ui::get(cars).rebuild=vsaved::exportRows;ui::get(guns).rebuild=weapons::exportRows;
 ui::get(looks).rebuild=wardrobe::exportRows;ui::get(scenes).rebuild=spooner::exportRows;
 ui::get(exports).link("Cars",cars,"Garage favorites.").link("Guns",guns,"Saved loadouts and attachments.")
  .link("Outfits",looks,"Saved outfit slots.").link("Scenes",scenes,"Placed builds.")
  .action("Current Palette","Export both accent colors.",[]{
   File f;f.set("accent",util::fmt("%08X",ui::accent()));f.set("accent2",util::fmt("%08X",ui::accent2()));pack(f,"theme","My palette");
  });
 for(int i=0;i<4;i++){
  auto title=ui::get(challengePage).items[i].key;
  ui::get(exports).action(title,"Export challenge.",[title]{File f;f.set("event",title);pack(f,"challenge",title);});
 }
 ui::get(localPage).rebuild=local;
 ui::get(detail).rebuild=[](ui::Menu& m){
  auto f=picked;if(!valid(f))return;
  m.info(f.get("title"),f.get("description"),[f]{return f.get("type");});art(m.items.back(),f);
  m.info("Creator","",[f]{return f.get("author");});
  auto count=f.get("downloads");
  if(!count.empty()&&count.size()<=10&&count.find_first_not_of("0123456789")==count.npos)
   m.info("Downloads","Count supplied by the catalog.",[count]{return count;});
  m.action(f.get("type")=="challenge"?"Play":"Import","Validate and apply to local slots.",[f]{
   if(!apply(f))return util::notify("Incompatible build, unavailable item or no free slot");
   if(f.get("type")!="challenge")util::notify("Imported %s",f.get("title").c_str());
  });
  m.action("Save Offline","Save a copy in MangoMenu / Workshop.",[f]{pack(f,f.get("type"),f.get("title"));});
 };
 ui::get(shop).rebuild=[=](ui::Menu& m){
  m.link("Local Packs",localPage,"Open a .mango preset.").link("Share Preset",exports,"Create a file, nothing uploaded.")
   .action("Refresh GitHub","Request the public catalog from GitHub.",refreshCatalog).val([]{return status;});
  for(auto& f:catalog)card(m,f);
  File f;f.set("format","MANGO1");f.set("author","Lorkydey");f.set("type","theme");f.set("title","Miami Sunset");
  f.set("description","Warm orange and magenta.");f.set("accent","FF9933FF");f.set("accent2","E72B86FF");card(m,f);
  f.kv.resize(2);f.set("type","guns");f.set("title","Street Kit");f.set("description","Carbine, sidearm and knife.");f.set("guns","298D4E30,5875B5DC,4969611C");card(m,f);
  f.kv.resize(2);f.set("type","challenge");f.set("title","Hot Feet");f.set("description","Survive 60 seconds.");f.set("event","Hot Feet");card(m,f);
 };
 return shop;
}
}
