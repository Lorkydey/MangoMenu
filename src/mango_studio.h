#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// The overlay already owns a WIC decoder on its render thread. Process only
// Mango's transparent cutouts there, once per cache fill, never on a game tick.
// HD art and photos with an opaque backdrop keep their original lighting.
namespace mango_studio {
enum class Kind { Other, Car, Item, HD };
inline Kind classify(std::wstring path) {
    std::replace(path.begin(),path.end(),L'/',L'\\');
    const std::wstring prefix = L"\\MangoMenu\\gallery\\";
    const auto at = path.rfind(prefix);
    if (at == path.npos) return Kind::Other;
    const auto leaf = path.substr(at+prefix.size());
    if (leaf.find(L"..") != leaf.npos) return Kind::Other;
    if (leaf.rfind(L"3d\\",0)==0) return Kind::HD;
    if (leaf.rfind(L"hd\\",0)==0) return Kind::HD;
    if (leaf.rfind(L"cars\\",0)==0) return Kind::Car;
    if (leaf.rfind(L"items\\",0)==0 || leaf.rfind(L"groups\\",0)==0) return Kind::Item;
    return Kind::Other;
}
struct Pixel { unsigned char b,g,r,a; };
static_assert(sizeof(Pixel)==4,"WIC PBGRA");
inline unsigned char channel(float n) { return static_cast<unsigned char>(std::clamp(n+.5f,0.f,255.f)); }
inline float sat(float n) { return std::clamp(n,0.f,1.f); }
inline void shade(std::vector<Pixel>& pixels,int w,int h,Kind kind) {
    if (kind!=Kind::Car && kind!=Kind::Item) return;
    if (w<64 || h<32 || w>960 || h>528 || size_t(w*h)!=pixels.size()) return;
    if (pixels[0].a || pixels[w-1].a || pixels.back().a || pixels[(h-1)*w].a) return;
    const bool car = kind==Kind::Car;
    // Integral alpha and luma allow a wide penumbra and a narrow contact
    // shadow without sampling a large kernel at every pixel.
    const int stride = w+1;
    struct Sum { int a=0, l=0; };
    std::vector<Sum> sums(stride*(h+1));
    std::vector<int> floor(w,0);
    int base = 0;
    for (int y=0;y<h;y++) {
        Sum row;
        for (int x=0;x<w;x++) {
            auto p = pixels[y*w+x];
            if (p.a>128) { floor[x]=y; base=y; }
            row.a+=p.a;
            row.l+=(p.r*3+p.g*6+p.b)/10;
            const auto above = sums[y*stride+x+1];
            sums[(y+1)*stride+x+1]={above.a+row.a,above.l+row.l};
        }
    }
    if (!base) return;
    auto box = [&](int x,int y,int r) {
        const int a=std::max(0,x-r), b=std::min(w,x+r+1);
        const int c=std::max(0,y-r)*stride, d=std::clamp(y+r+1,0,h)*stride;
        const Sum tl=sums[c+a], br=sums[d+b], tr=sums[c+b], bl=sums[d+a];
        return Sum{br.a-tr.a-bl.a+tl.a,br.l-tr.l-bl.l+tl.l};
    };
    const int r=std::max(1,w/200), blur=r*5;
    const float inv=1.f/(255.f*(2*blur+1)*(2*blur+1));
    // A soft floor follows the lower silhouette, including raised rear wheels.
    std::vector<float> contact(w,0.f);
    if (car) for (int x=0;x<w;x++) {
        for (int j=std::max(0,x-blur);j<=std::min(w-1,x+blur);++j)
            contact[x]=std::max(contact[x],floor[j]-.35f*std::abs(j-x));
    }
    for (int y=0;y<h;y++) {
        const float v=float(y)/h;
        for (int x=0;x<w;x++) {
            auto& p=pixels[y*w+x];
            const float u=float(x)/w, a=p.a/255.f;
            const float dx=(u-.51f)*1.6f, dy=(v-.39f)*1.35f;
            const float light=sat(1.f-dx*dx-dy*dy);
            const float floorLight=sat((v-.59f)*5.f)*(1.f-v)*light;
            float b=0,g=0,red=0;
            if (p.a<255) {
                const float soft=box(x,y-r*3,blur).a*inv;
                const float nearShadow=box(x,y-r,r).a/(255.f*(2*r+1)*(2*r+1));
                float shadow=.44f*soft+.21f*nearShadow;
                if (car) {
                    const float dist=std::abs(y-contact[x]-r);
                    const float ground=sat((contact[x]-base*.52f)/(.2f*h));
                    shadow+=ground*(.56f*sat(1.f-dist/(5*r))+.26f*sat(1.f-dist/(11*r)));
                }
                const float bg=(1.f-a)*(1.f-std::min(.89f,shadow));
                b=(32+62*light+75*floorLight+12*(1-u))*bg;
                g=(18+31*light+87*floorLight+15*u)*bg;
                red=(28+53*light+113*floorLight+30*u)*bg;
            }
            if (p.a) {
                const auto local=box(x,y,r);
                const float luma=(.3f*p.r+.6f*p.g+.1f*p.b);
                const float detail=std::clamp(luma-float(local.l)*p.a/std::max(local.a,1),-26.f,26.f);
                const float gain=1.045f+.08f*(.5f-v);
                // A fixed, subtle metallic grain in midtones keeps flat fills
                // from looking plastic and does not shimmer between frames.
                unsigned seed=unsigned(y*w+x)*0x9E3779B1u;
                seed=(seed^(seed>>15))*0x85EBCA77u;
                const float grain=(int(seed>>24)-127)*.018f*sat((luma-24.f)/55.f)*sat((224.f-luma)/42.f);
                const float curve=.46f*detail+(grain-6.f)*a;
                const float rim=sat(1.f-local.a/(255.f*(2*r+1)*(2*r+1)))*a*light;
                red+=p.r*gain+curve+rim*(15+24*u);
                g+=p.g*gain+curve+rim*19;
                b+=p.b*gain+curve+rim*(38-23*u);
            }
            p={channel(b),channel(g),channel(red),255};
        }
    }
}
} // namespace mango_studio
