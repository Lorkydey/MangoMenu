// Included inside physgun::render after Canvas. Only the Toolgun's LCD changes
// while idling. The surrounding 3D model stays in the normal viewmodel cache.
#pragma once
namespace lcd {
struct Page {
    uint8_t px[64][64]{};
    void rect(int x,int y,int w,int h,uint8_t ink) {
        for(int j=y;j<y+h;++j)std::memset(px[j]+x,ink,w);
    }
    void glyph(char ch,int x,int y,int scale,uint8_t ink) {
        // Five columns, bit 0 is the first row.
        static constexpr char alphabet[]="01234567ACDEFILMNOPRSVWYZ";
        static constexpr uint8_t columns[][5]={
            {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
            {24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,48},{1,113,9,5,3},
            {126,9,9,9,126},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},
            {127,9,9,9,1},{0,65,127,65,0},{127,64,64,64,64},{127,2,12,2,127},
            {127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{127,9,25,41,70},
            {38,73,73,73,50},{31,32,64,32,31},{63,64,56,64,63},{7,8,112,8,7},
            {97,81,73,69,67}
        };
        static_assert(sizeof(alphabet)-1==std::size(columns));
        const auto* p=std::strchr(alphabet,ch);
        if(!p||!ch)return;
        for(int i=0;i<5;++i)for(int j=0;j<7;++j)
            if(columns[p-alphabet][i]&(1<<j))rect(x+i*scale,y+j*scale,scale,scale,ink);
    }
    void build(unsigned mode) {
        static constexpr const char* names[]={"SPAWN","EASY WELD","WELD","COPY","FREEZE","COLLISION","REMOVE"};
        // 11 x 11 pictograms, one bit per dot.
        static constexpr uint16_t icons[][11]={
            {32,32,248,32,32,0,910,514,514,514,1022}, // spawn
            {15,137,137,911,0,0,0,1934,1160,1160,1920}, // snap
            {32,292,136,0,32,1911,32,0,136,292,32}, // weld
            {127,65,65,65,2033,1105,1119,1040,1040,1040,2032}, // copy
            {32,168,112,546,292,2047,292,546,112,168,32}, // freeze
            {32,32,292,168,1105,2015,1105,168,292,32,32}, // collision
            {0,774,910,476,248,112,248,476,910,774,0} // remove
        };
        rect(0,0,64,12,2);
        glyph('0',4,3,1,1);
        glyph(char('1'+mode),10,3,1,1);
        for(int n=0;n<4;++n)rect(46+n*4,8-n*2,3,2+n*2,1);
        for(int j=0;j<11;++j)for(int i=0;i<11;++i)
            if(icons[mode][j]&(1<<i))rect(21+i*2,15+j*2,2,2,3);
        const char* title=names[mode];
        const int chars=int(std::strlen(title)),scale=chars<=5?2:1;
        const int x=(64-(6*chars-1)*scale)/2;
        for(int i=0;i<chars;++i)glyph(title[i],x+i*6*scale,47-7*scale/2,scale,4);
        for(unsigned i=0;i<7;++i)rect(5+i*8,57,6,3,i==mode?5:6);
    }
};
} // namespace lcd

inline void drawToolScreen(Canvas& c,V tr,V tl,V bl,V br,unsigned mode,bool selected,float phase) {
    static constexpr V accents[]={{58,219,251},{255,169,48},{255,218,87},{92,238,167},
                                  {121,176,255},{204,140,255},{255,89,75}};
    if(mode>=std::size(accents)||!std::isfinite(phase)||!finite(tl)||!finite(tr)||!finite(bl)||!finite(br)||
       std::min({tl.z,tr.z,bl.z,br.z})<.1f)return;
    static const auto pages=[]{
        std::array<lcd::Page,7> out{};
        for(unsigned i=0;i<out.size();++i)out[i].build(i);
        return out;
    }();
    const auto& page=pages[mode];
    const V tint=accents[mode];
    const float pulse=selected?.83f+.17f*std::sin(phase):.73f;
    const V inks[]={{7,19,29},{6,20,30},tint*.9f,tint*pulse,{237,252,255},
                    selected?mix(tint,{255,255,255},pulse):tint,{34,59,73}};
    // The four display corners are coplanar. Invert their camera projection once
    // and interpolate u/z, v/z and 1/z across the cropped bounds in screen space.
    const V origin={0,0,tl.z};
    auto relative=[tl](V p){return V{(p.x-tl.x)*p.z,(p.y-tl.y)*p.z,p.z-tl.z};};
    const V a=relative(tr),b=relative(bl);
    const float det=dot(cross(a,b),origin);
    if(!(det>.001f))return;
    const V u=cross(b,origin)*(1.f/det),v=cross(origin,a)*(1.f/det),d=cross(a,b)*(1.f/det);
    const int left=std::max(c.x0,int(std::min({tl.x,bl.x,tr.x,br.x})));
    const int right=std::min(c.x0+c.w,int(std::max({tl.x,bl.x,tr.x,br.x}))+1);
    const int top=std::max(c.y0,int(std::min({tl.y,bl.y,tr.y,br.y})));
    const int bottom=std::min(c.y0+c.h,int(std::max({tl.y,bl.y,tr.y,br.y}))+1);
    for(int y=top;y<bottom;++y){
        V p{left+.5f-tl.x,y+.5f-tl.y,1};
        float uz=dot(u,p),vz=dot(v,p),iz=dot(d,p);
        for(int x=left;x<right;++x,uz+=u.x,vz+=v.x,iz+=d.x){
            if(uz<0||uz>=iz||vz<0||vz>=iz)continue;
            const float z=1.f/iz;
            int i=std::min(63,int(64*uz*z)),j=std::min(63,int(64*vz*z));
            c.put(x,y,z-.0005f,1.f,inks[page.px[j][i]]);
        }
    }
}
