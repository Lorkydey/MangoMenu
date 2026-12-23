#pragma once
// Local open water for story build 1.0.2.1. Data layout and the idea of using
// spare sea regions from IkBrian/VI-SeaLevel and joeplenty/menyoo-dx12 (MIT).
// See NOTICE.md. Fixed storage, no new threads, no executable changes.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace tide::ocean {
using Word=std::uint16_t;
constexpr int columns=60,rows=68,span=512,west=-19456,south=-17408;
constexpr int capacity=0x1C40,side=4,slots=side*side;
struct Area {
    int16_t left,bottom,right,top;
    unsigned char slope[16];
    float z;
    unsigned char kind,details[11],sea,flags,other[2];
};
struct Tile { float low,high; int16_t size,first; };
struct Table {
    Area* regions;
    Word count,room;
    unsigned char reserved[0x130-12],ready,pad[7];
    Tile grid[columns*rows];
    unsigned char gap[0xC150-0x138-columns*rows*12],current;
};
static_assert(sizeof(Area)==44 && offsetof(Area,z)==24 && offsetof(Area,sea)==40);
static_assert(sizeof(Tile)==12 && offsetof(Table,ready)==0x130 && offsetof(Table,grid)==0x138 &&
              offsetof(Table,current)==0xC150);

// Signed distances are positive on the offshore side of the breaking line.
// Allocate only the same sixteen spare regions as the flat flood.  Eight
// surround the local impact tile, the other eight travel across it.
struct Bore {
    float x=0,y=0,extra=0;
    int axis=0; // 1/-1 = east/west, 2/-2 = north/south
    bool continuous=false;
    bool valid()const{
        return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(extra)&&
           (axis==1||axis==-1||axis==2||axis==-2) && extra>.05f;
    }
};
struct Window {
    Table* table=nullptr;
    Area* regions=nullptr;
    Area pattern{},saved[slots]{},placed[slots]{};
    Tile original[slots]{},active[slots]{};
    int cells[slots]{},x=-1,y=-1;
    Word count=0;
    float high=-1,ridge=0;
    bool shaped=false;
    bool bound(const Table* t)const{
        return t && t==table && t->ready==1 && t->regions==regions && t->room==capacity && t->count==count+slots;
    }
    bool owns(const Table* t)const{
        if(!bound(t)||std::memcmp(regions+count,placed,sizeof placed)!=0)return false;
        for(int i=0;i<slots;i++)if(std::memcmp(&t->grid[cells[i]],&active[i],sizeof(Tile)))return false;
        return true;
    }
    // Never rewind a different world's table or another mod's changes.
    void release(Table* t){
        if(bound(t)){
            bool complete=true;
            for(int i=0;i<slots;i++){
                auto& tile=t->grid[cells[i]];
                if(!std::memcmp(&tile,&active[i],sizeof(Tile)))tile=original[i];
                else if(tile.size && tile.first+tile.size>count)complete=false;
            }
            if(complete && !std::memcmp(regions+count,placed,sizeof placed)){
                t->count=count;
                std::memcpy(regions+count,saved,sizeof saved);
            }
            t->current=0;
        }
        *this={};
    }
    // The first coastal tile is often partial. Pick the largest level, flat
    // sea patch so the foam, reflection and swim surface use the ocean flags.
    bool prepare(Table* t){
        if(!t||!t->regions||t->ready!=1||t->room!=capacity||t->count!=capacity-slots)return false;
        int64_t best=0;
        for(int i=0;i<t->count;i++){
            const auto& a=t->regions[i];
            if(a.kind||a.sea!=1||(a.flags&8)||!std::isfinite(a.z)||std::abs(a.z)>1.f)continue;
            if(a.right<=a.left||a.top<=a.bottom)continue;
            auto size=int64_t(a.right-a.left)*(a.top-a.bottom);
            if(size>best){best=size;pattern=a;}
        }
        if(!best)return false;
        table=t;regions=t->regions;count=t->count;
        std::memcpy(saved,regions+count,sizeof saved);
        return true;
    }
    static int anchor(float a,int n,int old){
        // Move at most once per 512 m, with hysteresis across a grid line.
        if(old>=0 && std::abs(a-(old+side*.5f))<.61f)return old;
        return std::clamp(int(std::floor(a+.5f))-side/2,0,n-side);
    }
    bool cover(Table* t,float px,float py,float rise,Bore bore={}){
        if(!std::isfinite(px)||!std::isfinite(py)||!std::isfinite(rise)||rise>180.f||
           px<west||py<south||px>=west+span*columns||py>=south+span*rows||
           (rise<=.05f && !(bore.valid() && rise>=-9.f))){
            release(t);return false;
        }
        if(table&&!owns(t)){release(t);return false;}
        if(!table&&!prepare(t))return false;
        int a=anchor((px-west)/span,columns,x),b=anchor((py-south)/span,rows,y);
        const bool horizontal=bore.axis==1 || bore.axis==-1;
        const int col0=int((px-west)/span),row0=int((py-south)/span);
        const int edge=horizontal?west+span*col0:south+span*row0;
        const float delta=bore.valid()?(horizontal?bore.x:bore.y)-edge:0.f;
        const float fade=std::clamp(std::min(delta,span-delta)/40.f,0.f,1.f);
        const float lift=std::min(bore.valid()?bore.extra:0.f,180.f-rise)*fade;
        const bool shape=lift>.05f && col0>a && col0<a+side-1 && row0>b && row0<b+side-1;
        if(!shape && rise<=.05f){release(t);return false;}
        const float ceiling=pattern.z+std::ceil((rise+(shape?lift:0.f))*2.f)*.5f;
        const bool moved=a!=x||b!=y;
        if(moved){
            if(x>=0)for(int i=0;i<slots;i++)t->grid[cells[i]]=original[i];
            x=a;y=b;
            for(int i=0;i<slots;i++){
                cells[i]=(x+i/side)*rows+y+i%side;
                original[i]=t->grid[cells[i]];
            }
        }
        if(!moved&&!shape&&!shaped){
            if(high==ceiling)return true;
            for(int i=0;i<slots;i++)t->grid[cells[i]].high=active[i].high=ceiling;
        }else{
            // Keep each region wholly inside its own 512 m streaming cell.
            // No guessed slope flags or extra allocation. Front segments
            // bunch at the lip and stretch out into the long trailing swell.
            constexpr int edges[7]={-34,-20,-12,-6,0,6,33};
            constexpr float levels[8]={0,.06f,.19f,.42f,.69f,.92f,1.f,.84f};
            // With a continuous face, keep the swim ledges *inside* the roller.
            // Water writes depth. A shelf ahead of the mesh clips out long
            // horizontal stripes, especially from an elevated camera.
            constexpr float inset[7]={-.255f,-.076f,.097f,.18f,.24f,.32f,.57f};
            constexpr float swim[8]={0,.055f,.17f,.36f,.59f,.76f,.826f,.75f};
            const bool meshed=bore.continuous && shape;
            int next=0;
            for(int i=0;i<slots;i++){
                const int col=x+i/side,row=y+i%side;
                if(shape && (std::abs(col-col0)>1||std::abs(row-row0)>1)){
                    active[i]=original[i];continue;
                }
                const bool crest=shape&&col==col0&&row==row0;
                const int pieces=crest?8:1;
                active[i]={std::min({0.f,pattern.z,pattern.z+rise}),ceiling,int16_t(pieces),int16_t(count+next)};
                int bottom=edge;
                for(int j=0;j<pieces;j++){
                    auto& sea=placed[next++];sea=pattern;
                    sea.left=int16_t(west+col*span);sea.right=int16_t(sea.left+span);
                    sea.bottom=int16_t(south+row*span);sea.top=int16_t(sea.bottom+span);
                    if(!crest)continue;
                    const int dir=bore.axis>0?1:-1;
                    const int slot=std::min(j,6);
                    const int k=dir==1?slot:6-slot;
                    const int offset=meshed?int(std::round(lift*inset[k]))+6:edges[k];
                    const int top=j==7?edge+span:std::clamp(edge+int(std::round(delta))+
                           dir*offset,bottom+1,edge+span-(7-j));
                    if(horizontal){sea.left=int16_t(bottom);sea.right=int16_t(top);}
                    else{sea.bottom=int16_t(bottom);sea.top=int16_t(top);}
                    sea.z+=lift*(meshed?swim:levels)[dir==1?j:7-j];bottom=top;
                }
            }
            std::memcpy(regions+count,placed,sizeof placed);
            t->count=Word(count+slots);
            for(int i=0;i<slots;i++)t->grid[cells[i]]=active[i];
        }
        high=ceiling;shaped=shape;ridge=shape?lift:0;
        t->current=0;
        return true;
    }
};
} // namespace tide::ocean
