// Kerosene - Criminal Profile (0.10.1): Jason's and Lucia's criminal profile, from Professional to Irredeemable, with a lock.
//
// GTA VI rates how each character commits crimes (the pause menu and the check-in screen show it). Internally it's the
// "temperament": a score per character, keyed by joaat("jason") / joaat("lucia"), from -100 to +10, whose band gives the
// profile, and a separate condition. Two pull requests found it, and this page is both:
//   lixiangwuxian, #35 (research/temperament): the score and its bands, read and set through the game's own natives, at
//     once (the pause menu followed immediately):
//       0xDBC5FD94E329B1B7 (character) -> float score       0x4FA3A918D3A62600 (character, float score)
//       0x6FD083FFCF8D1155 (character) -> profile: 7 Professional (score > -11), 5 Hardened (> -41), 4 Violent (> -71),
//                                         2 Psycho (the rest)
//   Gamen0ut, #55 (research/criminal): Irredeemable is the condition, not a score: 0x8E7E5529D775CC9F (character) reads it,
//     0xB99BA0E3611EFFBB (character, condition) sets it; 3 is Irredeemable, shown over the profile, and 0 takes it away
//     (checked in game: the check-in icon followed both ways, and a save / reload kept it). Lock, checked in game too:
//     during a rampage the game moved a locked Professional, and it was put back.
// #55 moved the profile a step at a time through the game's crime-event native; the score setter (#35) does it at once,
// so that's what's used. The scores picked for each profile are oakboat/gta6master's (MIT): 0, -26, -56, -85.
// UI fiber (criminal::tick from the main loop, menu callbacks).
#include "kerosene.h"

#include <cmath>

namespace criminal {
namespace {
constexpr uint64_t kGetScore = 0xDBC5FD94E329B1B7ull;
constexpr uint64_t kSetScore = 0x4FA3A918D3A62600ull;
constexpr uint64_t kGetProfile = 0x6FD083FFCF8D1155ull;
constexpr uint64_t kGetCondition = 0x8E7E5529D775CC9Full;
constexpr uint64_t kSetCondition = 0xB99BA0E3611EFFBBull;

constexpr uint32_t kKey[2] = {0x257E5BACu, 0x2FE5AF54u};  // joaat("jason"), joaat("lucia")
const char* const kWho[2] = {"Jason", "Lucia"};
// The menu's order, best first; Irredeemable (last) is the condition, not a score.
const char* const kNames[5] = {"Professional", "Hardened", "Violent", "Psycho", "Irredeemable"};
constexpr float kScoreOf[4] = {0.f, -26.f, -56.f, -85.f};
constexpr int kProfileValue[4] = {7, 5, 4, 2};
constexpr int kIrredeemable = 4;          // its place in kNames
constexpr int kIrredeemableCondition = 3;
constexpr float kMinScore = -100.f, kMaxScore = 10.f;
constexpr double kLockEvery = 1.0;

struct Profile {
    float score = 0;
    int condition = 0;
};
struct Character {
    int pick = 0;
    float score = 0;
    bool lock = false;
    Profile target;  // last edit, or the game's value when Lock was enabled
    bool pending = false;
    bool retried = false;
    double checkAt = 0;
};
Character g[2];
double g_nextLock = 0;

float clampScore(float v) { return v < kMinScore ? kMinScore : v > kMaxScore ? kMaxScore : v; }
Profile readProfile(int who) {
    return {vh::invoke<float>(kGetScore, kKey[who]), vh::invoke<int>(kGetCondition, kKey[who])};
}
std::string nameOf(int index) { return i18n::tr(kNames[index]); }
std::string whoName(int who) { return i18n::tr(kWho[who]); }

int band(float s) { return s > -11.f ? 0 : s > -41.f ? 1 : s > -71.f ? 2 : 3; }
int pickOf(int who, Profile p) {
    if (p.condition == kIrredeemableCondition) return kIrredeemable;
    const int v = vh::invoke<int>(kGetProfile, kKey[who]);
    for (int i = 0; i < 4; ++i)
        if (kProfileValue[i] == v) return i;
    return band(p.score);
}

bool matches(Profile actual, Profile target) {
    return actual.condition == target.condition && std::fabs(actual.score - target.score) < 0.01f;
}

// All three rows must reflect the same read. A rebuild during a delayed write mustn't lose the user's choice.
void syncRows(int who, Profile p, int pick) {
    auto& ch = g[who];
    if (ch.pending || !std::isfinite(p.score)) return;
    ch.pick = pick;
    ch.score = clampScore(std::round(p.score));
}

void writeProfile(int who, Profile actual, Profile target) {
    if (!std::isfinite(actual.score) || !std::isfinite(target.score)) return;
    if (actual.condition != target.condition)
        vh::invoke<void>(kSetCondition, kKey[who], target.condition);
    if (std::fabs(actual.score - target.score) >= 0.01f)
        vh::invoke<void>(kSetScore, kKey[who], clampScore(target.score));
}

void edit(int who, bool byProfile) {
    if (!supported()) return util::notify("Criminal Profile needs natives this game build doesn't have");
    auto& ch = g[who];
    const Profile actual = readProfile(who);
    if (!std::isfinite(actual.score)) {
        util::notify("%s's profile didn't change (the game reports %s)", whoName(who).c_str(), "?");
        return;
    }
    Profile target = ch.pending ? ch.target : actual;
    if (byProfile) {
        if (ch.pick == kIrredeemable) target.condition = kIrredeemableCondition;
        else target = {kScoreOf[ch.pick], 0};
    } else {
        target.score = clampScore(ch.score);
        if (target.condition == kIrredeemableCondition) target.condition = 0;
        ch.pick = band(target.score);
    }
    // Set the lock target BEFORE writing. A late readback must never restore the previous lock.
    ch.target = target;
    ch.score = clampScore(std::round(target.score));
    writeProfile(who, actual, target);
    const Profile read = readProfile(who);
    ch.pending = !matches(read, target);
    ch.retried = false;
    ch.checkAt = util::now() + 0.15;
    if (!ch.pending) syncRows(who, read, pickOf(who, read));
    if (byProfile)
        util::log("criminal: %s -> %s, score %.1f, condition %d%s", kWho[who], kNames[ch.pick],
                  target.score, target.condition, ch.pending ? " (pending)" : "");
}

// Give a port with deferred writes one retry. A failed edit mustn't turn into an endless lock retry.
void checkEdit(int who, double now) {
    auto& ch = g[who];
    Profile actual = readProfile(who);
    if (!matches(actual, ch.target) && !ch.retried) {
        writeProfile(who, actual, ch.target);
        ch.retried = true;
        ch.checkAt = now + 0.4;
        return;
    }
    ch.pending = false;
    const int pick = pickOf(who, actual);
    if (!matches(actual, ch.target)) {
        util::log("criminal: %s edit not confirmed, score %.1f, condition %d", kWho[who], actual.score, actual.condition);
        if (std::isfinite(actual.score)) ch.target = actual;
        else ch.lock = false;
        util::notify("%s's profile didn't change (the game reports %s)", whoName(who).c_str(),
                     std::isfinite(actual.score) ? nameOf(pick).c_str() : "?");
    }
    syncRows(who, actual, pick);
}

std::string nowText(int who) {
    if (!supported()) return "";
    const Profile actual = readProfile(who);
    if (!std::isfinite(actual.score)) return "?";
    const int pick = pickOf(who, actual);
    syncRows(who, actual, pick);
    return util::fmt("%s (%.0f)", nameOf(pick).c_str(), actual.score);
}
}  // namespace

bool supported() {
    static const bool ok = game::nativeOk(kGetScore) && game::nativeOk(kSetScore) && game::nativeOk(kGetProfile) &&
                           game::nativeOk(kGetCondition) && game::nativeOk(kSetCondition);
    return ok;
}

std::string current(int who) { return who == 0 || who == 1 ? nowText(who) : std::string(); }

void reset() {
    for (auto& ch : g) ch = {};
    g_nextLock = 0;
}

void tick(double now) {
    const bool checkLocks = now >= g_nextLock && (g[0].lock || g[1].lock);
    if (!checkLocks && !g[0].pending && !g[1].pending) return;
    if (!supported()) return;
    if (checkLocks) g_nextLock = now + kLockEvery;
    for (int who = 0; who < 2; ++who) {
        auto& ch = g[who];
        if (ch.pending) {
            if (now >= ch.checkAt) checkEdit(who, now);
            continue;
        }
        if (!checkLocks || !ch.lock) continue;
        const Profile actual = readProfile(who);
        if (actual.condition != ch.target.condition || std::fabs(actual.score - ch.target.score) >= 0.5f)
            writeProfile(who, actual, ch.target);
    }
}

int buildMenu() {
    const int id = ui::create("Criminal Profile", "criminal_profile");
    ui::get(id).rebuild = [](ui::Menu& m) {
        const bool ok = supported();
        const std::vector<std::string> names(std::begin(kNames), std::end(kNames));
        for (int who = 0; who < 2; ++who) {
            if (ok && !g[who].pending) {
                const Profile p = readProfile(who);
                syncRows(who, p, pickOf(who, p));
            }
            const std::string wn = whoName(who);
            const char* w = wn.c_str();
            m.info(util::fmt(i18n::tr("%s Now").c_str(), w), i18n::tr("The profile the game has for this character right now, and its "
                   "score (from -100, Psycho, to +10, Professional)."), [who] { return nowText(who); });
            if (!ok) m.na();
            m.list(util::fmt(i18n::tr("%s's Profile").c_str(), w), &g[who].pick, names,
                   util::fmt(i18n::tr("Use Left or Right to change %s's profile immediately. If locked, the new profile stays locked. Choose another profile to clear Irredeemable.").c_str(), w),
                   [who] { edit(who, true); })
                .noWrap()
                .noSave();  // the game's own progress: never set back at a start (Remember Options)
            if (!ok) m.na();
            m.real(util::fmt(i18n::tr("%s's Score").c_str(), w), &g[who].score, kMinScore, kMaxScore, 1.f, "%.0f",
                   i18n::tr("Changing the score also changes the profile. Professional: -10 to +10. Hardened: -40 to -11. Violent: -70 to -41. Psycho: -100 to -71."),
                   [who] { edit(who, false); })
                .noSave();
            if (!ok) m.na();
            m.toggle(util::fmt(i18n::tr("Lock %s's Profile").c_str(), w), &g[who].lock,
                     util::fmt(i18n::tr("Keeps %s's profile and score where they are now (or where you set them here) whatever you "
                               "do in game: the game's changes are undone within a second. Off: the game moves it again as you play.").c_str(), w),
                     [who] {
                         if (!g[who].lock) return;
                         if (!supported()) { g[who].lock = false; return; }
                         auto& ch = g[who];
                         if (!ch.pending) {
                             const Profile p = readProfile(who);
                             if (!std::isfinite(p.score)) { ch.lock = false; return; }
                             ch.target = p;
                             syncRows(who, p, pickOf(who, p));
                         }
                         util::notify("%s's profile locked on %s", whoName(who).c_str(), nameOf(ch.pick).c_str());
                     })
                .saveAs(std::string("Lock ") + kWho[who] + "'s Profile");  // English, whatever the menu's language
            if (!ok) m.na();
        }
    };
    return id;
}

}  // namespace criminal
