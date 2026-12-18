#pragma once
// Local previews only. No extraction, persistent cache, game calls, or network.
// The script thread checks the installation and the small static index. Only
// the overlay thread reads a selected model, then reuses it across views.
#include "mango_scene.h"
#include "mango_catalog.h"
#include <windows.h>
#include <shellapi.h>
#include <cctype>
#include <filesystem>
#include <map>
#include <set>
#include <string_view>
#include "../third_party/miniz/miniz_tinfl.h"

namespace mango_native {
namespace fs=std::filesystem;
using Bytes=std::vector<uint8_t>;
inline const Listing* request(const std::wstring& key) {
    constexpr std::wstring_view token=L"\\MangoMenu\\gallery\\3d\\@game\\";
    auto i=key.find(token),end=key.rfind(L'\\');
    if(i==key.npos || end<=i+token.size() || !mango_scene::scenePath(key))return nullptr;
    auto id=key.substr(i+token.size(),end-i-token.size());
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
        if(!*this || !b.packed || !b.size || b.packed>2097152 || b.size>2097152 ||
           out.size()+b.size>4194304)return false;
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
    std::vector<fs::path> roots;
    wchar_t buf[32768];
    // The title selected for this launch takes priority over inherited paths.
    int argc=0;
    if(auto argv=CommandLineToArgvW(GetCommandLineW(),&argc)) {
        for(int i=1;i<argc;++i) {
            std::wstring arg=argv[i];
            if(arg==L"--game-dir" && i+1<argc)roots.emplace_back(argv[++i]);
            else if(arg.rfind(L"--game-dir=",0)==0)roots.emplace_back(arg.substr(11));
            else if(_wcsicmp(fs::path(arg).filename().c_str(),L"game_scarlett_master.exe")==0)
                roots.push_back(fs::path(arg).parent_path());
            else if(i>1 && !wcscmp(argv[i-1],L"run") && !arg.empty() && arg.front()!=L'-')roots.emplace_back(arg);
        }
        LocalFree(argv);
    }
    for(auto name:{L"LARP_GAME_DIR",L"VODKA_GAME_DIR"}) {
        DWORD n=GetEnvironmentVariableW(name,buf,DWORD(std::size(buf)));
        if(n && n<std::size(buf))roots.emplace_back(buf);
    }
    HMODULE self=nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&locate),&self);
    for(HMODULE m:{self,HMODULE(nullptr)}) {
        auto n=GetModuleFileNameW(m,buf,DWORD(std::size(buf)));
        if(n && n<std::size(buf))roots.push_back(fs::path(buf).parent_path());
    }
    std::error_code ec;
    roots.push_back(fs::current_path(ec));
    std::set<fs::path> tried;
    for(auto p:roots) {
        if(p.empty())continue;
        if(_wcsicmp(p.filename().c_str(),L"game_scarlett_master.exe")==0)p=p.parent_path();
        if(p.empty())continue;
        p=fs::absolute(p,ec).lexically_normal();
        if(ec || p.native().size()<3 || p.native()[1]!=L':' || GetDriveTypeW(p.root_path().c_str())==DRIVE_REMOTE)continue;
        for(int i=0;i<5 && !p.empty();++i,p=p.parent_path()) {
            if(!tried.insert(p).second)continue;
            if(Archive(p,false) && Archive(p,true))return p;
            if(p==p.root_path())break;
        }
    }
    return {};
}
inline const fs::path& root() {
    static const fs::path directory=locate();
    return directory;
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
struct Vertex { Vec p,n; };
struct Face { Vertex a,b,c; float area; unsigned color; uint8_t gloss; };
struct Mesh {
    std::vector<Face> faces;
    Vec low{300,300,300},high{-300,-300,-300};
    double area=0;
    void include(Vec p) {
        low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};
        high={std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};
    }
    void add(Vertex a,Vertex b,Vertex c,unsigned color,uint8_t gloss) {
        if(faces.size()>=220000 || !a.p.valid() || !b.p.valid() || !c.p.valid())return;
        auto normal=(b.p-a.p).cross(c.p-a.p);
        float size=normal.length()*.5f;
        if(size<1.e-12f)return;
        if(a.n.dot(a.n)<.2f)a.n=b.n=c.n=normal.unit();
        include(a.p);include(b.p);include(c.p);
        area+=size;faces.push_back({a,b,c,size,color,gloss});
    }
};
inline Vec oct(uint32_t n) {
    auto x=float(n&1023)/511.5f-1, y=float((n>>10)&1023)/511.5f-1;
    auto z=1.f-std::abs(x)-std::abs(y);
    auto fold=std::max(-z,0.f);
    return Vec{x-std::copysign(fold,x),y-std::copysign(fold,y),z}.unit();
}
inline bool surface(Mesh& dst,Page vb,Page ib,Basis frame,unsigned paint,uint8_t gloss) {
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
    std::vector<Vertex> vertices(count);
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
        vertices[i]={frame.apply(pos),smooth?frame.rotate(oct(vb.u32(normalStart+i*4))):Vec{}};
    }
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
        if(j==3)dst.add(vertices[ids[0]],vertices[ids[1]],vertices[ids[2]],paint,gloss);
    }
    return true;
}
struct Piece {
    Bytes system,gpu;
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
    void draw(Mesh& mesh,unsigned color,bool car)const {
        Page sys(system),gfx(gpu);
        std::set<const uint8_t*> done;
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
    static const std::map<std::string,std::string> alternatives={
        {"scope","rail_optics"},{"optic","rail_optics"},{"frontrail","handguard"},
        {"ironsights_r","ironsight_r"},{"ironsights_f","fsights"},
        {"suppressor","muzzle"},{"grip","rail_front_bot"},{"stock","arstock"}};
    for(size_t round=0;round<pieces.size();++round) {
        bool changed=false;
        for(auto& part:pieces)if(!part.mounted) {
            for(auto& bone:part.bones)if(bone.first.rfind("aap_",0)==0) {
                auto name=bone.first.substr(4);
                auto at=sockets.find(name);
                auto other=alternatives.find(name);
                if(at==sockets.end() && other!=alternatives.end())at=sockets.find(other->second);
                if(at==sockets.end())continue;
                mount(part,at->second.compose(bone.second));changed=true;break;
            }
        }
        if(!changed)break;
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
inline bool build(Mesh& mesh,const fs::path& dir,const Listing& list,bool car,unsigned paint,
                  unsigned trim) {
    if(!list.count || list.count>std::size(list.pieces))return false;
    std::vector<Piece> pieces(list.count);
    Archive levels(dir,false),data(dir,true);
    for(size_t i=0;i<pieces.size();++i) {
        if(list.pieces[i]>=std::size(parts))return false;
        const Part& part=parts[list.pieces[i]];
        if(!pieces[i].read(part.data?data:levels,part))return false;
    }
    if(car) {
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
    const bool assembled=std::any_of(pieces.begin()+1,pieces.end(),[](auto& p){return p.mounted;});
    for(size_t i=assembled?1:0;i<pieces.size();++i)if(pieces[i].mounted) {
        unsigned color=(i<2)?paint:((i%3)==0?0x414951:0x282E37);
        pieces[i].draw(mesh,color,car);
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
inline bool sample(const Mesh& mesh,bool car,mango_scene::Model& model) {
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
    auto& out=model.data;
    out.clear();out.reserve(size_t(target+1)*mango_scene::stride);
    double quota=.5;
    float offset=.5f;
    for(const auto& f:mesh.faces) {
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
    if(!build(mesh,root(),*listing,car,paint,trim) || !sample(mesh,car,model))return false;
    model.key=key;
    return true;
}
} // namespace mango_native
