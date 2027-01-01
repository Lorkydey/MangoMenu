// Camera-space Physgun. Same texture filtering, depth and scene transport as the
// character renderer. No game calls, driver handles or entity data on this thread.
#pragma once
#include "mango_cj_mesh.h"
namespace physgun { namespace render {
using namespace cjskin;
struct Shot {
    V endpoint{0,1,0}; // actual contact in camera axes
    float sway=0, lift=0, pull=0, flash=0, phase=0;
    bool beam=false, locked=false;
    uint64_t stamp=0;
    unsigned mode=0;
};
struct Model {
    Mesh mesh;
    V muzzle;
    bool tool=false;
    bool load(const void* src,size_t size,bool toolgun=false){
        struct Header {char magic[4];uint32_t verts,tris,w,h;V muzzle;};
        struct Point {V p,n;float u,v;};
        static_assert(sizeof(Header)==32 && sizeof(Point)==32 && sizeof(Tri)==8);
        if(!src||size<sizeof(Header))return false;
        const auto* data=static_cast<const unsigned char*>(src);
        Header hdr;std::memcpy(&hdr,data,sizeof hdr);data+=sizeof hdr;
        const unsigned side=toolgun?1024:512;
        if(std::memcmp(hdr.magic,"PGS1",4)||hdr.verts!=(toolgun?5218:3868)||hdr.tris!=(toolgun?4962:3262)||
           hdr.w!=side||hdr.h!=side||!finite(hdr.muzzle)||len(hdr.muzzle)>1.f||
           size!=sizeof hdr+hdr.verts*sizeof(Point)+hdr.tris*sizeof(Tri)+4*hdr.w*hdr.h)return false;
        tool=toolgun;
        muzzle=hdr.muzzle;
        mesh.vertices.resize(hdr.verts);
        for(auto& v:mesh.vertices){
            Point p;std::memcpy(&p,data,sizeof p);data+=sizeof p;
            if(!finite(p.p)||!finite(p.n)||len(p.p)>1.3f||len(p.n)>1.01f||
               !(p.u>=0 && p.v>=0 && p.u<=1 && p.v<=1))return false;
            v.pos=p.p;v.normal=p.n;v.u=p.u;v.v=p.v;
        }
        mesh.faces.resize(hdr.tris);
        std::memcpy(mesh.faces.data(),data,hdr.tris*sizeof(Tri));data+=hdr.tris*sizeof(Tri);
        for(auto t:mesh.faces)
            if(t.m||t.a>=hdr.verts||t.b>=hdr.verts||t.c>=hdr.verts)return false;
        auto& tex=mesh.texture[0];tex.width=hdr.w;tex.height=hdr.h;
        tex.pixel.resize(hdr.w*hdr.h);
        std::memcpy(tex.pixel.data(),data,4*tex.pixel.size());
        return true;
    }
};
// A tight rectangle of colour + Z pairs. Draw the three tines, braided arcs
// and contact spark here so a moving target and the beam share one timestamp.
struct Canvas {
    uint32_t* pixels;
    int x0,y0,w,h;
    void put(int x,int y,float z,float a,V c){
        x-=x0;y-=y0;
        if(unsigned(x)>=unsigned(w)||unsigned(y)>=unsigned(h)||a<.065f)return;
        auto p=pixels+2*(y*w+x);
        if(p[0]&&fbits(p[1])+.015f<z)return;
        unsigned opacity=unsigned(255*sat(a));
        if((p[0]>>24)>opacity){
            if((p[0]>>24)<255)return;
            c=mix(texel(p[0]),c,sat(a));opacity=255;
        }
        p[0]=(pack(c,1)&0xffffff)|(opacity<<24);p[1]=bits(z);
    }
    void spark(float x,float y,float radius,float strength,V color,float depth){
        for(int j=int(y-radius);j<=int(y+radius);++j)for(int i=int(x-radius);i<=int(x+radius);++i){
            float dx=x-i,dy=y-j,a=sat(1.f-(dx*dx+dy*dy)/(radius*radius));
            put(i,j,depth,a*a*strength,color);
        }
    }
};
#include "mango_tool_screen.h"
inline bool draw(const Model& model,const Shot& s,unsigned w,unsigned h,float lens,
                 uint32_t* box,uint32_t* pixels,unsigned count){
    if(!box||!pixels||w<80||h<80||w>8192||h>8192||!s.stamp||!finite(s.endpoint)||
       !std::isfinite(s.lift+s.sway+s.pull+s.flash+s.phase)||model.mesh.vertices.size()!=(model.tool?5218:3868))return false;
    float scale=h/720.f,cx=w*.5f,cy=h*.5f;
    float fit=std::min(1.f,w/(h*1.52f));
    // Fixed lens for the viewmodel only, independent of the player's zoom.
    float focus=h*.94f*fit;
    V grip{.307f,.48f,-.412f};
    V forward=unit({-.172f,1,.043f});
    V right=unit(cross(forward,V{.065f,0,1}));
    Basis gun{right,forward,cross(right,forward)};
    auto project=[&](V p){
        V a=grip+gun.apply(p);
        if(a.y<.10f)return V{};
        return V{cx+focus*a.x/a.y,cy-focus*a.z/a.y,a.y};
    };
    float projection=cy/std::tan(lens>.15f&&lens<2.8f?lens*.5f:.5f);
    float d=std::max(.15f,s.endpoint.y);
    V end{cx+std::clamp(projection*s.endpoint.x/d,-cx*.88f,cx*.88f),
          cy-std::clamp(projection*s.endpoint.z/d,-cy*.88f,cy*.88f),d};
    // The local perspective of this rigid viewmodel is constant. Keep the
    // colour/depth result across ticks and move the optical centre for sway.
    // Both tools share this renderer. Rebuild when changing tools or resolution.
    struct Cache {
        unsigned w=0,h=0;
        bool tool=false;
        uint32_t box[4]{};
        std::vector<uint32_t> pairs;
    };
    thread_local Cache cache;
    if(cache.w!=w||cache.h!=h||cache.tool!=model.tool){
        std::vector<Projected> pts(model.mesh.vertices.size());
        int x0=w,y0=h,x1=0,y1=0;
        V light=unit({-.43f,-.41f,.84f});
        size_t i=0;
        for(const auto& v:model.mesh.vertices){
            V p=project(v.pos),n=gun.apply(v.normal);
            auto& pt=pts[i++];
            if(!p.z){pt.iz=0;continue;}
            float iz=1.f/p.z;
            float lum=.55f+.49f*sat(dot(n,light))+.24f*sat(.45f+.55f*n.z)+.13f*(1.f-std::abs(n.y));
            pt={p.x,p.y,iz,v.u*iz,v.v*iz,lum*iz};
            x0=std::min(x0,int(p.x)-1);y0=std::min(y0,int(p.y)-1);
            x1=std::max(x1,int(p.x)+2);y1=std::max(y1,int(p.y)+2);
        }
        // Padding at right and bottom avoids clipping as the grip sways.
        x1=std::min(x1,int(w)+int(40*scale));y1=std::min(y1,int(h)+int(40*scale));
        if(x0<0||y0<0||x1<=x0||y1<=y0||uint64_t(x1-x0)*(y1-y0)>5000000)return false;
        cache.w=0;
        cache.pairs.resize(size_t(x1-x0)*(y1-y0)*2);
        if(!raster<true>(model.mesh,pts.data(),x1,y1,x0,y0,x1,y1,cache.box,cache.pairs.data(),
                         unsigned(cache.pairs.size())))return false;
        cache.w=w;cache.h=h;cache.tool=model.tool;
    }
    int dx=int(std::round(scale*std::clamp(s.sway*660.f-5.f*s.pull,-35.f,35.f)));
    int dy=int(std::round(scale*std::clamp(-s.lift*660.f-10.f*s.pull,-35.f,35.f)));
    V shift{float(dx),float(dy),0};
    V tip=project(model.muzzle+V{0,model.tool?.006f:.05f,0})+shift;
    int margin=int(std::max(12.f,scale*23.f));
    int x0=int(cx)-margin,y0=int(cy)-margin,x1=int(cx)+margin,y1=int(cy)+margin;
    if(s.beam || s.flash>0){
        x0=std::min(x0,int(end.x)-margin);y0=std::min(y0,int(end.y)-margin);
        x1=std::max(x1,int(end.x)+margin);y1=std::max(y1,int(end.y)+margin);
    }
    int gx=int(cache.box[0])+dx,gy=int(cache.box[1])+dy;
    int ex=std::min(int(w),gx+int(cache.box[2])),ey=std::min(int(h),gy+int(cache.box[3]));
    x0=std::max(0,std::min(x0,gx));y0=std::max(0,std::min(y0,gy));
    x1=std::min(int(w),std::max(x1,ex));y1=std::min(int(h),std::max(y1,ey));
    int stride=x1-x0;
    unsigned words=2*stride*(y1-y0);
    if(words>count)return false;
    box[0]=x0;box[1]=y0;box[2]=stride;box[3]=y1-y0;
    std::fill_n(pixels,words,0u);
    int left=std::max(gx,0);
    if(ex>left)for(int y=std::max(gy,0);y<ey;++y){
        auto src=cache.pairs.data()+2*((y-gy)*cache.box[2]+left-gx);
        std::memcpy(pixels+2*((y-y0)*stride+left-x0),src,8*(ex-left));
    }
    Canvas c{pixels,int(box[0]),int(box[1]),int(box[2]),int(box[3])};
    if(model.tool){
        const auto corner=[&](int i){return project(model.mesh.vertices[i].pos)+shift;};
        drawToolScreen(c,corner(0),corner(1),corner(2),corner(3),s.mode,s.locked,s.phase);
    }
    const V cyan=model.tool?V{110,180,255}:V{47,202,255},white={209,254,255};
    if(s.beam && tip.z>0){
        auto arc=[&](V a,V b,float radius,float phase,bool core){
            float dist=std::max(std::abs(a.x-b.x),std::abs(a.y-b.y));
            int steps=std::max(1,int(dist*1.35f));
            for(int j=0;j<=steps;++j){
                float t=float(j)/steps;
                V p=mix(a,b,t);
                float wav=std::sin(t*3.141593f)*scale;
                p.x+=wav*std::sin(t*11.f+phase)*(core?1.4f:3.2f);
                p.y+=wav*std::cos(t*14.f+phase)*(core?1.5f:3.4f);
                float z=.95f/(t/b.z+(1-t)/a.z);
                c.spark(p.x,p.y,radius*scale+.8f,core?.98f:.84f,core?white:cyan,z);
            }
        };
        if(!model.tool)for(V tine:{V{0,.698f,.118f},V{.047f,.697f,.061f},V{-.047f,.697f,.061f}}){
            V a=project(tine)+shift;
            if(a.z>0)arc(a,tip,1.3f,s.phase+tine.x*40.f,false);
        }
        arc(tip,end,s.locked?3.9f:2.1f,s.phase,false);
        arc(tip,end,s.locked?1.9f:.9f,s.phase+2.2f,true);
        c.spark(tip.x,tip.y,11*scale,.9f,cyan,tip.z*.95f);
        c.spark(tip.x,tip.y,4*scale,1.f,white,tip.z*.93f);
    }
    if(s.beam||s.flash>0){
        c.spark(end.x,end.y,(s.locked?13:8)*scale,s.beam?.68f:s.flash,cyan,d*.91f);
        c.spark(end.x,end.y,4*scale,s.beam?1.f:s.flash,white,d*.9f);
    }
    // A hollow sight leaves the point of contact visible. Freeze expands it.
    float radius=(6.f+s.flash*11.f)*scale;
    for(int k=0;k<64;++k){
        float a=k*.09817477f;
        float x=cx+radius*std::cos(a),y=cy+radius*std::sin(a);
        c.spark(x,y,1.9f*scale+.6f,.63f,{3,13,28},.10f);
    }
    for(int k=0;k<64;++k){
        float a=k*.09817477f;
        c.spark(cx+radius*std::cos(a),cy+radius*std::sin(a),1.25f*scale+.6f,.98f,
                s.locked||s.flash>0?cyan:white,.09f);
    }
    c.spark(cx,cy,1.25f*scale+.7f,.99f,white,.08f);
    return true;
}
}} // physgun::render
