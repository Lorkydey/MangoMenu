// Local, offline player skin. Geometry, not a screen-aligned image.
// FBX bind axes: +X anatomical left, -Y front, +Z up. Coordinates in metres.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace cjskin {
struct V {
    float x=0,y=0,z=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(float s)const{return {x*s,y*s,z*s};}
};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float len(V a){return std::sqrt(dot(a,a));}
inline V unit(V a,V backup={}){float n=len(a);return n>.00001f?a*(1.f/n):backup;}
inline bool finite(V a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
inline V mix(V a,V b,float f){return a+(b-a)*f;}
inline float sat(float x){return std::clamp(x,0.f,1.f);}
struct Basis {
    V x{1,0,0},y{0,1,0},z{0,0,1};
    V apply(V v)const{return x*v.x+y*v.y+z*v.z;}
    V inverse(V v)const{return {dot(v,x),dot(v,y),dot(v,z)};}
};
inline Basis axes(V left,V up,Basis fallback={}){
    V x=unit(left),y=unit(cross(up,x));
    if(dot(y,y)<.9f)return fallback;
    return {x,y,cross(x,y)};
}
// Parallel transport secondary axes down each limb. Avoid the pole flip
// of look-at frames near a straight knee or a vertical upper arm.
inline Basis aim(Basis base,V from,V to) {
    V a=unit(base.apply(from)),b=unit(to);
    if(dot(a,a)<.9f||dot(b,b)<.9f)return base;
    V v=cross(a,b);
    float c=std::clamp(dot(a,b),-1.f,1.f);
    auto rot=[&](V u){
        if(c<-.9999f){
            auto axis=unit(cross(a,std::abs(a.z)<.9f?V{0,0,1}:V{0,1,0}));
            return axis*(2*dot(axis,u))-u;
        }
        V t=cross(v,u);
        return u+t+cross(v,t)*(1.f/(1.f+c));
    };
    return {rot(base.x),rot(base.y),rot(base.z)};
}
struct Bone {
    V from{},to{};
    Basis rotate{};
    V axis{},stretch{};
    V transform(V p)const{
        auto v=p-from;
        return to+rotate.apply(v)+stretch*dot(v,axis);
    }
};
using Skeleton=std::array<V,26>;
using Palette=std::array<Bone,26>;
struct Vertex{V pos,normal;float u,v;uint8_t joint[4];float weight[4];};
struct Tri{uint16_t a,b,c,m;};
struct Texture{uint32_t width=0,height=0;std::vector<uint32_t> pixel;};
struct Mesh {
    Skeleton bind{};
    std::vector<Vertex> vertices;
    std::vector<Tri> faces;
    std::array<Texture,4> texture;
    static bool header(std::ifstream& f) {
        if(!f||f.tellg()!=578692)return false;
        f.seekg(0);
        uint32_t h[5]{};
        return f.read(reinterpret_cast<char*>(h),sizeof h) && !std::memcmp(h,"CJS1",4) &&
               h[1]==1630 && h[2]==2304 && h[3]==26 && h[4]==4;
    }
    bool read(const std::filesystem::path& path) {
        static_assert(sizeof(Vertex)==52&&sizeof(Tri)==8&&sizeof(Skeleton)==312);
        std::ifstream f(path,std::ios::binary|std::ios::ate);
        if(!header(f))return false;
        auto read=[&](void* p,size_t n){return !!f.read(static_cast<char*>(p),n);};
        vertices.resize(1630);faces.resize(2304);
        if(!read(bind.data(),sizeof(bind))||!read(vertices.data(),sizeof(Vertex)*vertices.size())||
           !read(faces.data(),sizeof(Tri)*faces.size()))return false;
        for(auto p:bind)if(!finite(p)||len(p)>2.5f)return false;
        for(auto& v:vertices){
            if(!finite(v.pos)||!finite(v.normal)||len(v.pos)>2.5f||len(v.normal)>1.01f||
                !(v.u>=0&&v.u<=1&&v.v>=0&&v.v<=1))return false;
            float total=0;
            for(int j=0;j<4;++j){
                if(v.joint[j]>=bind.size()||!(v.weight[j]>=0&&v.weight[j]<=1))return false;
                total+=v.weight[j];
            }
            if(std::abs(total-1)>.0005f)return false;
        }
        for(auto t:faces)if(t.a>=vertices.size()||t.b>=vertices.size()||t.c>=vertices.size()||t.m>=texture.size())return false;
        for(auto& tx:texture) {
            if(!read(&tx.width,4)||!read(&tx.height,4)||!tx.width||!tx.height||tx.width>256||tx.height>256)return false;
            tx.pixel.resize(tx.width*tx.height);
            if(!read(tx.pixel.data(),tx.pixel.size()*4))return false;
        }
        return f.peek()==std::char_traits<char>::eof();
    }
};
// Only read bone positions, never change the game's skeleton, ped or inventory.
enum Joint {
    Neck,Head,LShoulder,LElbow,LWrist,RShoulder,RElbow,RWrist,
    LHip,LKnee,LHeel,RHip,RKnee,RHeel,
    LEye,REye,LToe,RToe,LKnuckle,RKnuckle,LThumb,RThumb,LTip,RTip,JointCount
};
inline constexpr const char* names[JointCount]={
    "skel_neck1","skel_head","skel_l_upperarm","skel_l_forearm","skel_l_hand",
    "skel_r_upperarm","skel_r_forearm","skel_r_hand","skel_l_thigh","skel_l_calf",
    "skel_l_foot","skel_r_thigh","skel_r_calf","skel_r_foot","fb_l_eyeball","fb_r_eyeball",
    "skel_l_toe0","skel_r_toe0","skel_l_finger20","skel_r_finger20","skel_l_finger01",
    "skel_r_finger01","skel_l_finger22","skel_r_finger22"};
struct Pose {
    V p[JointCount]{};
    bool found[JointCount]{};
    V forward{0,-1,0};
    bool nearPoint(int i,V anchor,float lo,float hi) const{
        float d=len(p[i]-anchor);
        return found[i]&&d>=lo&&d<hi;
    }
};
inline bool retarget(const Skeleton& b,const Pose& a,Palette& out){
    for(int i=0;i<LEye;++i)if(!a.found[i]||!finite(a.p[i]))return false;
    auto p=a.p;
    V hip=(p[LHip]+p[RHip])*.5f, shoulder=(p[LShoulder]+p[RShoulder])*.5f;
    V hips0=(b[10]+b[18])*.5f,shoulders0=(b[7]+b[15])*.5f;
    V span=shoulder-hip;
    if(len(span)<.20f||len(span)>.93f||len(p[Head]-shoulder)>.51f||
        len(p[Neck]-shoulder)>.36f||len(p[LShoulder]-p[RShoulder])<.11f)return false;
    Basis upper=axes(p[LShoulder]-p[RShoulder],span);
    Basis lower=axes(p[LHip]-p[RHip],span,upper);
    Basis face=upper;
    if(a.nearPoint(LEye,p[Head],.02f,.26f)&&a.nearPoint(REye,p[Head],.02f,.26f)){
        V across=p[LEye]-p[REye];
        auto up=unit(p[Head]-p[Neck],upper.z);
        face=axes(across,up,upper);
    }
    auto attach=[&](int i,V origin,V target,Basis frame){
        out[i]={origin,target,frame,{},{}};
    };
    auto segment=[&](int i,V start,V stop,V target,V end,Basis frame){
        V d=stop-start;
        auto rot=aim(frame,d,end-target);
        out[i]={start,target,rot,d*(1.f/std::max(.00001f,dot(d,d))),end-target-rot.apply(d)};
    };
    for(int i=0;i<4;i++){
        float f=i==0?0.f:i==1?.24f:i==2?.54f:1.f;
        Basis r=axes(mix(lower.x,upper.x,f),span,upper);
        segment(i,hips0,shoulders0,hip,shoulder,r);
    }
    // Preserve the neck seam, turning the skull around its own pivot.
    V neck=mix(shoulder,p[Neck],.70f)+upper.z*.035f;
    V head=p[Head];
    if(len(head-neck)<.035f)neck=head-upper.z*.065f;
    segment(4,b[4],b[5],neck,head,upper);
    attach(5,b[5],head,face);
    for(int side=0;side<2;++side){
        int i=6+8*side, j=22+2*side, arm=LShoulder+3*side,leg=LHip+3*side;
        V s=p[arm],e=p[arm+1],w=p[arm+2],h=p[leg],k=p[leg+1],f=p[leg+2];
        if(!a.nearPoint(arm+1,s,.09f,.59f)||!a.nearPoint(arm+2,e,.09f,.54f)||
           !a.nearPoint(leg+1,h,.14f,.72f)||!a.nearPoint(leg+2,k,.14f,.72f))return false;
        segment(i,shoulders0,b[i+1],shoulder,s,upper);
        segment(i+1,b[i+1],b[i+2],s,e,upper);
        segment(i+2,b[i+2],b[i+3],e,w,out[i+1].rotate);
        Basis hand=out[i+2].rotate;
        if(a.nearPoint(LKnuckle+side,w,.025f,.17f)){
            V dir=p[LKnuckle+side]-w;
            hand=aim(hand,b[j+1]-b[i+3],dir);
            if(a.nearPoint(LThumb+side,w,.018f,.16f)){
                auto bx=unit(dir);
                auto thumb=p[LThumb+side]-w;
                auto by=unit(cross(bx,thumb));
                V ref=unit(b[j+1]-b[i+3]);
                V rid=unit(cross(ref,b[j]-b[i+3]));
                if(len(by)>.9f&&len(rid)>.9f){
                    Basis src{ref,rid,cross(ref,rid)},dst{bx,by,cross(bx,by)};
                    hand={dst.apply(src.inverse({1,0,0})),dst.apply(src.inverse({0,1,0})),dst.apply(src.inverse({0,0,1}))};
                }
            }
        }
        attach(i+3,b[i+3],w,hand);
        attach(j,b[i+3],w,hand);
        attach(j+1,b[i+3],w,hand);
        V knuckle=out[i+3].transform(b[j+1]);
        if(a.nearPoint(LTip+side,knuckle,.02f,.115f))
            attach(j+1,b[j+1],knuckle,aim(hand,{side?-.045f:.045f,0,-.038f},p[LTip+side]-knuckle));
        segment(i+4,b[i+4],b[i+5],h,k,lower);
        segment(i+5,b[i+5],b[i+6],k,f,out[i+4].rotate);
        Basis foot=axes(lower.x,{0,0,1},lower);
        if(a.nearPoint(LToe+side,f,.06f,.30f))
            foot=aim(foot,b[i+7]-b[i+6],p[LToe+side]-f);
        attach(i+6,b[i+6],f,foot);
        attach(i+7,b[i+6],f,foot);
    }
    return true;
}
inline V deform(const Vertex& v,const Palette& pose,V& normal){
    normal={}; V p{};
    for(int i=0;i<4&&v.weight[i]>0;++i){
        auto& b=pose[v.joint[i]];
        p=p+b.transform(v.pos)*v.weight[i];
        normal=normal+b.rotate.apply(v.normal)*v.weight[i];
    }
    return p;
}

struct Snapshot {
    Palette bones{};
    V eye{},front{0,1,0},right{1,0,0},up{0,0,1},light{.3f,-.5f,.8f};
    float fov=1.f,day=1.f;
    uint64_t stamp=0;
};
inline V texel(uint32_t c){return {float(c&255),float((c>>8)&255),float((c>>16)&255)};}
inline uint32_t pack(V v,float weight) {
    auto channel=[&](float x){return uint32_t(std::clamp(x*weight+.5f,0.f,255.f));};
    return channel(v.x)|(channel(v.y)<<8)|(channel(v.z)<<16)|0xff000000u;
}
inline V sample(const Texture& t,float u,float v) {
    float x=std::clamp(u*t.width-.5f,0.f,float(t.width-1));
    float y=std::clamp(v*t.height-.5f,0.f,float(t.height-1));
    unsigned i=unsigned(x),j=unsigned(y),k=std::min(i+1,t.width-1);
    auto top=&t.pixel[j*t.width],bottom=&t.pixel[std::min(j+1,t.height-1)*t.width];
    return mix(mix(texel(top[i]),texel(top[k]),x-i),mix(texel(bottom[i]),texel(bottom[k]),x-i),y-j);
}
struct Projected {float x,y,iz,u,v,light;};
inline uint32_t bits(float f){uint32_t t;std::memcpy(&t,&f,4);return t;}
inline float fbits(uint32_t u){float f;std::memcpy(&f,&u,4);return f;}
// Shared triangle pass for both the character mesh and the handheld tool.
template<bool glowing=false>
inline bool raster(const Mesh& mesh,const Projected* points,unsigned w,unsigned h,
                   int x0,int y0,int x1,int y1,uint32_t* rect,uint32_t* target,unsigned count) {
    x0=std::max(x0,0);y0=std::max(y0,0);x1=std::min(x1,int(w));y1=std::min(y1,int(h));
    if(x1<=x0||y1<=y0)return false;
    int stride=x1-x0;
    unsigned pixels=unsigned(stride*(y1-y0));
    if(pixels<16||pixels>count/2)return false;
    rect[0]=x0;rect[1]=y0;rect[2]=stride;rect[3]=y1-y0;
    std::fill_n(target,pixels*2,0u);
    unsigned written=0;
    for(auto tri:mesh.faces){
        const auto& a=points[tri.a];const auto& b=points[tri.b];const auto& c=points[tri.c];
        if(!a.iz||!b.iz||!c.iz)continue;
        float bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
        float area=bx*cy-cx*by;
        if(std::abs(area)<.0001f)continue;
        int left=std::max(x0,int(std::min({a.x,b.x,c.x}))),right=std::min(x1,int(std::max({a.x,b.x,c.x}))+1);
        int top=std::max(y0,int(std::min({a.y,b.y,c.y}))),bottom=std::min(y1,int(std::max({a.y,b.y,c.y}))+1);
        if(left>=right||top>=bottom)continue;
        const Texture& tex=mesh.texture[tri.m];
        float inv=1.f/area;
        for(int y=top;y<bottom;++y){
            float dy=y+.5f-a.y;
            uint32_t* px=target+2*((y-y0)*stride+left-x0);
            for(int x=left;x<right;++x,px+=2){
                float dx=x+.5f-a.x;
                float r=(dx*cy-dy*cx)*inv,s=(dy*bx-dx*by)*inv,t=1-r-s;
                if(std::min({r,s,t})<-.00001f)continue;
                float z=1.f/(t*a.iz+r*b.iz+s*c.iz);
                if(px[0]&&fbits(px[1])<=z)continue;
                float u=(t*a.u+r*b.u+s*c.u)*z,v=(t*a.v+r*b.v+s*c.v)*z;
                float illumination=(t*a.light+r*b.light+s*c.light)*z;
                const V rgb=sample(tex,u,v);
                if constexpr(glowing) {
                    if(rgb.z>105 && rgb.y>rgb.x*1.3f && rgb.z>rgb.x*1.5f)
                        illumination=std::max(illumination,1.26f);
                }
                px[0]=pack(rgb,illumination);px[1]=bits(z);
                ++written;
            }
        }
    }
    return written>=10;
}
// Local triangle buffer. Projection, lighting and skinning use one immutable snapshot.
// Output is a tight rectangle of RGBA + linear eye-depth, not a full-screen overlay.
inline bool draw(const Mesh& mesh,const Snapshot& snap,unsigned w,unsigned h,float lens,uint32_t* rect,uint32_t* target,unsigned count) {
    if(!w||!h||w>8192||h>8192||!target||!rect||!snap.stamp||mesh.vertices.size()!=1630)return false;
    float fov=lens>.12f&&lens<2.8f?lens:snap.fov;
    if(!(fov>.12f&&fov<2.9f))return false;
    float focus=h*.5f/std::tan(fov*.5f);
    std::array<Projected,1630> points;
    int x0=int(w),y0=int(h),x1=0,y1=0;
    size_t i=0;
    for(auto& v:mesh.vertices){
        V n;
        V a=deform(v,snap.bones,n)-snap.eye;
        float z=dot(a,snap.front);
        Projected& pt=points[i++];
        if(z<=.11f){pt.iz=0;continue;}
        float iz=1.f/z;
        float x=.5f*w+focus*dot(a,snap.right)*iz;
        float y=.5f*h-focus*dot(a,snap.up)*iz;
        if(!std::isfinite(x+y)||std::abs(x)+std::abs(y)>80000)return false;
        float diffuse=sat(dot(n,snap.light));
        float fill=sat(.48f+.48f*n.z);
        float light=(.63f+.20f*fill+.24f*diffuse)*(.84f+.16f*snap.day);
        pt={x,y,iz,v.u*iz,v.v*iz,light*iz};
        x0=std::min(x0,int(x)-1);y0=std::min(y0,int(y)-1);
        x1=std::max(x1,int(x)+2);y1=std::max(y1,int(y)+2);
    }
    return raster(mesh,points.data(),w,h,x0,y0,x1,y1,rect,target,count);
}
} // namespace cjskin
