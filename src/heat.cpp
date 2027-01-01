// Kerosene - Heat (Player > Wanted Level > Heat): Clear Heat, Clear Identification, and the icon switches.
//
// 0.11.0, from Gamen0ut's pull request #62 (the research and the record layout are his: research/heat/NOTES.md).
//
// After the stars are gone, GTA VI's police keep searching where the crime happened: the red "heat" stars under the
// minimap, which step down (3, 2, 1) until the game says "Heat cleared", and the profiling icons under them: what the
// police know about you (clothing, appearance, vehicle, weapon). No native ends it: the natives the scripts use for
// crimes and incidents didn't touch it, and none of them is called when the game clears it (traced in game). The heat
// lives in police records in the game's memory (16-byte aligned):
//
//   record +0x00   1, then a small count (1 / 1 in most heats, 2 / 1 in a heat set from 6 stars)
//   record +0x10   appearance: hair, face, hat, glasses (item hashes, to +0x2F)
//   record +0x30   clothing: shirt, trousers (to +0x3B); +0x3C the weapon group: erasing it didn't take the weapon icon
//                  away (a live check: a weapon in your hands in the area)
//   record +0x70   the vehicle model the police saw, and a hash after it (empty on foot)
//   record +0xC0   a count, then a second one up to it: 6 / 1 and 6 / 5 while the stars are still on, 6 / 6,
//                  7 / 7, 9 / 9 once only the heat is left (#113)
//   record +0xD0   the heat tier, one of six hashes (1 DCE6E966 ... 6 9326A70C, the criminal-status tiers worldsmith by
//                  worldsmithh lists), and 0x6B1418B5 after it
//
// Checked in game on 1.0.2.1 (larp, 2026-12-10, #62): the tier set to 0 in every record -> "Heat cleared" at once; each
// part of the description set to 0 -> its icon goes while the heat goes on, and comes back when the values are written
// back (clothing, appearance, vehicle). Setting the tier one up or down didn't move the red stars on the HUD (left out).
//
// The records have no fixed address. Search the title heap on VODKA or the original low range on older hosts.
// This runs on the worker fiber, about 4 ms of each frame. The records found are
// kept while they still hold a heat tier, so the switches after the first one act at once, with no search. A record is
// only taken when the head, the count, the tier and its tag match; it is checked again before every write, and each
// write is a compare-and-swap of the value read (under SEH), so memory the game has since reused is never written.
// Game build 1.0.2.1 only.
//
// Changes from #62: the search runs in place with an 8-byte stride and a time budget (it copied 32 MB a frame and
// checked every 4 bytes); a known record is checked again before each write (a heat that ended could leave a stale
// record whose memory the game reuses, and switching an icon back on wrote into it); a switch flipped during a search
// is applied when it ends (it was dropped with "already looking"); the switches act at once on known records (each one
// started a job); Clear Heat clears the known records at once, then searches for more; the page isn't remembered by
// Remember Options (a heat doesn't outlive the session); it builds in the simulator, which tests it.
#include "kerosene.h"
#if defined(_WIN32) && defined(_MSC_VER)
#include "mango_ports.h"
#include <emmintrin.h>
#endif

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace heat {
namespace {
constexpr uint32_t kTiers[6] = {0xDCE6E966u, 0xB846A9F9u, 0x79899614u, 0x622EEB4Eu, 0x5D81EFFBu, 0x9326A70Cu};
constexpr uint32_t kTierTag = 0x6B1418B5u;              // the dword after the tier
constexpr size_t kPairOff = 0xC0, kTierOff = 0xD0, kRecordSize = 0xD8;
constexpr size_t kFaceFrom = 0x10, kFaceTo = 0x30;      // hair, face, hat, glasses: the appearance icon
constexpr size_t kOutfitFrom = 0x30, kOutfitTo = 0x3C;  // shirt, trousers: the clothing icon
constexpr size_t kCarFrom = 0x70, kCarTo = 0x78;        // the vehicle model the police saw, and a hash after it
#if defined(_WIN32) && defined(_MSC_VER)
constexpr uintptr_t kScanFrom = 0x10000, kScanTo = 0x200000000ull;  // legacy host
// VODKA 0.9.2 places the primary 1.0.2.1 title pool at 36 GiB. Never
// search arbitrary high process memory, mapped textures or thread stacks.
constexpr uintptr_t kPool=0x900000000ull, kPoolLimit=kPool+0x50000000;
bool vodkaPool(){
    if(mango_ports::current().family!=mango_ports::Family::Vodka)return false;
    MEMORY_BASIC_INFORMATION mi{};
    return VirtualQuery(reinterpret_cast<const void*>(kPool),&mi,sizeof mi) &&
        reinterpret_cast<uintptr_t>(mi.AllocationBase)==kPool && mi.Type==MEM_PRIVATE &&
        mi.State==MEM_COMMIT && mi.Protect==PAGE_READWRITE && mi.RegionSize>=0x40000000;
}
#else
constexpr uintptr_t kScanFrom = 0x10000, kScanTo = ~uintptr_t(0);    // simulator: its test memory, wherever it is
#endif
constexpr size_t kChunk = 0x10000;                      // searched in one guarded call
constexpr double kBudget = 0.004;                       // seconds of each frame the search may use
constexpr int kMaxRecords = 32, kMaxHits = 64;

bool isTier(uint32_t v) {
    for (uint32_t t : kTiers) if (t == v) return true;
    return false;
}
int tierOf(uint32_t v) {
    for (int i = 0; i < 6; ++i) if (kTiers[i] == v) return i + 1;
    return 0;
}

// ---- memory access: guarded in the game (no C++ objects in these functions: SEH rules), plain in the simulator ------
#if defined(_WIN32) && defined(_MSC_VER)
bool peek(uintptr_t src, void* dst, size_t n) {
    __try {
        memcpy(dst, reinterpret_cast<const void*>(src), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool swap32(uintptr_t at, uint32_t want, uint32_t put) {  // writes put only if at still holds want (atomic)
    __try {
        return uint32_t(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(at), LONG(put), LONG(want))) == want;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Offsets (8-byte steps) in [p, p + len) where a heat tier is followed by its tag; -1 if the memory faulted.
int scanChunk(uintptr_t p, size_t len, uint32_t* hits, int maxHits) {
    int n = 0;
    __try {
        const uint32_t* d = reinterpret_cast<const uint32_t*>(p);
        // Filter by the tag before checking any tier. Both pairs in each
        // vector are aligned on the same 8-byte stride as the scalar loop.
        const auto tags=_mm_set1_epi32(int(kTierTag));
        size_t i=0;
        for (; i+3<len/4 && n<maxHits; i+=4) {
            const auto v=_mm_loadu_si128(reinterpret_cast<const __m128i*>(d+i));
            const auto mask=_mm_movemask_epi8(_mm_cmpeq_epi32(v,tags));
            if ((mask&0x00F0) && isTier(d[i])) hits[n++]=uint32_t(i*4);
            if ((mask&0xF000) && n<maxHits && isTier(d[i+2])) hits[n++]=uint32_t((i+2)*4);
        }
        if(i+1<len/4 && n<maxHits && d[i+1]==kTierTag && isTier(d[i])) hits[n++]=uint32_t(i*4);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    return n;
}
// The region holding at: its end, and whether it's writable private memory to search.
bool region(uintptr_t at, uintptr_t* end, bool* search) {
    MEMORY_BASIC_INFORMATION mi{};
    if (!VirtualQuery(reinterpret_cast<const void*>(at), &mi, sizeof mi)) return false;
    *end = reinterpret_cast<uintptr_t>(mi.BaseAddress) + mi.RegionSize;
    *search = mi.State == MEM_COMMIT && mi.Type == MEM_PRIVATE && (mi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) &&
              !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS));
    if(at>=kPool) *search=*search && mi.Protect==PAGE_READWRITE &&
        reinterpret_cast<uintptr_t>(mi.AllocationBase)==kPool && at<kPoolLimit;
    return *end > at;
}
#else
// Simulator: plain access, and only the memory a test hands in (setTestMemory) is searched.
std::vector<std::pair<uintptr_t, uintptr_t>> g_testMemory;
bool peek(uintptr_t src, void* dst, size_t n) { memcpy(dst, reinterpret_cast<const void*>(src), n); return true; }
bool swap32(uintptr_t at, uint32_t want, uint32_t put) {
    return __sync_bool_compare_and_swap(reinterpret_cast<volatile uint32_t*>(at), want, put);
}
int scanChunk(uintptr_t p, size_t len, uint32_t* hits, int maxHits) {
    int n = 0;
    const uint32_t* d = reinterpret_cast<const uint32_t*>(p);
    for (size_t i = 0; i + 1 < len / 4 && n < maxHits; i += 2)
        if (d[i + 1] == kTierTag && isTier(d[i])) hits[n++] = uint32_t(i * 4);
    return n;
}
bool region(uintptr_t at, uintptr_t* end, bool* search) {
    uintptr_t next = 0;
    for (auto& r : g_testMemory) {
        if (at >= r.first && at < r.second) { *end = r.second; *search = true; return true; }
        if (r.first > at && (!next || r.first < next)) next = r.first;
    }
    if (!next) return false;
    *end = next;
    *search = false;
    return true;
}
#endif

bool isRecord(uintptr_t r, uint32_t* tier = nullptr) {
    uint8_t b[kRecordSize];
#if defined(_WIN32) && defined(_MSC_VER)
    if(r>=kScanTo){
        uintptr_t end=0;
        bool writable=false;
        if(r<kPool || r>kPoolLimit-kRecordSize || !region(r,&end,&writable) || !writable || end-r<kRecordSize)return false;
    }
#endif
    if (r < kScanFrom || !peek(r, b, sizeof b)) return false;
    uint32_t head[2], pair[2], t = 0, tag = 0;
    memcpy(head, b, 8);
    memcpy(pair, b + kPairOff, 8);
    memcpy(&t, b + kTierOff, 4);
    memcpy(&tag, b + kTierOff + 4, 4);
    if (head[1] != 1 || head[0] == 0 || head[0] > 255 || pair[1] == 0 || pair[1] > pair[0] || pair[0] > 255 ||
        tag != kTierTag || !isTier(t))
        return false;
    if (tier) *tier = t;
    return true;
}
int level(uintptr_t r) {
    uint32_t t = 0;
    return isRecord(r, &t) ? tierOf(t) : 0;
}

// The police records with a heat tier now, not in skip. Worker fiber: about kBudget of each frame.
int find(uintptr_t* out, int max) {
    const double t0 = util::now();
    double slice = t0;
    size_t searched = 0;
    int candidates = 0, n = 0;
    uint32_t hits[kMaxHits];
    auto scan=[&](uintptr_t at,uintptr_t stop){
        uintptr_t end=0;
        bool search = false;
        while (at < stop && n < max && region(at, &end, &search)) {
            end=std::min(end,stop);
            for (uintptr_t p = search ? at : end; p < end && n < max; p += kChunk) {
                const size_t len = size_t(std::min<uintptr_t>(kChunk, end - p));
                const int h = scanChunk(p, len, hits, kMaxHits);
                searched += len;
                for (int k = 0; k < h && n < max; ++k) {
                    ++candidates;
                    if (p + hits[k] < kTierOff) continue;
                    const uintptr_t r = p + hits[k] - kTierOff;
                    if (isRecord(r) && std::find(out, out + n, r) == out + n) out[n++] = r;
                }
                if (util::now() - slice >= kBudget) {
                    WAIT(0);
                    slice = util::now();
                }
            }
            at = end;
        }
    };
#if defined(_WIN32) && defined(_MSC_VER)
    if(vodkaPool()){
        // Both police records were observed in the upper quarter of the
        // first GiB. If the allocator moved them, check the rest of that
        // same allocation. Do not rely on any individual record address.
        scan(kPool+0x30000000,kPool+0x40000000);
        if(!n){
            scan(kPool,kPool+0x30000000);
            scan(kPool+0x40000000,kPoolLimit);
        }
    } else
#endif
    scan(kScanFrom,kScanTo);
    util::log("heat: searched %zu MB in %.1f s: %d candidate(s), %d police record(s)", searched >> 20, util::now() - t0,
              candidates, n);
    return n;
}

// ---- the records found last, kept while they're still records with a heat tier ------------------------------------
// A part of the description hidden (an icon switched off) is saved per record, and written back when it's switched on.
struct Part {
    size_t from, to;
    uint32_t saved[8];
    bool hidden;
};
struct Rec {
    uintptr_t at;
    Part face{kFaceFrom, kFaceTo, {}, false}, outfit{kOutfitFrom, kOutfitTo, {}, false}, car{kCarFrom, kCarTo, {}, false};
};
std::vector<Rec> g_recs;
bool g_outfitIcon = true, g_faceIcon = true, g_carIcon = true;
bool g_busy = false, g_iconsPending = false;
double g_nextCheck = 0;

// Drops the records that are gone or cleared. When the heat has ended (records known, none left) and it isn't the
// player's own switch being applied, the icons are the game's again: every switch back on, for the next heat.
void forgetGone(bool heatEnded = true) {
    if (g_recs.empty()) return;
    g_recs.erase(std::remove_if(g_recs.begin(), g_recs.end(), [](const Rec& r) { return level(r.at) == 0; }), g_recs.end());
    if (g_recs.empty() && heatEnded) g_outfitIcon = g_faceIcon = g_carIcon = true;
}

void hide(uintptr_t r, Part& p) {
    if (p.hidden) return;
    uint32_t cur[8] = {};
    const size_t n = (p.to - p.from) / 4;
    if (!peek(r + p.from, cur, n * 4)) return;
    for (size_t k = 0; k < n; ++k) p.saved[k] = cur[k] && swap32(r + p.from + 4 * k, cur[k], 0) ? cur[k] : 0;
    p.hidden = true;
}

void show(uintptr_t r, Part& p) {
    if (!p.hidden) return;
    for (size_t k = 0; k < (p.to - p.from) / 4; ++k)
        if (p.saved[k]) swap32(r + p.from + 4 * k, 0, p.saved[k]);  // only where it's still erased
    p.hidden = false;
}

// Makes every known record match the switches. Each record is checked again first: one whose heat ended is dropped,
// never written (the game may have reused its memory).
void applyIcons() {
    forgetGone(false);
    for (Rec& r : g_recs) {
        if (!isRecord(r.at)) continue;
        if (g_faceIcon) show(r.at, r.face); else hide(r.at, r.face);
        if (g_outfitIcon) show(r.at, r.outfit); else hide(r.at, r.outfit);
        if (g_carIcon) show(r.at, r.car); else hide(r.at, r.car);
    }
}

const char* onOff(bool on) { return on ? "on" : "off"; }
void notifyIcons() {
    const int n = int(g_recs.size());
    util::notify(n == 1 ? "Clothing icon %s, appearance icon %s, vehicle icon %s (%d police record)"
                        : "Clothing icon %s, appearance icon %s, vehicle icon %s (%d police records)",
                 i18n::tr(onOff(g_outfitIcon)).c_str(), i18n::tr(onOff(g_faceIcon)).c_str(), i18n::tr(onOff(g_carIcon)).c_str(), n);
}

bool supported() {
    if (getGameVersion() == KEROSENE_GAME_BUILD) return true;
    util::notify("Heat: needs game build 1.0.2.1");
    return false;
}

bool start(const char* label, std::function<void()> fn) {
    if (g_busy) { util::notify("Heat: still looking for the police records, a moment"); return false; }
    g_busy = true;
    if (!jobs::post(label, [fn] {
            fn();
            g_busy = false;
            if (g_iconsPending) {  // a switch flipped during the search: applied now, to the records found
                g_iconsPending = false;
                applyIcons();
                if (!g_recs.empty()) notifyIcons();
            }
        })) {
        g_busy = false;
        return false;
    }
    return true;
}

// The switches to the records: at once when they're known, otherwise after a search.
void icons(const char* label) {
    if (!supported()) { g_outfitIcon = g_faceIcon = g_carIcon = true; return; }
    if (g_busy) { g_iconsPending = true; return; }  // applied when the search ends
    forgetGone(false);
    if (!g_recs.empty()) {
        applyIcons();
        notifyIcons();
        return;
    }
    start(label, [] {
        uintptr_t found[kMaxRecords];
        const int n = find(found, kMaxRecords);
        for (int i = 0; i < n; ++i) g_recs.push_back(Rec{found[i]});
        if (g_recs.empty()) {
            g_outfitIcon = g_faceIcon = g_carIcon = true;
            g_iconsPending = false;
            util::notify("No heat: the icons only show while the police are searching");
            return;
        }
        g_iconsPending = false;  // the switches as they are now, including any flipped during the search
        applyIcons();
        notifyIcons();
    });
}
// Lose Cops is a one-shot action. Searches can appear a few frames after the
// wanted level drops. Keep a single bounded request, separate from Never Wanted.
struct Pursuit {
    Ped owner{};
    double started=0, check=0, scanAfter=0;
    unsigned serial=0;
    int attempts=0;
    bool hadStars=false;
};
Pursuit pursuit;
unsigned sequence=0;
constexpr double grace=1.8, expiry=12.0;
bool currentPursuit(unsigned serial) {
    return serial && pursuit.serial==serial && util::now()-pursuit.started<expiry &&
           game::me()==pursuit.owner && PLAYER::GET_PLAYER_WANTED_LEVEL(pursuit.owner)==0;
}

int clearRecords(int& top, unsigned serial=0) {
    int cleared = 0;
    auto clear = [&](uintptr_t r) {
        uint32_t tier = 0;
        if (isRecord(r, &tier) && swap32(r + kTierOff, tier, 0)) { ++cleared; top = std::max(top, tierOf(tier)); }
    };
    for (const Rec& r : g_recs) clear(r.at);  // the known ones at once: the game ends the heat as soon as they're 0
    uintptr_t found[kMaxRecords];
    const int n = find(found, kMaxRecords);   // and any others
    // find() yields. A new pursuit or a character switch invalidates this request.
    if (serial && !currentPursuit(serial)) return 0;
    for (int i = 0; i < n; ++i) clear(found[i]);
    forgetGone();
    util::log("heat: %d record(s) cleared (highest heat level %d)", cleared, top);
    return cleared;
}

void pursuitTick(double now) {
    if (!pursuit.serial || now<pursuit.check) return;
    if (pursuit.owner!=game::me()) { pursuit={}; return; }
    const auto age=now-pursuit.started;
    const auto p=pursuit.owner;
    pursuit.check=now+.16;
    if (age>=expiry || PLAYER::GET_PLAYER_WANTED_LEVEL(p)>0) {
        if (age>=grace) {
            pursuit={};
            util::notify("Police search not confirmed. Try again.");
            return;
        }
        // The game can reissue stars from the same incident just after a clear.
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
        pursuit.hadStars=true;
        pursuit.scanAfter=now+.45;
        return;
    }
    if (g_busy || now<pursuit.scanAfter || jobs::queued()>=32) return;
    const unsigned serial=pursuit.serial;
    start("Clearing the heat", [serial] {
        if (!currentPursuit(serial)) return;
        int top=0;
        const int cleared=clearRecords(top,serial);
        if (!currentPursuit(serial)) return;
        // A second pass only for an active chase with no record on the first
        // pass. An ordinary heat-only clear never starts a polling loop.
        if (!cleared && pursuit.hadStars && ++pursuit.attempts<2) {
            pursuit.scanAfter=std::max(util::now()+.45,pursuit.started+grace);
            return;
        }
        pursuit={};
        if (cleared) util::notify("Police search cleared.");
        else util::notify("No active stars. No search found.");
    });
}
}  // namespace

void cancelPursuit() { pursuit={}; }

void loseCops(Ped p) {
    if (!p.valid() || !supported()) return;
    const auto now=util::now();
    const bool active=PLAYER::GET_PLAYER_WANTED_LEVEL(p)>0;
    PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
    if (pursuit.serial && pursuit.owner==p && now-pursuit.started<grace) {
        pursuit.hadStars |= active;
        return;
    }
    if (!++sequence) ++sequence;
    pursuit={p,now,now+.15,now+(active?.5:.15),sequence,0,active};
    util::notify("Clearing the heat");
}

void clearHeat() {
    if (!supported()) return;
    start("Clearing the heat", [] {
        int top=0;
        const int cleared=clearRecords(top);
        if (cleared) util::notify(cleared == 1 ? "Heat cleared (%d police record, heat level %d)" : "Heat cleared (%d police records, heat level %d)", cleared, top);
        else util::notify("No heat to clear");
    });
}

void clearIdentification() {
    g_outfitIcon = g_faceIcon = g_carIcon = false;
    icons("Clearing your identification");
}

std::string levelText() {
    if (g_busy) return "...";
    int h = 0;
    for (const Rec& r : g_recs) h = std::max(h, level(r.at));
    return h ? util::fmt("%d", h) : std::string("-");
}

bool* outfitIcon() { return &g_outfitIcon; }
bool* faceIcon() { return &g_faceIcon; }
bool* carIcon() { return &g_carIcon; }
void iconsChanged() { icons("Looking for the police records"); }

void tick(double now) {  // UI fiber: once a second, drops the records the game has ended
    pursuitTick(now);
    if (now < g_nextCheck || g_busy || g_recs.empty()) return;
    g_nextCheck = now + 1.0;
    forgetGone();
}

#if !(defined(_WIN32) && defined(_MSC_VER))
void setTestMemory(const void* p, size_t n) {  // simulator only: the memory the search goes through
    g_testMemory.clear();
    if (p && n) g_testMemory.push_back({reinterpret_cast<uintptr_t>(p), reinterpret_cast<uintptr_t>(p) + n});
}
#endif

}  // namespace heat
