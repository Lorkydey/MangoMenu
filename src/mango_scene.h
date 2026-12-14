#pragma once
#include "mango_studio.h"
#include <cstdint>
#include <fstream>
#include <limits>
#include <cstring>

// MNG3 stores surface samples, not game resources. All coordinates use metres.
// The UI reads the fixed header only. Decoding and projection stay on the
// overlay thread. A stopped camera has the same cost as a cached PNG.
namespace mango_scene {
using mango_studio::Pixel;
using mango_studio::channel;
using mango_studio::sat;
constexpr int W=800, H=440, N=W*H, angles=36, zooms=4;
struct Header {
    char magic[4];
    uint32_t room;
    float x,y,z,density;
    uint32_t count;
    float span() const { return std::max({x,y,z}); }
};
struct Sample {
    int16_t x,y,z;
    int8_t nx,ny,nz;
    uint8_t r,g,b,gloss;
};
static_assert(sizeof(Header)==28,"MNG3 header");
constexpr int stride=13;
inline bool header(std::ifstream& in,Header& h) {
    if(!in.read(reinterpret_cast<char*>(&h),sizeof h) || std::memcmp(h.magic,"MNG3",4) ||
       (h.room!=1 && h.room!=2) || !h.count || h.count>1900000 ||
       !(h.x>0 && h.x<=300 && h.y>0 && h.y<=300 && h.z>0 && h.z<=300 &&
         h.density>=64 && h.density<=2048)) return false;
    in.seekg(0,std::ios::end);
    if(in.tellg()!=std::streamoff(sizeof h+h.count*stride)) return false;
    in.seekg(sizeof h);
    return bool(in);
}
inline bool inspect(const std::wstring& path,Header& h) {
    std::ifstream in(path,std::ios::binary);
    return header(in,h);
}
inline bool scenePath(const std::wstring& file) {
    std::wstring p=file;
    std::replace(p.begin(),p.end(),L'/',L'\\');
    return p.size()>4 && p.compare(p.size()-4,4,L".m3d")==0 &&
        p.find(L"\\MangoMenu\\gallery\\3d\\")!=p.npos && p.find(L"..")==p.npos;
}
struct Color {
    float r=0,g=0,b=0;
    Color operator*(float v) const {return {r*v,g*v,b*v};}
    Color operator+(Color q) const {return {r+q.r,g+q.g,b+q.b};}
    Pixel pixel() const {return {channel(b),channel(g),channel(r),255};}
};
inline float fract(float x){return x-std::floor(x);}
inline float sq(float v){return v*v;}
inline float fall(float d){return 1.f/(1.f+d*d);}
inline float noise(int x,int y){
    uint32_t k=uint32_t(x)*0xd4712b71u+uint32_t(y)*0xe791d1b3u;
    k=(k^(k>>13))*0x97833143u;
    return int(k>>24)/255.f-.5f;
}
inline Color mix(Color a,Color b,float t){t=sat(t);return a*(1-t)+b*t;}

// Skylights, ribs, sliding doors and a painted circular parking bay.
// Floor coordinates are perspective-correct. The lens stays fixed as the
// turntable moves, so the floor and its contact patch don't spin together.
inline float windowLight(int x){return 1.f-std::abs(fract((x+40)/80.f)-.5f);}
inline Color hangar(int x,int y) {
    float u=x-399.5f;
    float side=std::abs(u);
    float v=y-154.f;
    float light=fall(u/230);
    const Color cold{138,202,240}, amber{252,148,48};
    float edge=side*.035f;
    float rib=std::abs(fract((u+40)/80.f)-.5f);
    Color col;
    if(v<edge) {
        float s=y-edge;
        float window=std::abs(fract((u+40)/80.f)-.5f);
        col=Color{37,49,60}*(.73f+.22f*light+.17f*fract(x/5.f));
        if(s<38) {
            float t=(38-s);
            float cross=std::abs(fract((u+t*1.35f)/92.f)-.5f);
            col=Color{32,43,56}*(.7f+.3f*light);
            if(cross<.047f || std::abs(fract((u-t*1.35f)/92.f)-.5f)<.043f || t<4)col=Color{11,20,30};
            if(t>14 && t<20 && window<.37f)col={221,249,255};
            col=col+cold*(.32f*fall((t-17)/8));
        } else {
            if(s<78 && s>43 && window<.46f) {
                col=mix({115,169,194},{227,241,247},(s-40)/40);
                if(int(s)%17==0 || x%20<2)col=col*.43f;
            }
            if(s>83 && s<87)col=amber*.9f;
            if(s>91 && s<95)col=col*.48f;
            if(rib>.452f || side>355)col=Color{12,23,30}*(1.f+fract(x/6.f)*.55f);
            if(s>91 && s<154 && side>333 && side<356) {
                col=std::fmod(s+side,17.f)>8 ? amber*.80f : Color{13,22,32};
            }
            if(side<4)col={233,250,255};
            col=col+cold*(.28f*fall((s-60)/19.f)+.40f*fall(u/16));
        }
        // Low service cabinets either side of the bay.
        if(side>286 && side<339 && v>edge-33 && v<edge) {
            col=Color{120,55,32}*(.68f+.2f*fract(v/7.f));
            if(int(v)%7==0 || v<edge-30)col={23,27,32};
        }
    } else {
        const float k=230.f/(y-64.f);
        float a=u*k,b=290.f*(1-k);
        float radius=std::sqrt(sq(a)+sq(b*2.15f));
        col=mix({34,42,49},{100,114,121},.32f+light*.61f-.001f*v);
        float joints=std::min(fract((a+95)/190),fract((b+55)/110));
        if(joints<.009f)col=col*.62f;
        if(std::abs(radius-277)<2.f || std::abs(radius-288)<1.f)col={192,178,132};
        if(std::abs(std::abs(a)-323)<4.f || (std::abs(a)<2 && radius>285))col=amber*.87f;
        if(std::abs(std::abs(a)-341)<10 && fract(b/18.f+a/45.f)<.48f)col=amber*.74f;
        if(std::abs(radius-269)<5 && std::abs(fract(std::atan2(b*2.15f,a)*12.73f)-.5f)<.043f)
            col={217,212,182};
        if(radius<274)col=col*.86f;
        float ripple=noise(x/6,y)*.15f+noise(x,y)*.12f;
        col=col+cold*((.16f+.15f*light+ripple)*fall(v/140.f)*(.48f+windowLight(x)));
        col=col+amber*((.15f+ripple*.5f)*fall((side-308)/32));
    }
    return col+cold*(.11f*fall((v+45)/70)*light);
}
// A shop counter with a pegboard back, parts drawers, walnut edge, graduated
// cutting mat, brass fasteners and warm task lighting.
inline Color counter(int x,int y) {
    float u=x-399.5f,v=y-66.f;
    float key=fall((u+75)/278.f);
    Color lamp{255,185,91};
    Color c;
    if(v<0) {
        c=Color{30,35,38}*(.85f+.38f*key);
        float hole=sq(x%13-6.f)+sq(y%13-5.f);
        if(hole<6)c=hole<4?Color{6,10,14}:Color{61,62,55};
        if(x<151 || x>621) {
            c=Color{94,48,31}*(.65f+.45f*fract(y/21.f));
            if(x%76<4 || y%21<3)c={19,18,19};
            if(x%76>21 && x%76<58 && y%21>6 && y%21<13)c={195,159,106};
        }
        if(y>54)c={21,17,14};
        if(y>61)c={255,220,165};
        return c+lamp*(.44f*fall((y-63)/10.f));
    }
    const float k=1.f/(1.f+(y-264.f)/920.f);
    float a=u*k,b=200.f*(1-k)*4.6f;
    float edge=std::max(std::abs(a)-341,std::abs(b+25)-146);
    float grain=noise(int(a/50),int(b*1.7f))*.13f+noise(int(a/6),int(b*3))*.055f;
    c=Color{124,72,41}*(.90f+.14f*std::sin(b*1.5f+2.f*std::sin(a*.01f+b*.1f))+grain);
    if(fract(b/53.f)<.025f)c=c*.49f;
    if(edge<5)c=c*.38f;
    if(edge<0) {
        c=mix({21,36,39},{47,75,77},.17f+key*.80f);
        float dx=std::abs(fract(a/21.f)-.5f),dy=std::abs(fract(b/21.f)-.5f);
        if(dx>.485f || dy>.485f)c=c+Color{13,19,17};
        if(std::abs(edge+8)<.85f)c={142,138,101};
        if(b>100 && edge<-8 && dx>.46f && b>(int((a+500)/21)%5==0?101:109))c={213,186,127};
        if(edge<-14 && std::abs(std::abs(a)-292)<.9f && std::abs(b+24)<5)c={235,168,67};
        if(edge<-14 && std::abs(std::abs(a)-292)<5 && std::abs(b+24)<.85f)c={235,168,67};
    }
    float nail=sq(std::abs(a)-362)+sq(std::abs(b+23)-130);
    if(nail<32)c=nail<11?Color{59,38,19}:Color{198,147,75};
    return c*(.79f+.25f*key)+lamp*(.45f*fall(v/23.f)+.12f*fall((a+230)/86.f)*key);
}
inline std::vector<Pixel> room(bool air) {
    std::vector<Pixel> image(N);
    for(int y=0;y<H;++y)for(int x=0;x<W;++x) {
        Color c=air?hangar(x,y):counter(x,y);
        float vignette=1.f-.26f*(sq((x-400)/400.f)+sq((y-220)/250.f));
        float n=noise(x,y)*(air?7.f:10.f);
        image[y*W+x]=(c*vignette+Color{n,n,n}).pixel();
    }
    return image;
}
inline void soften(std::vector<float>& src,std::vector<float>& tmp,int radius) {
    const float inv=1.f/(2*radius+1);
    for(int pass=0;pass<2;pass++) {
        const int pitch=pass?1:W, step=pass?W:1, len=pass?H:W;
        for(int i=0;i<(pass?W:H);i++){
            int base=i*pitch;
            float sum=0;
            for(int j=0;j<len+radius;j++){
                if(j<len)sum+=src[base+j*step];
                if(j>2*radius)sum-=src[base+(j-2*radius-1)*step];
                if(j>=radius)tmp[base+(j-radius)*step]=std::max(0.f,sum*inv);
            }
        }
        tmp.swap(src);
    }
}
struct Model {
    Header h{};
    std::vector<unsigned char> data;
    std::wstring key;
    bool load(const std::wstring& path) {
        if(path==key && !data.empty())return true;
        key.clear();
        std::ifstream in(path,std::ios::binary);
        if(!header(in,h))return false;
        data.resize(size_t(h.count)*stride);
        if(!in.read(reinterpret_cast<char*>(data.data()),data.size()))return false;
        key=path;
        return true;
    }
    bool project(int view,std::vector<Pixel>& output) const {
        if(view<0 || view>=angles*zooms || key.empty())return false;
        const bool air=h.room==1;
        const float span=h.span(), floor=-h.y*.5f/span;
        const float yaw=(air?-2.25f:-.18f)+(view%angles)*(6.2831853f/angles);
        const float tilt=air?.36f:1.13f;
        const float c=std::cos(yaw),s=std::sin(yaw),ct=std::cos(tilt),st=std::sin(tilt);
        float minX=2,maxX=-2,minY=2,maxY=-2;
        for(uint32_t i=0;i<h.count;i++) {
            Sample p{};std::memcpy(&p,data.data()+size_t(i)*stride,stride);
            float a=(p.x*c-p.z*s)/60000.f,b=((p.x*s+p.z*c)*st-p.y*ct)/60000.f;
            minX=std::min(minX,a);maxX=std::max(maxX,a);
            minY=std::min(minY,b);maxY=std::max(maxY,b);
        }
        const float zoom[]={1.f,1.26f,1.64f};
        // Last stop keeps the same metres per pixel across menu rows.
        const bool compare=view/angles==zooms-1;
        const float scale=compare ? (air?8.f:200.f)*span : std::min({(air?644.f:596.f)/std::max(.01f,maxX-minX),
              (air?297.f:235.f)/std::max(.01f,maxY-minY),995.f})*zoom[view/angles];
        const float cx=W*.5f-scale*(minX+maxX)*.5f;
        const float cy=compare && air ? 288.f+floor*scale*ct : (air?241.f:231.f)-scale*(minY+maxY)*.5f;
        const int size=std::clamp(int(std::ceil(scale*1.29f/h.density)),2,5);
        static const auto hangarImage=room(true), shopImage=room(false);
        output=air?hangarImage:shopImage;
        std::vector<float> z(N,-4.f),shadow(N),contact(N),tmp(N);
        std::vector<uint32_t> visible(N);
        const float k=scale/60000.f;
        for(uint32_t i=0;i<h.count;i++) {
            Sample p{};std::memcpy(&p,data.data()+size_t(i)*stride,stride);
            float right=p.x*c-p.z*s, nearZ=p.x*s+p.z*c;
            float px=cx+right*k,py=cy+(nearZ*st-p.y*ct)*k;
            const float depth=(nearZ*ct+p.y*st)/60000.f;
            float dist=std::max(0.f,p.y*k-floor*scale);
            int sx=int(px+dist*.43f),sy=int(py+dist*(ct+st*.32f));
            int ax=int(px),ay=int(py+dist*ct);
            if(sx>=0 && sx<W-1 && sy>=0 && sy<H-1){
                int j=sy*W+sx;
                shadow[j]=shadow[j+1]=shadow[j+W]=shadow[j+W+1]=1;
            }
            if(ax>=0 && ax<W && ay>=0 && ay<H) {
                int j=ay*W+ax;
                contact[j]=std::max(contact[j],fall(dist/(air?23.f:17.f)));
            }
            int x0=int(px)-size/2,y0=int(py)-size/2;
            if(x0<0 || x0>W-size || y0<0 || y0>H-size)continue;
            for(int dy=0;dy<size;dy++)for(int dx=0;dx<size;dx++){
                int j=(y0+dy)*W+x0+dx;
                if(depth>z[j]){z[j]=depth;visible[j]=i;}
            }
        }
        soften(shadow,tmp,air?9:5); soften(shadow,tmp,air?7:4);
        soften(contact,tmp,4);soften(contact,tmp,3);
        for(int j=0;j<N;j++) {
            if(z[j]<-3){
                Pixel p=output[j];
                output[j]=(Color{float(p.r),float(p.g),float(p.b)}*
                    std::max(.085f,1.f-.63f*shadow[j]-.8f*contact[j])).pixel();
                continue;
            }
            Sample p{};std::memcpy(&p,data.data()+size_t(visible[j])*stride,stride);
            float nx=(p.nx*c-p.nz*s)/127.f,n=(p.nx*s+p.nz*c)/127.f;
            float ny=n*st-p.ny*ct/127.f,nz=n*ct+p.ny*st/127.f;
            if(nz<0) {nx=-nx;ny=-ny;nz=-nz;}
            float diffuse=sat(-.52f*nx-.73f*ny+.46f*nz);
            float cool=sat(.76f*nx-.62f*ny+.18f*nz);
            float warm=sat(-.8f*nx-.42f*ny-.43f*nz);
            float rim=sq(1-sat(nz));
            float gloss=p.gloss/255.f;
            float ry=-2*ny*nz;
            float strip=fall((ry-.52f-.22f*nx)*28)+.66f*fall((ry-.86f)*28);
            float spec=sat(-.31f*nx-.44f*ny+.84f*nz);
            spec=sq(sq(sq(sq(sq(spec)))));
            float occlusion=1;
            for(int d:{4,13,4*W,13*W})for(int off:{-d,d})
                if(j+off>=0 && j+off<N && (z[j+off]-z[j])*scale>(d%W?d:d/W)*1.28f)occlusion-=.043f;
            float sheen=gloss*(spec*.75f+strip*(air?.59f:.23f))+.09f*rim;
            Color base{float(p.r),float(p.g),float(p.b)};
            Color color=base*(.48f+diffuse*.74f+cool*.26f)+
                Color{238,157,72}*(warm*(.22f+.4f*gloss))+
                Color{174,222,255}*(sheen+.11f*sq(cool));
            output[j]=(color*occlusion).pixel();
        }
        // Blend isolated bright samples on edges without smearing panel detail.
        for(int j=W+1;j<N-W-1;++j) {
            if(z[j]<-3)continue;
            const auto& p=output[j];
            const Pixel a=output[j-1],b=output[j+1],d=output[j-W],e=output[j+W];
            int l=(a.g+b.g+d.g+e.g)/4;
            if(std::abs(l-p.g)<52)continue;
            output[j]={uint8_t((4*p.b+a.b+b.b+d.b+e.b)/8),
                       uint8_t((4*p.g+a.g+b.g+d.g+e.g)/8),
                       uint8_t((4*p.r+a.r+b.r+d.r+e.r)/8),255};
        }
        return true;
    }
};
} // namespace mango_scene
