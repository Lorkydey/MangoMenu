// Notifications only. The browser opens on explicit selection of the home row.
#include "kerosene.h"
#include "release_feed.h"

namespace updates {
namespace {
State phase = State::Unknown;
bool startup = true, attempted = false, manual = false;
bool visible = false;
double nextRequest = 0;
std::string latest, notified;
HANDLE worker = nullptr;
releases::Result answer{releases::Status::Offline, {}};

DWORD WINAPI fetch(void* module) {
    // The game reads answer only after this thread has finished.
    answer = releases::check("v" MANGO_VERSION);
    FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
    return 0;
}

void start(bool byHand) {
    if (worker || util::now() < nextRequest) return;
    attempted = true;
    manual = byHand;
    nextRequest = util::now()+15;
    HMODULE self = nullptr;
    // Keep the module loaded for the duration of a request, including during plugin reloads.
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&fetch), &self)) {
        worker = CreateThread(nullptr, 0, fetch, self, 0, nullptr);
        if (!worker) FreeLibrary(self);
    }
    phase = worker ? State::Checking : State::Error;
}
} // namespace

bool& enabled() { return startup; }
State state() { return phase; }
std::string latestText() { return latest; }
void checkNow() { start(true); }

bool hasAlert() { return visible; }
void openRelease() {
    static double nextOpen = 0;
    const double now = util::now();
    if (!visible || phase != State::Outdated || now < nextOpen) return;
    nextOpen = now + 2;
    if (!releases::openPage(latest)) util::notify("Could not open GitHub. Check your default browser.");
}

void tick(double now) {
    static const double firstCheck = now + 5;
    if (!attempted && startup && now >= firstCheck) start(false);
    if (worker && WaitForSingleObject(worker, 0) == WAIT_OBJECT_0) {
        CloseHandle(worker);
        worker = nullptr;
        latest = answer.tag;
        switch (answer.status) {
        case releases::Status::Current: phase = State::UpToDate; break;
        case releases::Status::Newer:
            phase = State::Outdated;
            // Automatic checks use the home row. A manual check may also toast.
            if (manual && latest != notified) {
                notified = latest;
                util::notify("Mango %s available on GitHub", latest.c_str());
            }
            break;
        case releases::Status::RateLimited: phase = State::Limited; break;
        case releases::Status::NoRelease: phase = State::Empty; break;
        case releases::Status::Offline: phase = State::Offline; break;
        default: phase = State::Error; break;
        }
        if (latest.empty()) util::log("Mango release check: %s", status().c_str());
    }
    const bool show = phase == State::Outdated && (manual || startup);
    if (show != visible) {
        visible = show;
        ui::refreshHome();
    }
}

std::string status() {
    switch (phase) {
    case State::Checking: return "Checking...";
    case State::Outdated: return "Available";
    case State::UpToDate: return "Up to date";
    case State::Limited: return "GitHub limit";
    case State::Empty: return "No releases";
    case State::Offline: return "GitHub unavailable";
    case State::Error: return "Check failed";
    default: return "Not checked";
    }
}
} // namespace updates
