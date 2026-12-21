#pragma once
#include "mango_scene.h"
#ifdef MANGO_ARCHIVE_VIEW
#include "mango_native.h"
#endif
#include <cwchar>

// Original, self-contained illustrations. No game files or downloaded gallery
// needed. Build a surface once, on the overlay thread, and reuse MNG3's camera,
// materials, bitmap budget and studio lighting for subsequent orbit views.
namespace mango_models {
using namespace mango_scene;
constexpr wchar_t marker[] = L"\\MangoMenu\\gallery\\3d\\@studio\\";
constexpr wchar_t gameMarker[] = L"\\MangoMenu\\gallery\\3d\\@game\\";
inline bool gameView(const std::wstring& name) {
    return name.find(gameMarker)!=name.npos && scenePath(name);
}
inline bool local(const std::wstring& name) {
    auto p=name;
    std::replace(p.begin(),p.end(),L'/',L'\\');
    return scenePath(p) && p.find(marker)!=p.npos;
}
enum Shape { Sport, Saloon, Pickup, Van, Bike, Boat, Jet, Heli, Bus, Utility,
             Sidearm, Revolver, Carbine, LongGun, Launcher, Blade, Club, Grenade, Tool, Limit };
// Shared by the gallery and the optional offline first-view renderer.
inline unsigned vehiclePaint(uint32_t hash){
    constexpr unsigned paints[]={0xDD533C,0x3784AF,0xFFA329,0x37A7A0,0x667488,0xCFD6D7,0x7C69B4,0xB42238};
    return paints[hash%std::size(paints)];
}
constexpr unsigned vehicleTrim=0x88939F;
struct Point {float x,y,z;};
struct Builder {
    Model& m;
    bool bench;
    unsigned paint, trim, flags;
    int style;
    static constexpr unsigned tyre=0x262933, steel=0xABB4BE, dark=0x363D49, black=0x191C27,
                              amber=0xFFAA36, lamp=0xE2FCFF, red=0xF1372B;
    void sample(Point p,Point n,unsigned rgb,int gloss) {
        auto q=[](float v){return int16_t(std::clamp(v,-.5f,.5f)*60000.f);};
        // Weapons lie flat, vehicles face out of the bay.
        if(bench){p={p.x,p.z,-p.y}; n={n.x,n.z,-n.y};}
        else {p={-p.z,p.y,-p.x}; n={-n.z,n.y,-n.x};}
        Sample s{q(p.x),q(p.y),q(p.z),int8_t(n.x*127),int8_t(n.y*127),int8_t(n.z*127),
                 uint8_t(rgb>>16),uint8_t(rgb>>8),uint8_t(rgb),uint8_t(gloss)};
        auto ptr=reinterpret_cast<unsigned char*>(&s);
        m.data.insert(m.data.end(),ptr,ptr+stride);
    }
    // Rounded bevels, tapered bodies and swept surfaces. Units are thousandths of the span.
    template<typename X,typename Y,typename Z,typename Wd,typename Ht,typename D,typename R=float,typename T=float,typename L=float>
    void form(X x0,Y y0,Z z0,Wd w0,Ht h0,D d0,unsigned color,
              R r0=0,T t0=0,L l0=0,int gloss=90) {
        surface(float(x0),float(y0),float(z0),float(w0),float(h0),float(d0),color,float(r0),float(t0),float(l0),gloss);
    }
    void surface(float x,float y,float z,float w,float h,float d,unsigned color,
                 float radius,float taper,float lean,int gloss) {
        const float half[]={w/2,h/2,d/2};
        radius=std::min({radius,half[0],half[1],half[2]});
        for(int axis=0;axis<3;++axis) {
            int a=(axis+1)%3,b=(axis+2)%3;
            int u=1+int(half[a]*.60f),v=1+int(half[b]*.60f);
            for(int sign:{-1,1})for(int i=0;i<=u;++i)for(int j=0;j<=v;++j) {
                float p[3]{},n[3]{};
                p[axis]=sign*half[axis];p[a]=half[a]*(2.f*i/u-1);p[b]=half[b]*(2.f*j/v-1);
                if(radius>0) {
                    for(int t=0;t<3;++t)n[t]=p[t]-std::clamp(p[t],radius-half[t],half[t]-radius);
                    float inv=1.f/std::sqrt(sq(n[0])+sq(n[1])+sq(n[2]));
                    for(int t=0;t<3;++t){p[t]-=n[t]*(1-radius*inv);n[t]*=inv;}
                } else n[axis]=float(sign);
                float rise=p[1]/h+.5f;
                p[0]=p[0]*(1-taper*rise)+lean*(rise-.5f);
                sample({(x+p[0])*.001f,(y+p[1])*.001f,(z+p[2])*.001f},{n[0],n[1],n[2]},color,gloss);
            }
        }
    }
    void wheel(int x,int y,int z,int r) {
        int dir=z<0?-1:1;
        for(int i=-31;i<=31;i+=2)for(int j=0;j<320;j++){
            float a=j*.019635f,c=std::cos(a),s=std::sin(a);
            sample({(x+r*c)*.001f,(y+r*s)*.001f,(z+i)*.001f},{c,s,0},tyre,14);
        }
        // Circular faces with alternating spoke and inner brake highlights.
        for(int face:{-1,1})for(int i=0;i<=r;i+=2)for(int j=0;j<320;j++){
            float a=j*.019635f,c=std::cos(a),s=std::sin(a),f=float(i)/r;
            bool rim=f<.69f;
            unsigned col=!rim ? tyre : f>.61f||f<.16f||std::cos(a*(5+style%4))>.45f ? trim :
                         f<.5f && c<-.1f ? red : dark;
            float k=f>.8f?.7f:.05f;
            sample({(x+i*c)*.001f,(y+i*s)*.001f,(z+face*dir*(41.f-std::max(0.f,f-.8f)*64))*.001f},
                   {k*c,k*s,face*dir*(1-k*.42f)},col,rim?180:15);
        }
    }
    void coupe(bool sport,unsigned glass) {
        // Evaluate the arch, roofline and shoulder curves in side profile.
        // Taper the nose and tail, then shade with the profile derivatives.
        float axle=302.f+style*3,rad=(sport?83.f:89.f)+(flags&2?6:0);
        const float bottom=-133,hub=-101;
        for(int i=-160;i<=160;++i) {
            float x=i*3.f,u=x/480,edge=std::pow(std::abs(u),6.f);
            float arch=std::max(0.f,sq(rad+8)-sq(std::abs(x)-axle));
            float low=arch>0 ? hub+std::sqrt(arch) : bottom;
            float top=26-16*u-36*edge+(sport?-10:14)+11*std::cos(u*8.f+1);
            float width=189-46*edge+10*sq(u);
            for(int j=0;j<=138;++j) {
                float q=(j-69)/69.f;
                float z=q*width;
                float flank=std::abs(q);
                float y=top+18*std::exp(-sq((flank-.81f)*8))-18*std::pow(flank,12.f);
                float nz=(q>0?1.f:-1.f)*std::min(.89f,.05f+std::pow(flank,11.f));
                float nx=.08f+.42f*u*edge;
                sample({x/1000,y/1000,z/1000},{nx,std::sqrt(std::max(.01f,1-sq(nz)-sq(nx))),nz},paint,194);
            }
            for(int side:{-1,1})for(float y=low;y<=top-7;y+=2) {
                float f=(y-bottom)/(top-bottom);
                float z=width-17*sq(f-.75f)-6*std::exp(-sq((f-.44f)*10));
                unsigned col=y<bottom+14?black:((std::abs(x-165)<2||std::abs(x+182)<2)&&y<-12)?dark:paint;
                sample({x/1000,y/1000,z*side/1000},{.35f*u*edge,f-.61f,side*.88f},col,168);
            }
        }
        form(0,-70,0,939,112,276,paint,44,.03f,0,185);
        form(-27,37,0,572,119,330,glass,24,.51f,-27,223);
        form(-43,95,0,289,19,303,paint,9,.05f,0,212);
        form(466,-71,0,31,53,282,black,12,.15f);
        form(480,-75,0,7,5,217,steel);
        form(436,-124,0,89,13,327,tyre,6);
        form(-452,-31,0,74,63,315,dark,23);
        form(-441,-122,0,85,22,337,black,7);
        for(int s:{-1,1}){
            form(-78,44,s*164,21,99,10,black,4,0,14);
            form(178,27,s*177,21,51,25,dark,5,0,-12);
            form(164,51,s*199,56,22,47,paint,10);
            form(-116,-23,s*185,49,7,10,steel,3);
            form(3,-124,s*183,393,16,19,dark,7);
            form(441,-36,s*119,72,25,81,black,11);
            form(449,-32,s*120,68,12,79,lamp,5);
            form(429,-91,s*130,71,38,53,black,12);
            form(-483,-17,s*102,17,22,105,red,8);
            form(-473,-102,s*113,36,22,51,steel,8);
            form(-490,-102,s*113,7,14,39,black,3);
            for(int i:{-1,1})wheel(i*int(axle),int(hub),s*159,int(rad));
            if(flags&4)form(-404,68,118*s,17,79,16,black);
        }
        if(flags&4)form(-416,113,0,91,13,391,trim,6);
    }
    void vehicle(int kind) {
        unsigned glass=flags&1?0x13182B:0x35526B;
        if(kind==Sport || kind==Saloon)return coupe(kind==Sport,glass);
        if(kind==Jet || kind==Heli) {
            bool heli=kind==Heli;
            form(-10,0,0,heli?710:955,heli?146:104,heli?130:105,paint,54);
            form(246,36,0,heli?265:175,112,heli?151:86,glass,43,.32f,-20,224);
            form(-340,69,0,180,167,20,paint,6,.65f,-68);
            form(-344,27,0,108,14,319,trim,5);
            if(heli) {
                form(135,148,0,18,142,18,steel);
                form(45,213,0,880,9,24,black); form(135,213,0,24,9,880,black);
                for(int s:{-1,1}){
                    form(135,-113,s*82,385,15,16,dark,7);
                    for(int x:{25,227})form(x,-71,s*82,17,86,17,steel);
                }
            } else {
                for(int i=0;i<145;i++)for(int s:{-1,1})
                    form(47-i*1.6f,-6,s*(50+i*3),239-i,19,4,paint);
                for(int s:{-1,1}){
                    form(55,-61,177*s,184,75,72,dark,34);
                    form(135,-61,177*s,38,78,75,steel,18);
                    form(153,-61,177*s,11,54,54,black,5);
                    form(-72,-122,85*s,15,150,15,steel);
                    wheel(-72,-170,86*s,43);
                }
                form(294,-120,0,12,153,13,steel); wheel(294,-175,0,38);
            }
            return;
        }
        if(kind==Boat){
            form(0,-62,0,802,164,335,paint,33,-.18f,65);
            form(20,25,0,943,21,342,steel,10);
            form(20,68,0,314,93,270,glass,22,.55f,-55);
            form(-406,4,0,145,211,142,dark,33);
            return;
        }
        if(kind==Bike){
            for(int i:{-1,1})wheel(i*309,-112,0,161);
            form(-27,-50,0,463,221,158,dark,65);
            form(-153,63,0,319,74,130,black,37);
            form(92,112,0,248,134,170,paint,64);
            form(246,57,0,41,390,60,steel,15,0,-142);
            form(201,254,0,23,26,307,black,11);
            form(262,174,0,82,92,114,lamp,41);
            return;
        }
        const bool pickup=kind==Pickup, van=kind==Van || kind==Bus;
        int roof=van?214:pickup||kind==Utility?163:120;
        int cabin=van?804:pickup?396:kind==Utility?668:553;
        int offset=van?-42:pickup?95:kind==Utility?-90:-28;
        int base=5;
        form(0,-54,0,957,157,389,paint,39,.045f,0,179);
        form(-4,-116,0,945,36,392,dark,14);
        form(offset,base+roof/2,0,cabin,roof,353,glass,21,van?.06f:.28f,-24,196);
        form(offset-12,base+roof,0,cabin*(van?.95f:.75f),24,344,paint,11);
        form(315,base,0,285,30,360,paint,14);
        form(472,-64,0,21,60,182,black,6);
        form(484,-64,0,7,9,147,steel);
        if(pickup)form(-294,24,0,305,16,294,black,6);
        for(int s:{-1,1}){
            form(465,-22,136*s,32,31,86,lamp,12);
            form(-468,-17,129*s,26,36,102,red,9);
            form(offset-20,base+roof/2,s*176,23,roof,10,black,4);
            form(141,base+32,s*200,59,31,55,paint,14);
            form(-25,-22,s*194,51,10,5,steel);
            for(int i:{-1,1})wheel(i*(301+style*4),-108,s*177,(pickup?99:85)+(flags&2?8:0));
            if(flags&4)form(-407,58,139*s,16,116,14,black);
        }
        if(flags&4)form(-409,115,0,96,16,438,trim,6);
    }
    void weapon(int kind) {
        if(kind==Blade||kind==Club||kind==Tool) {
            form(-273,0,0,372,72,61,dark,29);
            for(int i=0;i<10;i++)form(-435+i*35,0,0,10,74,63,black,5);
            if(kind==Blade) {
                form(-98,0,0,32,139,51,trim,12);
                form(159,12,0,494,109,26,steel,12,-.14f,40);
                form(160,34,14,379,11,5,dark);
            } else {
                form(134,0,0,656,112,110,paint,54);
                if(kind==Tool)form(361,0,0,173,325,129,steel,38);
            }
            return;
        }
        if(kind==Grenade) {
            form(0,-90,0,563,682,537,0x69734A,247);
            form(0,279,0,223,174,194,black,33);
            form(132,376,0,435,47,83,steel,14);form(343,132,0,47,511,84,steel,12,0,-54);
            return;
        }
        bool pistol=kind==Sidearm||kind==Revolver;
        int t=pistol?2:1;
        if(!pistol){
            form(-341,-6,0,267,125,65,kind==LongGun?0x945E38:dark,16,.22f,12);
            form(-465,-10,0,31,148,77,black,12);
        }
        form(-42,26,0,427,107*t,82*t,dark,14);
        form(-17,68*t,0,pistol?536:424,60*t,85*t,paint,11);
        form(-183,-95*t,0,87*t,188*t,71*t,black,17,.14f,49*t);
        for(int j=0;j<6;++j)form(-194+j*7,41*t,0,5,83*t,88*t,black);
        form(-65,-64*t,0,156,12*t,38*t,steel,5);
        form(9,-30*t,0,13,74*t,39*t,dark);
        form(-66,-20*t,0,11,61*t,21*t,steel,4,0,14);
        form(238,52*t,0,pistol?119:456,kind==Launcher?133:38*t,41*t,black,19);
        if(pistol){
            form(-212,-202,0,151,248,153,dark,23,.06f,39);
            form(-222,-331,0,201,32,158,tyre,12);
            for(int side:{-1,1}){
                form(-210,-200,side*76,116,209,8,0x4F4F50,4,.09f,35);
                for(int j=0;j<15;++j)form(-222+j*2,-281+j*12,side*82,98,4,5,black,2);
                for(int j=0;j<9;++j)form(-236+j*10,143,side*85,5,80,5,black,2,0,11);
                form(70,144,side*85,143,37,4,dark,2);
                form(66,149,side*88,83,6,6,steel,2);
                form(-123,72,side*85,72,14,9,black,4);
                form(-117,74,side*91,24,7,5,trim,2);
                form(-149,10,side*84,13,13,11,steel,5);
            }
            form(-215,207,0,47,32,90,black,8);
            form(208,206,0,29,34,32,black,6);
            form(208,224,0,19,6,27,amber,2);
            form(96,5,0,180,27,133,black,9);
            form(-46,-75,0,18,87,28,steel,6,0,-21);
            form(4,-90,0,22,99,70,dark,9);
        }
        if(kind==Revolver)form(-10,49,0,174,193,186,steel,58);
        if(!pistol)form(193,15,0,215,72,85,kind==LongGun?0x98603D:paint,18);
        if(kind==Carbine||kind==LongGun)form(50,-77,0,70,152,52,dark,9,0,-21);
        if(flags&1)form(pistol?376:412,52*t,0,160,63*t,65*t,tyre,25);
        if(flags&2) {
            form(-52,111*t,0,66,60*t,54,dark);
            form(-46,141*t,0,197,47*t,53*t,black,19);
            form(48,141*t,0,52,61*t,65*t,trim,17);
        }
        if(flags&4)form(pistol?-226:62,pistol?-388:-164,0,87*t,56*t,67*t,trim,18);
        if(flags&8)form(169,-45*t,0,104,75,76,trim,13);
    }
};
inline bool load(Model& model,const std::wstring& key) {
    if(!local(key) && !gameView(key))return model.load(key);
#ifdef MANGO_ARCHIVE_VIEW
    const auto generation=mango_native::previewGeneration.load(std::memory_order_acquire);
    if(model.finishGeneration!=generation){
        model.key.clear();
        model.finishGeneration=generation;
    }
#endif
    if(model.key==key && !model.data.empty())return true;
    unsigned kind,body,trim,flags,variant;
    const auto leaf=key.substr(key.find_last_of(L"/\\")+1);
    if(leaf.size()!=25 || swscanf_s(leaf.c_str(),L"%2u_%6x_%6x_%2x_%1u.m3d",&kind,&body,&trim,&flags,&variant)!=5 ||
       kind>=Limit || variant>7)return false;
    bool bench=kind>=Sidearm;
#ifdef MANGO_ARCHIVE_VIEW
    if(gameView(key) && mango_native::load(model,key,!bench,body,trim))return true;
#endif
    float length=kind==Jet?23.f:kind==Heli?13.f:kind==Bike?2.1f:kind==Boat?7.f:kind==Bus?11.f:
                 !bench?4.7f:kind==Sidearm||kind==Revolver?.36f:kind==Grenade?.15f:kind==Blade?.38f:1.04f;
    model.key.clear(); model.data.clear();model.anchors.clear();model.coat={};model.triangles=model.highDetail=false;
    model.data.reserve(500000*stride);
    Builder b{model,bench,body,trim,flags,int(variant)};
    if(bench)b.weapon(kind);else b.vehicle(kind);
    model.h={{'M','N','G','3'},bench?2u:1u,length,length*(bench?.21f:kind==Bike?.56f:.41f),
             length*(bench?.7f:1.f),292.f,uint32_t(model.data.size()/stride)};
    if(!bench)model.fitted=FlightCamera::fit(model.h,model.data);
    model.key=key;
    return model.h.count>0;
}
} // namespace mango_models
