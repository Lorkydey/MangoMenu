#pragma once
#include "mango_studio.h"
#include "mango_inspect.h"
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
constexpr int inspectionAngles=2*angles;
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
inline void soften(std::vector<float>& src,std::vector<float>& tmp,int radius,int width=W,int height=H) {
    const float inv=1.f/(2*radius+1);
    for(int pass=0;pass<2;pass++) {
        const int pitch=pass?1:width, step=pass?width:1, len=pass?height:width;
        for(int i=0;i<(pass?width:height);i++){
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
// Use the same perspective ray as FlightCamera::project. Over a flat
// window the reflected sky still varies with the position of the viewer.
inline Color vehicleSurface(Color base,uint8_t finish,float nx,float ny,float nz,
                            int pixel,float invFocal,const FlightCamera& camera) {
    const float sx=(W*.5f-.5f-pixel%W)*invFocal;
    const float sy=(camera.cy-.5f-pixel/W)*invFocal;
    const float inv=1.f/std::sqrt(1.f+sx*sx+sy*sy);
    const float nv=(nx*sx+ny*sy+nz)*inv;
    const float rx=2*nv*nx-sx*inv;
    const float up=(sy*inv-2*nv*ny)*camera.ct+(2*nv*nz-inv)*camera.st;
    const float edge=sq(1-sat(std::abs(nv)));
    // A broad skylight and a narrower shoulder highlight run across the
    // body. The ground reflects much less light than the overhead panels.
    const float sky=sat(up*1.35f+.24f);
    const float ceiling=fall((up-.59f+.24f*rx)*6.f);
    const float strip=fall((up-.29f-.13f*rx)*22.f);
    const float side=fall((rx-.64f-.10f*up)*15.f)*sat(.76f+up);
    const float horizon=fall((up+.20f-.19f*rx)*14.f);
    if(finish==249)
        return base*(.34f-.19f*edge)+Color{8,12,17}+
            Color{161,185,210}*(.19f*sky+.15f*ceiling+.22f*strip+.16f*side+.28f*edge+.08f*horizon);
    if(finish==248)
        return base*(.79f-.31f*edge)+Color{213,227,240}*(.12f*sky+.15f*ceiling+.28f*strip+.25f*side+.26f*edge);

    const float key=sat(-.68f*nx-.69f*ny+.24f*nz);
    const float top=sat(-.95f*ny+.30f*nz);
    const float fill=sat(.76f*nx-.62f*ny+.18f*nz);
    const float diffuse=.35f+.52f*key+.18f*top+.21f*fill;
    Color color;
    if(finish==202){
        const float roof=fall((up-.21f-.085f*rx)*21.f)*edge;
        color=base*diffuse+
            Color{216,230,245}*(.04f*sky+.11f*ceiling+.36f*strip+.25f*edge+.32f*roof+.095f*horizon)+
            Color{255,232,210}*(.185f*side+.035f*sq(key));
    }else{
        // Keep tread, upholstery and unpainted trim matte. Alloys reflect
        // both the brighter sky and the darker lower half of the room.
        const float gloss=finish/255.f;
        color=base*(diffuse+gloss*(.30f*sky-.17f))+
            Color{219,233,247}*(gloss*(.14f*ceiling+.38f*strip+.28f*side+.23f*edge+.15f*horizon)+.025f*fill);
    }
    // Compress all channels together so bright paint retains its hue.
    const float peak=std::max({color.r,color.g,color.b});
    if(peak>210.f){
        const float excess=peak-210.f;
        color=color*((210.f+45.f*excess/(45.f+excess))/peak);
    }
    return color;
}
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
// Distinct from legacy page-key angles. The three-digit file views stay
// backwards compatible. Encode a two-axis turntable in a bounded pose grid.
struct Turn {
    static constexpr int fine=50000;
    static constexpr int first=1000,steps=360,limit=65,end=first+steps*(2*limit+1);
    static_assert(end<fine && end+fine<100000);
    float a=1,b=0,pitch=0;
    // Continuous inspection uses the model centre as a fixed pivot. Tilt
    // around its long axis before orbiting so a long barrel never swings
    // through the top of the horizontal viewport and triggers a refit.
    bool live=false;
    float rollC=1,rollS=0;
    Turn(float yaw,float elevation):live(true){
        constexpr float rad=3.141592654f/180.f;
        a=std::cos(yaw*rad);b=std::sin(yaw*rad);
        rollC=std::cos(elevation*rad);rollS=std::sin(elevation*rad);
    }
    void rotate(float& x,float& y,float& z)const{
        const float side=rollC*y-rollS*z;
        z=rollS*y+rollC*z;
        y=side;apply(x,y);
    }
    float lens(float depth)const{
        // Mild perspective enlarges the near end without moving the camera.
        return live?1.f/std::max(.45f,1.f-.78f*depth):1.f;
    }
    static float framing(const Header& h){
        const float radius=std::sqrt(h.y*h.y+h.z*h.z);
        return std::min(684.f,264.f*h.span()/std::max(radius,.001f));
    }
    explicit Turn(int id){
        if(id<first || id>=end)return;
        id-=first;
        constexpr float step=6.283185307f/steps;
        a=std::cos((id%steps)*step);b=std::sin((id%steps)*step);
        pitch=(id/steps-limit)*step;
    }
    void apply(float& x,float& y)const{
        float right=x*a-y*b;
        y=x*b+y*a;x=right;
    }
};
struct Drag {
    static constexpr float horizontalGain=294.f,verticalGain=185.f,damping=9.4f;
    static float travel(float dt){return -std::expm1(-damping*dt)/damping;}
    float horizontal=0,vertical=0,vx=0,vy=0;
    int x=0,y=0;
    bool held=false,turned=false;
    void stop(){vx=vy=0;held=false;}
    void spin(float dx,float dy){
        horizontal=std::remainder(horizontal+dx,360.f);
        vertical=std::clamp(vertical+dy,-float(Turn::limit),float(Turn::limit));
        if(std::abs(vertical)>=Turn::limit)vy=0;
        turned=true;
    }
    void move(bool pressed,int u,int v,int height,float seconds=1.f/60){
        // Pixel motion is direct. Estimate release speed over ~40 ms. Integrate
        // exponential drag analytically so throws match at 30, 60 and 120 Hz.
        const float dt=std::clamp(seconds,.001f,.10f);
        if(pressed && !held)vx=vy=0;
        else if(pressed && height>0){
            float dx=float(u-x)*horizontalGain/height,dy=float(v-y)*verticalGain/height;
            const float weight=1-std::exp(-dt*32.f);
            vx+=weight*(std::clamp(dx/dt,-510.f,510.f)-vx);
            vy+=weight*(std::clamp(dy/dt,-300.f,300.f)-vy);
            if(dx||dy)spin(dx,dy);
        }else if(std::abs(vx)+std::abs(vy)>.6f){
            const float fall=std::exp(-damping*dt);
            const float step=travel(dt);
            spin(vx*step,vy*step);
            vx*=fall;vy*=fall;
        }else vx=vy=0;
        x=u;y=v;held=pressed;
    }
    int pose(int fallback)const{
        if(!turned)return fallback;
        return Turn::first+(Turn::limit+int(std::round(vertical)))*Turn::steps+
            (int(std::round(horizontal))+Turn::steps)%Turn::steps;
    }
};
// The display thread can sample the cursor in between game updates. The
// game owns the authoritative turn; prediction is never added back to it.
struct OrbitFrame {
    float yaw=0,pitch=0;
    bool fine=false;
    bool operator==(const OrbitFrame& o)const{return yaw==o.yaw && pitch==o.pitch && fine==o.fine;}
};
struct OrbitFilter {
    OrbitFrame frame;
    double last=-1,changed=-1,received=-1;
    float aimX=0,aimY=0;
    bool tick(const mango_inspect::Motion& cmd,double now,bool fresh,bool pointer,int x,int y){
        const bool start=last<0 || now<last || now-last>.25;
        if(start || fresh)received=now;
        const float dt=float(std::clamp(now-last,0.,.08));
        const float age=float(std::clamp(now-received,0.,.10));
        last=now;
        if(cmd.dragging && pointer && cmd.height>0){
            aimX=cmd.yaw+(float(x)-cmd.x)*Drag::horizontalGain/cmd.height;
            aimY=cmd.pitch+(float(y)-cmd.y)*Drag::verticalGain/cmd.height;
        }else if(!cmd.dragging || fresh || start){
            const float lead=cmd.dragging?0:Drag::travel(age);
            aimX=cmd.yaw+cmd.vx*lead;aimY=cmd.pitch+cmd.vy*lead;
        }
        aimX=std::remainder(aimX,360.f);
        aimY=std::clamp(aimY,-float(Turn::limit),float(Turn::limit));
        const float gap=std::remainder(aimX-frame.yaw,360.f);
        const float weight=1-std::exp(-dt*(cmd.dragging?91.f:63.f));
        const auto before=frame;
        if(start || (cmd.reset && !cmd.dragging) || std::abs(gap)<.009f)frame.yaw=aimX;
        else frame.yaw=std::remainder(frame.yaw+gap*weight,360.f);
        if(start || (cmd.reset && !cmd.dragging) || std::abs(aimY-frame.pitch)<.009f)frame.pitch=aimY;
        else frame.pitch+=(aimY-frame.pitch)*weight;
        const bool moving=frame.yaw!=before.yaw || frame.pitch!=before.pitch;
        if(start || moving)changed=now;
        frame.fine=now-changed>=.135 && !cmd.dragging;
        return cmd.dragging || !frame.fine;
    }
};
#include "mango_finish.inc"
#include "mango_inspect_mesh.inc"
struct Model {
    unsigned finishGeneration=0;
    bool triangles=false,highDetail=false;
    FlightCamera fitted{};
    Header h{};
    std::vector<unsigned char> data;
    Coatings coat;
    std::wstring key;
    std::vector<mango_inspect::Anchor> anchors;
    bool load(const std::wstring& path) {
        if(path==key && !data.empty())return true;
        key.clear();anchors.clear();triangles=highDetail=false;coat={};
        std::ifstream in(path,std::ios::binary);
        if(!header(in,h))return false;
        data.resize(size_t(h.count)*stride);
        if(!in.read(reinterpret_cast<char*>(data.data()),data.size()))return false;
        if(h.room==1)fitted=FlightCamera::fit(h,data);
        key=path;
        return true;
    }
    bool project(int view,std::vector<Pixel>& output,const std::vector<Pixel>* plate=nullptr,
                 std::vector<mango_inspect::Point>* pins=nullptr,const Turn* orbit=nullptr) const {
        if(pins)pins->clear();
        const bool fine=view>=Turn::fine;
        if(fine)view-=Turn::fine;
        const bool drag=view>=Turn::first && view<Turn::end;
        if(view<0 || (view>=angles*zooms && !drag) || key.empty())return false;
        const Turn turn=orbit?*orbit:Turn(view);
        const bool air=h.room==1;
        const float span=h.span(), floor=-h.y*.5f/span;
        const bool inspectGun=!air && key.find(L"\\kit_")!=key.npos;
        const bool floating=inspectGun && key.find(L"\\kit_-")!=key.npos;
        if((drag || fine || orbit) && !floating)return false;
        if(orbit && (!turn.live || view!=0))return false;
        // Render directly at the display resolution after the player stops
        // moving the model. The same pose and normalized anchors are reused.
        const int resolution=fine && triangles?2:1;
        const int W=mango_scene::W*resolution,H=mango_scene::H*resolution,N=W*H;
        const int stop=floating?0:view/angles;
        const bool compare=stop==zooms-1;
        const float zoom[]={1.f,1.26f,1.64f,1.f};
        const int steps=floating?inspectionAngles:angles;
        const float yaw=(air?-2.40f:inspectGun?0.f:-.18f)+(drag?0:view%steps)*(6.2831853f/steps);
        const float c=std::cos(yaw),s=std::sin(yaw);
        FlightCamera camera=air && compare ? FlightCamera::compare(h) : fitted;
        camera.focal*=zoom[stop];
        const float tilt=turn.live?1.570796327f:inspectGun?1.50f+turn.pitch:1.13f;
        const float ct=air?camera.ct:std::cos(tilt),st=air?camera.st:std::sin(tilt);
        float scale=camera.focal/camera.eye, cx=0,cy=0;
        if(turn.live){
            scale=Turn::framing(h)*resolution;
            cx=W*.5f;cy=H*.5f;
        }else if(!air) {
            float minX=2,maxX=-2,minY=2,maxY=-2;
            for(uint32_t i=0;i<h.count;i++) {
                Sample p{};std::memcpy(&p,data.data()+size_t(i)*stride,stride);
                float vx=p.x,vy=p.y;
                turn.apply(vx,vy);
                float a=(vx*c-p.z*s)/60000.f,b=((vx*s+p.z*c)*st-vy*ct)/60000.f;
                minX=std::min(minX,a);maxX=std::max(maxX,a);
                minY=std::min(minY,b);maxY=std::max(maxY,b);
            }
            scale=compare ? 200.f*span : std::min({(inspectGun?705.f:596.f)/std::max(.01f,maxX-minX),
                  235.f/std::max(.01f,maxY-minY),995.f})*zoom[stop];
            if(drag)scale=std::min(scale,std::min(705.f*span/h.x,235.f*span/h.z));
            scale*=resolution;
            cx=W*.5f-scale*(minX+maxX)*.5f;
            cy=(floating?H*.5f:231.f)-scale*(minY+maxY)*.5f;
        }
        const int fixedSize=std::clamp(int(std::ceil(scale*1.29f/h.density)),2,5);
        const float groundStart=wideBay(h,view)?206.f:191.f;
        const float floorLine=camera.cy+(groundStart-camera.cy)*zoom[stop];
        if (air && plate && plate->size()==N) backdrop(output,*plate,camera.cy,zoom[stop]);
        else if (air) {
            static const auto fallback=room(true);
            output=fallback;
        } else if(floating) {
            output.assign(N,Pixel{0,0,0,0});
        } else if(inspectGun) {
            output.resize(N);
            for(int y=0;y<H;++y)for(int x=0;x<W;++x){
                float k=fall((x-397)/326.f)*fall((y-217)/178.f);
                float line=(x%40==0 || y%40==0)?4.f:0.f;
                output[y*W+x]=Color{18+33*k+line,23+36*k+line,28+41*k+line}.pixel();
            }
        } else {
            static const auto counterImage=room(false);
            output=counterImage;
        }
        // Only the diffuse silhouette shadow needs filtering in the free
        // viewer. Blur it on a half-size plane and interpolate at composite.
        const bool reduced=floating && triangles;
        const int sw=reduced?W/2:W,sh=reduced?H/2:H;
        std::vector<float> z(N,-4.f),shadow(sw*sh),contact(reduced?0:N),tmp(sw*sh);
        std::vector<uint32_t> visible(triangles?0:N);
        // Mirror samples across the actual floor. Only the points close
        // to the concrete contribute to its diffuse, low-contrast reflection.
        std::vector<float> bounce(air?N:0);
        const float k=scale/60000.f;
        std::vector<Sample> surfaces;
        std::vector<uint8_t> coverage;
        if(triangles)
            inspectMesh(data,coat,cx,cy,k,c,s,ct,st,z,surfaces,coverage,air?&camera:nullptr,turn,floating?resolution:0);
        // Keep contact and cast shadows, using mesh vertices as shadow taps.
        if(!triangles || !floating)for(uint32_t i=0;i<h.count;i++) {
            Sample p{};std::memcpy(&p,data.data()+size_t(i)*stride,stride);
            float vx=p.x,vy=p.y,vz=p.z;turn.rotate(vx,vy,vz);
            float right=vx*c-vz*s, nearZ=vx*s+vz*c;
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
                depth=(nearZ*ct+vy*st)/60000.f;
                const float focal=k*turn.lens(depth);
                px=cx+right*focal;py=cy+(nearZ*st-vy*ct)*focal;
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
            if(triangles)continue;
            int x0=int(px)-size/2,y0=int(py)-size/2;
            if(x0<0 || x0>W-size || y0<0 || y0>H-size)continue;
            for(int dy=0;dy<size;dy++)for(int dx=0;dx<size;dx++){
                int j=(y0+dy)*W+x0+dx;
                if(depth>z[j]){z[j]=depth;visible[j]=i;}
            }
        }
        if(reduced){
            for(int y=0;y<sh;++y)for(int x=0;x<sw;++x){
                int j=2*(y*W+x);
                shadow[y*sw+x]=.25f*((z[j]>-3)+(z[j+1]>-3)+(z[j+W]>-3)+(z[j+W+1]>-3));
            }
            for(int i=0;i<2;++i)soften(shadow,tmp,3*resolution,sw,sh);
        }else if(floating){
            // A soft contact edge belongs to the silhouette. No opaque
            // backdrop or floor reflection in the hand-held inspection view.
            for(int j=0;j<N;++j)shadow[j]=coverage.empty()?(z[j]>-3?1.f:0.f):coverage[j]*.25f;
            for(int i=0;i<2;++i)soften(shadow,tmp,6*resolution,W,H);
        }else{
            soften(shadow,tmp,air?12:5); soften(shadow,tmp,air?9:4);
            soften(contact,tmp,4);soften(contact,tmp,3);
        }
        if(air)soften(bounce,tmp,7);
        const float invFocal=air?1.f/camera.focal:0.f;
        for(int j=0;j<N;j++) {
            if(z[j]<-3){
                if(floating){
                    if(j>=6*resolution*W){
                        const int q=j-6*resolution*W;
                        if(reduced){
                            int x=q%W,y=q/W,a=(y/2)*sw+x/2;
                            int dx=(x&1) && x+1<W,dy=((y&1) && y+1<H)?sw:0;
                            output[j].a=uint8_t(38.5f*(shadow[a]+shadow[a+dx]+shadow[a+dy]+shadow[a+dx+dy]));
                        }else output[j].a=uint8_t(154*sat(shadow[q]));
                    }
                    continue;
                }
                Pixel p=output[j];
                float shade=1.f-.63f*shadow[j]-.8f*contact[j];
                if(air) {
                    const float ground=sat((float(j/W)-floorLine)/(22.f*zoom[stop]));
                    shade=1.f-ground*(.44f*shadow[j]+.94f*contact[j]-.42f*bounce[j]);
                }
                output[j]=(Color{float(p.r),float(p.g),float(p.b)}*std::max(.085f,shade)).pixel();
                continue;
            }
            Sample p{};
            if(!surfaces.empty())p=surfaces[j];
            else std::memcpy(&p,data.data()+size_t(visible[j])*stride,stride);
            float vx=p.nx,vy=p.ny,vz=p.nz;turn.rotate(vx,vy,vz);
            float nx=(vx*c-vz*s)/127.f,n=(vx*s+vz*c)/127.f;
            float ny=n*st-vy*ct/127.f,nz=n*ct+vy*st/127.f;
            if(nz<0) {nx=-nx;ny=-ny;nz=-nz;}
            float occlusion=1;
            for(int d:{4*resolution,13*resolution,4*resolution*W,13*resolution*W})for(int off:{-d,d})
                if(j+off>=0 && j+off<N && (z[j+off]-z[j])*scale>(d%W?d:d/W)*1.28f)occlusion-=.043f;
            Color base{float(p.r),float(p.g),float(p.b)};
            Color color;
            if(air && triangles){
                color=vehicleSurface(base,p.gloss,nx,ny,nz,j,invFocal,camera);
            }else{
                float diffuse=sat(-.52f*nx-.73f*ny+.46f*nz);
                float cool=sat(.76f*nx-.62f*ny+.18f*nz);
                float warm=sat(-.8f*nx-.42f*ny-.43f*nz);
                float rim=sq(1-sat(nz));
                float gloss=p.gloss/255.f;
                float ry=-2*ny*nz;
                float strip=fall((ry-.52f-.22f*nx)*28)+.66f*fall((ry-.86f)*28);
                float spec=sat(-.31f*nx-.44f*ny+.84f*nz);
                spec=sq(sq(sq(sq(sq(spec)))));
                float sheen=gloss*(spec*.75f+strip*(air?.59f:.23f))+.09f*rim;
                color=base*(.48f+diffuse*.74f+cool*.26f)+
                    Color{238,157,72}*(warm*(.22f+.4f*gloss))+
                    Color{174,222,255}*(sheen+.11f*sq(cool));
                if(floating){
                    // Soft studio lighting keeps dark finishes readable on night scenes.
                    color=color*1.08f+Color{146,178,205}*(.055f+.23f*rim+.095f*strip);
                }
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
                if(triangles && !air){
                    // Short shadows between adjacent metal pieces. Let the
                    // finish carry detail without losing the underlying shape.
                    for(int d:{2*resolution,6*resolution,2*resolution*W,6*resolution*W})for(int off:{-d,d})
                        if(j+off>=0 && j+off<N && z[j+off]>z[j]+.007f)occlusion-=.026f;
                    color=color*.93f+Color{215,226,240}*(gloss*(.2f*strip+.08f*fall(ny*15.f)));
                    if(!coat.maps.empty()){
                        // Short, neutral reflections on brushed metal and much
                        // softer light on the rubber grip and black polymer.
                        float soft=fall((ry-.22f-.13f*nx)*6.f);
                        float edge=fall((ry+.60f-.16f*nx)*18.f);
                        color=color*.88f+Color{241,233,218}*(gloss*(.22f*soft+.32f*edge+.24f*rim));
                    }
                }
            }
            const float alpha=coverage.empty()?1.f:coverage[j]*.25f;
            if(alpha<1 && !floating){
                Pixel bg=output[j];
                output[j]=(color*(occlusion*alpha)+Color{float(bg.r),float(bg.g),float(bg.b)}*(1-alpha)).pixel();
                continue;
            }
            output[j]=(color*occlusion).pixel();
            if(alpha<1){
                auto& q=output[j];
                q.a=uint8_t(std::ceil(255*alpha));
                q.b=uint8_t(q.b*alpha);q.g=uint8_t(q.g*alpha);q.r=uint8_t(q.r*alpha);
            }
        }
        // The triangle view has already resolved its subpixel coverage.
        if(surfaces.empty())for(int j=W+1;j<N-W-1;++j) {
            if(z[j]<-3)continue;
            const auto& p=output[j];
            const Pixel a=output[j-1],b=output[j+1],d=output[j-W],e=output[j+W];
            if(floating && (a.a<255 || b.a<255 || d.a<255 || e.a<255)){
                // Keep filtered RGB premultiplied at the silhouette.
                output[j]={uint8_t((4*p.b+a.b+b.b+d.b+e.b)/8),
                           uint8_t((4*p.g+a.g+b.g+d.g+e.g)/8),
                           uint8_t((4*p.r+a.r+b.r+d.r+e.r)/8),
                           uint8_t((4*p.a+a.a+b.a+d.a+e.a)/8)};
                continue;
            }
            int l=(a.g+b.g+d.g+e.g)/4;
            if(std::abs(l-p.g)<52)continue;
            output[j]={uint8_t((4*p.b+a.b+b.b+d.b+e.b)/8),
                       uint8_t((4*p.g+a.g+b.g+d.g+e.g)/8),
                       uint8_t((4*p.r+a.r+b.r+d.r+e.r)/8),255};
        }
        if(floating && pins){
            // Use the very same pose and framing as the projected samples.
            // Empty mounts sometimes sit a few pixels off the body. Snap to
            // its nearest visible surface, never to an unrelated screen point.
            for(const auto& a:anchors){
                float vx=a.x,vy=a.y,vz=a.z;turn.rotate(vx,vy,vz);
                const float focal=scale*turn.lens((vx*s+vz*c)*ct+vy*st);
                float x=cx+(vx*c-vz*s)*focal;
                float y=cy+((vx*s+vz*c)*st-vy*ct)*focal;
                if(!std::isfinite(x) || !std::isfinite(y) || x<0 || y<0 || x>=W || y>=H)continue;
                int bx=-1,by=-1;
                const int radius=26*resolution;
                float best=float(radius*radius);
                for(int r=0;r<=radius && r*r<=best+2;++r){
                    for(int v=std::max(0,int(y)-r);v<=std::min(H-1,int(y)+r);++v)
                        for(int u=std::max(0,int(x)-r);u<=std::min(W-1,int(x)+r);++u){
                            if(std::max(std::abs(v-int(y)),std::abs(u-int(x)))!=r || z[v*W+u]<-3)continue;
                            float d=sq(u-x)+sq(v-y);
                            if(d<best){bx=u;by=v;best=d;}
                        }
                }
                if(bx>=0)pins->push_back({a.slot,(bx+.5f)/W,(by+.5f)/H});
            }
        }
        return true;
    }
};
} // namespace mango_scene
