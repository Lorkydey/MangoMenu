#include "mango_phys_render.h"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace physgun::render;
int main(int argc,char** argv){
    std::ifstream in("resources/physgun/physgun.mpg",std::ios::binary);
    std::vector<char> raw((std::istreambuf_iterator<char>(in)),{});
    Model gun;
    assert(!raw.empty()&&!gun.load(raw.data(),raw.size()-1));
    assert(gun.load(raw.data(),raw.size()));
    Model tool;
    std::ifstream toolFile("resources/toolgun/toolgun.mpg",std::ios::binary);
    std::vector<char> model((std::istreambuf_iterator<char>(toolFile)),{});
    assert(!model.empty()&&!tool.load(model.data(),model.size()));
    assert(!tool.load(model.data(),model.size()-1,true));
    assert(tool.load(model.data(),model.size(),true));
    for(unsigned w:{800u,1280u,1920u}){
        unsigned h=w==1920?1080:720;
        std::vector<uint32_t> pixels(w*h*2);
        uint32_t box[4]{};
        Shot s{};
        assert(!draw(gun,s,w,h,1,box,pixels.data(),unsigned(pixels.size())));
        s.stamp=1;
        s.beam=s.locked=true;s.phase=1;s.pull=1;
        assert(!draw(gun,s,w,h,1,box,pixels.data(),30));
        auto start=std::chrono::steady_clock::now();
        for(int i=0;i<32;++i){
            s.phase=i*.2f;
            assert(draw(gun,s,w,h,1,box,pixels.data(),unsigned(pixels.size())));
        }
        auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        std::cout<<w<<" x "<<h<<", "<<elapsed*1000/32<<" ms"<<std::endl;
        assert(box[0]+box[2]<=w&&box[1]+box[3]<=h);
        std::vector<uint32_t> frame(w*h,0xff463830);
        unsigned painted=0;
        for(unsigned j=0;j<box[3];++j)for(unsigned i=0;i<box[2];++i){
            const auto* p=pixels.data()+2*(i+j*box[2]);
            if(!*p)continue;
            assert(fbits(p[1])>0 && std::isfinite(fbits(p[1])));
            ++painted;
            auto& at=frame[i+box[0]+(j+box[1])*w];
            at=pack(mix(texel(at),texel(*p),(*p>>24)/255.f),1);
        }
        assert(painted>w*h/60 && painted<w*h/3 && frame[w/2+w*h/2]!=0xff463830);
        if(argc>1&&w==1280)std::ofstream(argv[1],std::ios::binary).write((char*)frame.data(),frame.size()*4);
        // Same viewport, different model. Prove the renderer invalidates
        // its cached grip, animates the tool LCD, and can switch back.
        auto wordsForBox=[](const uint32_t* b){return size_t(b[2])*b[3]*2;};
        std::vector<uint32_t> original(pixels.begin(),pixels.begin()+wordsForBox(box));
        std::vector<uint32_t> previous;
        for(unsigned mode=0;mode<7;++mode) {
            s.mode=mode;
            assert(draw(tool,s,w,h,1,box,pixels.data(),unsigned(pixels.size())));
            assert(box[0]+box[2]<=w&&box[1]+box[3]<=h);
            std::vector<uint32_t> current(pixels.begin(),pixels.begin()+wordsForBox(box));
            assert(current!=original && current!=previous);
            previous.swap(current);
        }
        assert(draw(gun,s,w,h,1,box,pixels.data(),unsigned(pixels.size())));
        assert(wordsForBox(box)==original.size() && std::equal(original.begin(),original.end(),pixels.begin()));
    }
}
