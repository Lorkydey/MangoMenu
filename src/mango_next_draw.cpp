#include "kerosene.h"
#include "mango_next_draw.h"
#include "mango_next_chase.h"
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <wincodec.h>
#include <wrl/client.h>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#include "mango_next_scene.inc"

namespace nextbots::visual {
namespace {
using Microsoft::WRL::ComPtr;
constexpr unsigned maxPixels = 4 * 1024 * 1024;
constexpr int maxBots = 16;
constexpr float rad = .01745329252f;

struct Picture {
    int id = -1;
    float aspect = 1;
    std::shared_ptr<const scene::Bitmap> pixels;
};
Picture active;

// ViceHook retains textures until shutdown and doesn't deduplicate paths.
// Reuse even after stopping the chase, but allow in-place edits on Reload.
struct Revision {
    std::wstring path;
    size_t fingerprint;
    Picture picture;
};
std::vector<Revision> revisions;
unsigned registeredPixels = 0;
constexpr unsigned maxRevisions = 64;

bool cacheDirectory(const std::wstring& path) {
    if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) &&
           !(attr & FILE_ATTRIBUTE_REPARSE_POINT);
}

// Direct2D's software render target can keep the WIC file open for the
// lifetime of the texture. Give it a private snapshot so the user can
// overwrite or remove the original while the bot is on screen.
int snapshot(const std::vector<BYTE>& bytes, bool png) {
    const auto root = util::dataDir();
    const auto cache = root + L"cache", dir = cache + L"\\Nextbots";
    if (!cacheDirectory(root) || !cacheDirectory(cache) || !cacheDirectory(dir)) return -1;
    // Reclaim precisely these numbered cache slots on the next launch.
    // Never open an existing file for writing or reuse a live slot.
    static unsigned slot = 0;
    while (slot < maxRevisions) {
        const auto stem = dir + L"\\mango-next-" + std::to_wstring(slot++);
        bool free = true;
        for (auto ext : {L".png", L".jpg"}) {
            const auto prior = stem + ext;
            DWORD attr = GetFileAttributesW(prior.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && ((attr & (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) ||
                !DeleteFileW(prior.c_str()))) free = false;
        }
        if (!free) continue;
        const auto path = stem + (png ? L".png" : L".jpg");
        HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return -1;
        DWORD written = 0;
        bool ok = WriteFile(file, bytes.data(), DWORD(bytes.size()), &written, nullptr) && written == bytes.size();
        CloseHandle(file);
        int id = ok ? createTexture(util::toUtf8(path).c_str()) : -1;
        if (id < 0) DeleteFileW(path.c_str());
        return id;
    }
    return -1;
}

struct Apartment {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~Apartment() { if (SUCCEEDED(hr)) CoUninitialize(); }
};

// WIC tolerates some incomplete streams. Reject half-written files on Reload.
bool complete(const std::vector<BYTE>& bytes, bool png) {
    if (bytes.size() < 8) return false;
    if (!png) {
        if (std::memcmp(bytes.data(), "\xff\xd8\xff", 3)) return false;
        for (size_t i=bytes.size()-1; i>2; --i) {
            if (bytes[i-1]==0xff && bytes[i]==0xd9) return true;
        }
        return false;
    }
    if (std::memcmp(bytes.data(), "\x89PNG\r\n\x1a\n", 8)) return false;
    for (size_t i=8; i+12<=bytes.size();) {
        const auto* p = bytes.data()+i;
        const size_t n = (size_t(p[0])<<24) | (p[1]<<16) | (p[2]<<8) | p[3];
        if (!std::memcmp(p+4, "IEND", 4)) return n==0;
        if (n>bytes.size()-i-12) return false;
        i += n+12;
    }
    return false;
}

bool validate(std::vector<BYTE>& bytes, bool png, scene::Bitmap& bitmap) {
    auto& w=bitmap.width;
    auto& h=bitmap.height;
    if (!complete(bytes, png)) return false;
    Apartment com;
    if (FAILED(com.hr) && com.hr != RPC_E_CHANGED_MODE) return false;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> image;
    // Use the expected decoder only. Check dimensions before touching pixel data.
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(bytes.data(), DWORD(bytes.size()))) ||
        FAILED(factory->CreateDecoder(png ? GUID_ContainerFormatPng : GUID_ContainerFormatJpeg, nullptr, &decoder)) ||
        FAILED(decoder->Initialize(stream.Get(), WICDecodeMetadataCacheOnDemand)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) ||
        !w || !h || w > 4096 || h > 4096 || w*h > maxPixels || registeredPixels + w*h > 32*1024*1024 ||
        FAILED(factory->CreateFormatConverter(&image)) ||
        FAILED(image->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                 nullptr, 0, WICBitmapPaletteTypeMedianCut))) return false;
    // createTexture only checks the path. Don't start an invisible chase
    // because a truncated file has an intact header but cannot be decoded.
    bitmap.rgba.resize(w*h);
    if (FAILED(image->CopyPixels(nullptr,4*w,4*w*h,reinterpret_cast<BYTE*>(bitmap.rgba.data())))) return false;
    return !png || std::any_of(bitmap.rgba.begin(),bitmap.rgba.end(),[](uint32_t c){return c>>24;});
}

struct Sight {
    Ped bot{};
    Entity ignore{};
    int pending = 0;
    double sent = -1, clear = -1;
    Vector3 from{}, to{}, clearFrom{}, clearTo{};

    // Never wait on the script fiber. A pending result can reuse a recent
    // clear ray only while the camera and target are still close to it.
    bool visible(Ped p, Entity player, Entity vehicle, Vector3 eye, Vector3 target, double now) {
        Entity skip = vehicle.valid() ? vehicle : player;
        if (bot != p || ignore != skip || now < sent) {
            *this = {};
            bot = p;
            ignore = skip;
        }
        if (pending > 0) {
            alignas(16) uint64_t hit[2]{}, end[2]{}, normal[2]{}, entity[2]{};
            auto status = SHAPETEST::GET_SHAPE_TEST_RESULT(pending, Any(hit), Any(end), Any(normal), Any(entity), FALSE);
            if (status != 1 || now - sent > .25) {
                pending = 0;
                Entity e{entity[0], entity[1]};
                bool exception = e.valid() && (e == p || e == player || e == vehicle);
                clear = status == 2 && (!(hit[0] & 255) || exception) ? sent : -1;
                clearFrom = from;
                clearTo = to;
            }
        }
        if (pending <= 0 && now - sent >= .032) {
            // Map, objects, glass and vehicles. Exclude pedestrians so the
            // third-person player's body cannot block a pursuer.
            pending = SHAPETEST::START_SHAPE_TEST_LOS_PROBE(eye, target, 83, skip, 4);
            sent = now;
            from = eye;
            to = target;
        }
        return clear >= 0 && now-clear <= .15 && game::dist(clearFrom, eye) < 2.f && game::dist(clearTo, target) < 2.f;
    }
};
std::array<Sight, maxBots> sight;

using Sprite = scene::Plane;
// In a script tick the final rendered camera is one frame behind the
// geometry we just placed. Predict only continuous camera motion. Project
// the SAME world point through all three poses so a running prop gets no
// extra velocity. Camera cuts and reversals invalidate the prediction.
struct View {
    Vector3 eye{},forward{};
    float yaw=0, focal=0, aspect=0;
    double time=-1;
    scene::ScreenPoint project(Vector3 p) const {
        const float dx=p.x-eye.x,dy=p.y-eye.y,dz=p.z-eye.z;
        const auto& f=forward;
        const float z=dx*f.x+dy*f.y+dz*f.z;
        const float rx=std::cos(yaw),ry=std::sin(yaw);
        return {.5f*z+(rx*dx+ry*dy)*focal/aspect,
                .5f*z-((ry*dx-rx*dy)*f.z+(rx*f.y-ry*f.x)*dz)*focal,z};
    }
    bool follows(const View& prev) const {
        return prev.time>=0 && time>prev.time && time-prev.time<.095 &&
               std::abs(aspect-prev.aspect)<.001f && std::abs(focal-prev.focal)<.04f &&
               game::dist(eye,prev.eye)<.65f && game::dist(forward,prev.forward)<.15f;
    }
};
View last{},older{};
scene::ScreenPoint compensate(scene::ScreenPoint cur,scene::ScreenPoint prev,scene::ScreenPoint old){
    if(!(cur.z>.4f && prev.z>.4f && old.z>.4f))return cur;
    auto shift=[](float a,float b,float c,float cap){
        const float delta=a-b, before=b-c;
        if(!(delta*before>0.f && std::abs(delta)<cap))return 0.f;
        return std::copysign(.86f*std::min(std::abs(delta),1.25f*std::abs(before)),delta);
    };
    const float z=cur.z+shift(cur.z,prev.z,old.z,.50f);
    const float x=cur.x/cur.z,y=cur.y/cur.z;
    return {(x+shift(x,prev.x/prev.z,old.x/old.z,.075f))*z,
            (y+shift(y,prev.y/prev.z,old.y/old.z,.10f))*z,z};
}
} // namespace

void reset() {
    scene::clear();
    older=last=View{};
    active = {};
    sight = {};
}

bool load(const std::wstring& absolutePath) {
    reset();
    namespace fs = std::filesystem;
    fs::path file(absolutePath);
    if (!file.is_absolute() || absolutePath.find(L'\0') != absolutePath.npos) return false;
    auto ext = file.extension().wstring();
    bool png = !_wcsicmp(ext.c_str(), L".png");
    if (!png && _wcsicmp(ext.c_str(), L".jpg") && _wcsicmp(ext.c_str(), L".jpeg")) return false;
    const DWORD attr = GetFileAttributesW(file.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES ||
        (attr & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE|FILE_ATTRIBUTE_OFFLINE))) return false;
    std::ifstream input(file, std::ios::binary | std::ios::ate);
    auto n = input.tellg();
    if (n <= 0 || n > 16*1024*1024) return false;
    std::vector<BYTE> bytes(static_cast<size_t>(n));
    auto data = reinterpret_cast<char*>(bytes.data());
    if (!input.seekg(0).read(data, n)) return false;
    auto key = std::hash<std::string_view>{}({data, bytes.size()});
    for (const auto& r : revisions) {
        if (key == r.fingerprint && r.path == absolutePath) {
            active = r.picture;
            return true;
        }
    }
    auto pixels=std::make_shared<scene::Bitmap>();
    if (revisions.size() >= maxRevisions || !validate(bytes, png, *pixels)) return false;
    const unsigned w=pixels->width, h=pixels->height;
    // The material lives on the native object. No overlay texture is
    // registered at all on this path, even if a frame arrives late.
    const bool nativeObject=chase::objectMode();
    int id = nativeObject ? -1 : snapshot(bytes, png);
    if (!nativeObject && id < 0) return false;
    active = {id, float(w)/h,pixels};
    registeredPixels += w*h;
    revisions.push_back({absolutePath, key, active});
    return true;
}

float pan(const Ped& p) {
    if (!game::exists(p)) return 0;
    auto eye = CAM::GET_FINAL_RENDERED_CAM_COORD(), pos = game::coords(p);
    float yaw = engine::screen::cameraYaw(), x = pos.x-eye.x, y = pos.y-eye.y;
    float d = std::sqrt(x*x+y*y);
    if (!std::isfinite(yaw) || !std::isfinite(d) || d < .01f) return 0;
    return std::clamp((x*std::cos(yaw) + y*std::sin(yaw))/d, -1.f, 1.f);
}

void draw(const Ped* bots, int count, float height, double now) {
    if (!bots || !active.pixels || count <= 0 || !(height > 0) || !std::isfinite(height) || !std::isfinite(now)) {
        scene::clear();
        return;
    }
    auto eye = CAM::GET_FINAL_RENDERED_CAM_COORD(), rot = CAM::GET_FINAL_RENDERED_CAM_ROT(2);
    auto f = game::rotToDir(rot);
    float yaw = rot.z * (game::rotIsDegrees() ? rad : 1.f);
    float fov = CAM::GET_FINAL_RENDERED_CAM_FOV();
    if (fov > 3.f) fov *= rad;
    if (!(fov > .1f && fov < 3.f)) fov = 50*rad;
    float focal = .5f / std::tan(.5f*fov), aspect = ui::winAspect();
    if (!(aspect > 0) || !std::isfinite(aspect)) return;

    std::array<Sprite, maxBots> visible{};
    scene::Frame frame;
    frame.time=GetTickCount64();
    frame.texture=active.pixels;
    frame.material=chase::objectMode();
    const View view{eye,f,yaw,focal,aspect,now};
    const bool predict=frame.material && view.follows(last) && last.follows(older);
    auto player = game::me(), vehicle = game::vehicle();
    int n = 0;
    for (int i=0; i<std::min(count, maxBots); ++i) {
        Ped bot = bots[i];
        if (!game::exists(bot)) continue;
        if (frame.material) {
            Vector3 tl{},tr{},bl{};
            if (!chase::face(i,eye,tl,tr,bl)) continue;
            frame.world[frame.surfaces++]={tl,tr,bl};
            const auto project=[&](Vector3 p)->scene::ScreenPoint{
                auto v=view.project(p);
                const auto t=predict?compensate(v,last.project(p),older.project(p)):v;
                float x=0,y=0;
                if (v.z>.06f && game::worldToScreen(p,&x,&y))
                    return {t.x+(x-v.x/v.z)*t.z,t.y+(y-v.y/v.z)*t.z,t.z};
                return t;
            };
            const auto a=project(tl),b=project(tr),c=project(bl);
            Sprite& s=frame.planes[frame.count];
            s.depth=(b.z+c.z)*.5f;
            if (s.mapping.setup(a,b,c,s.x,s.y,s.w,s.h)) ++frame.count;
            continue;
        }
        auto at = game::coords(bot);
        at.z += .5f*height - .9f;
        float dx = at.x-eye.x, dy = at.y-eye.y, dz = at.z-eye.z;
        float depth = dx*f.x + dy*f.y + dz*f.z;
        if (!(depth > .08f) || !std::isfinite(depth)) continue;
        float x=0, y=0, scale = focal/depth;
        if (!game::worldToScreen(at, &x, &y)) {
            // Native projection rejects off-screen centres even when a
            // close-up image still occupies half of the viewport.
            float rx = std::cos(yaw), ry = std::sin(yaw);
            x = .5f + (rx*dx + ry*dy)*scale/aspect;
            y = .5f - ((ry*dx-rx*dy)*f.z + (rx*f.y-ry*f.x)*dz)*scale;
        }
        float ratio = active.aspect/aspect;
        float h = std::min({height*scale, 6.f, 6.f/ratio}), w = h*ratio;
        x -= .5f*w;
        y -= .5f*h;
        if (!(x < 1 && y < 1 && x+w > 0 && y+h > 0 && w>0 && h>0)) continue;
        frame.planes[frame.count++]={x,y,w,h,depth};
        if (sight[i].visible(bot, player, vehicle, eye, at, now)) visible[n++] = {x, y, w, h, depth};
    }
    older=last;last=view;
    const auto backToFront=[](const Sprite& a, const Sprite& b) {return a.depth>b.depth;};
    std::sort(frame.planes.begin(),frame.planes.begin()+frame.count,backToFront);
    if (scene::publish(frame) || frame.material || active.id<0) return;
    std::sort(visible.begin(), visible.begin()+n, backToFront);
    for (int i=0; i<n; ++i) {
        const auto& s = visible[i];
        drawImage(active.id, s.x, s.y, s.w, s.h, 1.f);
    }
}
} // namespace nextbots::visual
