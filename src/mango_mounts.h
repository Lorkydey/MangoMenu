#pragma once
#include "mango_catalog.h"
#include <string>
#include <algorithm>
#include <string_view>

namespace mango_native {
struct Mount {
    uint16_t base;
    uint32_t id, socket;
    uint16_t mesh;
    const char* label;
    unsigned number;
};
inline constexpr Mount mounts[]={
#include "mango_mounts.inc"
};
inline auto firstMount(uint16_t base) {
    return std::lower_bound(std::begin(mounts),std::end(mounts),base,
        [](auto& m,auto n){return m.base<n;});
}
inline const Mount* mountFor(const Listing* gun,uint32_t id) {
    if(!gun || !gun->count || gun->similar)return nullptr;
    auto first=firstMount(gun->pieces[0]);
    for(auto m=first;m!=std::end(mounts) && m->base==gun->pieces[0];++m)
        if(m->id==id)return m;
    return nullptr;
}
// Model choices are scoped to one weapon. Never take a file offset or a
// gameplay command from a preview key. Keep the receiver's original rig.
inline bool customize(Listing& gun,std::wstring_view codes,int* highlight=nullptr) {
    if(!gun.count || gun.count>std::size(gun.pieces))return false;
    auto first=firstMount(gun.pieces[0]);
    // Catalog thumbnails can ship with optional accessories fitted. In
    // the workshop keep the core assembly, then add only selected extras.
    if(!codes.empty() && codes.front()==L'-'){
        codes.remove_prefix(1);
        unsigned keep=1;
        for(unsigned i=1;i<gun.count;++i){
            bool accessory=false;
            for(auto m=first;m!=std::end(mounts) && m->base==gun.pieces[0];++m){
                if(m->mesh!=gun.pieces[i])continue;
                std::string_view kind=m->label;
                accessory=kind=="Suppressor" || kind=="Red dot" || kind=="Scope" ||
                          kind=="Holo" || kind=="Optic" || kind=="Light";
                break;
            }
            if(!accessory)gun.pieces[keep++]=gun.pieces[i];
        }
        gun.count=uint8_t(keep);
    }
    const bool focus=!codes.empty() && codes.front()==L'!';
    if(focus)codes.remove_prefix(1);
    if((focus && codes.empty()) || codes.size()>8*32 || codes.size()%8)return false;
    while(!codes.empty()){
        uint32_t h=0;
        for(auto c:codes.substr(0,8)){
            if(c>=L'0' && c<=L'9')h=h*16+c-L'0';
            else if(c>=L'A' && c<=L'F')h=h*16+c-L'A'+10;
            else return false;
        }
        codes.remove_prefix(8);
        const auto* part=mountFor(&gun,h);
        if(!part)return false;
        unsigned index=gun.count;
        for(auto m=first;m!=std::end(mounts) && m->base==part->base;++m){
            if(m->socket!=part->socket)continue;
            for(unsigned i=1;i<gun.count;++i)
                if(gun.pieces[i]==m->mesh)index=i;
        }
        if(index>=std::size(gun.pieces))return false;
        gun.pieces[index]=part->mesh;
        if(highlight && focus && codes.empty())*highlight=int(index);
        if(index==gun.count)++gun.count;
    }
    return true;
}
}
