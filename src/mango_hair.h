#pragma once

#include <cstdint>
#include <string>

namespace wardrobe::salon {

// The game exposes discrete cuts, not an arbitrary strand-length morph.
// Classify base catalogue names only (never localized labels or dye names).
inline int lengthGroup(const std::string& name){
    auto has=[&](const char* token){return name.find(token)!=std::string::npos;};
    if(has("Buzz Cut") || has("Induction Cut") || has("Shaved Close"))return 1;
    if(has("Pixie") || has("Short ") || has("Crew Cut") || has("Caesar") ||
       has("French Crop") || has("Close Sides"))return 2;
    if(name.rfind("Long ",0)==0 || has("Flowing ") || has("Box Braids"))return 4;
    if(has("Mid Length") || has("Shoulder Length") || has("Bob") || has("Lob") ||
       has("Mullet") || has("Shaggy") || has("Beachy Waves") || has("Curtains"))return 3;
    if(has("Knot") || has("Bun") || has("Ponytail") || has("Braid") ||
       has("Cornrows") || has("Updo") || has("Topknot"))return 5;
    if(has("Hawk") || has("Mohawk") || has("Fade") || has("Flat Top") ||
       has("Spiky") || has("Quiff") || has("Undercut"))return 2;
    return 0; // Unspecified lengths stay visible under All.
}

inline bool fitsLead(int gender,int male){
    return (male==0 || male==1) && (!gender || gender==(male?1:2));
}

inline bool hairSlot(uint32_t cat){
    // Only hair and its strand LODs. Never include beard, dye, hat or scalp.
    switch(cat){
    case 0x864B03AEu: case 0x7C3689DCu: case 0xDCEE8C18u:
    case 0x38B84C7Du: case 0xCDECC238u: case 0x3C31D8BFu:return true;
    default:return false;
    }
}

// A row is only a request. One worker consumes the last row once the player stops
// scrolling. Apply freezes that choice, including while its asset is streaming.
struct Selection {
    int index=0;
    bool pending=false, apply=false;
    double due=0;
    void change(double now) { pending=true; due=now+.16; }
    void confirm() { pending=apply=true; due=0; }
    void cancel() { index=0; pending=true; apply=false; due=0; }
    bool ready(double now) const { return pending && now>=due; }
};

inline uint32_t parseStyle(const std::string& raw){
    if(raw.size()!=8)return 0;
    uint32_t id=0;
    for(char ch:raw){
        unsigned n=ch>='0'&&ch<='9'?ch-'0':ch>='A'&&ch<='F'?ch-'A'+10:ch>='a'&&ch<='f'?ch-'a'+10:16;
        if(n>15)return 0;
        id=(id<<4)|n;
    }
    return id;
}

// One restore per settled wardrobe rebuild. A barber changing just the hair
// does not start a fight with the pin. A hard retry budget also covers
// scripts which repeatedly rebuild the whole outfit.
struct Watch {
    uint64_t outfit=0, hair=0;
    double stableAt=0, window=0;
    int attempts=0;
    bool armed=true;
    bool observe(double now,uint64_t clothes,uint64_t style,bool matches){
        if(!outfit || clothes!=outfit)armed=true;
        if(clothes!=outfit || style!=hair){
            stableAt=now+1.25;
            outfit=clothes;
            hair=style;
        }
        if(!armed || now<stableAt)return false;
        armed=false;
        if(matches)return false;
        if(!attempts || now-window>=45){window=now;attempts=0;}
        if(attempts>=2)return false;
        ++attempts;
        return true;
    }
    void interrupt(){ outfit=0; }
};
} // namespace wardrobe::salon
