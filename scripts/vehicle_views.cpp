// Optional offline gallery cache for a local installation. Build with the
// same miniz_tinfl.obj and flight.res as the hook. Write only to a new file.
#define MANGO_ARCHIVE_VIEW
#include "../src/mango_vehicle_views.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <atomic>
#include <mutex>
#include <thread>
extern "C" IMAGE_DOS_HEADER __ImageBase;
#include "../src/mango_studio_plates.inc"
using namespace mango_views;

namespace {
bool vehicle(const mango_native::Listing& row){
    std::wstring_view id=row.id;
    if(id.substr(0,5)==L"cars/")return true;
    if(id.substr(0,7)!=L"groups/")return false;
    for(const auto& item:mango_native::catalog)
        if(item.pieces[0]==row.pieces[0] && std::wstring_view(item.id).substr(0,5)==L"cars/")return true;
    return false;
}
std::wstring requestKey(const wchar_t* id){
    uint32_t hash=nameKey(id);
    wchar_t leaf[48]{};
    swprintf_s(leaf,L"\\01_%06X_%06X_00_%u.m3d",mango_models::vehiclePaint(hash),
               mango_models::vehicleTrim,(hash>>4)%8);
    auto path=std::wstring(mango_models::gameMarker)+id+leaf;
    std::replace(path.begin(),path.end(),L'/',L'\\');
    return path;
}
// Store the exact rectangle that differs from the shared hangar, including
// shadows and reflections. No resampling or lossy compression.
bool saveTile(std::ofstream& file,Frame& f,const std::vector<Pixel>& plate,const std::vector<Pixel>& image){
    int l=W,t=H,r=0,b=0;
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        auto i=y*W+x;
        if(!std::memcmp(&plate[i],&image[i],sizeof(Pixel)))continue;
        l=std::min(l,x);r=std::max(r,x+1);t=std::min(t,y);b=std::max(b,y+1);
    }
    if(l>=r || t>=b)return false;
    f.x=uint16_t(l);f.y=uint16_t(t);f.w=uint16_t(r-l);f.h=uint16_t(b-t);
    f.checksum=checksum(image);
    f.offset=uint32_t(file.tellp());
    for(int y=t;y<b;++y)
        if(!file.write(reinterpret_cast<const char*>(image.data()+y*W+l),f.w*sizeof(Pixel)))return false;
    return true;
}
bool generate(const fs::path& path,const std::vector<Pixel>* plates[]){
    if(fs::exists(path))return false;
    Index index{};
    if(!fingerprint(mango_native::root(),index.sources))return false;
    std::ofstream file(path,std::ios::binary);
    if(!file.write(reinterpret_cast<const char*>(&index),sizeof index))return false;
    std::mutex lock;
    std::atomic<size_t> next{0};
    std::atomic<bool> failed{false};
    int count=0,textured=0;
    auto build=[&]{
        while(!failed){
            const auto i=next++;
            if(i>=entries)return;
            const auto& row=mango_native::catalog[i];
            if(!vehicle(row))continue;
            Frame& f=index.frames[i];
            f.name=nameKey(row.id);
            f.paint=mango_models::vehiclePaint(f.name);
            f.trim=mango_models::vehicleTrim;
            Model model;
            std::vector<Pixel> px;
            if(!mango_native::load(model,requestKey(row.id),true,f.paint,f.trim) ||
               !model.triangles || !model.highDetail || model.h.room!=1){
                fprintf(stderr,"No detailed model for %ls\n",row.id);failed=true;return;
            }
            f.wide=wideBay(model.h,0);
            if(!model.project(0,px,plates[f.wide]) || px.size()!=N){failed=true;return;}
            std::lock_guard<std::mutex> guard(lock);
            if(!saveTile(file,f,*plates[f.wide],px)){failed=true;return;}
            if(std::any_of(model.coat.faces.begin(),model.coat.faces.end(),
                [](const auto& face){return face.map!=0;}))++textured;
            if(++count%50==0)printf("Rendered %d\n",count);
        }
    };
    std::thread a(build),b(build);
    build();a.join();b.join();
    if(failed)return false;
    file.seekp(0);
    file.write(reinterpret_cast<const char*>(&index),sizeof index);
    file.close();
    printf("Rendered %d detailed views (%d with texture pages)\n",count,textured);
    return bool(file);
}
bool verify(const fs::path& path,const std::vector<Pixel>* plates[]){
    Store store(mango_native::root(),path);
    int cars=0,groups=0;
    std::vector<double> timings;
    std::vector<Pixel> px;
    for(const auto& row:mango_native::catalog){
        auto key=requestKey(row.id);
        auto start=std::chrono::steady_clock::now();
        auto f=store.match(key,0);
        if(!vehicle(row)){if(f)return false;continue;}
        if(!f || !store.read(*f,*plates[f->wide],px) || px.size()!=N)return false;
        timings.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
        if(store.match(key,1) || store.match(key,angles))return false;
        auto at=key.find_last_of(L'\\')+4;
        key[at]=key[at]=='F'?'0':'F';
        if(store.match(key,0))return false;
        if(row.id[0]==L'c')++cars;else ++groups;
    }
    if(!cars || !groups)return false;
    std::sort(timings.begin(),timings.end());
    printf("PASS %d vehicles and %d categories. Cached read + verify: median %.3f ms, p95 %.3f ms. %llu bytes\n",
           cars,groups,timings[timings.size()/2],timings[timings.size()*95/100],
           static_cast<unsigned long long>(fs::file_size(path)));
    return true;
}
}
int wmain(int argc,wchar_t**argv){
    setbuf(stdout,nullptr);
    if(argc!=3 || (wcscmp(argv[1],L"--build") && wcscmp(argv[1],L"--verify")))return 2;
    if(mango_native::root().empty() || FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 3;
    Microsoft::WRL::ComPtr<IWICImagingFactory> wic;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic))))return 4;
    const std::vector<Pixel>* plates[]={&flightStudio(wic.Get(),false),&flightStudio(wic.Get(),true)};
    if(plates[0]->size()!=N || plates[1]->size()!=N)return 5;
    wic.Reset();
    CoUninitialize();
    if(!wcscmp(argv[1],L"--build") && !generate(argv[2],plates))return 6;
    return verify(argv[2],plates)?0:7;
}
