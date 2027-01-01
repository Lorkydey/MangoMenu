// Included by animations.cpp. Indices are also part of Manager's pack format.
namespace mango_actor {
namespace {
using namespace detail;
struct Settings {
    int idle = 0, mood = 0, seconds = 0;
    float left = 0;
    bool active() const { return idle || mood; }
};
Settings actors[2]; // game::lead() order: Lucia, Jason
int page = -1;
int editing = -1;
int owner = -1;
Ped idleOwner{};
uint32_t playing = 0;
double still = 0, idleTime = 0;
float expression = 0;
uint32_t lastMs = 0;
bool ticking = false;

bool canIdle() {
    // Both a task and an ownership test are required. If the port lacks
    // either, never fall back to cancelling arbitrary tasks.
    return game::nativeOk(0xEDD6EAB0ADB4ABC9ull) && game::nativeOk(0xA837DD93CB2953EEull) &&
           game::nativeOk(0x7F07AEBCA854B5CFull) && game::nativeOk(0xE9500D321E10C3EDull) &&
           game::nativeOk(0xACD84A9C13C36472ull) && game::nativeOk(0x6A8DA5B50C5DE432ull);
}
void stopIdle() {
    if (playing && game::exists(idleOwner) && PED::IS_PED_USING_SCENARIO_HASH(idleOwner, playing))
        TASK::CLEAR_PED_TASKS(idleOwner, FALSE, FALSE);
    playing = 0;
    idleOwner = {};
    still = idleTime = 0;
}
void detach() {
    stopIdle();
    publish({});
    owner = -1;
    ticking = false;
    expression = 0;
}
bool input() {
    static const auto lr = util::joaat("INPUT_MOVE_LR"), ud = util::joaat("INPUT_MOVE_UD");
    if (std::abs(PAD::GET_CONTROL_NORMAL(0, lr)) > .10f || std::abs(PAD::GET_CONTROL_NORMAL(0, ud)) > .10f) return true;
    static const uint32_t buttons[] = {
        util::joaat("INPUT_AIM"), util::joaat("INPUT_ATTACK"), util::joaat("INPUT_ENTER"),
        util::joaat("INPUT_JUMP"), util::joaat("INPUT_SPRINT"), util::joaat("INPUT_SELECT_WEAPON"),
        util::joaat("INPUT_PHONE"), util::joaat("INPUT_CONTEXT"), util::joaat("INPUT_RELOAD")
    };
    for (auto k : buttons) if (PAD::IS_CONTROL_PRESSED(0, k)) return true;
    return false;
}
bool onFoot(const Ped& p) {
    return !player::state().freeze && !teleport::busy() && !freecam::active() && !noclip::active() &&
           !spooner::active() && !wardrobe::fittingCamera() && !fun::colossus() &&
           CAM::IS_GAMEPLAY_CAM_RENDERING() && !CAM::IS_SCREEN_FADING_OUT() && !game::vehicle().valid() &&
           PED::IS_PED_ON_FOOT(p) && !ENTITY::IS_ENTITY_IN_AIR(p) && !PED::IS_PED_RAGDOLL(p) &&
           !PED::IS_PED_FALLING(p) && !PED::IS_PED_SWIMMING(p) && !PED::IS_PED_VAULTING(p) &&
           !PED::IS_PED_CLIMBING(p) && !TASK::IS_PED_GETTING_UP(p) && !PED::IS_PED_SHOOTING(p) &&
           !(game::nativeOk(0xF5C1568E3496F097ull) && WEAPON::IS_PED_ARMED(p, 7)) &&
           !(game::nativeOk(0xB41E31626C906982ull) && PLAYER::IS_PLAYER_FREE_AIMING(game::player())) &&
           !(game::nativeOk(0x7D0DA88AD501AD08ull) && PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(p, FALSE)) &&
           !(game::nativeOk(0xA8DDB87144F9D4D4ull) && PED::IS_PED_GETTING_INTO_A_VEHICLE(p)) &&
           !(game::nativeOk(0xE152AEA6B1DF64D3ull) && PED::IS_PED_IN_MELEE_COMBAT(p)) &&
           !(game::nativeOk(0x93551A734004CA67ull) && !PLAYER::IS_PLAYER_PLAYING(game::player()));
}
void updateIdle(Ped p, int choice, bool free, float dt) {
    if (playing && (p != idleOwner || scenarios[choice] != playing)) stopIdle();
    if (!choice) return;
    if (!free || ui::isOpen() || !ui::gameInFront() || input() || ENTITY::GET_ENTITY_SPEED(p) > .12f) {
        stopIdle();
        return;
    }
    if (playing) {
        idleTime += dt;
        // The script can end its own scenario sooner, or replace it with a
        // different activity. Never clear or restart that replacement.
        if (idleTime > 1.25 && !PED::IS_PED_USING_SCENARIO_HASH(p, playing)) stopIdle();
        return;
    }
    if (PED::IS_PED_USING_ANY_SCENARIO(p, FALSE)) { still = 0; return; }
    still += dt;
    if (still < 5.) return;
    playing = scenarios[choice];
    idleOwner = p;
    idleTime = 0;
    TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, playing, 15000, TRUE, 0, -1.f, FALSE);
}
bool accepted(const Settings& a) {
    return valid(a.idle, a.mood, a.seconds) &&
           (!a.idle || canIdle()) && (!a.mood || bodyshape::supported());
}
// Keep the two leads separate. Only explicitly held expressions survive
// a restart. No game save, outfit slot, or live character data is serialized.
bool restored = false;
int held[2]{};
const char* keyFor(int who) { return who == 0 ? "lucia" : "jason"; }
void restoreExpressions() {
    if (restored) return;
    restored = true;
    const auto dir = util::dataDir();
    if (dir.empty()) return;
    util::Ini ini;
    if (!ini.load(dir + L"studio-expressions.ini")) return;
    for (int i=0; i<2; ++i) {
        const int value=ini.geti(keyFor(i), 0);
        if (value > 0 && value < kMoodCount) {
            held[i] = value;
            if (bodyshape::supported()) actors[i].mood = value;
        }
    }
}
void remember(int who) {
    const auto& a = actors[who];
    const int value = a.seconds ? 0 : a.mood;
    if (held[who] == value) return;
    const auto dir = util::dataDir();
    if (dir.empty()) return;
    util::Ini ini;
    for (int i=0; i<2; ++i) ini.seti(keyFor(i), i==who ? value : held[i]);
    if (ini.save(dir + L"studio-expressions.ini", "# Mango Menu | Character Studio | Held expressions\n"))
        held[who] = value;
    else util::log("Character Studio: could not save held expression");
}
void arm(Settings& a) {
    expression = 0;
    a.left = float(a.seconds);
}
}  // namespace

bool apply(int idle, int mood, int seconds, char part) {
    if (!valid(idle,mood,seconds) || (part!='A' && part!='I' && part!='E')) return false;
    const int who = game::lead();
    if (unsigned(who) > 1) {
        if (part!='A' || idle || mood) return false;
        reset();
        return true;
    }
    restoreExpressions();
    auto& current = actors[who];
    auto next = current;
    if (part=='A' || part=='I') next.idle=idle;
    if (part=='A' || part=='E') { next.mood=mood; next.seconds=seconds; }
    if (!accepted(next)) return false;
    if (current.idle != next.idle) stopIdle();
    current = next;
    if (part=='A' || part=='E') { arm(current); remember(who); }
    if (!current.active()) detach();
    return true;
}
void reset() {
    actors[0] = actors[1] = {};
    detach();
}
void tick() {
    restoreExpressions();
    if (!actors[0].active() && !actors[1].active() && !ticking) return;
    const int who = game::lead();
    if (who != owner) {
        detach();
        if (page >= 0 && ui::currentMenu() == page && editing != who) ui::refresh();
    }
    if (unsigned(who) > 1 || !actors[who].active()) {
        if (ticking) detach();
        return;
    }
    const auto p = game::me();
    if (!game::exists(p) || ENTITY::IS_ENTITY_DEAD(p) || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() ||
        CAM::IS_SCREEN_FADED_OUT()) { if (ticking) detach(); return; }
    owner = who;
    const auto ms = uint32_t(MISC::GET_GAME_TIMER());
    const float dt = ticking ? float(std::min(250u, ms - lastMs)) * .001f : 0.f;
    ticking = true;
    lastMs = ms;
    auto& a = actors[who];
    const bool paused = mango_manager::overlayRunning();
    updateIdle(p, a.idle, a.idle && !paused && onFoot(p), dt);
    if (a.mood && !paused && !ui::isOpen()) {
        if (a.seconds && (a.left -= dt) <= 0.f) a.mood = 0;
    }
    // Leave the pose visible for close-up previews in the character camera.
    expression = a.mood ? std::min(1.f, expression + (paused ? 0.f : dt * 4.f)) : 0.f;
    const float fade = a.seconds ? std::clamp(a.left * 4.f, 0.f, 1.f) : 1.f;
    publish({a.mood, atlas::ease(std::min(expression, fade))});
}
int buildMenu() {
    if (page >= 0) return page;
    page = ui::create("Idle & Emotion", "animations");
    ui::get(page).rebuild = [](ui::Menu& m) {
        restoreExpressions();
        editing = game::lead();
        if (unsigned(editing) > 1) {
            m.info("Idle & Emotion", "Switch to Jason or Lucia.");
            return;
        }
        auto& a = actors[editing];
        m.list("Idle Animation", &a.idle, {"Default", "Arms crossed", "Check map", "Cheer", "Exhausted", "Hip-hop"},
               "Stand still for five seconds. Move to stop.", [] { stopIdle(); }).noSave();
        if (!canIdle()) m.na();
        auto restart = [] { if (unsigned(editing) < 2) { arm(actors[editing]); remember(editing); } };
        m.list("Emotion Editor", &a.mood, {"Default", "Cheerful", "Stern", "Surprised", "Tired"},
               "Expression only. Your face shape stays unchanged.", restart).noSave();
        if (!bodyshape::supported()) m.na();
        m.integer("Duration", &a.seconds, 0, 300, 1, "%d s", "Zero holds the expression until you change it.", restart)
            .noSave().val([] {
                int n = unsigned(editing) < 2 ? actors[editing].seconds : 0;
                return n ? util::fmt("%d s", n) : i18n::tr("Hold");
            });
        m.action("Reset animations", "Reset the idle pose and expression for this character.", [] {
            if (editing >= 0 && game::lead() == editing) apply(0, 0, 0);
        });
    };
    return page;
}
}  // namespace mango_actor
