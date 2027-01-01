#pragma once
// Local previews only. Optional offline material pages, no game calls or network.
// The script thread checks the installation and the small static index. Only
// the overlay thread reads a selected model, then reuses it across views.
#include "mango_scene.h"
#include "mango_mounts.h"
#include <windows.h>
#include <shellapi.h>
#include <atomic>
#include <cctype>
#include <filesystem>
#include <map>
#include <set>
#include <string_view>
#include "mango_game_paths.h"
#include "../third_party/miniz/miniz_tinfl.h"

namespace mango_native {
namespace fs=std::filesystem;
using Bytes=std::vector<uint8_t>;
#include "mango_high.inc"
inline const Listing* request(const std::wstring& key) {
    constexpr std::wstring_view token=L"\\MangoMenu\\gallery\\3d\\@game\\";
    auto i=key.find(token),end=key.rfind(L'\\');
    if(i==key.npos || end<=i+token.size() || !mango_scene::scenePath(key))return nullptr;
    auto stop=key.find(L"\\kit_",i+token.size());
    if(stop==key.npos)stop=end;
    auto id=key.substr(i+token.size(),stop-i-token.size());
    std::replace(id.begin(),id.end(),L'\\',L'/');
    return find(id);
}
constexpr uint64_t levelsSize=76155065056ULL, dataSize=481544304ULL;
inline bool validFile(HANDLE f,bool data) {
    LARGE_INTEGER size{};
    DWORD count=0;
    char magic[4];
    return GetFileSizeEx(f,&size) && uint64_t(size.QuadPart)==(data?dataSize:levelsSize)
        && ReadFile(f,magic,sizeof magic,&count,nullptr) && count==4 && !memcmp(magic,"9FPR",4);
}
struct Archive {
    HANDLE handle=INVALID_HANDLE_VALUE;
    explicit Archive(const fs::path& dir,bool data) {
        if(dir.empty())return;
        auto file=dir/(data?L"data.rpf":L"levels.rpf");
        handle=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                           nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(handle!=INVALID_HANDLE_VALUE && !validFile(handle,data)) {
            CloseHandle(handle);handle=INVALID_HANDLE_VALUE;
        }
    }
    Archive(const Archive&)=delete;
    ~Archive(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}
    explicit operator bool() const { return handle!=INVALID_HANDLE_VALUE; }
    bool read(const Block& b,Bytes& out) const {
        if(!*this || !b.packed || !b.size || b.packed>16777216 || b.size>33554432 ||
           out.size()+b.size>33554432)return false;
        LARGE_INTEGER pos{};pos.QuadPart=b.offset;
        Bytes src(b.packed);DWORD count=0;
        if(!SetFilePointerEx(handle,pos,nullptr,FILE_BEGIN) ||
           !ReadFile(handle,src.data(),b.packed,&count,nullptr) || count!=b.packed)return false;
        size_t start=out.size();
        out.resize(start+b.size);
        return tinfl_decompress_mem_to_mem(out.data()+start,b.size,src.data(),src.size(),
                                           TINFL_FLAG_PARSE_ZLIB_HEADER)==b.size;
    }
};
inline fs::path locate() {
    mango_game_paths::Launch launch;
    std::vector<wchar_t> buf(32768);
    int argc=0;
    if(auto argv=CommandLineToArgvW(GetCommandLineW(),&argc)) {
        for(int i=1;i<argc;++i)launch.args.emplace_back(argv[i]);
        LocalFree(argv);
    }
    HMODULE self=nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&locate),&self);
    auto directory=[&](HMODULE m){
        const auto n=GetModuleFileNameW(m,buf.data(),DWORD(buf.size()));
        return n && n<buf.size()?fs::path(buf.data()).parent_path():fs::path{};
    };
    launch.module=directory(self);
    launch.host=directory(nullptr);
    std::error_code ec;
    launch.cwd=fs::current_path(ec);
    auto readEnv=[&](const wchar_t* key){
        const auto n=GetEnvironmentVariableW(key,buf.data(),DWORD(buf.size()));
        return n && n<buf.size()?std::wstring(buf.data(),n):std::wstring{};
    };
    const auto& port = mango_ports::current();
    return mango_game_paths::find(launch,port.family,readEnv,[](const fs::path& p){
        const bool local=mango_game_paths::localPair(p,[](const fs::path& drive){
            const auto type=GetDriveTypeW(drive.c_str());
            return type==DRIVE_FIXED || type==DRIVE_REMOVABLE || type==DRIVE_RAMDISK || type==DRIVE_CDROM;
        },[](const fs::path& path,bool dir){
            const auto a=GetFileAttributesW(path.c_str());
            return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_REPARSE_POINT) &&
                   bool(a&FILE_ATTRIBUTE_DIRECTORY)==dir;
        });
        return local && Archive(p,false) && Archive(p,true);
    },port.gameDir);
}
#ifdef MANGO_MANAGER_STAGE
// Manager explicitly validates the selected installation for each request.
// Avoid probing the launcher's environment for a second installation.
inline thread_local fs::path stageRoot;
inline const fs::path& root() { return stageRoot; }
#else
inline const fs::path& root() {
    static const fs::path directory=locate();
    return directory;
}
#endif

// The hook promotes the verified pair at most once per session. The standalone
// builder may also select a staging directory before starting its workers.
inline fs::path preparedDir;
inline std::atomic<unsigned> previewGeneration{0};
inline void usePreviewDir(const fs::path& directory){
    preparedDir=directory;
    previewGeneration.fetch_add(1,std::memory_order_release);
}
inline fs::path legacyDir(const fs::path& game){return game/L"Mango Menu"/L"Cache";}
inline fs::path previewDir(const fs::path& game){
    return previewGeneration.load(std::memory_order_acquire)?preparedDir:legacyDir(game);
}

// A bounded view of a resource page. Offsets in this file are byte offsets.
struct Page {
    const uint8_t* bytes=nullptr; size_t length=0;
    Page()=default;
    explicit Page(const Bytes& b):bytes(b.data()),length(b.size()){}
    Page(const uint8_t* p,size_t n):bytes(p),length(n){}
    bool has(size_t at,size_t n)const {return at<=length && n<=length-at;}
    template<class T> T get(size_t at)const {
        T t{};if(has(at,sizeof t))memcpy(&t,bytes+at,sizeof t);return t;
    }
    uint32_t u32(size_t at)const {return get<uint32_t>(at);}
    uint16_t u16(size_t at)const {return get<uint16_t>(at);}
    size_t link(size_t at)const {
        uint64_t p=get<uint64_t>(at)-0x50000000ULL;
        return p<length?size_t(p):length;
    }
    Page buffer(size_t desc,Page gpu)const {
        if(!has(desc,32)||u16(desc+12)!=4)return {};
        uint64_t pos=get<uint64_t>(desc+24)-0x60000000ULL;
        size_t n=size_t(u32(desc+8))*4;
        if(!n || !gpu.has(pos,n))return {};
        return Page(gpu.bytes+pos,n);
    }
};
struct Vec {
    float x=0,y=0,z=0;
    Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
    Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
    Vec operator*(float f)const{return {x*f,y*f,z*f};}
    float dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}
    Vec cross(Vec b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    float length()const{return std::sqrt(dot(*this));}
    Vec unit()const{return *this*(1.f/std::max(1e-10f,length()));}
    bool valid()const{return dot(*this)<90000.f;}
};
struct Basis {
    Vec x{1,0,0},y{0,1,0},z{0,0,1},origin;
    Vec rotate(Vec p)const{return x*p.x+y*p.y+z*p.z;}
    Vec apply(Vec p)const{return origin+rotate(p);}
    Basis compose(const Basis& b)const{return {rotate(b.x),rotate(b.y),rotate(b.z),apply(b.origin)};}
    Basis inverse()const {
        return {{x.x,y.x,z.x},{x.y,y.y,z.y},{x.z,y.z,z.z},
                {-origin.dot(x),-origin.dot(y),-origin.dot(z)}};
    }
    bool ok()const{return origin.valid() && std::abs(x.cross(y).dot(z)-1)<.05f
        && x.length()<1.05f && y.length()<1.05f && z.length()<1.05f;}
};
using Bones=std::map<std::string,Basis>;
inline Bones skeleton(Page sys) {
    // Identify paired bone and inverse-bind arrays. Every bind is checked
    // before it can affect the position of a child part.
    for(size_t h=0;sys.has(h,32);h+=8) {
        auto records=sys.link(h),matrices=sys.link(h+8);
        if(!sys.has(records,80)||!sys.has(matrices,64)||sys.u16(records+70)!=65535 ||
           sys.u16(records+72)!=0 || sys.link(records+48)==sys.length)continue;
        Bones bones;
        for(unsigned j=0;j<800;++j) {
            size_t r=records+j*80,b=matrices+j*64;
            if(!sys.has(r,80)||!sys.has(b,64)||sys.u16(r+72)!=j)break;
            size_t np=sys.link(r+48);
            std::string name;
            while(name.size()<64 && sys.has(np,1)) {
                char c=sys.bytes[np++];if(!c)break;
                if(c<32 || c>126){name.clear();break;}
                name.push_back(char(std::tolower(static_cast<unsigned char>(c))));
            }
            if(name.empty())break;
            Basis matrix{sys.get<Vec>(b),sys.get<Vec>(b+16),sys.get<Vec>(b+32),sys.get<Vec>(b+48)};
            if(matrix.ok())bones.emplace(name,matrix);
        }
        if(!bones.empty())return bones;
    }
    return {};
}

// Decode the indexed surface in place. Nothing from either page survives the
// current preview, except the renderer's bounded, shaded surface in memory.
#include "mango_materials.inc"
struct Vertex { Vec p,n; mango_scene::FinishUV uv; };
struct Face { Vertex a,b,c; float area; unsigned color; uint8_t gloss; uint16_t map; };
struct Mesh {
    bool highDetail=false;
    std::vector<Face> faces;
    std::vector<mango_scene::FinishMap> maps;
    std::map<uint32_t,Vec> anchors;
    Vec low{300,300,300},high{-300,-300,-300};
    double area=0;
    void include(Vec p) {
        low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};
        high={std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};
    }
    void add(Vertex a,Vertex b,Vertex c,unsigned color,uint8_t gloss,uint16_t map=0) {
        if(faces.size()>=520000 || !a.p.valid() || !b.p.valid() || !c.p.valid())return;
        auto normal=(b.p-a.p).cross(c.p-a.p);
        float size=normal.length()*.5f;
        if(size<1.e-12f)return;
        if(a.n.dot(a.n)<.2f || b.n.dot(b.n)<.2f || c.n.dot(c.n)<.2f){
            Vec fallback=normal.unit();
            if(fallback.dot(a.n+b.n+c.n)<0)fallback=fallback*(-1.f);
            for(auto v:{&a,&b,&c})if(v->n.dot(v->n)<.2f)v->n=fallback;
        }
        include(a.p);include(b.p);include(c.p);
        area+=size;faces.push_back({a,b,c,size,color,gloss,map});
    }
};
inline Vec oct(uint32_t n) {
    auto x=float(n&1023)/511.5f-1, y=float((n>>10)&1023)/511.5f-1;
    auto z=1.f-std::abs(x)-std::abs(y);
    auto fold=std::max(-z,0.f);
    return Vec{x-std::copysign(fold,x),y-std::copysign(fold,y),z}.unit();
}
#include "mango_drawable.inc"
inline bool surface(Mesh& dst,Page vb,Page ib,Basis frame,unsigned paint,uint8_t gloss,
                    uint32_t effect=0,std::string_view palette={},uint64_t finish=0) {
    if(!vb.has(0,128) || !ib.has(0,28))return false;
    bool packed=vb.u32(0)==0x4042;
    if(!packed && vb.u32(0)!=0x3063)return false;
    uint32_t first=packed?128:96,pitch=packed?8:12,end=uint32_t(vb.length);
    for(size_t p=4;p<92;p+=4) {
        auto at=(vb.u32(p)>>8)*2;
        if(at>first && at<end)end=at;
    }
    size_t count=(end-first)/pitch;
    const auto normalStart=(vb.u32(8)>>8)*2;
    const bool smooth=(vb.u32(8)&255)==0x21 && vb.has(normalStart,count*4);
    if(!count || count>65536)return false;
    const Vec bias=vb.get<Vec>(96),scale=vb.get<Vec>(112);
    // Primary UV set, stored either as a signed fixed-point or float pair.
    const auto uvField=vb.u32(12);
    const size_t uvStart=(uvField>>8)*2,uvStride=(uvField&255)==0x28?4:(uvField&255)==0x42?8:0;
    const uint16_t map=uvStride && uvStart>=end && vb.has(uvStart,uvStride*count)?bindFinish(dst.maps,finish):0;
    std::vector<Vertex> vertices(count);
    std::vector<uint8_t> invalidUV;
    for(size_t i=0;i<count;++i) {
        size_t o=first+i*pitch;
        Vec pos;
        if(packed) {
            uint32_t x=vb.u16(o+2)*256u+vb.bytes[o],y=vb.u16(o+4)*256u+vb.bytes[o+1];
            pos=bias+Vec{x*scale.x,y*scale.y,vb.u16(o+6)*scale.z};
            switch(vb.u32(108)) {
                case 0:pos={pos.z,pos.y,pos.x};break;
                case 1:pos={pos.y,pos.z,pos.x};break;
            }
        }else pos=vb.get<Vec>(o);
        if(!pos.valid())return false;
        auto normal=smooth?vb.u32(normalStart+i*4):0;
        vertices[i]={frame.apply(pos),(normal>>31)?frame.rotate(oct(normal)):Vec{},{}};
        if(map){
            auto& tex=vertices[i].uv;
            const size_t at=uvStart+i*uvStride;
            if(uvStride==4)tex={vb.get<int16_t>(at)/8192.f,vb.get<int16_t>(at+2)/8192.f};
            else tex=vb.get<mango_scene::FinishUV>(at);
            // Tiled vehicle surfaces can repeat hundreds of times. Keep
            // interpolation unwrapped across tile boundaries. Reject NaNs
            // and extreme values locally, not the entire material group.
            if(!(std::abs(tex.u)<4096.f && std::abs(tex.v)<4096.f)){
                if(invalidUV.empty())invalidUV.resize(count);
                invalidUV[i]=1;
                tex={};
            }
        }
    }
    const auto channel=vb.u32(4);
    const size_t tagBase=(channel>>8)*2+3;
    const bool tagged=(channel&255)==0x26 && vb.has(tagBase,(count-1)*4+1);
    // Meshlets carry 7-bit local indices. Their base in the remap table
    // wraps every 65536 entries, independently of the vertex indices.
    const size_t groups=ib.u16(0),triangles=ib.u32(4),refs=ib.u32(8);
    const size_t start=12+groups*16,table=start+triangles*4;
    if(!groups || triangles>220000 || !ib.has(table,refs*2))return false;
    std::vector<size_t> offsets(groups);
    size_t page=0;
    for(size_t i=0;i<groups;++i) {
        auto rel=ib.u16(16+i*16);
        if(i && page+rel<offsets[i-1])page+=65536;
        offsets[i]=page+rel;
    }
    for(size_t i=0;i<triangles;++i) {
        auto word=ib.u32(start+4*i),group=word>>21;
        if(group>=groups)continue;
        uint16_t ids[3]{};
        int j=0;
        for(;j<3;++j) {
            auto k=offsets[group]+((word>>(j*7))&127);
            if(k>=refs || (ids[j]=ib.u16(table+2*k))>=count)break;
        }
        if(j==3){
            unsigned tag=tagged?vb.bytes[tagBase+ids[0]*4]:256;
            auto mat=material(paint,gloss,effect,tag,palette);
            const bool validUV=invalidUV.empty() || !(invalidUV[ids[0]] || invalidUV[ids[1]] || invalidUV[ids[2]]);
            dst.add(vertices[ids[0]],vertices[ids[1]],vertices[ids[2]],mat.color,mat.gloss,validUV?map:0);
        }
    }
    return true;
}
struct Piece {
    Bytes system,gpu;
    uint32_t pageKey=0;
    Bones bones;
    Basis world;
    bool mounted=false;
    bool read(const Archive& file,const Part& p) {
        if(p.first+p.total>std::size(blocks))return false;
        for(unsigned j=0;j<p.total;++j)
            if(!file.read(blocks[p.first+j],j<p.system?system:gpu))return false;
        bones=skeleton(Page(system));
        return true;
    }
    bool readDetail(const Archive& file,int index){
        if(index<0 || index>=int(std::size(detailParts)))return false;
        const auto& p=detailParts[index];
        pageKey=0x80000000u|(uint32_t(index)<<16);
        if(p.first+p.total>std::size(detailBlocks))return false;
        for(unsigned j=0;j<p.total;++j)
            if(!file.read(detailBlocks[p.first+j],j<p.system?system:gpu))return false;
        bones=skeleton(Page(system));
        return true;
    }
    void draw(Mesh& mesh,unsigned color,bool car,std::string_view palette={},bool detail=false)const {
        Page sys(system),gfx(gpu);
        std::set<const uint8_t*> done;
        if(!car || detail){
            size_t start=mesh.faces.size();
            const auto primitives=drawable(sys);
            if(detail){
                // The HD body can have hundreds of thousands of faces.
                // Size the first allocation from the actual meshlet headers.
                size_t total=start;
                for(auto& part:primitives){
                    auto ib=sys.buffer(sys.link(sys.link(part.record+56)),gfx);
                    auto count=ib.u32(4);
                    if(count<=220000 && ib.has(12+size_t(ib.u16(0))*16,size_t(count)*4))total+=count;
                }
                mesh.faces.reserve(std::min<size_t>(total,520000));
            }
            for(auto part:primitives){
                auto i=part.record;
                auto vb=sys.buffer(sys.link(i),gfx);
                auto ib=sys.buffer(sys.link(sys.link(i+56)),gfx);
                if(!vb.length || !ib.length || !done.insert(vb.bytes).second)continue;
                const auto key=part.shader?(uint64_t(part.shader)<<32)|pageKey|part.slot:0;
                surface(mesh,vb,ib,world,color,car?145:90,part.shader,palette,key);
            }
            if(mesh.faces.size()>start)return;
            done.clear();
        }
        for(size_t i=0;sys.has(i,64) && done.size()<64;i+=8) {
            auto desc=sys.link(i);
            if(desc==sys.length)continue;
            Page vb=sys.buffer(desc,gfx);
            if(!vb.length || done.count(vb.bytes))continue;
            auto ib=sys.buffer(sys.link(sys.link(i+56)),gfx);
            if(ib.length && surface(mesh,vb,ib,world,car&&!done.empty()?0x344452:color,car?145:89))
                done.insert(vb.bytes);
        }
    }
};
inline void assemble(std::vector<Piece>& pieces) {
    Bones sockets;
    auto mount=[&](Piece& child,Basis t) {
        child.world=t;child.mounted=true;
        for(auto& bone:child.bones)if(bone.first.rfind("wap_",0)==0)
            sockets.emplace(bone.first.substr(4),t.compose(bone.second.inverse()));
    };
    mount(pieces.front(),Basis{});
    // Mount parent components before their sights, grips and magazines.
    // A sight can have its own mount on one model and use the slide's
    // rear dovetail on another. Exhaust direct mounts at each priority
    // before allowing a fallback. Never take the first rail by map order.
    static const std::map<std::string,std::vector<std::string>> alternatives={
        {"scope",{"optics","rail_optics","scopemount"}},{"optic",{"optics","rail_optics"}},
        {"holo",{"optics","rail_optics","rail_back_top","dovetail","sight_r"}},
        {"dot",{"optics","rail_optics","rail_back_top","dovetail","sight_r"}},
        {"reflexmount_01",{"reflexmount","dovetail","sight_r"}},
        {"reflexmount",{"dovetail","sight_r"}},{"frontrail",{"handguard"}},
        {"ironsights_r",{"ironsight_r","sight_r"}},{"ironsights_f",{"fsights","sight_f"}},
        {"suppressor",{"muzzle","supp","muzzle_slide"}},{"grip",{"rail_front_bot"}},
        {"flashlight",{"rail_front_side_1","rail_front_bot","rail_back_bot"}},
        {"frontgrip",{"fgrip","rail_front_bot"}},{"fgrip",{"frontgrip","rail_front_bot"}},
        {"stock",{"arstock"}},{"rsights",{"sight_r","rearsight"}},
        {"rail_side_01",{"rail_front_side_1"}},{"rail_side_02",{"rail_front_side_2"}},
        {"rail_bottom_01",{"rail_front_bot"}},{"riser",{"riser_rail","rail_optics"}}};
    for(size_t tier=0;tier<=5;++tier){
#ifdef MANGO_MANAGER_STAGE
        // Offline drafts omit live intermediary rails. Only use alternate
        // bind points after exhausting the standard workbench matches.
        if(tier==5){
            auto alias=[&](const char* name,std::initializer_list<const char*> names){
                for(auto alternative:names){
                    auto it=sockets.find(alternative);
                    if(it!=sockets.end()){sockets.emplace(name,it->second);return;}
                }
            };
            alias("rail_optics",{"optics","rail_optics_2","scopemount","railmount","reflexmount",
                                  "rail_back_top","dovetail","scope","sight_r","rail"});
            alias("flashlight",{"rail_front_side_1","rail_front_bot","rail_back_bot","siderail",
                                 "frontrail","frail","frontgrip","underslung","handguard"});
            alias("flashlight_torch",{"flashlight"});
            alias("railcover",{"rail_front_side_1","flashlight"});
            alias("choke",{"muzzle"});
            alias("handle",{"carryhandle","rail","rail_optics"});
            alias("fgrip_plate",{"fgrip","frontgrip"});
            alias("rail",{"riser_rail","railmount"});
            alias("arstock",{"stock"});
        }
#endif
        for(size_t round=0;round<pieces.size();++round){
            bool changed=false;
            for(auto& part:pieces)if(!part.mounted){
                for(auto& bone:part.bones)if(bone.first.rfind("aap_",0)==0){
                    auto name=bone.first.substr(4);
                    auto at=sockets.find(name);
                    if(at==sockets.end() && tier){
                        auto alt=alternatives.find(name);
                        if(alt==alternatives.end())continue;
                        for(size_t i=0;i<std::min(tier,alt->second.size());++i){
                            at=sockets.find(alt->second[i]);
                            if(at!=sockets.end())break;
                        }
                    }
                    if(at==sockets.end())continue;
                    mount(part,at->second.compose(bone.second));changed=true;break;
                }
            }
            if(!changed)break;
        }
    }
}
// Use the vehicle's own axle pivots to shade rubber and rims separately.
// The model already contains the wheels. Do not invent extra geometry.
inline void finishWheels(Mesh& mesh,const Bones& bones,unsigned trim) {
    for(auto& bone:bones) {
        const auto& id=bone.first;
        if(id.rfind("wheel_",0)!=0 || id.size()>9)continue;
        Vec center=bone.second.inverse().origin;
        float radius=center.z-mesh.low.z;
        if(radius<.1f || radius>1.2f)continue;
        for(auto& f:mesh.faces) {
            Vec delta=(f.a.p+f.b.p+f.c.p)*(1.f/3)-center;
            if(std::abs(delta.x)>.47f*radius)continue;
            float r2=(delta.y*delta.y+delta.z*delta.z)/(radius*radius);
            if(r2>1.04f)continue;
            if(r2>.47f){f.color=0x23252A;f.gloss=12;}
            else if(r2>.37f || r2<.035f){f.color=trim;f.gloss=195;}
            else {f.color=0x535A63;f.gloss=132;}
        }
    }
}
#include "mango_wheel_detail.inc"
inline bool build(Mesh& mesh,const fs::path& dir,const Listing& list,bool car,unsigned paint,
                  unsigned trim,int highlight=-1,bool annotate=false) {
    if(!list.count || list.count>std::size(list.pieces))return false;
    std::vector<Piece> pieces(list.count);
    Archive levels(dir,false),data(dir,true);
    for(size_t i=0;i<pieces.size();++i) {
        if(list.pieces[i]>=std::size(parts))return false;
        const Part& part=parts[list.pieces[i]];
        pieces[i].pageKey=uint32_t(list.pieces[i])<<16;
        if(!pieces[i].read(part.data?data:levels,part))return false;
    }
    if(car) {
        auto spec=std::lower_bound(std::begin(details),std::end(details),list.pieces[0],
            [](const auto& a,int base){return a.base<base;});
        if(spec!=std::end(details) && spec->base==list.pieces[0]){
            if(detailedCar(mesh,*spec,levels,pieces.front(),paint,trim)){mesh.highDetail=true;return true;}
            mesh={};
        }
        pieces.front().draw(mesh,paint,true);
        if(pieces.size()==2) {
            auto bed=pieces.front().bones.find("mod_bed_attach");
            if(bed!=pieces.front().bones.end()) {
                pieces[1].world=bed->second.inverse();
                pieces[1].draw(mesh,paint,true);
            }
        }
        finishWheels(mesh,pieces.front().bones,trim);
        return !mesh.faces.empty();
    }
    assemble(pieces);
    // Empty optional sockets use the transformed bind pose. A mesh centre
    // below takes precedence as soon as the accessory is present.
    if(annotate){
        std::map<std::string,Vec> sockets;
        for(const auto& part:pieces)if(part.mounted)
            for(const auto& bone:part.bones)if(bone.first.rfind("wap_",0)==0)
                sockets.emplace(bone.first.substr(4),part.world.apply(bone.second.inverse().origin));
        auto pin=[&](uint32_t slot,std::initializer_list<const char*> names){
            for(auto name:names){
                auto it=sockets.find(name);
                if(it!=sockets.end()){mesh.anchors[slot]=it->second;return;}
            }
        };
        for(auto slot:{0x1301CC6Fu,0x879E7EA8u,0x6A758E81u})
            pin(slot,{"optics","rail_optics","scope","rail_back_top","dovetail","sight_r"});
        for(auto slot:{0x630AA491u,0x3A998C68u,0xE1F87ABAu})
            pin(slot,{"flashlight","flashlight_torch","rail_front_side_1","rail_front_bot"});
        for(auto slot:{0x060DC09Eu,0xEC70EDE8u,0xE7D3C572u,0x959FE520u})
            pin(slot,{"frontgrip","fgrip","rail_front_bot"});
        pin(0x3AF92B85,{"muzzle","supp","muzzle_slide"});
        pin(0x39E4984E,{"scopemount","reflexmount","sight_r","railmount"});
        pin(0xE3B008EB,{"sight_r","rearsight","ironsight_r"});
        pin(0x3174EA58,{"sight_f","fsights"});
        pin(0xDA748070,{"mag"});pin(0x3C0DD756,{"stock","arstock"});
        pin(0x59F38E8E,{"magwell","mag"});pin(0xC7B6710C,{"magpull"});
        pin(0x36C77A12,{"railmount"});pin(0xEB920A0A,{"follower"});
#ifdef MANGO_MANAGER_STAGE
        for(auto slot:{0x1301CC6Fu,0x879E7EA8u,0x6A758E81u})
            if(!mesh.anchors.count(slot))pin(slot,{"rail_optics_2","scopemount","railmount","reflexmount","rail"});
        for(auto slot:{0x630AA491u,0x3A998C68u,0xE1F87ABAu})
            if(!mesh.anchors.count(slot))pin(slot,{"rail_back_bot","siderail","frontrail","frail",
                                                   "frontgrip","underslung","handguard"});
        pin(0x1D2FEDF7,{"shellsaddle"});
#endif
    }
    const bool assembled=std::any_of(pieces.begin()+1,pieces.end(),[](auto& p){return p.mounted;});
    for(size_t i=assembled?1:0;i<pieces.size();++i)if(pieces[i].mounted) {
        unsigned color=i<2?paint:0x333941;
        if(i)for(auto m=firstMount(list.pieces[0]);m!=std::end(mounts) && m->base==list.pieces[0];++m){
            if(m->mesh!=list.pieces[i])continue;
            std::string_view label=m->label;
            if(label=="Receiver" || label=="Frame")color=paint;
            else if(label.find("grip")!=label.npos || label=="Grip" || label=="Stock")color=0x25282B;
            else if(label=="Bolt" || label=="Trigger" || label=="Slide")color=0x575F68;
            else if(label=="Magazine" || label=="Handguard")color=0x393F44;
            else if(label=="Barrel" || label=="Muzzle" || label=="Suppressor")color=0x292E32;
            else color=0x282D34;
            break;
        }
        auto begin=mesh.faces.size();
        pieces[i].draw(mesh,color,car);
        if(annotate && i && begin<mesh.faces.size()){
            Vec center{};
            double total=0;
            for(size_t j=begin;j<mesh.faces.size();++j){
                const auto& f=mesh.faces[j];
                center=center+(f.a.p+f.b.p+f.c.p)*(f.area/3.f);
                total+=f.area;
            }
            if(total>0)for(auto m=firstMount(list.pieces[0]);m!=std::end(mounts) && m->base==list.pieces[0];++m){
                if(m->mesh==list.pieces[i])mesh.anchors[m->socket]=center*(1.f/float(total));
            }
        }
        if(int(i)==highlight){
            for(auto j=begin;j<mesh.faces.size();++j){
                // Subtle warm edge cue, retaining the underlying finish.
                unsigned c=mesh.faces[j].color;
                mesh.faces[j].color=(((3*((c>>16)&255)+185)/4)<<16) |
                    (((3*((c>>8)&255)+128)/4)<<8) | ((3*(c&255)+61)/4);
                mesh.faces[j].gloss=103;
            }
        }
    }
    return !mesh.faces.empty();
}

// Lay inventory on the counter with the narrowest dimension upright.
// For vehicles, preserve the game's right, forward and up axes.
struct Orientation {
    bool car; int longest,thin;
    Vec map(Vec p)const {
        if(car)return {p.x,p.z,-p.y};
        float a[]={p.x,p.y,p.z};
        return {a[longest],a[thin],-a[3-longest-thin]};
    }
};
inline bool sample(Mesh& mesh,bool car,mango_scene::Model& model,bool preserveFaces=false) {
    auto range=mesh.high-mesh.low,center=(mesh.low+mesh.high)*.5f;
    if(!(mesh.area>0 && range.valid()))return false;
    float lengths[]={range.x,range.y,range.z};
    auto axes=std::minmax_element(lengths,lengths+3);
    Orientation orient{car,int(axes.second-lengths),int(axes.first-lengths)};
    Vec d=orient.map(range);
    float span=*axes.second;
    if(!(span>.001f))return false;
    const auto target=std::clamp(mesh.area*340.*340./(span*span),140000.,480000.);
    const auto rate=target/mesh.area;
    float density=std::clamp(float(std::sqrt(rate)*span),140.f,600.f);
    model.anchors.clear();
    for(auto& entry:mesh.anchors){
        const auto p=orient.map(entry.second-center)*(1.f/span);
        if(p.valid())model.anchors.push_back({entry.first,p.x,p.y,p.z});
    }
    auto& out=model.data;
    out.clear();
    if(!preserveFaces)out.reserve(size_t(target+1)*mango_scene::stride);
    // Keep triangles for every archived model, including ordinary list previews.
    model.highDetail=mesh.highDetail;
    model.triangles=preserveFaces;
    model.coat={};
    if(preserveFaces && !mesh.maps.empty()){
        model.coat.maps=std::move(mesh.maps);
        model.coat.faces.reserve(mesh.faces.size());
    }
    if(model.triangles)out.resize(mesh.faces.size()*3*mango_scene::stride);
    auto* write=out.data();
    double quota=.5;
    float offset=.5f;
    for(const auto& f:mesh.faces) {
        if(model.triangles){
            if(!model.coat.maps.empty()){
                mango_scene::FinishFace tri{f.a.uv,f.b.uv,f.c.uv,f.map};
                if(f.map){
                    const float u=tri.b.u-tri.a.u,v=tri.b.v-tri.a.v,s=tri.c.u-tri.a.u,t=tri.c.v-tri.a.v;
                    const float det=u*t-v*s;
                    if(std::abs(det)>1.e-12f){
                        const auto e=orient.map(f.b.p-f.a.p),g=orient.map(f.c.p-f.a.p);
                        const auto x=(e*t-g*v).unit()*(det<0?-127.f:127.f);
                        const auto y=(g*u-e*s).unit()*(det<0?-127.f:127.f);
                        tri.tx=int8_t(x.x);tri.ty=int8_t(x.y);tri.tz=int8_t(x.z);
                        tri.bx=int8_t(y.x);tri.by=int8_t(y.y);tri.bz=int8_t(y.z);
                    }else if(!car)tri.map=0;
                    // A point or line in the vehicle UV atlas has no tangent
                    // frame. Keep its colour and roughness. Zero tangents
                    // disable only the normal perturbation.
                }
                model.coat.faces.push_back(tri);
            }
            for(const auto* vertex:{&f.a,&f.b,&f.c}){
                const Vec p=orient.map(vertex->p-center)*(60000.f/span);
                const Vec n=orient.map(vertex->n).unit()*127.f;
                const mango_scene::Sample v{int16_t(p.x),int16_t(p.y),int16_t(p.z),
                    int8_t(n.x),int8_t(n.y),int8_t(n.z),
                    uint8_t(f.color>>16),uint8_t(f.color>>8),uint8_t(f.color),f.gloss};
                std::memcpy(write,&v,mango_scene::stride);
                write+=mango_scene::stride;
            }
            continue;
        }
        quota+=f.area*rate;
        const int count=int(quota);
        quota-=count;
        for(int i=0;i<count;++i) {
            // Equal-area strata with a golden-ratio step along each edge.
            offset+=.618034f;if(offset>1)offset-=1;
            float t=std::sqrt((i+.5f)/count),u=1-t,v=offset*t,w=t-v;
            Vec p=orient.map(f.a.p*u+f.b.p*v+f.c.p*w-center)*(60000.f/span);
            Vec n=orient.map(f.a.n*u+f.b.n*v+f.c.n*w).unit()*127.f;
            mango_scene::Sample s{int16_t(p.x),int16_t(p.y),int16_t(p.z),
                int8_t(n.x),int8_t(n.y),int8_t(n.z),
                uint8_t(f.color>>16),uint8_t(f.color>>8),uint8_t(f.color),f.gloss};
            const auto* bytes=reinterpret_cast<const uint8_t*>(&s);
            out.insert(out.end(),bytes,bytes+mango_scene::stride);
        }
    }
    model.h={{'M','N','G','3'},car?1u:2u,std::abs(d.x),std::abs(d.y),std::abs(d.z),
             density,uint32_t(out.size()/mango_scene::stride)};
    if(car)model.fitted=mango_scene::FlightCamera::fit(model.h,out);
    return !out.empty();
}
inline bool load(mango_scene::Model& model,const std::wstring& key,bool car,
                 unsigned paint,unsigned trim) {
    auto listing=request(key);
    if(!listing || root().empty())return false;
    Mesh mesh;
    Listing assembly=*listing;
    int highlight=-1;
    auto kit=key.find(L"\\kit_");
    if(kit!=key.npos) {
        auto sep=key.find(L'\\',kit+5);
        if(car || sep==key.npos || !customize(assembly,std::wstring_view(key).substr(kit+5,sep-kit-5),&highlight))return false;
    }
    if(!build(mesh,root(),assembly,car,paint,trim,highlight,kit!=key.npos) ||
       !sample(mesh,car,model,true))return false;
    model.key=key;
    return true;
}
} // namespace mango_native
