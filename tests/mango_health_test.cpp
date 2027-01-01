// Standalone C++17. No game, hook, or installed profile required.
#include "../src/mango_health.h"
#include <cassert>
#include <initializer_list>
#include <iostream>

int main() {
    using namespace mango_health;
    int count=0;
    auto all=[&](uint64_t){ ++count; return true; };
    assert(checkGame(0,1,all)==Issue::Build && count==0);
    assert(checkGame(1,1,all)==Issue::None && count==4);
    for(int missing=0; missing<4; ++missing) {
        count=0;
        assert(checkGame(1,1,[&](uint64_t){ return count++!=missing; })==Issue::Natives);
        assert(count==missing+1);
    }
    for(unsigned code:{0u,0x4D100u,0x4D101u,0x4D103u,0x4D104u,0x4D105u,0x4D106u,0x4D107u,0x4D110u,0x4D119u})
        assert(overlayExit(code)==Issue::None);
    assert(overlayExit(0x4D102u)==Issue::Startup);
    assert(overlayExit(0x4D1E3u)==Issue::ManagerFiles);
    assert(overlayExit(0x4D1E4u)==Issue::WebView);
    assert(overlayExit(0x4D1E5u)==Issue::Framework);
    assert(overlayExit(0x80131700u)==Issue::Framework);
    for(std::string_view code:{"en-US","fr-FR","zh-CN","de-DE","es-MX","pt-BR","ru-RU","tr-TR"}) {
        for(auto issue:{Issue::Build,Issue::Natives,Issue::ManagerFiles,Issue::WebView,Issue::Framework,Issue::Startup}) {
            std::string_view text=message(issue,code);
            assert(!text.empty() && text.size()<256);
            if(code!="en-US") assert(text!=message(issue,"en-US"));
        }
    }
    assert(std::string_view(message(Issue::Natives,"xx"))==message(Issue::Natives,"en-US"));
    std::cout<<"PASS startup, missing natives, overlay, studio routing and 8 languages\n";
}
