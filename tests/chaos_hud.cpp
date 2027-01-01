// Standalone HUD layout checks. No window, game handle or GPU required.
#include "../src/mango_chaos_hud.h"
#include <cassert>

namespace {
int calls=0, translations=0;
float aspect=16.f/9.f;
bool clean=false, menu=false;
std::string lang="en-US";
std::vector<std::string> seen;
void viewport(float x,float y,float w,float h) {
    ++calls;
    assert(x>=0 && y>=0 && w>0 && h>0 && x+w<=1.001f && y+h<.1f);
}
void reset(){seen.clear();calls=0;}
bool has(const char* item){return std::find(seen.begin(),seen.end(),item)!=seen.end();}
}

namespace ui {
bool hidden(){return clean;}
bool isOpen(){return menu;}
uint32_t accent(){return 0xFF8A3DFF;}
uint32_t accent2(){return 0xFF3E7EFF;}
float PX(float p){return p/(1080*aspect);}
float PY(float p){return p/1080;}
float winAspect(){return aspect;}
float textWidth(const std::string& s,float sz){return float(s.size())*.65f*sz/aspect;}
std::string fitText(const std::string& src,float room,float size){
    assert(room>0 && size>0);
    return src.substr(0,size_t(room*aspect/(size*.65f)));
}
void rect(float x,float y,float w,float h,uint32_t color){
    assert(color&255);
    viewport(x,y,w,h);
}
void text(const std::string& s,float x,float y,float sz,uint32_t color,int align){
    assert((color&255) && !s.empty());
    const float w=textWidth(s,sz);
    viewport(x-align*.5f*w,y-sz*.5f,w,sz);
    seen.push_back(s);
}
}
namespace i18n {
std::string language(){return lang;}
std::string tr(std::string_view s){
    ++translations;
    if(lang=="fr-FR" && s=="Lightning")return "Eclairs";
    return std::string(s);
}
}
namespace util {
std::string fmt(const char* f,...){
    char b[64];
    std::va_list args;
    va_start(args,f);
    std::vsnprintf(b,sizeof b,f,args);
    va_end(args);
    return b;
}
}
int main(){
    const char* picks[]={"A long event requiring truncation","Storm","Zoom"};
    int votes[]={1000000,2,2};
    auto frame=[&](float t,bool voting=true,int id=8){
        reset();
        chaoshud::draw(id,"Lightning","Quake","Reverse",t,30,voting?picks:nullptr,voting?votes:nullptr);
    };
    clean=true;frame(0);assert(!calls);
    clean=false;menu=true;frame(0);assert(!calls);
    menu=false;frame(0);assert(has("Quake") && has("0:30") && !has("Lightning"));
    frame(.19f);assert(has("Reverse") && !has("Lightning"));
    frame(.56f);assert(has("Lightning") && has("1000000") && has("#08"));
    const int initial=translations;
    frame(29.95f);assert(has("0:01") && translations==initial);
    lang="fr-FR";
    frame(18,false);assert(has("Eclairs") && !has("1000000") && has("0:12"));
    frame(100);assert(has("0:00"));
    for(float a:{.5f,.85f,1.33f,16.f/9.f,2.4f,3.55f}) {
        aspect=a;
        for(int i=0;i<80;i++){
            frame(i*.01f,true,999999);
            assert(calls>0 && calls<50);
        }
    }
    reset();
    chaoshud::draw(0,"test","","",1,0,nullptr,nullptr);
    assert(!calls);
    std::puts("PASS Chaos Roulette HUD, reel, votes, live translation, countdown, aspect ratios and clean mode");
}
