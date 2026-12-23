// Optional catalog. Opening the menu only reads a bounded local cache.
void loadCache(){
 static bool tried=false;
 if(tried)return;
 tried=true;
 const auto path=util::dataDir()+L"community_cache.txt";
 WIN32_FILE_ATTRIBUTE_DATA meta{};
 if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&meta)||meta.nFileSizeHigh||
    meta.nFileSizeLow>262144||(meta.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return;
 std::string raw;
 for(auto& line:util::readLines(path)){raw+=line;raw+='\n';}
 if(parse(raw))status="Cached";
}
void preview(ui::Menu& m,const File& f){
 const auto tag=f.get("type");
 auto info=[&](std::string title,std::string value,std::string desc=""){
    m.info(title,desc,[value]{return value;});
 };
 if(tag=="guns"){
    int i=0;
    for(auto raw:util::split(f.get("guns"),',')){
        if(++i>6)break;
        const auto key=uint32_t(strtoul(raw.c_str(),nullptr,16));
        const auto mods=f.get(util::fmt("mod.%08X",key));
        info("Weapon "+std::to_string(i),mods.empty()||mods=="-"?"Stock":std::to_string(util::split(mods,',').size())+" parts");
        if(key)m.items.back().mangoImage=weapons::cover(key);
    }
 }else if(tag=="look")info("Outfit",f.get("look").substr(0,f.get("look").find('|')).substr(0,20),"Requires a matching character.");
 else if(tag=="form")info("Character",f.get("model"),"Applies the base character model.");
 else if(tag=="scene")info("Objects",f.get("count"),"Imports to a free scene slot.");
 else if(tag=="challenge"){
    info("Challenge",f.get("event"),"Survive for the selected duration in free roam.");
    info("Duration",f.get("duration","60")+" s");
    const auto flags=f.get("modifiers","00");
    if(flags[0]=='1')info("Angry Drivers","On");
    if(flags[1]=='1')info("Reverse Gravity","On");
 }
 else if(tag=="theme"){info("Accent","#"+f.get("accent"));info("Highlight","#"+f.get("accent2"));}
 else if(tag=="chaos"){
    info("Round",f.get("interval")+" s");
    const char* names[]={"Angry Drivers","Reverse Gravity","Floor Is Lava","Random Car","Budget Cut"};
    const auto flags=f.get("switches");
    for(int i=0;i<5;++i)if(flags[i]=='1')info(names[i],"On");
 }
}
// A deliberate user action copies data only. The site and draft title are fixed,
// the user decides whether to paste and submit after reviewing the data.
bool copyPack(const File& f){
 if(!valid(f))return false;
 std::string out="\x60\x60\x60ini\n";
 for(const auto& item:f.kv){
    if(item.first=="issue"||item.first=="votes"||item.first=="downloads")continue;
    if(item.second.find('\x60')!=std::string::npos)return false;
    out+=item.first+"="+item.second+"\n";
    if(out.size()>59000)return false;
 }
 out+="\x60\x60\x60\n";
 const auto value=util::toWide(out);
 auto size=(value.size()+1)*sizeof(wchar_t);
 auto mem=GlobalAlloc(GMEM_MOVEABLE,size);if(!mem)return false;
 auto dst=GlobalLock(mem);
 if(!dst){GlobalFree(mem);return false;}
 memcpy(dst,value.c_str(),size);GlobalUnlock(mem);
 HWND owner=CreateWindowExW(0,L"STATIC",L"Mango share",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
 bool ok=false;
 if(owner && OpenClipboard(owner)){
    ok=EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,mem)!=nullptr;
    CloseClipboard();
 }
 if(owner)DestroyWindow(owner);
 if(!ok)GlobalFree(mem);
 return ok;
}
void submit(ui::Menu& m){
 if(!valid(picked))return;
 m.info(picked.get("title"),"Only submit your own work.",[]{return picked.get("author");});
 m.action("Copy Pack","Copy this preset as text. Your clipboard will be replaced.",[]{
    util::notify(copyPack(picked)?"Copied. Review before submitting.":"Copy failed or pack too large");
 });
 m.action("Open GitHub Draft","Paste the pack, add a title and review before posting.",[]{
    if(!releases::openCommunity())util::notify("Open Lorkydey/MangoMenu on GitHub");
 });
 m.info("Community Review","Approved creations appear after a catalog update.");
}
