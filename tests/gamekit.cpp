// Standalone pack handoff regression. Pass a Manager-exported Robbery.mango
// as the optional first argument to also exercise the desktop writer's bytes.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "mango_share.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <set>

namespace sim {
struct Service {
    bool ready=true, accepts=true;
    int status=1;
};
struct State {
    Service look, guns, car;
    std::string calls, notice;
    bool busy=false, queued=false, driving=false, closed=false;
    uint32_t actor=1;
    double now=0;
} s;
std::wstring dir;
bool apply(const mx::File& f, const char* type, const Service& service) {
    assert(s.closed && f.get("type")==type);
    s.calls+=type[0];
    return service.accepts;
}
}
namespace util {
double now(){return sim::s.now;}
std::string lower(std::string s){
    for(auto& c:s)if(c>='A' && c<='Z')c=char(c+32);
    return s;
}
std::string trim(const std::string& s){
    const auto a=s.find_first_not_of(" \t\r\n");
    return a==s.npos ? "" : s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);
}
std::vector<std::string> split(const std::string& s,char sep){
    std::vector<std::string> v;
    size_t i=0;
    for(;;){
        const auto j=s.find(sep,i);
        v.push_back(s.substr(i,j-i));
        if(j==s.npos)return v;
        i=j+1;
    }
}
std::string Ini::get(const std::string& key,const std::string& def)const{
    for(auto& pair:kv)if(pair.first==key)return pair.second;
    return def;
}
void notify(const char* fmt,...){
    char msg[512];
    va_list ap;va_start(ap,fmt);vsnprintf(msg,sizeof(msg),fmt,ap);va_end(ap);
    sim::s.notice=msg;
}
}
namespace i18n { std::string tr(std::string_view t){return std::string(t);} }
namespace jobs { bool busy(){return sim::s.busy;} size_t queued(){return sim::s.queued;} }
namespace game {
uint32_t originalCharacter(){return sim::s.actor;}
Vehicle vehicle(){return Vehicle{sim::s.driving?1ull:0ull,0};}
}
namespace ui { void close(){sim::s.closed=true;} }
namespace wardrobe {
bool beginPackUndo(){return true;}
bool undoPack(){sim::s.calls+="L";return sim::s.look.accepts;}
bool packReady(const mx::File&){return sim::s.look.ready;}
bool applyPack(const mx::File& f){return sim::apply(f,"look",sim::s.look);}
int packState(){return sim::s.look.status;}
}
namespace weapons {
bool beginPackUndo(){return true;}
bool undoPack(){sim::s.calls+="G";return sim::s.guns.accepts;}
bool packReady(const mx::File&){return sim::s.guns.ready;}
bool applyPack(const mx::File& f){return sim::apply(f,"guns",sim::s.guns);}
int packState(){return sim::s.guns.status;}
}
namespace vsaved {

bool undoPack(){sim::s.calls+="C";return sim::s.car.accepts;}
bool packReady(const mx::File&){return sim::s.car.ready;}
bool applyPack(const mx::File& f){return sim::apply(f,"car",sim::s.car);}
int packState(){return sim::s.car.status;}
}
namespace mx {
namespace {
std::wstring folder(){return sim::dir;}
// Simulate validation of each MANGO1 payload. A failed child validator must
// reject the entire collection before the first worker can start.
bool valid(const File& f){
    const auto t=f.get("type");
    return f.get("format")=="MANGO1" && safeName(f.get("title")) && safeName(f.get("author")) &&
           !f.get(t=="car"?"build":t).empty();
}
#include "mango_gamekit.inc"
}
}

namespace {
using namespace mx;
using sim::s;
const std::string header="# Mango Manager collection\r\nformat=MANGO2\r\ntitle=Robbery\r\nauthor=Local\r\ncount=";
const std::string child="\r\n---\r\nformat=MANGO1\r\ntitle=Item\r\nauthor=Local\r\ntype=";
const std::string look=child+"look\r\nlook=0x6B13B6B43F959856|000000002165E156:00000000";
const std::string guns=child+"guns\r\nguns=9B877501,5875B5DC\r\nmod.5875B5DC=A789560F";
const std::string car=child+"car\r\nbuild=Robbery - Ride|tempesta|C5DFEB180225A12A";
const std::string bytes=header+"3"+car+guns+look;

GameKit parse(const std::string& text){
    GameKit kit;
    assert(parseKit(text,kit));
    return kit;
}
void quickPackNames(){
    assert(mx::quickPackName("kit_"+std::string(64,'a')+".kit"));
    assert(mx::quickPackName("Robbery (Lucia).mango"));
    assert(mx::quickPackName("Tenue Été.MANGO"));
    for(const std::string& bad:std::vector<std::string>{
        "",".mango","./Race.mango","..\\Race.mango","C:\\Race.mango","Play.mango:stream",
        "kit_.kit","bad.kit","play_10.request","*.mango","bad\nname.mango","NUL.mango",
        " con.mango","Lpt1.abc.mango","bad"+std::string(1,'\0')+".mango",std::string(1024,'x')+".mango"
    })assert(!mx::quickPackName(bad));
}
void parsing(){
    auto kit=parse(bytes);
    assert(kit.title=="Robbery" && kit.hasLook() && kit.hasGuns() && kit.hasCar());
    assert(kit.guns.get("mod.5875B5DC")=="A789560F");
    for(const std::string& bad:std::vector<std::string>{
        "",header+"1"+guns,header+"3"+look+car,header+"2"+car+guns+look,header+"2"+guns+guns,
        header+"2"+look+child+"scene\r\nscene=other",header+"2"+guns+child+"car",
        header+"2"+car+look+"\nTYPE=look",header+"2\nextra=1"+car+guns,
        bytes+"\n---",bytes+char(0),bytes+"\nkey="+std::string(60002,'a'),std::string(131073,'x')
    }){
        assert(!parseKit(bad,kit));
        assert(kit.title=="Robbery" && kit.hasLook() && kit.hasGuns() && kit.hasCar());
    }
}
void tick(double seconds=.05){s.now+=seconds;tickKit(s.now);}
void reset(){assert(task.part==Part::Done);s={};previousKit={};}
void sequence(const GameKit& kit,const std::string& expected){
    reset();
    startKit(kit);
    assert(s.closed && s.calls.empty() && s.notice=="Equipping "+kit.title);
    s.busy=true;tick();assert(s.calls.empty());s.busy=false;
    for(size_t i=0;i<expected.size();++i){
        tick();
        assert(s.calls==expected.substr(0,i+1));
        tick();tick();
        assert(s.calls.size()==i+1 && task.started);
        auto& current=expected[i]=='l'?s.look:expected[i]=='g'?s.guns:s.car;
        current.status=2;
        tick();
        assert(s.calls.size()==i+1);
    }
    tick();tick();
    assert(s.calls==expected && task.part==Part::Done && s.notice=="Equipped "+kit.title);
}
void undoChecks(){
    sequence(parse(bytes),"lgc");
    assert(rollbackReady());
    ++s.actor;assert(!rollbackReady() && !rollbackKit());--s.actor;
    s.driving=true;assert(!rollbackKit());s.driving=false;
    s.busy=true;assert(!rollbackKit());s.busy=false;
    assert(rollbackKit() && !rollbackReady());
    for(int i=0;i<10;++i)tick();
    assert(!rollbackReady() && s.calls=="lgcLGC" && s.notice=="Previous setup restored");
    sequence(parse(header+"2"+look+car),"lc");
    s.car.accepts=false;
    assert(rollbackKit());
    for(int i=0;i<10;++i)tick();
    assert(rollbackReady() && s.calls=="lcLC");
    s.car.accepts=true;
    assert(rollbackKit());
    for(int i=0;i<10;++i)tick();
    assert(!rollbackReady() && s.calls=="lcLCC");
}
void failures(){
    const auto kit=parse(bytes);
    for(int gate=0;gate<6;++gate){
        reset();
        s.busy=gate==0;s.queued=gate==1;s.driving=gate==2;
        s.look.ready=gate!=3;s.guns.ready=gate!=4;s.car.ready=gate!=5;
        startKit(kit);tick();
        assert(!s.closed && s.calls.empty() && task.part==Part::Done);
    }
    reset();startKit(kit);startKit(kit);tick();
    assert(s.calls=="l");
    s.look.status=-1;tick();tick();
    assert(s.calls=="l" && s.notice=="Outfit not confirmed");
    reset();startKit(kit);tick();s.look.status=2;tick();
    s.guns.accepts=false;tick();tick();
    assert(s.calls=="lg" && s.notice=="Loadout not confirmed");
    reset();startKit(kit);tick();s.look.status=2;tick();tick();
    s.guns.status=2;tick();tick();s.car.status=0;tick();
    assert(s.calls=="lgc" && s.notice=="Vehicle not confirmed");
    reset();startKit(kit);tick();++s.actor;tick();
    assert(s.calls=="l" && s.notice=="Outfit not confirmed");
    reset();startKit(kit);s.queued=true;tick(16);
    assert(s.calls.empty() && s.notice=="Outfit not confirmed");
    reset();startKit(kit);tick();tick(99.9);
    assert(task.started && s.calls=="l");
    tick(.11);
    assert(s.calls=="l" && s.notice=="Outfit not confirmed");
    sequence(kit,"lgc"); // failed requests must release the scheduler
}
void handoff(const std::string& data){
    wchar_t tmp[MAX_PATH+1];
    const auto n=GetTempPathW(MAX_PATH+1,tmp);
    assert(n && n<=MAX_PATH);
    sim::dir=std::wstring(tmp)+L"MangoKitTest-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    assert(CreateDirectoryW(sim::dir.c_str(),nullptr));
    const auto file=sim::dir+L"\\play_1.request";
    HANDLE h=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(h!=INVALID_HANDLE_VALUE);
    DWORD written=0;
    assert(WriteFile(h,data.data(),DWORD(data.size()),&written,nullptr) && written==data.size());
    assert(CloseHandle(h));
    GameKit kit;
    bool collection=false;
    assert(readKit(file,kit,false,&collection) && collection);
    const auto alias=sim::dir+L"\\alias";
    if(CreateHardLinkW(alias.c_str(),file.c_str(),nullptr)){
        assert(!readKit(file,kit,true));
        assert(DeleteFileW(alias.c_str()));
    }
    assert(readKit(file,kit,true) && kit.hasLook() && kit.hasGuns() && kit.hasCar());
    assert(GetFileAttributesW(file.c_str())==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND);
    assert(!readKit(file,kit,true));
    assert(RemoveDirectoryW(sim::dir.c_str()));
}
}

int main(int argc,char** argv){
    quickPackNames();
    undoChecks();
    parsing();
    sequence(parse(bytes),"lgc");
    sequence(parse(header+"2"+car+guns),"gc");
    sequence(parse(header+"2"+look+car),"lc");
    sequence(parse(header+"2"+guns+look),"lg");
    failures();
    handoff(bytes);
    if(argc>1){
        std::ifstream in(argv[1],std::ios::binary);
        assert(in);
        const std::string exported((std::istreambuf_iterator<char>(in)),{});
        sequence(parse(exported),"lgc");
        handoff(exported); // only a copy in our private temporary directory
        std::puts("Mango Manager export passed");
    }
    std::puts("GameKit parser, sequencing, failure and single-use handoff checks passed");
}
