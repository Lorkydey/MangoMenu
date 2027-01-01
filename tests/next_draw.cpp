// Standalone MSVC test. Real WIC decoding, synthetic camera and asynchronous rays.
#include "kerosene.h"
#include "mango_next_chase.h"
#include "mango_next_draw.h"
#include <cassert>
#include <filesystem>
#include <wincodec.h>
#include <wrl/client.h>
namespace fs = std::filesystem;
namespace fixture {
Vector3 origin{}, positions[16]{};
float yaw = 0, fov = 90, aspect = 2;
int starts = 0, polls = 0, registrations = 0;
int status = 2;
bool blocked = false, reject = false;
bool objects = false;
struct Face { Vector3 tl,tr,bl; };
Face faces[2]{};
int faceCount = 0;
ULONGLONG clockMs = 10000;
ULONGLONG ticks(){return clockMs;}
Entity collision{}, car{};
constexpr Ped self{14, 1};
struct Sprite { int id; float x,y,w,h; };
std::vector<Sprite> drawn;
std::string registered;
fs::path root;
int texture(const char* path) {
    registered = path;
    return reject ? -1 : registrations++;
}
void display(int id,float x,float y,float w,float h,float opacity) {
    assert(opacity == 1 && id >= 0);
    drawn.push_back({id,x,y,w,h});
}
Vector3 GET_FINAL_RENDERED_CAM_COORD(){return origin;}
Vector3 GET_FINAL_RENDERED_CAM_ROT(int order){assert(order==2);return {0,0,yaw};}
float GET_FINAL_RENDERED_CAM_FOV(){return fov;}
int START_SHAPE_TEST_LOS_PROBE(Vector3,Vector3,int bits,Entity ignore,int) {
    assert((bits & 1) && !(bits & 4) && ignore == (car.valid()?car:self));
    return ++starts;
}
Hash GET_SHAPE_TEST_RESULT(int token,Any hit,Any end,Any normal,Any entity,BOOL) {
    assert(token > 0 && token <= starts && !((hit|end|normal|entity)&15));
    ++polls;
    *reinterpret_cast<uint64_t*>(hit) = blocked;
    std::memcpy(reinterpret_cast<void*>(entity), &collision, sizeof collision);
    return status;
}
}
namespace nextbots::chase {
bool objectMode(){ return fixture::objects; }
bool face(int i, Vector3 eye, Vector3& tl, Vector3& tr, Vector3& bl) {
    using namespace fixture;
    assert(objects && eye.x==origin.x && eye.y==origin.y && eye.z==origin.z);
    if (i<0 || i>=faceCount) return false;
    tl=faces[i].tl; tr=faces[i].tr; bl=faces[i].bl;
    return true;
}
}
namespace game {
using namespace fixture;
bool exists(const Entity& p){return p.valid() && p.a < 16;}
Vector3 coords(const Entity& p){assert(exists(p));return positions[p.a];}
Ped me(){return self;}
Vehicle vehicle(){return car;}
bool rotIsDegrees(){return false;}
Vector3 rotToDir(Vector3 r){return {-std::sin(r.z), std::cos(r.z), 0};}
bool worldToScreen(Vector3 p,float* x,float* y) {
    // Pinhole camera, zero pitch. Off-screen corners use the renderer's fallback.
    const auto dx=p.x-origin.x,dy=p.y-origin.y;
    const auto depth=dy*std::cos(yaw)-dx*std::sin(yaw);
    if (!(depth>0)) return false;
    const float focal=.5f/std::tan(.5f*(fov>3.f?fov*.01745329252f:fov));
    *x = .5f + (dx*std::cos(yaw)+dy*std::sin(yaw))*focal/(depth*aspect);
    *y = .5f - (p.z-origin.z)*focal/depth;
    return *x>=0 && *x<=1 && *y>=0 && *y<=1;
}
float dist(Vector3 a,Vector3 b) {
    return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
}
}
namespace engine::screen { float cameraYaw(){return fixture::yaw;} }
namespace ui { float winAspect(){return fixture::aspect;} }
namespace util {
std::wstring dataDir(){ return fixture::root.wstring()+L"\\"; }
std::string toUtf8(const std::wstring& path){return fs::path(path).u8string();}
}
#define CAM fixture
#define SHAPETEST fixture
#define createTexture fixture::texture
#define drawImage fixture::display
#define GetTickCount64 fixture::ticks
#include "../src/mango_next_draw.cpp"
#undef GetTickCount64
#undef drawImage
#undef createTexture
#undef SHAPETEST
#undef CAM

void writePicture(fs::path file, UINT w, UINT h, bool png, BYTE tone=120, bool pattern=false) {
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> enc;
    ComPtr<IWICBitmapFrameEncode> frame;
    assert(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))));
    assert(SUCCEEDED(factory->CreateStream(&stream)));
    assert(SUCCEEDED(stream->InitializeFromFilename(file.c_str(),GENERIC_WRITE)));
    assert(SUCCEEDED(factory->CreateEncoder(png?GUID_ContainerFormatPng:GUID_ContainerFormatJpeg,nullptr,&enc)));
    assert(SUCCEEDED(enc->Initialize(stream.Get(),WICBitmapEncoderNoCache)));
    assert(SUCCEEDED(enc->CreateNewFrame(&frame,nullptr)) && SUCCEEDED(frame->Initialize(nullptr)));
    assert(SUCCEEDED(frame->SetSize(w,h)));
    auto fmt = png ? GUID_WICPixelFormat32bppBGRA : GUID_WICPixelFormat24bppBGR;
    assert(SUCCEEDED(frame->SetPixelFormat(&fmt)));
    auto stride = w*(png?4:3);
    std::vector<BYTE> pixels(stride*h,tone);
    if (pattern) {
        assert(png);
        for (unsigned y=0;y<h;++y) for (unsigned x=0;x<w;++x) {
            pixels[y*stride+x*4+2]=BYTE(x*255/(w-1)); // red along U
            pixels[y*stride+x*4+1]=BYTE(y*255/(h-1)); // green along V
        }
    }
    assert(SUCCEEDED(frame->WritePixels(h,stride,UINT(pixels.size()),pixels.data())));
    assert(SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit()));
}
bool nearFloat(float a,float b) {return std::abs(a-b)<.0001f;}

void testObjectProjection(const fs::path& png) {
    using namespace fixture;
    using namespace nextbots::visual;
    assert(load(png.wstring()));
    origin={}; yaw=0; fov=90; aspect=2;
    objects=true;
    faceCount=1;
    constexpr Face front{{-2,4,1},{2,4,1},{-2,4,-1}};
    faces[0]=front;
    Ped bots[]={{1,1},{2,1}};
    const int rays=starts;
    auto publish=[&](int count=1) {
        drawn.clear();
        clockMs+=40;
        draw(bots,count,2,clockMs*.001);
        assert(drawn.empty() && starts==rays);
    };
    auto armed=[]{
        wchar_t value[4]{};
        return GetEnvironmentVariableW(L"MANGO_NEXTBOT_ACTIVE",value,4)==1 && value[0]==L'1';
    };
    uint32_t box[4]{};
    constexpr unsigned words=200*100*2;
    std::vector<uint32_t> px(words+1,0xdeadbeef);
    auto render=[&] {
        const auto ok=MangoNextbotObjectV1(200,100,1.57f,box,px.data(),words);
        assert(px[words]==0xdeadbeef);
        if (ok) assert(box[2] && box[3] && box[0]+box[2]<=200 && box[1]+box[3]<=100);
        return ok!=0;
    };
    auto pixel=[&](unsigned x,unsigned y){
        assert(x>=box[0] && y>=box[1] && x-box[0]<box[2] && y-box[1]<box[3]);
        return px.data()+2*((y-box[1])*box[2]+x-box[0]);
    };
    auto depth=[&](unsigned x,unsigned y){
        auto p=pixel(x,y);
        assert(p[0]>>24);
        float z;
        std::memcpy(&z,p+1,sizeof z);
        return z;
    };

    SetEnvironmentVariableW(L"MANGO_NEXTBOT_SCENE",nullptr);
    SetEnvironmentVariableW(L"MANGO_NEXTBOT_DRAWN",nullptr);
    publish();
    assert(armed() && !MangoNextbotFrameV1(200,100,1.57f,box,px.data(),words));
    assert(!MangoNextbotObjectV1(0,100,1.57f,box,px.data(),words));
    assert(!MangoNextbotObjectV1(200,16385,1.57f,box,px.data(),words));
    assert(!MangoNextbotObjectV1(200,100,1.57f,nullptr,px.data(),words));
    assert(!MangoNextbotObjectV1(200,100,1.57f,box,nullptr,words));
    assert(!MangoNextbotObjectV1(200,100,1.57f,box,px.data(),8));
    assert(px.front()==0xdeadbeef);
    assert(render());
    assert(box[0]==75 && box[1]==37 && box[2]==50 && box[3]==26);
    assert(nearFloat(depth(76,50),4) && nearFloat(depth(123,50),4));
    assert((*pixel(76,50)&255)<16 && (*pixel(123,50)&255)>239);
    assert(((*pixel(100,39)>>8)&255)<32 && ((*pixel(100,60)>>8)&255)>223);
    // Keep the script snapshot fixed and move only the dispatch camera.
    // The projected panel must follow that camera, including depth.
    float cam[18]={1,0,0,0, 0,0,1,0, 0,-1,0,0, 1,0,0,1, 90,2};
    auto exact=[&](const float* m){return MangoNextbotObjectV2(200,100,m,box,px.data(),words);};
    assert(exact(cam) && box[0]==62 && box[2]==51 && nearFloat(depth(90,50),4));
    cam[13]=2.f;
    assert(exact(cam) && box[0]==25 && nearFloat(depth(70,50),2));
    cam[13]=6.f;
    assert(!exact(cam));
    cam[16]=NAN;
    assert(exact(cam) && box[0]==75 && nearFloat(depth(90,50),4));
    assert(exact(nullptr) && box[0]==75);

    // Once the acknowledgement window has elapsed, the old HUD path stays off.
    SetEnvironmentVariableW(L"MANGO_NEXTBOT_SCENE",L"1");
    clockMs+=241;
    assert(!render());
    publish();
    assert(render());
    SetEnvironmentVariableW(L"MANGO_NEXTBOT_SCENE",nullptr);

    // Oblique surface y = 4 + 2*x. Solve its intersection with pixel-centre rays.
    faces[0]={{-1,2,1},{1,6,1},{-1,2,-1}};
    publish();
    assert(render() && box[2]<50);
    const auto expected=[](int x){return 4.f/(1.f-2.f*(x+.5f-100.f)/50.f);};
    assert(nearFloat(depth(80,50),expected(80)) && nearFloat(depth(105,50),expected(105)));
    assert(*pixel(105,30)==0 && pixel(105,30)[1]==0); // outside the trapezoid
    // Intersect a second face: the closest surface changes across the image.
    faces[1]=front; faceCount=2;
    publish(2);
    assert(render() && nearFloat(depth(80,50),expected(80)) && nearFloat(depth(105,50),4));
    faceCount=1;

    // Reverse face as supplied by the chase layer when viewed from behind.
    origin={0,8,0}; yaw=3.14159265f;
    faces[0]={{2,4,1},{-2,4,1},{2,4,-1}};
    publish();
    assert(render() && nearFloat(depth(100,50),4));
    assert((*pixel(76,50)&255)<16 && (*pixel(123,50)&255)>239);
    yaw=0;
    publish();
    assert(!armed() && !render()); // entire object behind the camera
    origin={};
    faces[0]={{-9,4,1},{-5,4,1},{-9,4,-1}};
    publish();
    assert(render() && box[0]==0 && box[2]==38 && nearFloat(depth(0,50),4));
    SetEnvironmentVariableA("MANGO_NEXTBOT_V2","1");
    faces[0]={{10,4,1},{14,4,1},{10,4,-1}};
    cam[12]=12; cam[13]=0; cam[16]=90;
    publish();
    assert(armed() && !render() && exact(cam) && box[0]==75);
    SetEnvironmentVariableA("MANGO_NEXTBOT_V2",nullptr);
    // Left edge is behind the near plane. Keep only the forward-facing pixels.
    faces[0]={{-1,-1,1},{1,3,1},{-1,-1,-1}};
    publish();
    assert(render() && nearFloat(depth(100,50),1.f/.98f) && *pixel(180,50)==0);
    for (auto bad : {Face{{20,4,1},{24,4,1},{20,4,-1}}, // wholly outside
                     Face{{0,4,1},{0,4,1},{0,4,-1}},    // collapsed
                     Face{{NAN,4,1},{2,4,1},{-2,4,-1}}}) {
        faces[0]=bad;
        publish();
        assert(!armed() && !render());
    }
    faces[0]=front;
    publish();
    assert(render());
    faceCount=0; // the object was removed while its runner still exists
    publish();
    assert(!render() && !armed());
    faceCount=1;
    publish();
    assert(render());
    // Constant camera motion gets one bounded step of compensation.
    // Stopping, reversing and cutting to a new camera must not drift.
    origin.z=.12f; publish(); assert(render() && box[1]==39);
    origin.z=.24f; publish(); assert(render() && box[1]==41);
    origin.z=.12f; publish(); assert(render() && box[1]==39);
    origin.z=-.8f; publish(); assert(render() && box[1]==27);
    origin.z=0; publish(); assert(render() && box[1]==37);
    reset();
    assert(!armed() && !render());
    objects=false;
}
int main() {
    using namespace nextbots::visual;
    using namespace fixture;
    assert(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    auto dir = fs::temp_directory_path() / (L"mango-next-"+std::to_wstring(GetCurrentProcessId()));
    assert(fs::create_directory(dir));
    root=dir;
    auto png=dir/L"écran.PNG", jpg=dir/L"bot.jpeg", bad=dir/L"bad.jpg";
    writePicture(png,100,50,true,0);
    assert(!load(png.wstring()));
    writePicture(png,100,50,true);
    writePicture(jpg,30,60,false);
    assert(!load(L"relative.png") && !load(bad.wstring()));
    fs::copy_file(png,bad);
    assert(!load(bad.wstring())); // wrong decoder
    fs::resize_file(bad,7);
    assert(!load(bad.wstring()));
    writePicture(bad,4097,1,false);
    assert(!load(bad.wstring()));
    fs::resize_file(bad,16*1024*1024+1);
    assert(!load(bad.wstring()) && registrations==0);
    fs::copy_file(png,bad,fs::copy_options::overwrite_existing);
    fs::resize_file(png,fs::file_size(png)/2);
    assert(!load(png.wstring()));
    fs::copy_file(bad,png,fs::copy_options::overwrite_existing);
    reject=true;
    assert(!load(png.wstring()));
    reject=false;
    assert(load(png.wstring()) && registered!=png.u8string());
    auto snapshot=fs::u8path(registered);
    auto cache=dir/"cache"/"Nextbots";
    assert(snapshot.parent_path()==cache && fs::file_size(snapshot)==fs::file_size(png));
    HANDLE held=CreateFileW(snapshot.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(held!=INVALID_HANDLE_VALUE);
    reset();
    assert(load(png.wstring()) && registrations==1);
    auto stamp=fs::last_write_time(png);
    writePicture(png,100,50,true,150,true);
    fs::last_write_time(png,stamp);
    assert(load(png.wstring()) && registrations==2 && fs::u8path(registered)!=snapshot);
    CloseHandle(held);
    fs::remove(snapshot);
    fs::remove(fs::u8path(registered));
    Ped bots[]={{1,1},{2,1},{3,1},{4,1},{5,1},{}};
    positions[1]={0,2,0};
    positions[2]={0,10,0};
    positions[3]={0,-1,0};
    positions[4]={30,1,0};
    positions[5]={NAN,1,0};
    double now=1;
    auto frame=[&](int count=1) {
        drawn.clear();
        draw(bots,count,2,now);
        now+=.04;
    };
    status=1;
    frame(6);
    frame(6);
    assert(drawn.empty() && starts==2 && polls==2);
    status=2;
    frame(6);
    assert(drawn.size()==2 && drawn[0].id==1);
    assert(nearFloat(drawn[0].h,.1f) && nearFloat(drawn[1].h,.5f)); // far first
    assert(nearFloat(drawn[1].w,.5f) && nearFloat(drawn[1].x,.25f) && nearFloat(drawn[1].y,.225f));
    blocked=true;
    frame();
    assert(drawn.empty()); // static wall: hit with a zero entity
    // VODKA still gets the entire image. Its real Z buffer, rather than a
    // ray to the centre, decides which parts of the runner are occluded.
    uint32_t box[4]{};
    std::vector<uint32_t> px(200*100*2,0);
    auto depthFrame=[&](unsigned capacity) {
        return MangoNextbotFrameV1(200,100,1.57f,box,px.data(),capacity);
    };
    assert(!depthFrame(8) && px[0]==0);
    assert(depthFrame(unsigned(px.size()))==1);
    assert(box[0]==50 && box[1]==22 && box[2]==100 && box[3]==51);
    float z=0;
    std::memcpy(&z,px.data()+1,sizeof z);
    assert((px[0]>>24)>0 && z==2.f);
    SetEnvironmentVariableW(L"MANGO_NEXTBOT_SCENE",L"1");
    assert(!MangoNextbotObjectV1(200,100,1.57f,box,px.data(),unsigned(px.size())));
    SetEnvironmentVariableW(L"MANGO_NEXTBOT_DRAWN",std::to_wstring(clockMs).c_str());
    collision=self;
    frame();
    assert(drawn.empty()); // no duplicate portable image on top
    SetEnvironmentVariableW(L"MANGO_NEXTBOT_SCENE",nullptr);
    SetEnvironmentVariableW(L"MANGO_NEXTBOT_DRAWN",nullptr);
    collision=self;
    frame();
    assert(drawn.size()==1);
    collision={9,1};
    frame();
    assert(drawn.empty());
    collision=car={9,1};
    frame();
    frame();
    assert(drawn.size()==1);
    status=0;
    frame();
    assert(drawn.empty());
    status=2;
    blocked=false;
    positions[1]={2.2f,1,0};
    frame();
    frame();
    assert(drawn.size()==1 && drawn[0].x<1 && drawn[0].x+drawn[0].w>1);
    positions[1]={0,.25f,0};
    fov=1.570796327f;
    frame();
    frame();
    assert(drawn.size()==1 && nearFloat(drawn[0].h,4));
    assert(load(jpg.wstring()) && registrations==3);
    aspect=16.f/9;
    frame();
    frame();
    assert(drawn.size()==1 && nearFloat(drawn[0].w*aspect/drawn[0].h,.5f));
    positions[1]={1,0,0};
    assert(nearFloat(pan(bots[0]),1));
    yaw=3.14159265f;
    assert(nearFloat(pan(bots[0]),-1) && pan({})==0);
    assert(!load(bad.wstring()));
    frame();
    assert(drawn.empty());
    assert(!depthFrame(unsigned(px.size())));
    testObjectProjection(png);
    fs::remove(fs::u8path(registered));
    fs::remove(cache); fs::remove(cache.parent_path());
    fs::remove(png); fs::remove(jpg); fs::remove(bad); fs::remove(dir);
    CoUninitialize();
    puts("Nextbot WIC images, reload, object projection, depth, clipping, LOS, panning passed");
}
