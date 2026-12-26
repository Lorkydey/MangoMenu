// The 2D overlay plugins draw with (drawRect / drawText / drawImage) and the
// notifications (showNotification).
//
// GTA VI's scripts have no drawing natives (its UI is data-bound), so ViceHook
// draws on its own: a click-through, layered, topmost window over the window
// the player is looking at, painted with Direct2D/DirectWrite into a
// premultiplied DIB and shown with UpdateLayeredWindow. VIctory and larp run
// borderless (never exclusive full screen), so the window shows above the game.
//
// 0.3.4: the window has no owner. Owned by the game's window from this thread, it tied the two threads' input
// together, so while it repainted Windows took the game for "not responding" and greyed it out: a black or white
// screen with only the menu, and freezes (Kerosene #47, found by DeVerino-DVR). It's raised back to the top only when
// another window covers it (it was raised every half second). And while a capture-based scaler (Lossless Scaling,
// Magpie) shows the game, the window is kept out of the scaler's capture and put over the scaled picture: the
// scaler copied the menu into its picture, so it showed twice (Kerosene #61).
// It is hidden whenever the draw list is empty, so it costs nothing while no
// menu is open.
//
// Which window it covers is decided every time, not once: the foreground
// window, when it belongs to this process. (It used to pick the biggest window
// once at start and show only while that one stayed in front, so a game that
// swaps its window, or has a second big one, in full screen never showed it.)
// It works in physical pixels (per-monitor DPI), so it lines up on any monitor,
// and it logs what it picked, where it was placed and, while hidden, why.
//
// Another program in front (Discord on a second monitor) used to hide it. Now,
// while nothing of another program lies over the game's picture, it stays on
// the game, and pads still reach plugins (keyboard keys don't: they're typed
// into the program in front). gameInView() tells plugins.
#define VICEHOOK_BUILDING
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

extern "C" IMAGE_DOS_HEADER __ImageBase;

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "core.h"
#include "overlay_dirty.h"
#define MANGO_ARCHIVE_VIEW
#include "../../../src/mango_models.h"
#include "../../../src/mango_vehicle_views.h"
#include "../../../src/mango_startup.h"
#include "../../../src/mango_settings_file.h"
#include "../sdk/inc/main.h"

#include <dwmapi.h>
#include <mmsystem.h>
#include <bcrypt.h>

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace {

// The fallback for hosts without a scene pass. Never keep pointers into
// the ASI or run game natives on the overlay thread.
struct SkinFrame {
    uint64_t session, stamp, received;
    unsigned x, y, width, height, canvasW, canvasH;
    std::vector<uint32_t> bgra;
    mutable bool drawn = false;  // overlay thread only
};
enum Kind { RECT_, TEXT_, IMAGE_, MANGO_STARTUP_, MANGO_SKIN_ };
struct Item {
    Kind kind;
    float x, y, w, h;  // text: x, y, -, size
    uint32_t rgba;     // image: opacity in the low byte
    int align;         // image: texture id
    std::wstring str;
    std::shared_ptr<const mango_inspect::Sheet> workshop;
    std::shared_ptr<const mango_inspect::Motion> motion;
    mango_scene::OrbitFrame orbit;
    double introStart=0; // QPC seconds. Only the overlay updates x (elapsed) on startup items.
    std::shared_ptr<const SkinFrame> skin;
    bool operator==(const Item& o) const {
        return kind == o.kind && x == o.x && y == o.y && w == o.w && h == o.h && rgba == o.rgba && align == o.align &&
               skin == o.skin && str == o.str && introStart==o.introStart && orbit==o.orbit && (motion==o.motion || (motion && o.motion && *motion==*o.motion)) &&
               (workshop==o.workshop || (workshop && o.workshop && *workshop==*o.workshop));
    }
};

std::mutex g_lock;
std::vector<Item> g_building;   // script thread
std::vector<Item> g_published;  // read by the overlay thread
bool g_dirty;
HANDLE g_wake;

// g_lock protects the single latest frame and its presentation receipt.
std::shared_ptr<const SkinFrame> g_skin;
uint64_t g_skinShown = 0, g_skinShownAt = 0;
constexpr DWORD skinLifetime = 180;

void expireSkin(uint64_t now) { // caller holds g_lock
    if (g_skin && now - g_skin->received >= skinLifetime) g_skin.reset();
    if (!g_skin || now - g_skinShownAt >= skinLifetime) g_skinShown = 0;
}

void reportSkin(const std::shared_ptr<const SkinFrame>& frame, bool visible) {
    if (!frame) return;
    std::lock_guard<std::mutex> lock(g_lock);
    if (!g_skin || g_skin->session != frame->session) return;
    const auto now = GetTickCount64();
    if (visible && frame->drawn && now - frame->received < skinLifetime) {
        g_skinShown = frame->stamp;
        g_skinShownAt = now;
    } else {
        g_skinShown = 0;
        if (g_skin == frame) g_skin.reset();
    }
}

Item skinItem(const std::shared_ptr<const SkinFrame>& frame) {
    Item it{};
    it.kind = MANGO_SKIN_;
    it.skin = frame;
    it.x = float(frame->x) / frame->canvasW;
    it.y = float(frame->y) / frame->canvasH;
    it.w = float(frame->width) / frame->canvasW;
    it.h = float(frame->height) / frame->canvasH;
    return it;
}

// Textures: paths from createTexture (any thread), decoded on the overlay thread.
struct Texture {
    std::wstring path;
    ID2D1Bitmap* bitmap = nullptr;
    bool failed = false;
    unsigned long long galleryUse = 0;
    std::vector<mango_inspect::Point> pins;
    bool firstView = false;
};
std::mutex g_texLock;
std::vector<Texture> g_textures;

struct Toast {
    std::wstring text;
    ULONGLONG until;
};
std::mutex g_toastLock;
std::vector<Toast> g_toasts;
constexpr ULONGLONG kToastMs = 4500, kFadeMs = 400;

std::wstring wide(const char* utf8) {
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    std::wstring s(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, s.data(), n);
    return s;
}

// ---- Which window to cover -------------------------------------------------------------------------

enum class Why { Ok, NothingToDraw, NoForeground, OtherProcess, OwnWindow, Hidden, Minimized, Small };

bool ownClass(HWND h) {
    wchar_t cls[64] = {};
    GetClassNameW(h, cls, 64);
    return wcscmp(cls, L"ConsoleWindowClass") == 0 || wcscmp(cls, L"ViceHookOverlay") == 0;
}

// ---- The game in view while another program is in front ---------------------------------------------------------

// The game's window when none of ours is in front: this process's biggest visible window (not ours: console, overlay).
HWND biggestOwnWindow() {
    struct Best { HWND h; LONGLONG area; } best{nullptr, 0};
    EnumWindows([](HWND h, LPARAM p) -> BOOL {
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || IsIconic(h) || ownClass(h)) return TRUE;
        RECT cr{};
        GetClientRect(h, &cr);
        if (cr.right < 320 || cr.bottom < 180) return TRUE;
        auto* b = reinterpret_cast<Best*>(p);
        const LONGLONG area = LONGLONG(cr.right) * cr.bottom;
        if (area > b->area) *b = {h, area};
        return TRUE;
    }, reinterpret_cast<LPARAM>(&best));
    return best.h;
}

// A window above the game that doesn't hide it: the desktop and the taskbar, windows clicks go through (overlays such
// as Discord's or NVIDIA's), tool windows (notifications) and cloaked ones (other virtual desktops, suspended apps).
bool passOver(HWND h) {
    wchar_t cls[64] = {};
    GetClassNameW(h, cls, 64);
    if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Shell_TrayWnd") ||
        !wcscmp(cls, L"Shell_SecondaryTrayWnd"))
        return true;
    const LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (ex & (WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW)) return true;
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked;
}

// Where a window can be seen: its visible frame (without the invisible resize border), within its own monitor, so a
// maximized window on the next monitor doesn't reach into the game's by those few pixels.
RECT seenRect(HWND h) {
    RECT r{};
    if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) GetWindowRect(h, &r);
    MONITORINFO mi{sizeof mi};
    if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi)) {
        RECT clipped{};
        IntersectRect(&clipped, &r, &mi.rcMonitor);
        r = clipped;
    }
    return r;
}

thread_local HWND g_coveredBy = nullptr;  // the window inPlainView last found over the game, on this thread (the log)

// The game is in plain view: not minimized, and no window of another program above it covers any of its picture.
bool inPlainView(HWND game) {
    g_coveredBy = nullptr;
    if (!game || !IsWindow(game) || !IsWindowVisible(game) || IsIconic(game)) return false;
    RECT cr{};
    GetClientRect(game, &cr);
    POINT a{0, 0}, b{cr.right, cr.bottom};
    ClientToScreen(game, &a);
    ClientToScreen(game, &b);
    const RECT pic{a.x, a.y, b.x, b.y};
    int seen = 0;
    for (HWND h = GetTopWindow(nullptr); h && h != game && seen < 4096; h = GetWindow(h, GW_HWNDNEXT), ++seen) {
        if (!IsWindowVisible(h) || IsIconic(h)) continue;
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid == GetCurrentProcessId() || passOver(h)) continue;
        RECT r = seenRect(h), both{};
        if (IntersectRect(&both, &r, &pic)) { g_coveredBy = h; return false; }
    }
    return true;
}

// The game window still in view while another program is in front: the one we were on, else the biggest of ours.
HWND viewTarget(HWND last) {
    if (last && IsWindow(last) && inPlainView(last)) return last;
    HWND g = biggestOwnWindow();
    return g && inPlainView(g) ? g : nullptr;
}

std::mutex g_viewLock;
ULONGLONG g_viewAt = 0;
bool g_view = false;

// The window to draw over right now: the one in front, if it is one of this process's. While a small window of
// ours (a dialog) is in front, the last one stays. With another program in front, the game while it's in plain view.
// Null, with the reason, when none of that.
HWND pickTarget(HWND last, Why* why) {
    HWND fg = GetForegroundWindow();
    if (!fg) {
        if (HWND g = viewTarget(last)) { *why = Why::Ok; return g; }
        *why = Why::NoForeground;
        return nullptr;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    static bool s_viewLogged = false;
    if (pid != GetCurrentProcessId()) {
        if (HWND g = viewTarget(last)) {
            if (!s_viewLogged) vhLog("overlay: another program is in front, but the game is in plain view: the menu stays on it");
            s_viewLogged = true;
            *why = Why::Ok;
            return g;
        }
        s_viewLogged = false;
        *why = Why::OtherProcess;
        return nullptr;
    }
    s_viewLogged = false;
    if (ownClass(fg)) { *why = Why::OwnWindow; return nullptr; }
    if (!IsWindowVisible(fg)) { *why = Why::Hidden; return nullptr; }
    if (IsIconic(fg)) { *why = Why::Minimized; return nullptr; }
    RECT cr{};
    GetClientRect(fg, &cr);
    if (cr.right < 320 || cr.bottom < 180) {
        if (last && IsWindow(last) && IsWindowVisible(last) && !IsIconic(last)) { *why = Why::Ok; return last; }
        *why = Why::Small;
        return nullptr;
    }
    *why = Why::Ok;
    return fg;
}

UINT dpiOf(HWND h) {
    using Fn = UINT(WINAPI*)(HWND);
    static Fn fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    return fn && h ? fn(h) : 0;
}

// A window, for the log: window, class, size, and the program it belongs to.
void describeWindow(HWND fg, char* out, size_t n) {
    if (!fg) { snprintf(out, n, "no window"); return; }
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    wchar_t cls[64] = {}, exe[MAX_PATH] = {};
    GetClassNameW(fg, cls, 64);
    if (HANDLE ph = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        DWORD len = MAX_PATH;
        if (QueryFullProcessImageNameW(ph, 0, exe, &len)) {
            wchar_t* slash = wcsrchr(exe, L'\\');
            if (slash) wmemmove(exe, slash + 1, wcslen(slash));
        }
        CloseHandle(ph);
    }
    RECT wr{};
    GetWindowRect(fg, &wr);
    snprintf(out, n, "window %p, class %ls, %ldx%ld, process %lu %ls (this game is %lu)", static_cast<void*>(fg), cls,
             wr.right - wr.left, wr.bottom - wr.top, static_cast<unsigned long>(pid), exe,
             static_cast<unsigned long>(GetCurrentProcessId()));
}

const char* whyText(Why w) {
    switch (w) {
        case Why::NoForeground: return "no window is in front";
        case Why::OtherProcess: return "another program's window is in front and covers the game";
        case Why::OwnWindow: return "ViceHook's own console or overlay window is in front";
        case Why::Hidden: return "the window in front is not visible";
        case Why::Minimized: return "the window in front is minimized";
        case Why::Small: return "the window in front is too small to be the game";
        default: return "";
    }
}

// Physical pixels, so the overlay covers the window exactly on any monitor and at any scaling: coordinates the
// window reports to a DPI-unaware thread are scaled by the main monitor's setting, and on a second monitor with
// another scaling they land somewhere else. A file named overlay-legacy-dpi.txt beside ViceHook.dll turns this off.
bool setPerMonitorDpi() {
    if (GetFileAttributesW((vhDir() + L"\\overlay-legacy-dpi.txt").c_str()) != INVALID_FILE_ATTRIBUTES) {
        vhLog("overlay: overlay-legacy-dpi.txt found, the overlay keeps the old DPI handling");
        return false;
    }
    using Fn = HANDLE(WINAPI*)(HANDLE);
    auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext"));
    // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    return fn && fn(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-4))) != nullptr;
}

// No owner (0.3.4, #47): an owner on another thread attaches the two threads' input, and the game was greyed out as
// "not responding" while this thread painted. Topmost keeps it above the game; it's hidden when the game isn't in view.
HWND makeOverlay(HINSTANCE inst) {
    const DWORD ex = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    HWND w = CreateWindowExW(ex, L"ViceHookOverlay", L"ViceHook", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    if (!w) vhLog("overlay: could not create the window (error %lu)", static_cast<unsigned long>(GetLastError()));
    return w;
}

// ---- Raised only when covered (0.3.4) ------------------------------------------------------------------------------
// Another window above the overlay that hides part of it: a topmost window of another program made after it, a
// scaler's picture. The desktop, the taskbar, cloaked and invisible windows don't count, nor this process's own.
bool coveredAbove(HWND overlay) {
    RECT o{};
    if (!GetWindowRect(overlay, &o)) return false;
    int seen = 0;
    for (HWND h = GetTopWindow(nullptr); h && h != overlay && seen < 4096; h = GetWindow(h, GW_HWNDNEXT), ++seen) {
        if (!IsWindowVisible(h) || IsIconic(h)) continue;
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid == GetCurrentProcessId()) continue;
        wchar_t cls[64] = {};
        GetClassNameW(h, cls, 64);
        if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Shell_TrayWnd") ||
            !wcscmp(cls, L"Shell_SecondaryTrayWnd"))
            continue;
        DWORD cloaked = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked) continue;
        RECT r{}, both{};
        GetWindowRect(h, &r);
        if (IntersectRect(&both, &r, &o)) return true;
    }
    return false;
}

// ---- Capture-based scalers (0.3.4, #61) ---------------------------------------------------------------------------
// Lossless Scaling and Magpie capture the screen around the game and show it again, scaled (and with frame generation),
// in a topmost window of their own. That capture took the overlay too, so the menu showed twice: in the scaled
// picture, and the real one over the game's own, smaller window. While one shows the game, the overlay is kept out of
// capture (WDA_EXCLUDEFROMCAPTURE, Windows 10 2004 and later) and drawn over the scaled picture instead.
bool scalerProcess(DWORD pid) {
    static std::vector<std::pair<DWORD, bool>> s_known;  // process id -> a scaler (a process's name doesn't change)
    for (auto& k : s_known)
        if (k.first == pid) return k.second;
    bool yes = false;
    if (HANDLE ph = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t exe[MAX_PATH] = {};
        DWORD len = MAX_PATH;
        if (QueryFullProcessImageNameW(ph, 0, exe, &len)) {
            const wchar_t* name = wcsrchr(exe, L'\\');
            name = name ? name + 1 : exe;
            yes = !_wcsicmp(name, L"LosslessScaling.exe") || !_wcsicmp(name, L"Magpie.exe");
        }
        CloseHandle(ph);
    }
    if (s_known.size() > 256) s_known.clear();
    s_known.push_back({pid, yes});
    return yes;
}

// A scaler's topmost window showing the game now (over half of the game's picture is under it), or null.
HWND findScaler(HWND game) {
    if (!game || !IsWindow(game)) return nullptr;
    RECT cr{};
    GetClientRect(game, &cr);
    POINT a{0, 0}, b{cr.right, cr.bottom};
    ClientToScreen(game, &a);
    ClientToScreen(game, &b);
    const RECT pic{a.x, a.y, b.x, b.y};
    const LONGLONG picArea = LONGLONG(pic.right - pic.left) * (pic.bottom - pic.top);
    if (picArea <= 0) return nullptr;
    int seen = 0;
    for (HWND h = GetTopWindow(nullptr); h && seen < 512; h = GetWindow(h, GW_HWNDNEXT), ++seen) {
        if (!(GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOPMOST)) break;  // the topmost windows come first
        if (!IsWindowVisible(h) || IsIconic(h)) continue;
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid == GetCurrentProcessId() || !scalerProcess(pid)) continue;
        RECT r{}, both{};
        GetWindowRect(h, &r);
        if (!IntersectRect(&both, &r, &pic)) continue;
        if (LONGLONG(both.right - both.left) * (both.bottom - both.top) * 2 >= picArea) return h;
    }
    return nullptr;
}

// Where the scaler shows the game: its window's client area, with the game's shape kept (centred, bars around it), as
// Lossless Scaling and Magpie scale by default.
bool scaledPicture(HWND scaler, HWND game, POINT* org, int* w, int* h) {
    RECT sr{}, gr{};
    if (!GetClientRect(scaler, &sr) || !GetClientRect(game, &gr) || sr.right <= 0 || sr.bottom <= 0 || gr.right <= 0 ||
        gr.bottom <= 0)
        return false;
    POINT o{0, 0};
    ClientToScreen(scaler, &o);
    const double k = std::min(double(sr.right) / gr.right, double(sr.bottom) / gr.bottom);
    *w = std::max(1, int(gr.right * k + 0.5));
    *h = std::max(1, int(gr.bottom * k + 0.5));
    org->x = o.x + (sr.right - *w) / 2;
    org->y = o.y + (sr.bottom - *h) / 2;
    return true;
}

// One line about where the overlay went: the window it covers, its monitor, and where Windows really put it.
void logPlacement(const char* what, HWND target, HWND overlay, POINT org, int w, int h) {
    wchar_t cls[64] = {};
    GetClassNameW(target, cls, 64);
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromWindow(target, MONITOR_DEFAULTTONEAREST), &mi);
    RECT ow{};
    GetWindowRect(overlay, &ow);
    const bool off = ow.left != org.x || ow.top != org.y || ow.right - ow.left != w || ow.bottom - ow.top != h;
    vhLog("overlay: %s window %p (class %ls, %dx%d at %ld,%ld, monitor %ldx%ld at %ld,%ld, dpi %u, style 0x%08lX); overlay "
          "%ldx%ld at %ld,%ld, %s%s",
          what, static_cast<void*>(target), cls, w, h, org.x, org.y, mi.rcMonitor.right - mi.rcMonitor.left,
          mi.rcMonitor.bottom - mi.rcMonitor.top, mi.rcMonitor.left, mi.rcMonitor.top, dpiOf(target),
          static_cast<unsigned long>(GetWindowLongW(target, GWL_STYLE)), ow.right - ow.left, ow.bottom - ow.top, ow.left,
          ow.top, IsWindowVisible(overlay) ? "visible" : "NOT visible", off ? ", NOT where it was asked to go" : "");
}

D2D1_COLOR_F colour(uint32_t rgba) {
    return D2D1::ColorF(((rgba >> 24) & 0xFF) / 255.f, ((rgba >> 16) & 0xFF) / 255.f, ((rgba >> 8) & 0xFF) / 255.f,
                        (rgba & 0xFF) / 255.f);
}

// Embed the environment in the bridge so existing installations and future
// two-binary updates use the same scene without a loose asset or network I/O.
#include "../../../src/mango_studio_plates.inc"
#include "../../../src/mango_vehicle_warm.inc"
#include "../../../src/mango_preview_cache.inc"

ID2D1Bitmap* decode(ID2D1RenderTarget* rt, IWICImagingFactory* wic, const std::wstring& path, std::vector<mango_inspect::Point>& pins) {
    if (mango_scene::scenePath(path)) {
        const auto mark=path.find(L'#');
        if(mark==path.npos || mark<1 || mark>5) return nullptr;
        int view=0;
        for(size_t j=0;j<mark;++j) {
            if(path[j]<L'0' || path[j]>L'9') return nullptr;
            view=view*10+int(path[j]-L'0');
        }
        static mango_scene::Model model;
        std::vector<mango_studio::Pixel> px;
        const auto key=path.substr(mark+1);
        if(view==0 && mango_models::gameView(key)){
            auto& views=mango_views::local();
            if(auto cached=views.match(key,view)){
                if(!views.read(*cached,flightStudio(wic,cached->wide!=0),px))
                    vhLog("Mango: stale vehicle view, rendering from model");
            }
        }
        if(px.empty()){
            if(vehicleStandby && model.key!=key)vehicleStandby->take(key,model);
            if(!mango_models::load(model,key))return nullptr;
            const auto* background=model.h.room==1 ? &flightStudio(wic,mango_scene::wideBay(model.h,view)) : nullptr;
            if(!model.project(view,px,background,&pins)) return nullptr;
        }
        auto props=D2D1::BitmapProperties(D2D1::PixelFormat(
            DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
        ID2D1Bitmap* frame=nullptr;
        const UINT scale=px.size()==4*mango_scene::N?2:1;
        if(px.size()!=scale*scale*mango_scene::N)return nullptr;
        rt->CreateBitmap(D2D1::SizeU(mango_scene::W*scale,mango_scene::H*scale),px.data(),mango_scene::W*scale*4,props,&frame);
        return frame;
    }
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* conv = nullptr;
    ID2D1Bitmap* bmp = nullptr;
    if (wic && SUCCEEDED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                        WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(dec->GetFrame(0, &frame)) && SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
        SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                   WICBitmapPaletteTypeMedianCut)))
    {
        const auto kind = mango_studio::classify(path);
        if (kind == mango_studio::Kind::Other) {
            // The fruit has very fine edges. Downsample once in premultiplied
            // alpha before it moves, instead of point-sampling a 1.5 MP icon.
            UINT w=0,h=0;
            if(path.size()>=14 && !_wcsicmp(path.c_str()+path.size()-14,L"\\mangologo.png") &&
               SUCCEEDED(conv->GetSize(&w,&h)) && w==1312 && h==1199){
                Microsoft::WRL::ComPtr<IWICBitmapScaler> fruit;
                if(SUCCEEDED(wic->CreateBitmapScaler(&fruit)) &&
                   SUCCEEDED(fruit->Initialize(conv,192,175,WICBitmapInterpolationModeFant)))
                    rt->CreateBitmapFromWicBitmap(fruit.Get(),nullptr,&bmp);
            }
            if(!bmp)rt->CreateBitmapFromWicBitmap(conv, nullptr, &bmp);
        } else {
            UINT w = 0, h = 0;
            // Gallery textures have a separate, bounded cache. Leave other
            // plugins' assets and Mango's theme artwork alone.
            if (SUCCEEDED(conv->GetSize(&w,&h)) && w && h && w<=1920 && h<=1056) {
                if (kind==mango_studio::Kind::HD || w>960 || h>528) {
                    rt->CreateBitmapFromWicBitmap(conv,nullptr,&bmp);
                } else {
                    std::vector<mango_studio::Pixel> px(w*h);
                    if (SUCCEEDED(conv->CopyPixels(nullptr,w*4,w*h*4,reinterpret_cast<BYTE*>(px.data())))) {
                        mango_studio::shade(px,int(w),int(h),kind);
                        auto props = D2D1::BitmapProperties(D2D1::PixelFormat(
                            DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
                        rt->CreateBitmap(D2D1::SizeU(w,h),px.data(),w*4,props,&bmp);
                    }
                }
            }
        }
    }
    if (conv) conv->Release();
    if (frame) frame->Release();
    if (dec) dec->Release();
    return bmp;
}

ID2D1Bitmap* texture(ID2D1RenderTarget* rt, IWICImagingFactory* wic, int id) {
    static unsigned long long sequence = 0;
    std::wstring path;
    {
        std::lock_guard<std::mutex> lock(g_texLock);
        if (id < 0 || id >= static_cast<int>(g_textures.size())) return nullptr;
        auto& t = g_textures[id];
        if (t.galleryUse) t.galleryUse = ++sequence;
        if (t.bitmap || t.failed) return t.bitmap;
        path = t.path;
    }
    std::vector<mango_inspect::Point> pins;
    ID2D1Bitmap* bmp = decode(rt, wic, path,pins);
    if (!bmp) vhLog("overlay: could not decode texture %d", id);
    std::lock_guard<std::mutex> lock(g_texLock);
    if (bmp && mango_studio::classify(path)!=mango_studio::Kind::Other) {
        // Keep stable IDs, evict only decoded gallery bitmaps on the render thread.
        constexpr size_t budget = 24u * 1024u * 1024u;
        auto bytes = [](ID2D1Bitmap* b) {
            const auto s = b->GetPixelSize();
            return size_t(s.width)*s.height*4u;
        };
        size_t used = bytes(bmp);
        for (auto& t:g_textures) if (t.galleryUse && t.bitmap) used+=bytes(t.bitmap);
        while (used>budget) {
            Texture* oldest = nullptr;
            for (auto& t:g_textures)
                if (t.galleryUse && t.bitmap && (!oldest || t.galleryUse<oldest->galleryUse)) oldest=&t;
            if (!oldest) break;
            used-=bytes(oldest->bitmap);
            oldest->bitmap->Release();
            oldest->bitmap=nullptr;
            oldest->galleryUse=0;
            oldest->pins={};
        }
        g_textures[id].galleryUse=++sequence;
    }
    g_textures[id].pins=std::move(pins);
    g_textures[id].bitmap = bmp;
    g_textures[id].failed = !bmp;
    return bmp;
}

// ---- Text (0.3.4) ------------------------------------------------------------------------------------
// Text is drawn through layouts kept between repaints: DrawText built one (and a text format) for every text on every
// repaint, about 60 a repaint with a menu open, in a handful of sizes. A layout's box is the one DrawText was given
// (the window's width, twice the size high, aligned the same), so the picture is the same; and a layout knows where its
// ink goes, which the changed-area repaints below need.

struct Format {
    uint32_t px;  // the size's bits: the exact size, as before
    int align;
    IDWriteTextFormat* format;
};
std::vector<Format> g_formats;  // a handful of sizes: a short list beats a map

IDWriteTextFormat* textFormat(IDWriteFactory* dw, float px, int align) {
    uint32_t bits;
    memcpy(&bits, &px, sizeof bits);
    for (const Format& f : g_formats)
        if (f.px == bits && f.align == align) return f.format;
    IDWriteTextFormat* fmt = nullptr;
    if (FAILED(dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
                                    DWRITE_FONT_STRETCH_NORMAL, px, L"en-us", &fmt)))
        return nullptr;
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    fmt->SetTextAlignment(align == 1   ? DWRITE_TEXT_ALIGNMENT_CENTER
                          : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                       : DWRITE_TEXT_ALIGNMENT_LEADING);
    if (g_formats.size() >= 64) {  // sizes that keep changing (a resize, a zoom): start over (layouts keep their own copy)
        for (Format& f : g_formats) f.format->Release();
        g_formats.clear();
    }
    g_formats.push_back({bits, align, fmt});
    return fmt;
}

struct Laid {
    uint32_t px;
    int align;
    int boxW;  // the window's width it was laid out for
    IDWriteTextLayout* layout;
    float inkL, inkT, inkR, inkB;  // where its ink can go, from the box's corner
    uint64_t used;                 // the repaint it was last asked for in
};
std::unordered_map<std::wstring, std::vector<Laid>> g_layouts;  // by text: looked up without copying it
size_t g_laidCount = 0;
uint64_t g_paintNo = 0;  // counts repaints, for dropping layouts no longer drawn

// A text item's layout and its box's corner, or null (nothing to draw).
const Laid* textLayout(IDWriteFactory* dw, const Item& it, int w, int h, float* ox, float* oy) {
    if (it.str.empty()) return nullptr;
    const float px = std::max(6.f, it.h * h), span = static_cast<float>(w);
    const bool fromRight = it.align == 1 || it.align == 2;  // any other value draws as left-aligned, as it always did
    *ox = fromRight ? it.x * w - span : it.x * w;
    *oy = it.y * h;
    uint32_t bits;
    memcpy(&bits, &px, sizeof bits);
    auto found = g_layouts.find(it.str);
    if (found != g_layouts.end())
        for (Laid& l : found->second)
            if (l.px == bits && l.align == it.align && l.boxW == w) {
                l.used = g_paintNo;
                return &l;
            }
    IDWriteTextFormat* fmt = textFormat(dw, px, it.align);
    if (!fmt) return nullptr;
    const float boxW = it.align == 1 ? span * 2 : span, boxH = px * 2;
    IDWriteTextLayout* layout = nullptr;
    if (FAILED(dw->CreateTextLayout(it.str.c_str(), static_cast<UINT32>(it.str.size()), fmt, boxW, boxH, &layout)))
        return nullptr;
    Laid l{bits, it.align, w, layout, -px, -px, boxW + px, boxH + px, g_paintNo};  // if DirectWrite can't say: generous
    DWRITE_OVERHANG_METRICS o{};
    if (SUCCEEDED(layout->GetOverhangMetrics(&o))) {
        // How far the ink reaches past each side of the box (negative: stops short of it). Antialiasing and hinting
        // can add a pixel or so past the outlines: 2 px, and a little more for large text.
        const float pad = 2.f + px * 0.05f;
        l.inkL = -o.left - pad;
        l.inkT = -o.top - pad;
        l.inkR = boxW + o.right + pad;
        l.inkB = boxH + o.bottom + pad;
    }
    std::vector<Laid>& v = found != g_layouts.end() ? found->second : g_layouts[it.str];
    v.push_back(l);
    ++g_laidCount;
    return &v.back();
}

// After a repaint: layouts not drawn for a while go, once there are many (ESP labels, coordinates that keep changing).
void dropOldLayouts() {
    if (g_laidCount <= 1500) return;
    const uint64_t keepFrom = g_paintNo > 8 ? g_paintNo - 8 : 0;
    for (auto it = g_layouts.begin(); it != g_layouts.end();) {
        auto& v = it->second;
        for (size_t i = 0; i < v.size();) {
            if (v[i].used < keepFrom || g_laidCount > 6000) {
                v[i].layout->Release();
                v[i] = v.back();
                v.pop_back();
                --g_laidCount;
            } else {
                ++i;
            }
        }
        it = v.empty() ? g_layouts.erase(it) : std::next(it);
    }
}

// ---- Painting ---------------------------------------------------------------------------------------

#include "../../../src/mango_startup_draw.inc"

// Where an item can put pixels on a w x h picture (a pixel's padding for antialiasing); empty when it draws nothing.
dirty::Box itemBox(ID2D1RenderTarget* rt, IDWriteFactory* dw, IWICImagingFactory* wic, const Item& it, int w, int h) {
    if(it.kind==MANGO_STARTUP_)return intro::box(it,w,h);
    if(it.workshop)return {it.workshop->edge*w-2.f,h*.069f,float(w),h*.921f};
    if (it.kind == TEXT_) {
        float ox, oy;
        const Laid* l = textLayout(dw, it, w, h, &ox, &oy);
        if (!l) return {};
        return {ox + l->inkL, oy + l->inkT, ox + l->inkR, oy + l->inkB};
    }
    float x = it.x * w, y = it.y * h, bw = it.w * w, bh = it.h * h;
    if (it.kind == IMAGE_) {
        ID2D1Bitmap* bmp = texture(rt, wic, it.align);
        if (!bmp) return {};
        const D2D1_SIZE_F sz = bmp->GetSize();
        if (!(it.h > 0)) bh = sz.width > 0 ? bw * sz.height / sz.width : 0;  // as drawItem decides it
    }
    // A negative width or height draws (Direct2D takes the corners as given): box it the right way round.
    const float l = std::min(x, x + bw), r = std::max(x, x + bw), t = std::min(y, y + bh), b = std::max(y, y + bh);
    if (!(r > l && b > t)) return {};
    return {l - 1, t - 1, r + 1, b + 1};
}

#include "../../../src/mango_inspect_draw.inc"

void drawItem(ID2D1RenderTarget* rt, IDWriteFactory* dw, IWICImagingFactory* wic, ID2D1SolidColorBrush* brush,
              const Item& it, int w, int h) {
    if (it.kind == MANGO_SKIN_) {
        const auto& frame = *it.skin;
        ID2D1Bitmap* bitmap = nullptr;
        auto props = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        frame.drawn = SUCCEEDED(rt->CreateBitmap(D2D1::SizeU(frame.width, frame.height), frame.bgra.data(),
                                                 frame.width * 4, props, &bitmap));
        if (frame.drawn) {
            rt->DrawBitmap(bitmap, D2D1::RectF(it.x*w, it.y*h, (it.x+it.w)*w, (it.y+it.h)*h),
                           1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            bitmap->Release();
        }
        return;
    }
    if(it.kind==MANGO_STARTUP_){
        intro::paint(rt,dw,wic,brush,it,w,h);
        return;
    }
    if (it.kind == IMAGE_) {
        if(it.motion){
            // The overlay owns a single replaceable surface, never a bitmap
            // or texture registration for every angle along the mouse path.
            static WorkshopSurface surface;
            if(auto* bmp=surface.render(rt,it))
                paintWorkshop(rt,dw,brush,bmp,*it.workshop,surface.pins,w,h);
            return;
        }
        ID2D1Bitmap* bmp = texture(rt, wic, it.align);
        if (!bmp) return;
        if(it.workshop){
            std::vector<mango_inspect::Point> pins;
            {std::lock_guard<std::mutex> guard(g_texLock);pins=g_textures[it.align].pins;}
            paintWorkshop(rt,dw,brush,bmp,*it.workshop,pins,w,h);
            return;
        }
        D2D1_SIZE_F sz = bmp->GetSize();
        float x = it.x * w, y = it.y * h, bw = it.w * w;
        float bh = it.h > 0 ? it.h * h : sz.width > 0 ? bw * sz.height / sz.width : 0;
        rt->DrawBitmap(bmp, D2D1::RectF(x, y, x + bw, y + bh), (it.rgba & 0xFF) / 255.f,
                       D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        return;
    }
    brush->SetColor(colour(it.rgba));
    if (it.kind == RECT_) {
        rt->FillRectangle(D2D1::RectF(it.x * w, it.y * h, (it.x + it.w) * w, (it.y + it.h) * h), brush);
        return;
    }
    float ox, oy;
    if (const Laid* l = textLayout(dw, it, w, h, &ox, &oy)) rt->DrawTextLayout(D2D1::Point2F(ox, oy), l->layout, brush);
}

// Paints the part `area` of a w x h picture (between BeginDraw and EndDraw). The target is that part alone (its
// corner is the picture's area.l, area.t): it is cleared, and every item whose box meets it is drawn, in order.
// `boxes`: each item's itemBox, or null to draw them all.
void paintArea(ID2D1RenderTarget* rt, IDWriteFactory* dw, IWICImagingFactory* wic, const std::vector<Item>& items,
               const std::vector<dirty::Box>* boxes, int w, int h, const dirty::Box& area) {
    ++g_paintNo;
    rt->Clear(D2D1::ColorF(0, 0, 0, 0));  // the whole target, whatever the transform
    ID2D1SolidColorBrush* brush = nullptr;
    rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush);
    if (!brush) return;
    rt->SetTransform(D2D1::Matrix3x2F::Translation(-area.l, -area.t));
    for (size_t i = 0; i < items.size(); ++i)
        if (!boxes || dirty::meets((*boxes)[i], area)) drawItem(rt, dw, wic, brush, items[i], w, h);
    rt->SetTransform(D2D1::Matrix3x2F::Identity());
    brush->Release();
}

// ---- Timings (ViceHook.ini [debug] perf_log=1, or a plugin's setPerfLog) -------------------------------

struct OverlayPerf {
    long full = 0, part = 0, same = 0;  // repaints of the whole window, of a part, and new lists that looked the same
    PerfStat paint, present;
    double pixels = 0, wholePixels = 0;  // painted, and what whole repaints would have painted
    double since = 0;
    void log() {
        const long n = full + part;
        if (n + same == 0) return;
        vhLog("perf: overlay, %.0f s: %ld repaints (%ld of a part, %ld whole), %ld new lists that changed nothing on "
              "screen; painting avg %.2f ms, max %.2f; handing it to Windows avg %.2f ms, max %.2f; %.1f Mpx painted, "
              "%.0f%% of whole repaints; %zu text layouts kept",
              (perfMs() - since) / 1000.0, n, part, full, same, paint.avg(), paint.max, present.avg(), present.max,
              pixels / 1e6, wholePixels > 0 ? 100.0 * pixels / wholePixels : 0.0, g_laidCount);
    }
};

DWORD WINAPI overlayThread(void*) {
    const bool perMonitor = setPerMonitorDpi();
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"ViceHookOverlay";
    RegisterClassW(&wc);

    ID2D1Factory* d2d = nullptr;
    IDWriteFactory* dw = nullptr;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d)) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&dw)))) {
        vhLog("overlay: Direct2D unavailable, drawing is off");
        return 0;
    }
    IWICImagingFactory* wic = nullptr;
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))))
        vhLog("overlay: no Windows Imaging Component, images are off");
    // Software: the picture ends up in a DIB in memory anyway, and a hardware target would render on the GPU and
    // read every repaint back (a 4K frame is 33 MB), competing with the layer's own GPU work for nothing.
    // 96 dpi: one unit is one pixel whatever this thread's DPI awareness (the layout below is in pixels).
    auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                                              D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                                              96.f, 96.f);
    ID2D1DCRenderTarget* rt = nullptr;
    if (FAILED(d2d->CreateDCRenderTarget(&props, &rt))) {
        props.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
        rt = nullptr;
    }
    if (!rt && FAILED(d2d->CreateDCRenderTarget(&props, &rt))) {
        vhLog("overlay: no Direct2D DC target, drawing is off");
        return 0;
    }
    rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    HWND overlay = nullptr, target = nullptr;
    HDC mem = CreateCompatibleDC(nullptr);
    HBITMAP dib = nullptr;
    int dibW = 0, dibH = 0;
    bool shown = false;
    std::vector<Item> items;
    std::shared_ptr<const SkinFrame> skin;
    Why lastWhy = Why::Ok;
    HWND lastFg = nullptr, placedOn = nullptr;
    POINT placedAt{-32768, -32768};
    int placedW = 0, placedH = 0, placedLogs = 0, routineLogs = 0, oddLogs = 0, failures = 0;
    ULONGLONG raisedAt = 0, scalerAt = 0;
    POINT lastOrg{-32768, -32768};
    HWND scaler = nullptr, loggedScaler = nullptr;
    bool excluded = false;  // the overlay kept out of capture by us (a scaler), not by a plugin
    std::vector<Item> painted;                // the list the picture shows
    std::vector<dirty::Box> paintedBoxes, boxes;  // its items' boxes; the new list's
    bool repaintAll = false;                  // the last paint failed: the whole window next
    bool partialOk = true;                    // Windows takes part-window updates
    int drawFails = 0;
    WorkshopClock clock;
    intro::Clock startup;
    intro::FrameWait startupWait;
    VehicleStandby standby;
    vehicleStandby=&standby;
    preview_cache::Job previewJob;
    if(wic)previewJob.start();
    OverlayPerf ovPerf;
    vhLog("overlay: ready, covering the window in front (per-monitor DPI %s)", perMonitor ? "on" : "off");

    for (;;) {
        startupWait.wait(g_wake,skin ? std::min<DWORD>(clock.delay(), 30) : clock.delay(),startup.next);
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        bool newList;
        {
            std::lock_guard<std::mutex> lock(g_lock);
            expireSkin(GetTickCount64());
            newList = g_dirty || skin != g_skin;
            g_dirty = false;
            if (newList) {
                items = g_published;
                skin = g_skin;
                if (skin) items.insert(items.begin(), skinItem(skin));
            }
        }
        if(previewJob.poll()){
            standby.select({});
            newList=repaintAll=true;
        }
        if(newList)selectVehicleView(items);
        const ULONGLONG now = GetTickCount64();
        if (!g_perfLog.load(std::memory_order_relaxed)) {
            ovPerf = OverlayPerf();
        } else if (ovPerf.since > 0 && perfMs() - ovPerf.since >= 10000) {
            ovPerf.log();
            ovPerf = OverlayPerf();
            ovPerf.since = perfMs();
        }
        if (items.empty()) lastWhy = Why::Ok;  // the next time a menu can't be seen, say why again

        // Which window to cover, decided every time.
        Why why = Why::NothingToDraw;
        HWND want = items.empty() ? nullptr : pickTarget(target, &why);
        if (!want) {
            reportSkin(skin, false);
            clock={};
            // Stop waking for invisible frames. Keep the epoch so returning
            // to the same cue cannot replay the sound or freeze the picture.
            startup.next=0;
            startup.priming=false;
            if (shown) ShowWindow(overlay, SW_HIDE);
            shown = false;
            painted.clear();
            paintedBoxes.clear();
            // Say why the menu can't be seen, once per reason and window in front. Another program being in front is
            // routine (alt-tab), so that is logged a few times only; anything else a few more.
            HWND fgNow = GetForegroundWindow();
            const bool routine = why == Why::OtherProcess || why == Why::NoForeground;
            int& logged = routine ? routineLogs : oddLogs;
            if (!items.empty() && (why != lastWhy || fgNow != lastFg) && logged < (routine ? 5 : 10)) {
                lastWhy = why;
                lastFg = fgNow;
                logged++;
                char fg[320];
                describeWindow(fgNow, fg, sizeof fg);
                char over[320] = "";
                if (why == Why::OtherProcess && g_coveredBy && g_coveredBy != fgNow) describeWindow(g_coveredBy, over, sizeof over);
                vhLog("overlay: a menu is drawn but not shown: %s (in front: %s%s%s)", whyText(why), fg,
                      over[0] ? "; over the game: " : "", over);
            }
            continue;
        }
        if (want != target || !overlay || !IsWindow(overlay)) {
            if (overlay && skin) {
                std::lock_guard<std::mutex> lock(g_lock);
                g_skinShown = 0;
            }
            if (overlay) DestroyWindow(overlay);
            overlay = makeOverlay(wc.hInstance);
            shown = false;
            excluded = false;  // a new window starts visible to capture
            scalerAt = 0;      // and is checked for a scaler at once
            if (!overlay) { target = nullptr; continue; }
            target = want;
        }

        // A scaler showing the game (looked for once a second): out of its capture, over its picture.
        if (now - scalerAt >= 1000) {
            scalerAt = now;
            scaler = findScaler(target);
            if (scaler != loggedScaler) {
                char who[320];
                describeWindow(scaler, who, sizeof who);
                vhLog(scaler ? "overlay: a scaler shows the game (%s): the overlay is kept out of its capture and drawn over its picture"
                             : "overlay: no scaler shows the game any more%s",
                      scaler ? who : "");
                loggedScaler = scaler;
            }
            const DWORD kExclude = 0x00000011;  // WDA_EXCLUDEFROMCAPTURE
            DWORD cur = 0;
            GetWindowDisplayAffinity(overlay, &cur);
            if (scaler && cur != kExclude) {
                if (SetWindowDisplayAffinity(overlay, kExclude)) excluded = true;
                else vhLog("overlay: Windows refused to keep the overlay out of capture (error %lu): the scaler can show the menu twice",
                           static_cast<unsigned long>(GetLastError()));
            } else if (!scaler && excluded) {
                if (cur == kExclude) SetWindowDisplayAffinity(overlay, 0);  // WDA_NONE (a plugin can set it again)
                excluded = false;
            }
        }

        RECT cr;
        if (!GetClientRect(target, &cr)) continue;
        POINT org{0, 0};
        ClientToScreen(target, &org);
        int w = std::min<LONG>(cr.right, 16384), h = std::min<LONG>(cr.bottom, 16384);
        if (scaler && IsWindow(scaler)) {
            POINT so{};
            int sw = 0, sh = 0;
            if (scaledPicture(scaler, target, &so, &sw, &sh)) org = so, w = std::min(sw, 16384), h = std::min(sh, 16384);
        }
        if (w <= 0 || h <= 0) continue;
        // Repaint on a new list, on coming back into view, or when the window moved or resized.
        bool moved = org.x != lastOrg.x || org.y != lastOrg.y || w != dibW || h != dibH;
        lastOrg = org;
        const bool welcomeChanged=startup.advance(items,newList || !shown);
        if(clock.advance(items,target,newList) || welcomeChanged)newList=true;
        if (!newList && shown && !moved && !repaintAll) {
            // Keep it above the game: a window made topmost after this one (a scaler's picture) would otherwise cover it.
            // Raised only then (0.3.4): raising it every half second moved it in the z-order for nothing.
            if (now - raisedAt >= 500) {
                raisedAt = now;
                if (coveredAbove(overlay)) SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
            continue;
        }
        if (w != dibW || h != dibH) {
            if (dib) DeleteObject(dib);
            BITMAPINFO bi{};
            bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
            void* bits = nullptr;
            dib = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (!dib) {
                vhLog("overlay: could not make a %dx%d picture (error %lu)", w, h, static_cast<unsigned long>(GetLastError()));
                dibW = dibH = 0;
                continue;
            }
            SelectObject(mem, dib);
            dibW = w;
            dibH = h;
            RECT all{0, 0, w, h};
            rt->BindDC(mem, &all);  // bound before anything is decoded for it (the boxes below decode images)
        }
        // The part that changed: only that is painted again and handed to Windows (0.3.4: every repaint used to paint
        // the whole window, 3.7 million pixels at 1440p, for a highlight that moved). The whole window when it was just
        // shown, moved or resized, or after a failure.
        const bool perf = g_perfLog.load(std::memory_order_relaxed);
        if (perf && ovPerf.since == 0) ovPerf.since = perfMs();
        const dirty::Box whole{0, 0, static_cast<float>(w), static_cast<float>(h)};
        dirty::Box area = whole;
        bool part = false;
        if (shown && !moved && !repaintAll) {
            area = dirty::snap(dirty::changed(painted, paintedBoxes, items, boxes,
                                              [&](const Item& it) { return itemBox(rt, dw, wic, it, w, h); }),
                               w, h);
            if (area.empty()) {  // a new list, but nothing on screen changed (a text with no ink, an image not there)
                painted = items;
                paintedBoxes.swap(boxes);
                if (perf) ovPerf.same++;
                continue;
            }
            part = area.area() < 0.6f * whole.area();  // most of it: the whole window is as cheap, and simpler for Windows
            if (!part) area = whole;
        } else {
            boxes.resize(items.size());
            for (size_t i = 0; i < items.size(); ++i) boxes[i] = itemBox(rt, dw, wic, items[i], w, h);
        }
        RECT r{static_cast<LONG>(area.l), static_cast<LONG>(area.t), static_cast<LONG>(area.r), static_cast<LONG>(area.b)};
        const double t0 = perf ? perfMs() : 0;
        if (FAILED(rt->BindDC(mem, &r))) {
            reportSkin(skin, false);
            repaintAll = true;
            if (shown) ShowWindow(overlay, SW_HIDE);
            shown = false;
            continue;
        }
        rt->BeginDraw();
        paintArea(rt, dw, wic, items, &boxes, w, h, area);
        const HRESULT drawn = rt->EndDraw();
        const double t1 = perf ? perfMs() : 0;
        dropOldLayouts();
        if (FAILED(drawn)) {
            if (drawFails++ < 5)
                vhLog("overlay: Direct2D couldn't paint (0x%08lX): the whole window again shortly",
                      static_cast<unsigned long>(drawn));
            repaintAll = true;  // the picture may be half painted: show it, then paint it all again (in 250 ms at most)
        } else {
            repaintAll = false;
        }

        POINT src{0, 0};
        SIZE size{w, h};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        BOOL ok = FALSE;
        if (part && partialOk) {
            // Windows copies only the changed part into the window's picture.
            UPDATELAYEREDWINDOWINFO u{sizeof(u), nullptr, &org, &size, mem, &src, 0, &blend, ULW_ALPHA, &r};
            ok = UpdateLayeredWindowIndirect(overlay, &u);
            if (!ok) {
                const DWORD err = GetLastError();
                // Off for good only if a whole-window update works where it didn't (a window being destroyed fails both).
                if (UpdateLayeredWindow(overlay, nullptr, &org, &size, mem, &src, 0, &blend, ULW_ALPHA)) {
                    ok = TRUE;
                    partialOk = false;
                    vhLog("overlay: Windows refused a part-window update (error %lu): whole-window updates from now on",
                          static_cast<unsigned long>(err));
                }
            }
        }
        if (!ok) ok = UpdateLayeredWindow(overlay, nullptr, &org, &size, mem, &src, 0, &blend, ULW_ALPHA);
        if (!ok) {
            reportSkin(skin, false);
            failures++;
            vhLog("overlay: UpdateLayeredWindow failed (error %lu, %d in a row), making the window again",
                  static_cast<unsigned long>(GetLastError()), failures);
            DestroyWindow(overlay);
            overlay = nullptr;
            target = nullptr;
            shown = false;
            continue;
        }
        failures = 0;
        painted = items;
        paintedBoxes.swap(boxes);
        if (perf) {
            const double t2 = perfMs();
            (part ? ovPerf.part : ovPerf.full)++;
            ovPerf.paint.add(t1 - t0);
            ovPerf.present.add(t2 - t1);
            ovPerf.pixels += area.area();
            ovPerf.wholePixels += whole.area();
        }
        if (!shown) {
            ShowWindow(overlay, SW_SHOWNOACTIVATE);
            SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            raisedAt = now;
            shown = true;
            lastWhy = Why::Ok;
        }
        if (skin) reportSkin(skin, SUCCEEDED(drawn) && IsWindowVisible(overlay));
        if (SUCCEEDED(drawn) && startup.priming && startup.presented(perfMs())) {
            intro::presentedAt.store(startup.start*.001,std::memory_order_relaxed);
            // The resource stays in this module for the full asynchronous playback.
            if (!PlaySoundW(MAKEINTRESOURCEW(103), reinterpret_cast<HMODULE>(&__ImageBase),
                            SND_RESOURCE | SND_ASYNC | SND_NODEFAULT | SND_NOSTOP))
                vhLog("overlay: startup sound unavailable");
        }
        // One line each time it lands somewhere new (another window, a move, a resize), 20 at most.
        if ((target != placedOn || org.x != placedAt.x || org.y != placedAt.y || w != placedW || h != placedH) &&
            placedLogs++ < 20)
            logPlacement("covering", target, overlay, org, w, h);
        placedOn = target;
        placedAt = org;
        placedW = w;
        placedH = h;
    }
}

}  // namespace

void overlayStart() {
    g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (HANDLE t = CreateThread(nullptr, 0, overlayThread, nullptr, 0, nullptr)) CloseHandle(t);
}

void overlayBeginFrame() { g_building.clear(); }

// Bottom left, newest at the bottom; each fades out at the end.
void overlayToasts() {
    std::lock_guard<std::mutex> lock(g_toastLock);
    ULONGLONG now = GetTickCount64();
    g_toasts.erase(std::remove_if(g_toasts.begin(), g_toasts.end(), [&](const Toast& t) { return now >= t.until; }),
                   g_toasts.end());
    float y = 0.86f;
    for (auto it = g_toasts.rbegin(); it != g_toasts.rend(); ++it, y -= 0.046f) {
        ULONGLONG left = it->until - now;
        float fade = left < kFadeMs ? static_cast<float>(left) / kFadeMs : 1.f;
        auto alpha = [&](uint32_t rgba) { return (rgba & 0xFFFFFF00) | static_cast<uint32_t>((rgba & 0xFF) * fade); };
        g_building.push_back({RECT_, 0.015f, y, 0.30f, 0.040f, alpha(0x0E1118E8), 0, {}});
        g_building.push_back({RECT_, 0.015f, y, 0.004f, 0.040f, alpha(0xFF3E9AFF), 0, {}});
        g_building.push_back({TEXT_, 0.026f, y + 0.009f, 0, 0.019f, alpha(0xF2F2F7FF), 0, it->text});
    }
}

void overlayEndFrame() {
    std::lock_guard<std::mutex> lock(g_lock);
    if (g_building == g_published) return;  // nothing changed: no repaint
    g_published.swap(g_building);
    g_dirty = true;
    SetEvent(g_wake);
}

// Optional dynamic export. The two words per pixel are straight RGBA and
// depth. The latter is meaningful only on hosts with a depth-aware scene.
VH_API uint64_t mangoSkinOverlayV1(unsigned w, unsigned h, const uint32_t* rect, const uint32_t* pixels,
                                   unsigned count, uint64_t session, uint64_t stamp) {
    if (!session) return 0;
    wchar_t scene[4]{};
    const bool native = GetEnvironmentVariableW(L"MANGO_CJ_SCENE", scene, 4) == 1 && scene[0] == L'1';
    if (native || (!rect && !pixels && !count)) {
        std::lock_guard<std::mutex> lock(g_lock);
        if (g_skin && (native || g_skin->session == session)) {
            g_skin.reset();
            g_skinShown = 0;
            if (g_wake) SetEvent(g_wake);
        }
        return 0;
    }
    if (!rect || !pixels || !stamp || !w || !h || w > 16384 || h > 16384 || uint64_t(w)*h > 2097152) return 0;
    const unsigned x = rect[0], y = rect[1], bw = rect[2], bh = rect[3];
    if (!bw || !bh || x >= w || y >= h || bw > w-x || bh > h-y || count != bw*bh*2) return 0;
    try {
        auto frame = std::make_shared<SkinFrame>();
        frame->session = session;
        frame->stamp = stamp;
        frame->canvasW = w;
        frame->canvasH = h;
        frame->x = x;
        frame->y = y;
        frame->width = bw;
        frame->height = bh;
        frame->bgra.resize(bw*bh);
        bool any = false;
        for (unsigned i = 0; i < bw*bh; ++i) {
            const uint32_t p = pixels[2*i], a = p >> 24;
            if (!a) continue;
            any = true;
            const auto premul = [a](uint32_t c) { return ((c & 255)*a + 127)/255; };
            frame->bgra[i] = (a<<24) | (premul(p)<<16) | (premul(p>>8)<<8) | premul(p>>16);
        }
        if (!any) return 0;
        std::lock_guard<std::mutex> lock(g_lock);
        frame->received = GetTickCount64();
        expireSkin(frame->received);
        if (!g_skin || g_skin->session != session) g_skinShown = 0;
        g_skin = std::move(frame);
        if (g_wake) SetEvent(g_wake);
        return g_skinShown;
    } catch (...) {
        return 0;
    }
}

VH_API void drawRect(float x, float y, float w, float h, uint32_t rgba) {
    if ((rgba & 0xFF) == 0) return;
    g_building.push_back({RECT_, x, y, w, h, rgba, 0, {}});
}

VH_API void drawText(const char* utf8, float x, float y, float size, uint32_t rgba, int align) {
    if (!utf8 || (rgba & 0xFF) == 0) return;
    g_building.push_back({TEXT_, x, y, 0, size, rgba, align, wide(utf8)});
}

VH_API int createTexture(const char* utf8Path) {
    if (!utf8Path) return -1;
    std::wstring p = wide(utf8Path);
    bool relative = p.size() < 2 || (p[1] != L':' && p[0] != L'\\' && p[0] != L'/');
    if (relative) p = vhDir() + L"\\" + p;
    std::wstring prefix;
    auto mark=p.rfind(L'#');
    if(mark!=p.npos && mango_scene::scenePath(p.substr(0,mark))) {
        prefix=p.substr(mark+1)+L"#";
        p.resize(mark);
    }
    if (mango_models::gameView(p)) {
        if (!mango_native::request(p)) return -1;
        static const bool available=[] {
            const bool found=!mango_native::root().empty();
            vhLog("Mango 3D: %s", found ? "local build 1.0.2.1 archives detected" :
                  "no compatible levels.rpf and data.rpf found; check the game folder in the launcher");
            return found;
        }();
        if (!available) return -1;
    } else if (!mango_models::local(p) && GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) {
        vhLog("createTexture: no file %s", utf8Path);
        return -1;
    }
    std::lock_guard<std::mutex> lock(g_texLock);
    const bool firstView=prefix==L"0#" && mango_models::gameView(p) && mango_views::local().match(p,0);
    g_textures.push_back({prefix+p});
    g_textures.back().firstView=firstView;
    return static_cast<int>(g_textures.size() - 1);
}

// Menu navigation can show a ready view immediately instead of waiting for
// key release. No rendering, bitmap access or file I/O on this path.
VH_API BOOL mangoViewReady(int id){
    std::lock_guard<std::mutex> lock(g_texLock);
    return id>=0 && size_t(id)<g_textures.size() &&
        (g_textures[id].firstView || g_textures[id].bitmap!=nullptr);
}

// Keep the menu command stable across game ticks. Movement is sampled by
// the overlay even while the game is loading or running below display rate.
VH_API double mangoStartupPresented(){
    return intro::presentedAt.load(std::memory_order_relaxed);
}
VH_API void mangoStartup(int fruit,const char* key,double started,BOOL raised){
    if(!std::isfinite(started) || !key || strnlen(key,64)>=64)return;
    Item msg{MANGO_STARTUP_,0,raised?.768f:.919f,0,0,0,fruit,{}};
    msg.introStart=started;
    g_building.push_back(std::move(msg));
}

VH_API void drawImage(int texture, float x, float y, float w, float h, float opacity) {
    auto a = static_cast<uint32_t>(std::clamp(opacity, 0.f, 1.f) * 255.f + 0.5f);
    if (texture < 0 || a == 0) return;
    g_building.push_back({IMAGE_, x, y, w, h, a, texture, {}});
}

// Optional versioned overlay command. Submit the pin layout and texture
// together so a cached view cannot inherit a different angle's labels.
static bool validInspect(int id,const mango_inspect::Sheet& s){
    return id>=0 && s.abi==mango_inspect::version && s.edge>=.12f && s.edge<=.40f &&
        s.row>=0 && s.row<=1 && std::abs(s.panX)<=.4f && std::abs(s.panY)<=.5f &&
        s.scale>=.60f && s.scale<=2.25f && s.fade>=0 && s.fade<=1 && s.focus>=0 && s.focus<=1;
}
VH_API BOOL mangoInspectLive(int textureId,const mango_inspect::Motion* spec,unsigned size){
    if(!spec || size!=sizeof(*spec) || !validInspect(textureId,spec->view) ||
       !(std::abs(spec->yaw)<=180 && std::abs(spec->pitch)<=mango_scene::Turn::limit &&
         std::abs(spec->vx)<=520 && std::abs(spec->vy)<=310))return FALSE;
    auto copy=std::make_shared<mango_inspect::Motion>(*spec);
    std::shared_ptr<const mango_inspect::Sheet> sheet(copy,&copy->view);
    g_building.push_back({IMAGE_,0,0,1,1,255,textureId,{},std::move(sheet),std::move(copy)});
    return TRUE;
}
VH_API BOOL mangoInspect(int textureId,const mango_inspect::Sheet* spec,unsigned size){
    if(!spec || size!=sizeof(*spec) || !validInspect(textureId,*spec))return FALSE;
    auto copy=std::make_shared<mango_inspect::Sheet>(*spec);
    g_building.push_back({IMAGE_,0,0,1,1,255,textureId,{},std::move(copy)});
    return TRUE;
}

VH_API void showNotification(const char* utf8) {
    if (!utf8 || !*utf8) return;
    std::lock_guard<std::mutex> lock(g_toastLock);
    if (g_toasts.size() >= 5) g_toasts.erase(g_toasts.begin());
    g_toasts.push_back({wide(utf8), GetTickCount64() + kToastMs});
}

// A window of the game's process is in front, or the game is in plain view with another program in front (Discord on
// another monitor). Pads count then; keyboard keys go to the program in front. Worked out at most every 100 ms.
bool overlayGameInView() {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    if (fg && pid == GetCurrentProcessId()) return true;
    std::lock_guard<std::mutex> lock(g_viewLock);
    const ULONGLONG now = GetTickCount64();
    if (now - g_viewAt >= 100) {
        const bool was = g_view;
        const HWND game = biggestOwnWindow();
        g_view = game && inPlainView(game);
        g_viewAt = now;
        if (g_view != was)
            vhLog(g_view ? "focus: another program is in front, but the game is in plain view: pads still reach plugins"
                         : "focus: another program covers the game or it's minimized: pads wait until it's in view");
    }
    return g_view;
}

VH_API BOOL gameInView() { return overlayGameInView() ? TRUE : FALSE; }
