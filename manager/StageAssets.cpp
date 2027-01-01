// Read one catalog selection into a bounded, transient WebGL vertex buffer.
// The workbench and Manager share the same assembly and material reader.
#define MANGO_MANAGER_STAGE
#include "../src/mango_native.h"
#include <objbase.h>
#include <array>
#include <memory>
#include <mutex>

namespace {
using namespace mango_native;
std::mutex reader;
constexpr uint32_t limit=46*1024*1024;
struct Header {
    uint32_t version,vertices,anchors,batches,similar;
};
struct Point {uint32_t slot; Vec point;};
struct Batch {uint32_t start,count,width,height,kind;};
constexpr unsigned side(unsigned n){return n>256?256:n;}
// Downsample only oversize dimensions. Preserve the gloss and tangent
// channels along with RGB so fine detail remains stable during rotation.
void materialPixels(const mango_scene::FinishMap& map,uint8_t* output){
    const unsigned w=side(map.w),h=side(map.h),sx=map.w/w,sy=map.h/h;
    const unsigned samples=sx*sy;
    auto normals=output+w*h*4;
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        const auto src=map.at(x*sx,y*sy);
        const size_t j=y*w+x;
        if(samples==1){
            std::memcpy(output+j*4,src,4);
            std::memcpy(normals+j*2,src+4,2);
            continue;
        }
        for(unsigned c=0;c<6;++c){
            unsigned sum=0;
            for(unsigned dy=0;dy<sy;++dy)for(unsigned dx=0;dx<sx;++dx)
                sum+=src[6*(dy*map.w+dx)+c];
            uint8_t average=uint8_t((sum+samples/2)/samples);
            if(c<4)output[j*4+c]=average;else normals[j*2+c-4]=average;
        }
    }
}
struct Packed {
    int16_t position[3];
    int8_t normal[3];
    uint8_t rgb[3],gloss,reserved[3];
    float u,v;
};
static_assert(sizeof(Header)==20 && sizeof(Point)==16 && sizeof(Batch)==20 &&
              sizeof(Packed)==24 && offsetof(Packed,u)==16);

bool plain(const fs::path& path,bool dir) {
    auto attr=GetFileAttributesW(path.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES &&
        !(attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DEVICE)) &&
        bool(attr&FILE_ATTRIBUTE_DIRECTORY)==dir;
}
bool local(const fs::path& path) {
    auto type=GetDriveTypeW(path.c_str());
    return type==DRIVE_FIXED || type==DRIVE_REMOVABLE;
}

// Clothing material pages are not part of the gallery cache. A few soft
// colour masks on the lead's face keep the expression legible at desk size.
unsigned portrait(Vec p,unsigned color,bool male){
    if(p.y>-.073f || p.z<.49f)return color;
    const float x=std::abs(p.x),z=p.z-(male?.703f:.602f);
    auto blend=[&](unsigned target,float u,float v){
        const float distance=u*u+v*v;
        const float strength=1.f/(1.f+distance*distance);
        auto channel=[&](int bit){
            float a=float((color>>bit)&255),b=float((target>>bit)&255);
            return unsigned(a+(b-a)*strength+.5f)<<bit;
        };
        color=channel(16)|channel(8)|channel(0);
    };
    if(color==0xCFC6BA)blend(0x342A26,(x-(male?.031f:.030f))/.0063f,z/.0063f);
    else {
        blend(0x56372B,(x-.032f)/.019f,(z-.015f+.18f*std::abs(x-.032f))/.0041f);
        blend(male?0xB0765E:0xA65952,x/.020f,(z+(male?.068f:.063f))/.006f);
    }
    return color;
}

// Use a side elevation, with the short axis facing the viewer. Keep the
// native weapon axes stable when changing the magazine, barrel or optic.
struct Camera {
    Vec center;
    float span;
    int x,y,z,actor;
    Vec orient(Vec p)const {
        const float v[]={p.x,p.y,p.z};
        return {v[x],v[y],-v[z]};
    }
    Vec point(Vec p)const {return orient(p-center)*(1.f/span);}
    Packed pack(Vertex v,const Face& f)const {
        const Vec a=point(v.p)*60000.f,b=orient(v.n).unit()*127.f;
        const unsigned color=actor && !(f.color>>24)?portrait(v.p,f.color,actor==1):f.color;
        return {{int16_t(a.x),int16_t(a.y),int16_t(a.z)},
                {int8_t(b.x),int8_t(b.y),int8_t(b.z)},
                {uint8_t(color>>16),uint8_t(color>>8),uint8_t(color)},
                f.gloss,{uint8_t(f.color>>24)},v.uv.u,v.uv.v};
    }
};

void* encode(const Mesh& mesh,bool similar,bool fixedAxes,int& byteCount,int actor=0) {
    auto range=mesh.high-mesh.low;
    if(!range.valid() || mesh.faces.empty())return nullptr;
    float lengths[]={range.x,range.y,range.z};
    auto axes=std::minmax_element(lengths,lengths+3);
    int longest=int(axes.second-lengths),thin=int(axes.first-lengths);
    if(*axes.second<.001f || longest==thin)return nullptr;
    Camera camera{(mesh.low+mesh.high)*.5f,*axes.second,0,2,1,actor};
    if(!fixedAxes){
        camera.x=longest;camera.y=3-longest-thin;camera.z=thin;
    }
    const size_t count=mesh.faces.size()*3;
    size_t base=sizeof(Header)+sizeof(Point)*mesh.anchors.size()+sizeof(Packed)*count;
    if(base+sizeof(Batch)>limit)return nullptr;
    std::vector<uint32_t> sizes(1+mesh.maps.size());
    for(const auto& f:mesh.faces)sizes[f.map]+=3;
    size_t bytes=base;
    uint32_t groups=0;
    for(size_t i=0;i<sizes.size();++i)if(sizes[i]){
        ++groups;
        bytes+=sizeof(Batch);
        if(i)bytes+=side(mesh.maps[i-1].w)*side(mesh.maps[i-1].h)*6;
    }
    // A very large set of finishes must not prevent a geometry preview.
    const bool flat=bytes>limit;
    if(flat){
        groups=1;bytes=base+sizeof(Batch);
        sizes.assign(1,uint32_t(count));
    }
    std::vector<uint32_t> offsets(sizes.size());
    std::unique_ptr<void,decltype(&CoTaskMemFree)> memory(CoTaskMemAlloc(bytes),CoTaskMemFree);
    if(!memory)return nullptr;
    auto header=static_cast<Header*>(memory.get());
    *header={1,uint32_t(count),uint32_t(mesh.anchors.size()),groups,uint32_t(similar)};
    auto anchor=reinterpret_cast<Point*>(header+1);
    for(const auto& entry:mesh.anchors)*anchor++={entry.first,camera.point(entry.second)};
    auto vertices=reinterpret_cast<Packed*>(anchor);
    auto out=reinterpret_cast<uint8_t*>(vertices+count);
    uint32_t first=0;
    for(size_t i=0;i<sizes.size();++i)if(sizes[i]){
        offsets[i]=first;
        Batch batch{first,sizes[i],0,0,0};
        auto dst=out+sizeof(Batch);
        if(i){
            const auto& map=mesh.maps[i-1];
            batch.width=side(map.w);batch.height=side(map.h);batch.kind=map.kind;
            materialPixels(map,dst);
            dst+=batch.width*batch.height*6;
        }
        std::memcpy(out,&batch,sizeof(batch));
        out=dst;first+=sizes[i];
    }
    for(const auto& face:mesh.faces){
        auto& next=offsets[flat?0:face.map];
        for(auto v:{&face.a,&face.b,&face.c})vertices[next++]=camera.pack(*v,face);
    }
    byteCount=int(bytes);
    return memory.release();
}
}

// No browser-supplied paths, offsets, shader IDs or mesh indices. Only
// inventory IDs accepted by GunDesk are translated to catalog model IDs.
extern "C" __declspec(dllexport) void* MangoStageWeapon(
    const wchar_t* game,const wchar_t* id,const wchar_t* kit,int* bytes) noexcept {
    if(!bytes)return nullptr;
    *bytes=0;
    try{
        if(!game || !id || !kit || wcslen(id)!=8 || *kit!=L'-')return nullptr;
        const auto* base=find(std::wstring(L"items/")+id);
        if(!base || !base->count)return nullptr;
        Listing selection=*base;
        if(!customize(selection,kit))return nullptr;
        const auto dir=mango_game_paths::normalize(game,{});
        if(!mango_game_paths::localPair(dir,local,plain) || !Archive(dir,true) || !Archive(dir,false))
            return nullptr;
        // The optional material reader must use this installation's cache.
        // Leave it disabled when even a single path component is redirected.
        std::lock_guard<std::mutex> lock(reader);
        const auto cache=legacyDir(dir);
        stageRoot=plain(cache.parent_path(),true) && plain(cache,true) && plain(cache/L"finishes.mmt",false)
            ?dir:fs::path{};
        if(!stageRoot.empty())usePreviewDir(cache);
        Mesh mesh;
        if(!build(mesh,dir,selection,false,0x444A50,0x888888,-1,true))return nullptr;
        return encode(mesh,base->similar,base->count>1,*bytes);
    }catch(...){return nullptr;}
}

namespace {
// Build 1.0.2.1 unencrypted, individually compressed resource pages in
// packs.rpf. Entries are references only. The first three cover the lead's
// head, eyes and arms. Other entries are one representative drawable for
// each garment or accessory type, independent of the selected fabric tint.
struct Garment { uint8_t zone,system,total; Block pages[3]; };
constexpr Garment jason[]={
    {0,1,2,{{3343077392,1536,3440},{3343078928,187598,524288}}},
    {0,1,2,{{3343761424,7068,15744},{3343768496,6985,19456}}},
    {0,1,2,{{2171846672,2177,5632},{2171848864,117277,262144}}},
    {1,1,3,{{3365081104,15345,29904},{3365096464,282777,524288},{3365379248,8493,9968}}},
    {2,1,3,{{3352592400,11379,23072},{3352603792,331419,589824},{3352935216,22582,26544}}},
    {3,1,2,{{3659038736,4089,9632},{3659042832,327926,720896}}},
    {4,1,2,{{1621635088,7244,16160},{1621642336,9910,47136}}},
    {5,1,3,{{3344506896,23796,61872},{3344530704,318443,589824},{3344849152,4391,8112}}},
    {6,1,2,{{1862074384,3384,7168},{1862077776,192638,393216}}},
    {7,1,3,{{3398357008,3251,8848},{3398360272,68741,196608},{3398429024,13547,21328}}},
    {8,1,3,{{4042723344,18004,41696},{4042741360,41082,65536},{4042782448,13927,24528}}},
    {9,1,3,{{2034098192,1966,5120},{2034100160,59170,262144},{2034159344,12176,14400}}},
    {10,1,2,{{3168301072,12877,32352},{3168313952,63458,131072}}},
    {11,1,3,{{4032954384,1910,5376},{4032956304,17110,65536},{4032973424,6174,27472}}},
    {12,1,2,{{1319968784,1279,3504},{1319970064,21715,39184}}},
    {13,1,2,{{3369848848,1333,3712},{3369850192,5403,18336}}},
    {14,1,3,{{2072215568,27013,65312},{2072242592,248564,458752},{2072491168,17585,29440}}},
    {15,1,2,{{3351932944,11303,23040},{3351944256,144620,327680}}},
    {16,1,3,{{3342147600,4042,9664},{3342151648,204848,524288},{3342356496,31980,42272}}},
};
constexpr Garment lucia[]={
    {0,1,2,{{3305754640,1538,3440},{3305756192,189033,524288}}},
    {0,1,2,{{3306438672,7019,15744},{3306445696,6844,18880}}},
    {0,1,2,{{2161987600,2133,5536},{2161989744,152966,327680}}},
    {1,1,3,{{3340005392,15950,34448},{3340021344,173725,327680},{3340195072,36248,61168}}},
    {2,1,3,{{3320750096,11099,23088},{3320761200,233895,393216},{3320995104,6408,7664}}},
    {3,1,2,{{3634991120,3455,8064},{3634994576,324324,720896}}},
    {4,1,2,{{1640792080,7182,16128},{1640799264,9460,46304}}},
    {5,1,3,{{3313397776,22199,57952},{3313419984,245461,458752},{3313665456,22210,38672}}},
    {6,1,2,{{1861369872,3434,7168},{1861373312,202118,393216}}},
    {7,1,3,{{3395555344,3209,8864},{3395558560,56256,131072},{3395614816,11866,18592}}},
    {8,1,3,{{4041605136,17040,41728},{4041622176,42025,65536},{4041664208,14865,26208}}},
    {9,1,2,{{2032554000,1985,5104},{2032556000,73857,327680}}},
    {10,1,3,{{3168170000,12864,32672},{3168182864,32966,65536},{3168215840,21698,41520}}},
    {11,1,3,{{4032827408,1929,5376},{4032829344,17660,65536},{4032847008,7088,27600}}},
    {12,1,3,{{1319198736,1547,4464},{1319200288,37247,65536},{1319237536,1555,1936}}},
    {13,1,2,{{3369631760,1336,3712},{3369633104,5543,18336}}},
    {14,1,3,{{2056908816,25165,61872},{2056933984,235692,458752},{2057169680,4337,6720}}},
    {15,1,3,{{3320217616,12818,29280},{3320230448,228008,458752},{3320458464,5492,9168}}},
    {16,1,3,{{3303874576,3439,8064},{3303878016,123615,262144},{3304001632,5018,6048}}},
};
enum Zone : uint8_t { Skin,Top,Jeans,Shoes,Hair,Jacket,Hat,Glasses,Mask,Headphones,
                      Necklace,Watch,Bracelet,Rings,Hoodie,Cargo,Boots };
constexpr unsigned palette[]={0xC98C6C,0xCAC9C2,0x435B78,0xBFB9AE,0x382820,0x554539,0x2D3540,
                             0x18202B,0x28272B,0x2C3036,0xC6A15C,0x394147,0x8B6A43,0xD6B466,
                             0x755D4C,0x535A50,0x624D3E};

bool unpack(std::ifstream& file,Block block,Bytes& bytes) {
    const auto at=bytes.size();
    bytes.resize(at+block.size);
    Bytes compressed(block.packed);
    if(!file.seekg(block.offset) || !file.read(reinterpret_cast<char*>(compressed.data()),block.packed))
        return false;
    return tinfl_decompress_mem_to_mem(bytes.data()+at,block.size,compressed.data(),block.packed,
                                      TINFL_FLAG_PARSE_ZLIB_HEADER)==block.size;
}

bool garment(std::ifstream& file,const Garment& item,Mesh& dst) {
    Bytes system,gpu;
    for(unsigned i=0;i<item.total;++i)
        if(!unpack(file,item.pages[i],i<item.system?system:gpu))return false;
    // The highest-detail drawable is stored under the character dictionary.
    // Lower levels share a bind pose and must not be drawn over the first.
    Page sys(system),gfx(gpu);
    auto root=sys.link(sys.link(48)),lod=sys.link(root+80);
    if(sys.u16(lod+8)!=1)return false;
    auto model=sys.link(sys.link(lod)),records=sys.link(model+8);
    auto count=sys.u16(model+16);
    if(!count || count>32 || !sys.has(records,count*8))return false;
    for(unsigned i=0;i<count;++i){
        auto record=sys.link(records+i*8)+8;
        auto vb=sys.buffer(sys.link(record),gfx);
        auto ib=sys.buffer(sys.link(sys.link(record+56)),gfx);
        if(!surface(dst,vb,ib,{},palette[item.zone],48))return false;
    }
    return !dst.faces.empty();
}

// The representative outfit is also used when an archive item is missing.
// Match the fitted reader's resting stance on this lower-detail path.
float poseWeight(float t){
    t=std::clamp(t,0.f,1.f);
    return t*t*(3-2*t);
}
void dressRotate(float& x,float& y,float& nx,float& ny,float a,float x0=0.f,float y0=0.f){
    const float s=std::sin(a),c=std::cos(a),dx=x-x0,dy=y-y0,normal=nx;
    x=x0+c*dx+s*dy;
    y=y0-s*dx+c*dy;
    nx=c*normal+s*ny;
    ny=c*ny-s*normal;
}
void pose(Vertex& v,bool male) {
    auto& p=v.p;auto& n=v.n;
    const float shoulder=male?.199f:.177f, top=male?.410f:.335f;
    if(std::abs(p.x)<=shoulder-.039f || p.z<=-.15f)return;
    const bool loaded=(p.x>0)==male;
    const float side=p.x>0?1.f:-1.f;
    p.x*=side;n.x*=side;
    const float elbow=male?.397f:.372f, y=male?-.005f:-.018f, z=male?.244f:.18f;
    const float along=(p.x-elbow)*.67f+(z-p.z)*.66f-(p.y-y)*.3f;
    const float bend=poseWeight((along+.091f)/.18f)*poseWeight((p.x-.245f)/.09f);
    // Keep the fallback in step with OutfitPreview.rs, including the torso mask.
    const float axis=(p.x-shoulder)*.77f+(top-p.z)*.64f;
    const float outside=poseWeight((p.x-shoulder+.039f)/.068f);
    const float arm=poseWeight((p.x-.225f)/(male?.075f:.054f));
    const float height=poseWeight((p.z-top+.191f)/.108f);
    const float weight=outside*poseWeight((axis+.065f)/.152f)*(arm+(1.f-arm)*height);
    if(weight==0.f){p.x*=side;n.x*=side;return;}
    const float flex=male?(loaded?-.370f:-.293f):(loaded?-.399f:-.246f);
    const float sweep=male?(loaded?-.081f:.146f):(loaded?-.015f:.216f);
    const float turn=male?(loaded?-.146f:-.107f):(loaded?-.125f:-.104f);
    const float drop=male?(loaded?.739f:.615f):(loaded?.711f:.580f);
    dressRotate(p.y,p.z,n.y,n.z,bend*flex,y,z);
    dressRotate(p.x,p.z,n.x,n.z,bend*sweep,elbow,z);
    dressRotate(p.x,p.y,n.x,n.y,bend*turn,elbow,y);
    dressRotate(p.x,p.z,n.x,n.z,drop*weight,shoulder,top);
    p.x*=side;n.x*=side;
}
void restWeight(Vertex& v,bool male){
    auto& p=v.p;auto& n=v.n;
    const float side=male?1.f:-1.f;
    const float leg=poseWeight((-p.z-.10f)/.75f);
    const float across=2.f*poseWeight((side*p.x+.07f)/.14f)-1.f;
    const float chest=poseWeight((p.z+.05f)/.53f);
    const float head=poseWeight((p.z-(male?.44f:.36f))/.114f);
    const float knee=2.f*leg*(1.f-leg)*(1.f-across);
    const float twist=.120f-.22f*chest+.15f*head+(.102f*across-.13f)*leg;
    dressRotate(p.x,p.y,n.x,n.y,-side*twist);
    p.x+=side*((male?.056f:.068f)*(1.f-leg)-.056f*chest+.012f*knee);
    p.y+=across*leg*(male?.115f:.106f)-.052f*knee;
    dressRotate(p.x,p.z,n.x,n.z,side*(.13f*head-.086f*chest),0.f,.4f);
}

// Some skinned drawables provide only geometric face normals. Weld normals
// at coincident vertices without pulling the lip and eyelid seams together.
void smoothSkin(Mesh& mesh){
    auto key=[](Vec p){return std::array<int,3>{int(p.x*20000),int(p.y*20000),int(p.z*20000)};};
    std::map<std::array<int,3>,Vec> sum;
    for(auto& face:mesh.faces)
        for(auto* v:{&face.a,&face.b,&face.c}){
            auto& at=sum[key(v->p)];
            at=at+v->n*std::sqrt(face.area);
        }
    for(auto& face:mesh.faces)
        for(auto* v:{&face.a,&face.b,&face.c}){
            auto avg=sum[key(v->p)].unit();
            if(avg.dot(v->n)>.35f)v->n=(v->n*.15f+avg*.85f).unit();
        }
}

void dress(Mesh& dst,Mesh& part,bool male,unsigned index,uint8_t zone) {
    const auto skin=male?0xCA9374u:0xBE825Fu;
    if(zone==Skin || zone==Hair)smoothSkin(part);
    // The watch uses local coordinates. Its strap axis follows the forearm.
    const Vec origin=male?Vec{-.55f,-.135f,.11f}:Vec{-.51f,-.156f,.045f};
    const Vec x=Vec{-.50f,-.42f,-.76f}.unit();
    const Vec y=Vec{0,0,1}.cross(x).unit();
    const Basis watch{x,y,x.cross(y),origin};
    for(auto f:part.faces){
        const Vec middle=(f.a.p+f.b.p+f.c.p)*(1.f/3);
        unsigned color=palette[zone];
        uint8_t gloss=zone>=Necklace && zone<=Rings?170:zone==Glasses?215:38;
        if(zone==Skin){
            color=skin;
            if(index==1){color=0xCFC6BA;gloss=132;}
        }
        // Keep only the hair silhouette of the matching cinematic head.
        if(zone==Hair){
            const float top=middle.z-(male?.703f:.602f);
            const float forehead=std::clamp((middle.y+.06f)*.65f,0.f,.107f);
            if(top<.053f-forehead && !(middle.y>.074f && top>-.11f))continue;
        }
        if((zone==Shoes || zone==Boots) && middle.z<-.982f)color=0x343338;
        if(zone==Glasses && middle.y<-.097f)color=0x293742;
        for(auto* v:{&f.a,&f.b,&f.c}){
            // Give the untucked shirt room over either waistband.
            if(zone==Top && std::abs(v->p.x)<.24f && v->p.z<.2f){
                float ease=std::clamp((.20f-v->p.z)*9.f,0.f,1.f);
                v->p.x*=1+.029f*ease;v->p.y*=1+.072f*ease;
            }
            if(zone==Watch){
                v->p=watch.apply((v->p+Vec{0,0,1})*1.14f);
                v->n=watch.rotate(v->n);
            }
            if(index==2 || zone==Top || zone==Jacket || zone==Hoodie ||
               zone==Watch || zone==Bracelet || zone==Rings)pose(*v,male);
            restWeight(*v,male);
        }
        dst.add(f.a,f.b,f.c,color|(unsigned(zone)<<24),gloss);
    }
}
}

extern "C" __declspec(dllexport) void* MangoStageOutfit(
    const wchar_t* game,int actor,int* bytes) noexcept {
    if(!bytes)return nullptr;
    *bytes=0;
    try{
        if(!game || (actor!=1 && actor!=2))return nullptr;
        const auto dir=mango_game_paths::normalize(game,{});
        if(!mango_game_paths::localPair(dir,local,plain) || !plain(dir/L"packs.rpf",false) ||
           !Archive(dir,true) || !Archive(dir,false))return nullptr;
        std::ifstream file(dir/L"packs.rpf",std::ios::binary|std::ios::ate);
        if(!file || file.tellg()!=4798213264LL)return nullptr;
        char magic[4];
        if(!file.seekg(0) || !file.read(magic,4) || std::memcmp(magic,"9FPR",4))return nullptr;
        const bool male=actor==1;
        const auto& items=male?jason:lucia;
        Mesh result;
        for(unsigned i=0;i<std::size(items);++i){
            Mesh part;
            if(!garment(file,items[i],part) || part.faces.size()>32000)return nullptr;
            dress(result,part,male,i,items[i].zone);
        }
        return encode(result,false,true,*bytes,actor);
    }catch(...){return nullptr;}
}

#include "VehicleStage.inc"
