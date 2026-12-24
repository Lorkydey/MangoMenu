// Only Mango copies in the same game share this election. The first UI fiber runs
// while duplicate Mango copies wait for release or a stalled owner's heartbeat.
// Other menus manage their own lifetimes, even if they share the same upstream.
#include "kerosene.h"

#ifdef _WIN32
#include <tlhelp32.h>
#endif

extern HMODULE g_module;  // main.cpp

namespace instance {
namespace {
constexpr int kOwnerLostFrames = 45;  // ~0.75 s of this copy's frames with no owner heartbeat

struct Shared {
    volatile int64_t owner;      // module base of the copy that runs, 0: none
    volatile int64_t beat;       // bumped by the owner every frame
    volatile int64_t claims;     // how many times the game changed hands (diagnostics)
    wchar_t ownerPath[MAX_PATH];  // the owner's .asi, for the log of a waiting copy
};

Shared* g_shared = nullptr;
#ifdef _WIN32
HANDLE g_mapping = nullptr;
#else
Shared g_local{};  // the simulator: one process, one plugin image
#endif
int64_t g_self = 0;
bool g_owner = false;
int64_t g_lastBeat = -1;
int g_still = 0;
std::wstring g_selfPath;

std::wstring modulePath(HMODULE m) {
    wchar_t buf[MAX_PATH] = {};
    DWORD n = GetModuleFileNameW(m, buf, MAX_PATH);  // ViceHook answers with the mods folder path for its copies
    return std::wstring(buf, n < MAX_PATH ? n : 0);
}
std::string fileName(const std::wstring& path) {
    size_t s = path.find_last_of(L"\\/");
    return util::toUtf8(s == std::wstring::npos ? path : path.substr(s + 1));
}

bool attach() {
    if (g_shared) return true;
#ifdef _WIN32
    wchar_t name[64];
    swprintf(name, 64, L"Local\\MangoMenu.Instance.%lu", GetCurrentProcessId());
    g_mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name);
    if (!g_mapping) return false;
    g_shared = static_cast<Shared*>(MapViewOfFile(g_mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
    if (!g_shared) {
        CloseHandle(g_mapping);
        g_mapping = nullptr;
        return false;
    }
#else
    g_shared = &g_local;
#endif
    return true;
}

int64_t cas(volatile int64_t* p, int64_t to, int64_t from) {
#ifdef _WIN32
    return InterlockedCompareExchange64(p, to, from);
#else
    return __sync_val_compare_and_swap(p, from, to);
#endif
}
void bump(volatile int64_t* p) {
#ifdef _WIN32
    InterlockedIncrement64(p);
#else
    __sync_fetch_and_add(p, 1);
#endif
}

bool claim(int64_t from) {
    if (cas(&g_shared->owner, g_self, from) != from) return false;
    bump(&g_shared->beat);
    bump(&g_shared->claims);
    const size_t n = std::min(g_selfPath.size(), size_t(MAX_PATH - 1));
    std::copy(g_selfPath.begin(), g_selfPath.begin() + n, g_shared->ownerPath);
    g_shared->ownerPath[n] = 0;
    g_owner = true;
    return true;
}

#ifdef _WIN32
struct Seen { uint64_t base; std::wstring path; };  // a module ViceHook may unload, and another may load at its base
std::vector<Seen> g_seen;
bool g_warnedHooks = false;

std::wstring folderOf(const std::wstring& p) {
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"" : p.substr(0, s + 1);
}
#endif

// On the owner (see heartbeat for when): plugins in the mods folder not looked at yet.
void scan() {
#ifdef _WIN32
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE) return;
    const std::wstring mods = util::moduleDir();
    std::vector<std::string> hooks;
    std::vector<uint64_t> present;  // every module loaded now, to tell which addons are gone
    MODULEENTRY32W me;
    me.dwSize = sizeof(me);
    for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me)) {
        const uint64_t base = reinterpret_cast<uint64_t>(me.modBaseAddr);
        HMODULE m = me.hModule;
        present.push_back(base);
        if (GetProcAddress(m, "scriptRegister") && GetProcAddress(m, "getHookVersion")) hooks.push_back(util::toUtf8(modulePath(m)));
        if (int64_t(base) == g_self) continue;
        const std::wstring path = modulePath(m);
        bool known = false;
        for (const Seen& s : g_seen) known = known || (s.base == base && s.path == path);
        if (known) continue;
        g_seen.push_back({base, path});
        // Plugins only: modules ViceHook loaded from the mods folder (its copies report that folder too).
        const bool inMods = !mods.empty() && folderOf(path).size() == mods.size() && _wcsnicmp(folderOf(path).c_str(), mods.c_str(), mods.size()) == 0;
        if (inMods) addons::found(m, path);
    }
    CloseHandle(snap);
    addons::reap(present);
    if (hooks.size() > 1 && !g_warnedHooks) {
        g_warnedHooks = true;
        std::string all;
        for (const std::string& h : hooks) all += (all.empty() ? "" : ", ") + h;
        util::log("instance: ViceHook is loaded %zu times (%s): every plugin may run twice. Keep one ViceHook.dll.", hooks.size(), all.c_str());
        util::notify("ViceHook is loaded %zu times: plugins can run twice. Keep one ViceHook.dll (ViceHook.log has the paths).", hooks.size());
    }
#endif
}
double g_nextScan = 0, g_scanStart = 0;
double g_nextConflictCheck = 0;
bool g_conflict = false;

bool otherMenuLoaded() {
#ifdef _WIN32
    for (auto name : {L"Kerosene.asi", L"Kerosene.dll"}) {
        const HMODULE module = GetModuleHandleW(name);
        if (module && module != g_module) return true;
    }
    // A renamed plugin can still advertise an owner for this process. Never
    // create its mapping, write to it, or keep it alive across polls.
    wchar_t name[64];
    swprintf(name, 64, L"Local\\Kerosene.Instance.%lu", GetCurrentProcessId());
    HANDLE mapping = OpenFileMappingW(FILE_MAP_READ, FALSE, name);
    if (!mapping) return false;
    const auto* owner = static_cast<const int64_t*>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, sizeof(int64_t)));
    const int64_t active = owner ? *owner : 0;
    if (owner) UnmapViewOfFile(owner);
    CloseHandle(mapping);
    return active && active != int64_t(reinterpret_cast<uintptr_t>(g_module));
#else
    return false;
#endif
}
}  // namespace

void checkMenuConflict() {
    const bool active = otherMenuLoaded();
    if (active == g_conflict) return;
    g_conflict = active;
    util::log("%s", active ? "Kerosene detected alongside Mango Menu. Controls may conflict. Disable one menu and restart."
                           : "Kerosene no longer detected.");
}

bool menuConflict() { return g_conflict; }

bool waitForTurn() {
    g_self = int64_t(reinterpret_cast<uintptr_t>(g_module ? g_module : reinterpret_cast<HMODULE>(&g_shared)));
    g_selfPath = modulePath(g_module);
    if (!attach()) {
#ifdef _WIN32
        util::log("instance: no shared memory (Windows error %lu): running without the one-copy check", (unsigned long)GetLastError());
#endif
        return true;
    }
    bool told = false;
    for (;;) {
        const int64_t cur = g_shared->owner;
        if (cur == g_self || (cur == 0 && claim(0))) break;
        if (cur != 0) {
            const int64_t beat = g_shared->beat;
            if (beat != g_lastBeat) { g_lastBeat = beat; g_still = 0; }
            else if (++g_still >= kOwnerLostFrames && claim(cur)) {
                util::log("instance: the previous Mango Menu stopped; this copy (%s) takes over", fileName(g_selfPath).c_str());
                break;
            }
            if (!told) {
                told = true;
                util::log("instance: another Mango Menu (%s) already runs this game; this copy (%s) waits and does nothing",
                          fileName(g_shared->ownerPath).c_str(), fileName(g_selfPath).c_str());
            }
        }
        WAIT(0);
    }
    g_owner = true;
    g_nextScan = g_nextConflictCheck = 0;
    return true;
}

bool heartbeat(double now) {
    if (now >= g_nextConflictCheck) {
        g_nextConflictCheck = now + 5.0;
        checkMenuConflict();
    }
    if (!g_shared) return true;
    if (g_shared->owner != g_self) {  // taken over (this copy's fibers stalled): stop acting at once
        if (g_owner) util::log("instance: another copy took over this game; this copy (%s) stops", fileName(g_selfPath).c_str());
        g_owner = false;
        return false;
    }
    bump(&g_shared->beat);
    // Plugins load when ViceHook starts (and on a hot reload, which restarts this copy too): look at once, again
    // after 5 s and 30 s for a late loader, then rarely. A module snapshot costs about a millisecond.
    if (now >= g_nextScan) {
        if (g_scanStart == 0) g_scanStart = now;
        const double age = now - g_scanStart;
        g_nextScan = now + (age < 5.0 ? 5.0 : age < 30.0 ? 25.0 : 120.0);
        scan();
    }
    return true;
}

bool owner() { return !g_shared || g_owner; }

// Any thread (pads.cpp's reader): the shared block's owner is another copy (after a hot reload, the new one).
bool otherCopyOwns() {
    if (!g_shared || !g_self) return false;
    const int64_t o = g_shared->owner;
    return o != 0 && o != g_self;
}

void rescan() {
    if (owner()) scan();
}

void release() {
    if (!g_shared) return;
    if (g_owner) cas(&g_shared->owner, 0, g_self);
    g_owner = false;
#ifdef _WIN32
    UnmapViewOfFile(g_shared);
    if (g_mapping) CloseHandle(g_mapping);
    g_mapping = nullptr;
#endif
    g_shared = nullptr;
}

std::string status() {
    if (!g_shared) return i18n::tr("no check");
    return util::fmt("%s (game changed hands %lld time%s)", i18n::tr(g_owner ? "this copy runs the game" : "waiting").c_str(),
                     (long long)g_shared->claims, i18n::plural(g_shared->claims));
}

}  // namespace instance
