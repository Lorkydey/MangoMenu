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

// Only used when a host cannot decode the embedded backdrop.
inline Color studio(int x,int y) {
    const float light=fall((x-330.f)/280.f)*fall((y-280.f)/145.f);
    return Color{29,33,40}+Color{67,70,72}*light;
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
        Color c=air?studio(x,y):counter(x,y);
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
                if(j>=radius)tmp[base+(j-radius)*step]=sum*inv;
            }
        }
        tmp.swap(src);
    }
}
// Orbit a fixed pivot. Samples use one model span as their unit, so distance
// and lens can stay independent of the model's heading.
struct FlightCamera {
    struct Hit {float x,y,depth,scale;};
    float st=0,ct=1,eye=1,focal=1,focus=0,cy=240;
    Hit project(float right,float y,float toward) const {
        const float v=y-focus, depth=toward*ct+v*st;
        const float scale=focal/std::max(.08f,eye-depth);
        return {W*.5f+right*scale,cy+(toward*st-v*ct)*scale,depth,scale};
    }
    static FlightCamera compare(const Header& h) {
        // Ground pivot, 100 m across at the pivot plane for every row.
        return {std::sin(.245f),std::cos(.245f),106.25f/h.span(),850.f,-.5f*h.y/h.span(),302.f};
    }
    static FlightCamera fit(const Header& h,const std::vector<unsigned char>& data) {
        const float t=sat((std::sqrt(h.span())-2.4f)/6.f);
        const float tilt=.22f, st=std::sin(tilt), ct=std::cos(tilt);
        const float f=810.f-50.f*t;
        const float side=f/(267.f+111.f*t), top=f/(163.f+36.f*t), bottom=f/(151.f+45.f*t);
        // Maximise the three frustum constraints over the circle swept by
        // each point. Fit once at load, without rescaling on every rotation.
        const float sideR=std::sqrt(ct*ct+side*side);
        const float topY=st+top*ct, topR=std::abs(ct-top*st);
        const float bottomY=st-bottom*ct, bottomR=ct+bottom*st;
        // Give even sparse samples enough clearance for the near plane.
        float eye=.65f;
        for(uint32_t i=0;i<h.count;i++) {
            Sample p{};std::memcpy(&p,data.data()+size_t(i)*stride,stride);
            const float r=std::sqrt(float(p.x)*p.x+float(p.z)*p.z)/60000.f,y=p.y/60000.f;
            eye=std::max({eye,st*y+sideR*r,topY*y+topR*r,bottomY*y+bottomR*r});
        }
        return {st,ct,eye,f,0,240.f-20.f*t};
    }
};
inline bool wideBay(const Header& h,int view) {
    return h.room==1 && (h.span()>=26.f || view/angles==zooms-1);
}

// Optical zoom crops the static environment about the same principal point.
inline void backdrop(std::vector<Pixel>& output,const std::vector<Pixel>& plate,float cy,float zoom) {
    if(zoom==1.f){output=plate;return;}
    output.resize(N);
    auto color=[](Pixel p){return Color{float(p.r),float(p.g),float(p.b)};};
    for(int y=0;y<H;++y){
        const float v=cy+(y-cy)/zoom;
        for(int x=0;x<W;++x){
            const float u=W*.5f+(x-W*.5f)/zoom;
            const Pixel* p=plate.data()+int(v)*W+int(u);
            output[y*W+x]=mix(mix(color(p[0]),color(p[1]),fract(u)),
                              mix(color(p[W]),color(p[W+1]),fract(u)),fract(v)).pixel();
        }
    }
}
struct Model {
    FlightCamera fitted{};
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
        if(h.room==1)fitted=FlightCamera::fit(h,data);
        key=path;
        return true;
    }
    bool project(int view,std::vector<Pixel>& output,const std::vector<Pixel>* plate=nullptr) const {
        if(view<0 || view>=angles*zooms || key.empty())return false;
        const bool air=h.room==1;
        const float span=h.span(), floor=-h.y*.5f/span;
        const int stop=view/angles;
        const bool compare=stop==zooms-1;
        const float zoom[]={1.f,1.26f,1.64f,1.f};
        const float yaw=(air?-2.40f:-.18f)+(view%angles)*(6.2831853f/angles);
        const float c=std::cos(yaw),s=std::sin(yaw);
        FlightCamera camera=air && compare ? FlightCamera::compare(h) : fitted;
        camera.focal*=zoom[stop];
        const float ct=air?camera.ct:std::cos(1.13f),st=air?camera.st:std::sin(1.13f);
        float scale=camera.focal/camera.eye, cx=0,cy=0;
        if(!air) {
            float minX=2,maxX=-2,minY=2,maxY=-2;
            for(uint32_t i=0;i<h.count;i++) {
                Sample p{};std::memcpy(&p,data.data()+size_t(i)*stride,stride);
                float a=(p.x*c-p.z*s)/60000.f,b=((p.x*s+p.z*c)*st-p.y*ct)/60000.f;
                minX=std::min(minX,a);maxX=std::max(maxX,a);
                minY=std::min(minY,b);maxY=std::max(maxY,b);
            }
            scale=compare ? 200.f*span : std::min({596.f/std::max(.01f,maxX-minX),
                  235.f/std::max(.01f,maxY-minY),995.f})*zoom[stop];
            cx=W*.5f-scale*(minX+maxX)*.5f;
            cy=231.f-scale*(minY+maxY)*.5f;
        }
        const int fixedSize=std::clamp(int(std::ceil(scale*1.29f/h.density)),2,5);
        const float groundStart=wideBay(h,view)?206.f:191.f;
        const float floorLine=camera.cy+(groundStart-camera.cy)*zoom[stop];
        if (air && plate && plate->size()==N) backdrop(output,*plate,camera.cy,zoom[stop]);
        else if (air) {
            static const auto fallback=room(true);
            output=fallback;
        } else {
            static const auto counterImage=room(false);
            output=counterImage;
        }
        std::vector<float> z(N,-4.f),shadow(N),contact(N),tmp(N);
        std::vector<uint32_t> visible(N);
        // Mirror samples across the actual floor. Only the points close
        // to the concrete contribute to its diffuse, low-contrast reflection.
        std::vector<float> bounce(air?N:0);
        const float k=scale/60000.f;
        for(uint32_t i=0;i<h.count;i++) {
            Sample p{};std::memcpy(&p,data.data()+size_t(i)*stride,stride);
            float right=p.x*c-p.z*s, nearZ=p.x*s+p.z*c;
            float px,py,depth,dist;
            int sx,sy,ax,ay,size=fixedSize;
            if(air) {
                const float y=p.y/60000.f, lift=std::max(0.f,y-floor);
                right/=60000.f;
                nearZ/=60000.f;
                const auto hit=camera.project(right,y,nearZ);
                px=hit.x;py=hit.y;depth=hit.depth;
                dist=lift*hit.scale;
                size=std::clamp(int(std::ceil(hit.scale*1.35f/h.density)),2,6);
                const auto foot=camera.project(right,floor,nearZ);
                const auto sun=camera.project(right+.65f*lift,floor,nearZ+.24f*lift);
                ax=int(foot.x);ay=int(foot.y);sx=int(sun.x);sy=int(sun.y);
                if(dist<100.f) {
                    const auto mirror=camera.project(right,2.f*floor-y,nearZ);
                    int rx=int(mirror.x),ry=int(mirror.y);
                    if(rx>=0 && rx<W && ry>floorLine && ry<H) {
                        const float reflect=fall(dist/33.f)*((p.r+p.g+p.b)/765.f-.49f);
                        auto& sample=bounce[ry*W+rx];
                        if(std::abs(reflect)>std::abs(sample))sample=reflect;
                    }
                }
            } else {
                px=cx+right*k;py=cy+(nearZ*st-p.y*ct)*k;
                depth=(nearZ*ct+p.y*st)/60000.f;
                dist=std::max(0.f,p.y*k-floor*scale);
                sx=int(px+dist*.43f);sy=int(py+dist*(ct+st*.32f));
                ax=int(px);ay=int(py+dist*ct);
            }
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
        soften(shadow,tmp,air?12:5); soften(shadow,tmp,air?9:4);
        soften(contact,tmp,4);soften(contact,tmp,3);
        if(air)soften(bounce,tmp,7);
        for(int j=0;j<N;j++) {
            if(z[j]<-3){
                Pixel p=output[j];
                float shade=1.f-.63f*shadow[j]-.8f*contact[j];
                if(air) {
                    const float ground=sat((float(j/W)-floorLine)/(22.f*zoom[stop]));
                    shade=1.f-ground*(.44f*shadow[j]+.94f*contact[j]-.42f*bounce[j]);
                }
                output[j]=(Color{float(p.r),float(p.g),float(p.b)}*std::max(.085f,shade)).pixel();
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
            if (air) {
                // Soft daylight from the high windows at left, warm glancing
                // highlights on the upper surfaces, darker undersides.
                const float sky=sat(-.68f*nx-.69f*ny+.24f*nz);
                const float top=sat(-.95f*ny+.30f*nz);
                const float reflection=gloss*(spec*.53f+strip*.27f);
                color=base*(.40f+sky*.54f+top*.24f+cool*.19f)+
                    Color{255,201,146}*(.26f*warm+.14f*sq(sky)*gloss)+
                    Color{203,221,238}*(reflection+.082f*rim+.075f*sq(cool));
            }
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
