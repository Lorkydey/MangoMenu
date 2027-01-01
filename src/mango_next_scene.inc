// Publish immutable script-thread poses to the optional VODKA scene pass.
// No native handles, texture handles or calls into the script VM on render.
namespace nextbots::scene {
struct Bitmap {
    unsigned width=0, height=0;
    std::vector<uint32_t> rgba;
};
// Homogeneous projection of one actual, upright object face. The columns are
// the image-space U axis, V axis and origin, all multiplied by camera Z.
// Inverting this matrix once gives both UV and depth per fragment. A pixel
// in the bounding rectangle isn't automatically on the surface.
struct ScreenPoint { float x=0,y=0,z=0; };
inline ScreenPoint operator-(ScreenPoint a,ScreenPoint b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline ScreenPoint cross(ScreenPoint a,ScreenPoint b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float dot(ScreenPoint a,ScreenPoint b){return a.x*b.x+a.y*b.y+a.z*b.z;}

struct Mapping {
    ScreenPoint u{},v{},q{};
    bool setup(ScreenPoint tl,ScreenPoint tr,ScreenPoint bl,float& x,float& y,float& w,float& h){
        const auto a=tr-tl,b=bl-tl;
        u=cross(b,tl);v=cross(tl,a);q=cross(a,b);
        const float det=dot(q,tl);
        if (!std::isfinite(det)||std::abs(det)<1.e-6f) return false;
        for(auto* row:{&u,&v,&q}){row->x/=det;row->y/=det;row->z/=det;}
        float left=1,top=1,right=0,bottom=0;
        bool crosses=false,front=false;
        for(auto p:{tl,tr,bl,ScreenPoint{tr.x+b.x,tr.y+b.y,tr.z+b.z}}){
            if(!std::isfinite(p.x+p.y+p.z))return false;
            if(p.z<=.06f){crosses=true;continue;}
            front=true;
            left=std::min(left,p.x/p.z);right=std::max(right,p.x/p.z);
            top=std::min(top,p.y/p.z);bottom=std::max(bottom,p.y/p.z);
        }
        if(!front)return false;
        if(crosses){left=top=0;right=bottom=1;}
        x=std::max(0.f,left);y=std::max(0.f,top);
        w=std::min(1.f,right)-x;h=std::min(1.f,bottom)-y;
        return w>0 && h>0;
    }
    void paint(const Bitmap& tex,uint32_t* dst,int l,int r,int y,float invW,float invH)const{
        const ScreenPoint uv{(l+.5f)*invW,(y+.5f)*invH,1};
        float a=dot(u,uv),b=dot(v,uv),c=dot(q,uv);
        for(int x=l;x<r;++x,dst+=2,a+=u.x*invW,b+=v.x*invW,c+=q.x*invW){
            if(!(c>0 && c<16.67f && a>=0 && b>=0 && a<c && b<c))continue;
            const float depth=1.f/c;
            if(dst[0]){
                float old;
                std::memcpy(&old,dst+1,sizeof old);
                if(old<depth)continue;
            }
            const float tx=std::clamp(a*depth*tex.width-.5f,0.f,float(tex.width-1));
            const float ty=std::clamp(b*depth*tex.height-.5f,0.f,float(tex.height-1));
            const auto ix=unsigned(tx),iy=unsigned(ty);
            const auto ix2=std::min(ix+1,tex.width-1),iy2=std::min(iy+1,tex.height-1);
            const auto* row0=tex.rgba.data()+iy*tex.width;
            const auto* row1=tex.rgba.data()+iy2*tex.width;
            const unsigned fx=unsigned((tx-ix)*256),fy=unsigned((ty-iy)*256);
            auto mix=[](uint32_t l,uint32_t r,unsigned f){
                constexpr uint32_t mask=0x00ff00ff;
                auto pair=[&](uint32_t v0,uint32_t v1){return (((v0&mask)*(256-f)+(v1&mask)*f)>>8)&mask;};
                return pair(l,r)|(pair(l>>8,r>>8)<<8);
            };
            const uint32_t color=mix(mix(row0[ix],row0[ix2],fx),mix(row1[ix],row1[ix2],fx),fy);
            if(color>>24){dst[0]=color;std::memcpy(dst+1,&depth,sizeof depth);}
        }
    }
};
struct Plane {
    float x,y,w,h,depth; // normalised screen bounds and metric camera-space Z
    Mapping mapping{};
};
struct Surface {
    Vector3 tl,tr,bl;
};
struct Frame {
    std::shared_ptr<const Bitmap> texture;
    std::array<Plane,16> planes{};
    std::array<Surface,16> world{};
    int surfaces=0;
    int count=0;
    bool material=false;
    ULONGLONG time=0;
};
// The upscaler's camera belongs to the actual scene being composed.
// Script-time W2S can be stale by several ticks when the GPU is busy.
// Render only from the snapshot; never call a game native from this thread.
void projectWorld(Frame& frame,const float* camera){
    if(!camera || !frame.material || !frame.surfaces)return;
    const auto row=[&](int i){return ScreenPoint{camera[i],camera[i+1],camera[i+2]};};
    auto right=row(0),up=row(4),back=row(8),eye=row(12);
    const float fov=camera[16],aspect=camera[17];
    if(!(fov>.5f && fov<178.f && aspect>.1f && aspect<10.f &&
         std::isfinite(eye.x+eye.y+eye.z)))return;
    for(auto axis:{right,up,back}) if(!(std::abs(dot(axis,axis)-1.f)<.025f))return;
    if(!(std::abs(dot(right,up))+std::abs(dot(up,back))+std::abs(dot(back,right))<.06f))return;
    const float focal=.5f/std::tan(fov*.00872664626f);
    const auto project=[&](Vector3 p){
        const auto v=ScreenPoint{p.x,p.y,p.z}-eye;
        const float z=-dot(v,back);
        return ScreenPoint{.5f*z+dot(v,right)*focal/aspect,.5f*z-dot(v,up)*focal,z};
    };
    frame.count=0;
    for(int i=0;i<frame.surfaces;++i){
        const auto& face=frame.world[i];
        auto a=project(face.tl),b=project(face.tr),c=project(face.bl);
        auto& dst=frame.planes[frame.count];
        dst.depth=(b.z+c.z)*.5f;
        if(dst.mapping.setup(a,b,c,dst.x,dst.y,dst.w,dst.h))++frame.count;
    }
}
static std::mutex guard;
static Frame current;
static bool armed=false;
static ULONGLONG waiting=0;

void clear() {
    if (armed) SetEnvironmentVariableW(L"MANGO_NEXTBOT_ACTIVE",nullptr);
    armed=false;
    waiting=0;
    std::lock_guard<std::mutex> lock(guard);
    current={};
}

bool publish(const Frame& f) {
    char exact[4]{};
    // The title camera can see a prop just outside the script frustum.
    if (!f.count && !(f.material && f.surfaces &&
        GetEnvironmentVariableA("MANGO_NEXTBOT_V2",exact,4)==1 && exact[0]=='1')) {
        if (armed) clear();
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(guard);
        current=f;
    }
    if (!armed) {
        if (!SetEnvironmentVariableW(L"MANGO_NEXTBOT_ACTIVE",L"1")) return false;
        waiting=f.time;
        armed=true;
    }
    if (f.material) return true; // Never draw an object a second time on the HUD.
    // Preserve the portable renderer if this build has no depth pass or
    // stopped accepting frames (e.g. another upscaler was selected).
    wchar_t ready[4]{}, stamp[32]{};
    if (GetEnvironmentVariableW(L"MANGO_NEXTBOT_SCENE",ready,4)!=1 || ready[0]!=L'1') return false;
    DWORD size=GetEnvironmentVariableW(L"MANGO_NEXTBOT_DRAWN",stamp,32);
    ULONGLONG drawn=size && size<32 ? _wcstoui64(stamp,nullptr,10) : 0;
    return f.time-waiting<240 || (drawn && (drawn>=f.time || f.time-drawn<240));
}

bool render(unsigned w,unsigned h,uint32_t* rect,uint32_t* out,unsigned words,bool material,const float* camera=nullptr) {
    if (!w || !h || w>16384 || h>16384 || !rect || !out) return false;
    Frame f;
    {
        std::lock_guard<std::mutex> lock(guard);
        f=current;
    }
    if (!f.texture || f.material!=material || GetTickCount64()-f.time>240) return false;
    projectWorld(f,camera);
    if(f.count<=0)return false;
    const auto& tex=*f.texture;
    int x0=int(w),y0=int(h),x1=0,y1=0;
    struct Bounds { int l,t,r,b; };
    std::array<Bounds,16> bounds{};
    for (int i=0;i<f.count;++i) {
        const auto& s=f.planes[i];
        auto& b=bounds[i];
        b={std::max(0,int(std::floor(s.x*w))),std::max(0,int(std::floor(s.y*h))),
           std::min(int(w),int(std::ceil((s.x+s.w)*w))),std::min(int(h),int(std::ceil((s.y+s.h)*h)))};
        x0=std::min(x0,b.l); y0=std::min(y0,b.t);
        x1=std::max(x1,b.r); y1=std::max(y1,b.b);
    }
    if (x1<=x0 || y1<=y0) return false;
    const unsigned ww=unsigned(x1-x0),hh=unsigned(y1-y0);
    if (ww*hh>std::min(2097152u,words/2)) return false;
    std::fill_n(out,2*ww*hh,0u);
    // Farthest first. Transparent pixels preserve the pursuer behind.
    for (int i=0;i<f.count;++i) {
        const auto& s=f.planes[i];
        const auto& b=bounds[i];
        if (material) {
            for(int y=b.t;y<b.b;++y)
                s.mapping.paint(tex,out+2*((y-y0)*ww+b.l-x0),b.l,b.r,y,1.f/w,1.f/h);
            continue;
        }
        uint32_t z;
        std::memcpy(&z,&s.depth,sizeof z);
        const float u=tex.width/(s.w*w),v=tex.height/(s.h*h);
        for (int y=b.t;y<b.b;++y) {
            unsigned row=unsigned(std::clamp(int((y+.5f-s.y*h)*v),0,int(tex.height)-1));
            const auto* src=tex.rgba.data()+row*tex.width;
            auto* dst=out+2*((y-y0)*ww+b.l-x0);
            for (int x=b.l;x<b.r;++x,dst+=2) {
                unsigned col=unsigned(std::clamp(int((x+.5f-s.x*w)*u),0,int(tex.width)-1));
                uint32_t c=src[col];
                if (c>>24) {dst[0]=c;dst[1]=z;}
            }
        }
    }
    rect[0]=x0;rect[1]=y0;rect[2]=ww;rect[3]=hh;
    return true;
}
} // namespace nextbots::scene

// V1 uses the script projection. V2 accepts a borrowed 4x4 world camera
// (right, up, back, position), vertical FOV in degrees and aspect ratio.
extern "C" __declspec(dllexport) int WINAPI MangoNextbotFrameV1(unsigned w,unsigned h,float,
        uint32_t* rect,uint32_t* out,unsigned words) noexcept {
    try {return nextbots::scene::render(w,h,rect,out,words,false)?1:0;}
    catch (...) {return 0;}
}
extern "C" __declspec(dllexport) int WINAPI MangoNextbotObjectV1(unsigned w,unsigned h,float,
        uint32_t* rect,uint32_t* out,unsigned words) noexcept {
    try {return nextbots::scene::render(w,h,rect,out,words,true)?1:0;}
    catch (...) {return 0;}
}
extern "C" __declspec(dllexport) int WINAPI MangoNextbotObjectV2(unsigned w,unsigned h,const float* camera,
        uint32_t* rect,uint32_t* out,unsigned words) noexcept {
    try {return nextbots::scene::render(w,h,rect,out,words,true,camera)?1:0;}
    catch (...) {return 0;}
}
