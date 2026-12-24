#pragma once
// Open water for story build 1.0.2.1. Data layout and the idea of using
// spare sea regions from IkBrian/VI-SeaLevel and joeplenty/menyoo-dx12 (MIT).
// See NOTICE.md. Fixed engine storage, no new threads or executable changes.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>

namespace tide::ocean {
using Word=std::uint16_t;
constexpr int columns=60,rows=68,span=512,west=-19456,south=-17408;
constexpr int capacity=0x1C40,slots=16;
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
struct Bore {
    float x=0,y=0,extra=0;
    int axis=0; // 1/-1 = east/west, 2/-2 = north/south
    bool continuous=false;
    bool sweeping=false;
    bool valid()const{
        return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(extra)&&
           (axis==1||axis==-1||axis==2||axis==-2) && extra>.05f;
    }
};

// A tile selects a contiguous range of areas with absolute world bounds.
// Share each range along the front. Split at y=0 so even the longest side
// of one rectangle fits a signed 16-bit distance.
constexpr int bands=slots/2,cells=columns*rows;
static_assert(rows%2==0 && columns*span<=32767 && rows/2*span<=32767 && bands==8);
struct Window {
    struct Grid {
        Tile original[cells],active[cells];
    };
    std::unique_ptr<Grid> grid;
    Table* table=nullptr;
    Area* regions=nullptr;
    Area pattern{},saved[slots]{},placed[slots]{};
    Word count=0;
    int cursor=0;
    float ridge=0;
    bool shaped=false,alongX=true;

    bool bound(const Table* t)const{
        return t && t==table && t->ready==1 && t->regions==regions && t->room==capacity && t->count==count+slots;
    }
    bool intact(const Table* t)const{
        return bound(t)&&!std::memcmp(regions+count,placed,sizeof placed);
    }
    bool owns(const Table* t)const{
        return intact(t)&&!std::memcmp(t->grid,grid->active,sizeof grid->active);
    }
    // Check the whole grid over successive updates, plus every tile we
    // actually change. A hold or a teleported player needs no grid writes.
    bool check(Table* t,int here){
        if(!intact(t)||std::memcmp(&t->grid[here],&grid->active[here],sizeof(Tile)))return false;
        int n=std::min(2*rows,cells-cursor);
        if(std::memcmp(t->grid+cursor,grid->active+cursor,n*sizeof(Tile)))return false;
        cursor=(cursor+n)%cells;
        return true;
    }
    // Never rewind a different world's table or another mod's changes.
    void release(Table* t){
        if(bound(t)){
            bool complete=true;
            for(int i=0;i<cells;i++){
                auto& tile=t->grid[i];
                if(!std::memcmp(&tile,&grid->active[i],sizeof(Tile)))tile=grid->original[i];
                else if(tile.size && (tile.size<0 || tile.first<0 || tile.first+tile.size>count))complete=false;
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
        for(const auto& tile:t->grid)
            if(tile.size<0 || (tile.size && (tile.first<0 || tile.first+tile.size>t->count)))return false;
        int64_t best=0;
        for(int i=0;i<t->count;i++){
            const auto& a=t->regions[i];
            if(a.kind||a.sea!=1||(a.flags&8)||!std::isfinite(a.z)||std::abs(a.z)>1.f)continue;
            if(a.right<=a.left||a.top<=a.bottom)continue;
            auto size=int64_t(a.right-a.left)*(a.top-a.bottom);
            if(size>best){best=size;pattern=a;}
        }
        if(!best)return false;
        grid.reset(new(std::nothrow) Grid);
        if(!grid)return false;
        table=t;regions=t->regions;count=t->count;
        std::memcpy(saved,regions+count,sizeof saved);
        std::memcpy(grid->original,t->grid,sizeof t->grid);
        std::memcpy(grid->active,t->grid,sizeof t->grid);
        return true;
    }
    // Eight shelves, including calm water on both sides. The continuous
    // renderer needs the native swim surface to stay inside the curl.
    void profile(Area* out,bool x,float front,float lift,Bore bore)const{
        constexpr float native[7]={-.90f,-.46f,-.21f,-.055f,.33f,.92f,1.92f};
        constexpr float levels[8]={0,.10f,.32f,.61f,1.f,.80f,.36f,0};
        constexpr float inset[7]={-.255f,.097f,.24f,.32f,.57f,1.22f,2.1f};
        constexpr float swim[8]={0,.055f,.17f,.59f,.826f,.64f,.36f,0};
        const int dir=bore.axis<0?-1:1;
        const float bias=bore.continuous?std::min(6.f,.07f*lift):0;
        int cuts[7];
        for(int i=0;i<7;i++){
            const int k=dir==1?i:6-i;
            const float dx=(bore.continuous?inset:native)[k]*std::max(12.f,lift)+bias;
            cuts[i]=lift>0?int(std::round(front+dir*dx)):west+span*((i+1)*columns/bands);
        }
        for(int half=0;half<2;half++){
            const int bottom=south+half*(rows/2)*span,top=bottom+(rows/2)*span;
            const int end=x?west+span*columns:top;
            int lo=x?west:bottom;
            for(int j=0;j<bands;j++){
                // Clip at the world limits and the equator. Re-sample any
                // clipped shelves so no artificial ridge appears there.
                const int hi=j==bands-1?end:std::clamp(cuts[j],lo+1,end-(bands-1-j));
                int k=0;
                while(k<7 && 2*cuts[k]<=lo+hi)++k;
                auto& a=out[half*bands+j];a=pattern;
                a.left=int16_t(x?lo:west);a.right=int16_t(x?hi:west+columns*span);
                a.bottom=int16_t(x?bottom:lo);a.top=int16_t(x?top:hi);
                const int shelf=dir==1?k:7-k;
                // Keep water behind the rolling front until the native sea
                // catches up. Do not flood the far inland side in advance.
                float height=(bore.continuous?swim:levels)[shelf];
                if(bore.sweeping && shelf==7)height=.32f;
                a.z+=lift*height;
                lo=hi;
            }
        }
    }
    // At most two runs per column or one per row. Only change references
    // when an edge enters or leaves a tile, not when it moves within one.
    bool index(Table* t,bool x,float low,float high,bool first){
        for(int half=0;half<2;half++){
            int begin=half*bands;
            const int row0=half*(rows/2);
            const auto end=[&](int i){return x?placed[i].right:placed[i].top;};
            for(int n=0;n<(x?columns:rows/2);n++){
                int edge=x?west+n*span:south+(row0+n)*span;
                while(end(begin)<=edge)++begin;
                int last=begin;
                while(end(last)<edge+span)++last;
                const Tile next{low,high,int16_t(last-begin+1),int16_t(count+begin)};
                int at=x?n*rows+row0:row0+n;
                if(!first && x==alongX && !std::memcmp(&grid->active[at],&next,sizeof next))continue;
                for(int j=0;j<(x?rows/2:columns);j++,at+=x?1:rows){
                    if(std::memcmp(&t->grid[at],&grid->active[at],sizeof(Tile)))return false;
                    t->grid[at]=grid->active[at]=next;
                }
            }
        }
        return true;
    }
    bool cover(Table* t,float px,float py,float rise,Bore bore={},float peak=0){
        if(!std::isfinite(px)||!std::isfinite(py)||!std::isfinite(rise)||rise>180.f||rise< -9.f||
           px<west||py<south||px>=west+span*columns||py>=south+span*rows){
            release(t);return false;
        }
        const bool horizontal=bore.axis==1||bore.axis==-1;
        const float front=horizontal?bore.x:bore.y;
        const float lift=bore.valid() && std::abs(front)<32767.f?std::min(bore.extra,180.f-rise):0.f;
        const bool shape=lift>.05f;
        if(!shape&&rise<=.05f){release(t);return false;}
        const bool first=!table;
        const int col=int((double(px)-west)/span),row=int((double(py)-south)/span);
        if(first){if(!prepare(t))return false;}
        else if(!check(t,col*rows+row)){release(t);return false;}

        // Use the event envelope for culling. The native sea offset already
        // changes the actual height of every area, including during drawdown.
        const float top=rise+(shape?lift:0.f);
        const float ceiling=std::isfinite(peak)&&peak>=top&&peak>0.f?std::min(peak,180.f):
                            std::min(std::ceil(top*2.f)*.5f,180.f);
        const float low=std::min(0.f,pattern.z-9.f),high=pattern.z+ceiling;
        const bool x=!shape||horizontal;
        Area next[slots];
        profile(next,x,front,shape?lift:0,bore);
        const bool changed=first||std::memcmp(placed,next,sizeof placed);
        shaped=shape;ridge=shape?lift:0;
        if(!changed && high==grid->active[0].high)return true;
        if(changed){
            std::memcpy(placed,next,sizeof placed);
            std::memcpy(regions+count,placed,sizeof placed);
        }
        if(first)t->count=Word(count+slots);
        if(!index(t,x,low,high,first)){release(t);return false;}
        alongX=x;
        t->current=0;
        return true;
    }
};
} // namespace tide::ocean
