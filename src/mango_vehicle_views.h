#pragma once
#include "mango_models.h"
#include <array>
#include <memory>

// Optional, local render cache. Only the initial pose of an exact catalog
// entry is eligible. A custom finish, a different camera or a stale file
// always goes through the normal 3D renderer.
namespace mango_views {
using namespace mango_scene;
namespace fs=std::filesystem;
constexpr wchar_t filename[]=L"vehicle-views-v1.mcv";
constexpr auto entries=std::size(mango_native::catalog);

inline bool vehicle(const mango_native::Listing& row){
    std::wstring_view id=row.id;
    if(id.substr(0,5)==L"cars/")return true;
    if(id.substr(0,7)!=L"groups/")return false;
    for(const auto& item:mango_native::catalog)
        if(item.pieces[0]==row.pieces[0] && std::wstring_view(item.id).substr(0,5)==L"cars/")return true;
    return false;
}

struct Frame {
    uint32_t name=0,paint=0,trim=0,checksum=0,offset=0;
    uint16_t x=0,y=0,w=0,h=0;
    uint32_t wide=0;
};
struct Index {
    // Change the revision when the renderer, default lighting or plates change.
    uint32_t magic=0x3156434D,revision=2,width=W,height=H;
    std::array<uint64_t,6> sources{};
    Frame frames[entries]{};
};
static_assert(sizeof(Frame)==32 && sizeof(Index)==64+entries*32);
inline fs::path cacheDir(const fs::path& game){return mango_native::previewDir(game);}
inline bool fingerprint(const fs::path& game,std::array<uint64_t,6>& values,const fs::path& dir={}){
    if(game.empty())return false;
    size_t i=0;
    for(const auto& path:{game/L"levels.rpf",game/L"data.rpf",(dir.empty()?cacheDir(game):dir)/L"finishes.mmt"}){
        WIN32_FILE_ATTRIBUTE_DATA a{};
        if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a))return false;
        values[i++]=(uint64_t(a.nFileSizeHigh)<<32)|a.nFileSizeLow;
        values[i++]=(uint64_t(a.ftLastWriteTime.dwHighDateTime)<<32)|a.ftLastWriteTime.dwLowDateTime;
    }
    return true;
}
inline uint32_t nameKey(const wchar_t* name){
    uint32_t h=2166136261u;
    for(;*name;++name)h=(h^uint8_t(*name))*16777619u;
    return h;
}
inline uint32_t checksum(const std::vector<Pixel>& pixels){
    uint32_t h=2166136261u;
    for(auto p:pixels){
        uint32_t word;
        std::memcpy(&word,&p,sizeof word);
        h=(h^word)*16777619u;
    }
    return h;
}
inline bool valid(const Frame& f,uint64_t size){
    return f.w && f.h && f.x+f.w<=W && f.y+f.h<=H && f.wide<=1 &&
           f.offset>=sizeof(Index) && uint64_t(f.offset)+uint64_t(f.w)*f.h*sizeof(Pixel)<=size;
}
class Store {
    Index index{};
    std::ifstream file;
    bool ready=false;
public:
    Store(const fs::path& game,const fs::path& path,const fs::path& dir={}){
        if(game.empty())return;
        file.open(path,std::ios::binary|std::ios::ate);
        auto end=file.tellg();
        if(end<std::streamoff(sizeof(Index)) || end>std::streamoff(sizeof(Index)+entries*N*sizeof(Pixel)))return;
        file.seekg(0);
        const auto magic=index.magic,revision=index.revision;
        std::array<uint64_t,6> current{};
        if(!file.read(reinterpret_cast<char*>(&index),sizeof index) ||
           index.magic!=magic || index.revision!=revision || index.width!=W || index.height!=H ||
           !fingerprint(game,current,dir) || current!=index.sources)return;
        for(auto& f:index.frames)if(f.offset && !valid(f,uint64_t(end)))f={};
        ready=true;
    }
    bool complete()const{
        if(!ready)return false;
        for(size_t i=0;i<entries;i++){
            const auto& row=mango_native::catalog[i];
            const auto& f=index.frames[i];
            if(vehicle(row) &&
               (!f.offset || f.name!=nameKey(row.id) || f.paint!=mango_models::vehiclePaint(f.name) ||
                f.trim!=mango_models::vehicleTrim))return false;
        }
        return true;
    }
    // Read-only index. Rendering and file reads happen on the overlay thread.
    const Frame* match(std::wstring_view key,int view)const{
        if(!ready || view || key.find(L"\\kit_")!=key.npos)return nullptr;
        const auto* entry=mango_native::request(std::wstring(key));
        if(!entry)return nullptr;
        const auto& f=index.frames[entry-mango_native::catalog];
        if(!f.offset || f.name!=nameKey(entry->id))return nullptr;
        unsigned kind,body,trim,flags,variant;
        auto leaf=key.substr(key.find_last_of(L'\\')+1);
        if(leaf.size()!=25 || swscanf_s(std::wstring(leaf).c_str(),L"%2u_%6x_%6x_%2x_%1u.m3d",
               &kind,&body,&trim,&flags,&variant)!=5 || kind>=mango_models::Sidearm ||
               flags || variant>7 || body!=f.paint || trim!=f.trim)return nullptr;
        return &f;
    }
    bool read(const Frame& f,const std::vector<Pixel>& plate,std::vector<Pixel>& out){
        if(plate.size()!=N)return false;
        std::vector<Pixel> tile(size_t(f.w)*f.h);
        file.clear();
        file.seekg(f.offset);
        if(!file.read(reinterpret_cast<char*>(tile.data()),tile.size()*sizeof(Pixel)))return false;
        auto frame=plate;
        for(int y=0;y<f.h;y++)
            std::memcpy(frame.data()+(f.y+y)*W+f.x,tile.data()+y*f.w,f.w*sizeof(Pixel));
        if(checksum(frame)!=f.checksum)return false;
        out.swap(frame);
        return true;
    }
};
inline std::unique_ptr<Store> prepared;
inline Store& local(){
    const auto& game=mango_native::root();
    if(mango_native::previewGeneration.load(std::memory_order_acquire) && prepared)return *prepared;
    static const auto dir=mango_native::legacyDir(game);
    static Store store(game,dir/filename,dir);
    return store;
}
} // namespace mango_views
