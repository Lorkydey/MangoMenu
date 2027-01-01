// Standalone profile matching and voice scheduler regressions.
#define NOMINMAX
#include "mango_next_profiles.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <cstdio>

int main(){
    using namespace nextbots;
    namespace fs=std::filesystem;
    const auto dir=fs::temp_directory_path() / (L"nextbot-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    assert(fs::create_directory(dir));
    auto add=[&](const std::wstring& name){std::ofstream f(dir/name); f<<"fixture";assert(f.good());};
    add(L"Cri.flac");add(L"cRi.JPG");add(L"Cri.png");add(L"Zed.png");add(L"Zed.m3u8");add(L"test.url");
    assert(fs::create_directory(dir/L"Frère"));
    add(L"Frère/visage.JpEg");add(L"Frère/ME VOILÀ.mp3");
    assert(fs::create_directory(dir/L"测试"));
    add(L"测试/笑.png");add(L"测试/笑.m4a");add(L"测试/不.png");add(L"测试/不.wav");
    std::vector<Profile> bots;
    profiles::scan(dir.wstring(),bots);
    assert(bots.size()==5 && bots[0].name==L"Cri" && bots[1].clip.empty());
    assert(fs::path(bots[0].image).extension()==L".png" && fs::path(bots[0].clip).filename()==L"Cri.flac");
    assert(bots[2].name==L"Frère" && fs::path(bots[2].clip).filename()==L"ME VOILÀ.mp3");
    for(int i=3;i<5;++i)assert(fs::path(bots[i].image).stem()==fs::path(bots[i].clip).stem());
    add(L"Zed.wav");
    bots.clear(); profiles::scan(dir.wstring(),bots);
    assert(bots.size()==5 && fs::path(bots[1].clip).filename()==L"Zed.wav");
    for(int i=0;i<80;++i)add(L"bot"+std::to_wstring(i)+L".png");
    bots.clear(); profiles::scan(dir.wstring(),bots); assert(bots.size()==64);
    for(const auto& item:fs::directory_iterator(dir)){
        if(item.is_directory())for(const auto& file:fs::directory_iterator(item))fs::remove(file.path());
        fs::remove(item.path());
    }
    fs::remove(dir);

    Voice v;
    int last=0;
    for(unsigned group=0;group<200;++group){
        unsigned mask=0;
        for(unsigned i=0;i<5;++i){
            const int pick=v.variant(0,group*117+i);
            assert(pick>=1 && pick<=5 && pick!=last);
            mask|=1u<<pick;
            last=pick;
        }
        assert(mask==62);
    }
    for(int i=1;i<=6;++i) assert(v.variant(i,3)==i-1);
    assert(v.cue(1,10,false,5));
    assert(!v.cue(1.1,10,true,5) && !v.cue(5.9,10,false,5));
    assert(v.cue(6,10,false,5) && v.cue(8,10,true,5));
    assert(!v.cue(100,109,false,5) && !v.cue(100,NAN,false,5));
    assert(v.gain(80,2)>v.gain(80,40) && v.gain(100,90)==0 && v.gain(0,1)==0);
    assert(v.gain(90,27)>.70f && v.gain(100,88)==0);
    puts("PASS Nextbot profile discovery, audio pairing, five pitch curves, distance and timing");
}
