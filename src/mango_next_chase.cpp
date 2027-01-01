#ifndef MANGO_NEXT_CHASE_TEST
#include "kerosene.h"
#endif
#include "mango_next_chase.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <charconv>
#include <cstring>
#include <cstdio>
#include <string>

namespace nextbots::chase {
namespace {
constexpr int limit = 5;
struct Runner {
    Ped ped{};
    Entity target{};
    Vector3 mark{};
    double moved = 0, retask = 0, probeAt = 0;
    float boost = 0;
    Entity panel{};
    float pace=0;
    Vector3 sent{};
    bool assisted=false;
    double blockedUntil=0, recoverAt=0;
    float bestGap=0;
    double closingAt=0;
};
std::array<Runner, limit> pack;
int live = 0, wanted = 0, hits = 0;
unsigned generation = 0, bearing = 0;
bool pending = false;
Ped owner{};
double retry = 0, nextHit = 0, lastFrame = 0;
constexpr uint64_t safeCoord = 0x75BE663549E37178ull;

uint64_t model() {
    static const auto key = util::modelKey("a_m_y_aa_genpop_casual_mixed_mid_00");
    return key;
}
bool sane(Vector3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
#include "mango_next_panel.inc"
#include "mango_next_trail.inc"
bool material=false;
// The menu's spawn registry is local to the DLL. Mirror only our live
// references in this game process, scoped by its creation time and PID.
// Save immediately after a create, before the next possible fiber switch.
constexpr char marker[] = "MANGOMENU_NEXTBOT_PEDS";
bool saveHandles(bool objects) {
    const auto name=objects?panels::marker:marker;
    if (!live || (objects&&!material)) return SetEnvironmentVariableA(name, nullptr) != FALSE;
    auto tag = util::gameSessionId();
    if (tag.empty()) return false;
    for (int i = 0; i < live; ++i) {
        char pair[34]{};
        const auto p = objects?pack[i].panel:pack[i].ped;
        std::snprintf(pair, sizeof pair, "/%016llX%016llX",
                      (unsigned long long)p.a, (unsigned long long)p.b);
        tag += pair;
    }
    return SetEnvironmentVariableA(name, tag.c_str()) != FALSE;
}
bool savePack(){
    const bool a=saveHandles(false),b=saveHandles(true);
    return a&&b;
}
bool ours(Ped p, bool recovered = false) {
    return game::isPed(p) && p != game::me() && p != game::basePed() && !PED::IS_PED_A_PLAYER(p) &&
           game::modelOf(p) == model() && !bodyguards::isBodyguard(p) &&
           (recovered ? ENTITY::DOES_ENTITY_BELONG_TO_THIS_SCRIPT(p) &&
                        !ENTITY::IS_ENTITY_VISIBLE(p) && !ENTITY::GET_ENTITY_CAN_BE_DAMAGED(p)
                      : game::spawnedByKerosene(p));
}
void retire(Ped p, bool recovered = false) {
    if (!ours(p, recovered) || game::deleteEntity(p) || !ours(p, recovered)) return;
    // A refused deletion must never leave an invisible invincible pursuer.
    TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    PED::SET_PED_KEEP_TASK(p, FALSE);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
    engine::ped::setRagdoll(toHandle(p), true);
    engine::entity::setInvincible(toHandle(p), false);
    ENTITY::SET_ENTITY_VISIBLE(p, TRUE);
    ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&p));
}

void dismiss(const Runner& b){
    panels::remove(b.panel);
    retire(b.ped);
}
// A rotating ring gives consecutive bots different approaches. Prefer a
// walkable navmesh point. Some builds only provide the ground probe.
bool placement(Vector3 center, Vector3& at, bool first=false) {
    if (!sane(center)) return false;
    // Let the player see the first runner even with the camera turned around.
    // Only the first spawn is staged. Subsequent runners can flank normally.
    const float view = first ? engine::screen::cameraYaw() : 0.f;
    constexpr float offset[] = {0.f, .31f, -.31f, 0.f};
    constexpr float distance[] = {18.f, 15.f, 15.f, 11.f};
    for (int i = 0; i < 4; ++i) {
        const float angle = first && std::isfinite(view) ? view+offset[i] :
            game::heading(owner) + float(bearing++ % 13) * 2.41661f;
        const float r = first ? distance[i] : 27.f + i * 3.f;
        const Vector3 candidate{center.x - std::sin(angle)*r, center.y + std::cos(angle)*r, center.z};
        if (!sane(candidate)) return false;
        alignas(16) Vector3 point{};
        if (!game::nativeOk(safeCoord) ||
            !PATHFIND::GET_SAFE_COORD_FOR_PED(candidate, FALSE, reinterpret_cast<Any>(&point), 0) ||
            !sane(point) || game::dist(candidate, point) > 10.f) {
            point = candidate;
            if (!game::groundZ(candidate, &point.z) || !sane(point)) continue;
        }
        if (std::abs(point.z - center.z) > 7.f) continue;
        point.z += .9f;
        at = point;
        return true;
    }
    return false;
}

void fill(unsigned ticket) {
    // At most one job, even when Stop and Start happen during a yielding
    // create. Re-check the current count and player after every wait.
    auto current = [ticket] {
        return generation == ticket && live < wanted && owner == game::me() &&
               game::exists(owner) && !ENTITY::IS_ENTITY_DEAD(owner);
    };
    if (!current()) return;
    const auto key = model();
    const bool physical=material;
    const bool loaded = game::loadModel(key, 2400);
    const bool wantPanel=loaded && physical && current();
    const bool ready=!wantPanel || (game::loadModel(panels::key(),3500) && panels::measure());
    while (loaded && ready && current()) {
        const auto center = game::coords(owner);
        Vector3 at{};
        if (!trail.spawn(center,at,live) && !placement(center, at, live==0) &&
            (live || !placement(center, at))) break;
        Ped p{};
        if (!game::createHelperPed(key, at, std::atan2(at.x-center.x, center.y-at.y), &p)) break;
        // The global registry is bounded. An unregistered return must
        // never be hidden, protected, added to the pack, or deleted by us.
        if (!ours(p)) {
            if (game::isPed(p) && p != game::me() && p != game::basePed() &&
                !PED::IS_PED_A_PLAYER(p) && !bodyguards::isBodyguard(p) &&
                game::modelOf(p) == key && !game::spawnedByKerosene(p) &&
                ENTITY::DOES_ENTITY_BELONG_TO_THIS_SCRIPT(p))
                ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&p));
            break;
        }
        ENTITY::SET_ENTITY_VISIBLE(p, FALSE);
        if (!current()) { retire(p); break; }
        engine::entity::keep(toHandle(p));
        engine::entity::setInvincible(toHandle(p), true);
        engine::ped::setRagdoll(toHandle(p), false);
        engine::ped::ignoreEvents(toHandle(p));
        Runner next{p, {}, at, util::now()};
        if (physical) {
            if (!panels::create(p,next.panel) || !current() || !ours(p)) {
                dismiss(next);
                break;
            }
            panels::place(next.panel,p);
            next.moved=util::now();
        }
        pack[live++] = next;
        if (!savePack()) { dismiss(pack[--live]);savePack();break; }
    }
    if (wantPanel) game::releaseModel(panels::key());
    game::releaseModel(key);
    if (ticket == generation && live < wanted) retry = util::now() + 5.;
}

// As in player::runBoost, root motion replaces velocity each frame on
// land. Push along actual navmesh motion, never directly through obstacles.
// Skip stationary and airborne peds where the impulses would accumulate.
void accelerate(Runner& b, float speed, float dt) {
    const auto p = b.ped;
    const float base = TASK::IS_PED_SPRINTING(p) ? 7.f : TASK::IS_PED_RUNNING(p) ? 4.5f : 0.f;
    if (!base || !PED::IS_PED_ON_FOOT(p) || ENTITY::IS_ENTITY_IN_AIR(p) || PED::IS_PED_JUMPING(p) ||
        PED::IS_PED_FALLING(p) || PED::IS_PED_CLIMBING(p) || PED::IS_PED_VAULTING(p) ||
        PED::IS_PED_RAGDOLL(p) || PED::IS_PED_SWIMMING(p)) {
        b.boost = 0;
        return;
    }
    // GET_ENTITY_SPEED_VECTOR's first parameter is a ped, despite the SDK type.
    const auto v = vh::invoke<Vector3>(0x95BE623A0D24F67Eull, p, FALSE);
    const float actual = std::hypot(v.x, v.y);
    if (!sane(v) || actual < .5f * base || speed <= base) { b.boost = 0; return; }
    const float initial = (speed - base) / .8f;
    b.boost = std::clamp(b.boost + 3.f * dt * (speed - actual), -initial, 32.f - initial);
    const float k = (initial + b.boost) / actual;
    if (k > 0) engine::entity::push(toHandle(p), {v.x*k, v.y*k, 0});
}

bool contact(Ped p, Entity target, Vector3 at, Vector3 center, Entity panel) {
    // A failed probe is inconclusive, never permission to hit through a wall.
    using engine::world::Probe;
    engine::Handle struck{};
    at.z += .15f;
    center.z += .15f;
    const auto result = engine::world::probe(toVec3(at), toVec3(center), toHandle(panel.valid()?panel:p), nullptr, &struck);
    return result == Probe::Clear || (result == Probe::Hit &&
           (struck == toHandle(target) || struck == toHandle(owner)));
}
void pursue(Runner& b, double now, float dt, Entity target, Vector3 center, float speed, bool lethal, bool exiting) {
    const auto p = b.ped;
    const auto at = game::coords(p);
    if (!sane(at)) return;
    const float d = game::dist(center, at);
    const bool car = target != owner;
    if(b.target!=target){
        b.pace=speed; b.boost=0; b.assisted=false;
        b.blockedUntil=0; b.recoverAt=0;
    }
    // A guide can keep circling a parked car or railing without getting
    // any closer. Measure progress separately from raw displacement.
    if(b.target!=target || d<b.bestGap-1.f || d<2.f){
        b.bestGap=d;
        b.closingAt=now;
    }
    b.pace=trail.pace(b.pace,speed,d,dt);
    if(exiting){
        // Repeated impacts can interrupt the exit animation indefinitely.
        // Keep the guide in pursuit, but let the player leave the seat.
        b.boost=0; b.assisted=false;
        b.moved=b.closingAt=now;
        return;
    }
    // A long vehicle can be touching a bot several metres from its root.
    // A follower can stop just beyond 1.45 m when its panel is solid.
    // Still require a clear probe or a real collision with the panel.
    const float reach=car?2.85f:(b.panel.valid()?1.58f:1.45f);
    const bool due=now>=nextHit && now>=b.probeAt;
    const bool panelHit=due && b.panel.valid() && d<=(car?12.f:2.f) &&
                        ENTITY::IS_ENTITY_TOUCHING_ENTITY(target,b.panel);
    if (due && (d <= reach || panelHit ||
        (car && d <= 12.f && ENTITY::IS_ENTITY_TOUCHING_ENTITY(target, p)))) {
        b.probeAt = now + .08;
        if (panelHit || contact(p, target, at, center,b.panel)) {
            const float dx = center.x-at.x, dy = center.y-at.y;
            // The exit task becomes visible a frame after the request.
            // Register a parked-car tag without launching it during that gap.
            const float force = car ? std::clamp((trail.speed-1.f)/12.f,0.f,1.f) : 1.f;
            if(force>0.f){
                const float k = force*(car ? 28.f : 19.f) / std::max(.1f, std::hypot(dx, dy));
                engine::entity::push(toHandle(target), {dx*k, dy*k, force*(car ? 9.f : 8.f)});
            }
            if (lethal) engine::entity::setHealthBy(toHandle(owner), 0, toHandle(p));
            nextHit = now + 1.15;
            b.boost=0; b.assisted=false; b.blockedUntil=now+.34;
            b.moved=b.closingAt=now;
            b.bestGap=d;
            ++hits;
            return;
        }
    }

    if (game::dist(b.mark, at) > 1.5f) { b.mark = at; b.moved = now; }
    const bool lost=d>(car?std::clamp(72.f+trail.speed*1.35f,90.f,205.f):155.f);
    const bool circling=d>9.f && now-b.closingAt>(car?5.5:6.5);
    if ((lost || circling || now-b.moved>(car && d>18.f?2.45:5.)) && now>=b.recoverAt) {
        Vector3 fresh{};
        if (trail.recover(center,fresh,int(&b-pack.data())) ||
            (!trail.flying && !trail.water && placement(center, fresh))) {
            game::teleport(p, fresh);
            b = Runner{p, {}, fresh, now,0,0,0,b.panel};
            b.recoverAt=now+1.6;
            return;
        } else {
            b.recoverAt=now+.65;
        }
    }
    if (b.target != target || now >= b.retask) {
        ENTITY::SET_ENTITY_VISIBLE(p, FALSE);
        engine::ped::follow(toHandle(p), toHandle(target), {}, speed < 6.f ? 2.f : 3.f);
        b.target = target;
        b.retask = now + (car?.92:1.65);
    }
    if ((car || b.assisted || now-b.closingAt>1.2) && now>=b.blockedUntil &&
        trail.advance(b,at,center,d,dt,target)) return;
    b.assisted=false;
    accelerate(b, car?std::min(b.pace,26.f):speed, dt);
}
} // namespace

static void recover(const char* name,bool objects) {
    if (live || pending || !game::exists(game::me())) return;
    char data[256]{};
    const auto n = GetEnvironmentVariableA(name, data, sizeof data);
    if (!n || n >= sizeof data) return;
    SetEnvironmentVariableA(name, nullptr);
    const auto& id = util::gameSessionId();
    const std::string tag(data, n);
    if (id.empty() || n <= id.size() || tag.compare(0, id.size(), id) != 0 ||
        (n-id.size()) % 33 || n-id.size() > 33*limit ||
        !game::nativeOk(0x341ECCCD9DD4E67Full) || !game::nativeOk(0x805BFB3500369134ull) ||
        !game::nativeOk(0x0D0FFA028A20618Cull)) return;
    std::array<Ped, limit> old{};
    int count = 0;
    for (auto i = id.size(); i < n; i += 33) {
        const char* a = data + i + 1;
        uint64_t lo = 0, hi = 0;
        if (data[i] != '/' || std::from_chars(a, a+16, lo, 16).ptr != a+16 ||
            std::from_chars(a+16, a+32, hi, 16).ptr != a+32) return;
        old[count++] = {lo, hi};
    }
    for (int i = 0; i < count; ++i) {
        if(objects)panels::remove(old[i],true);
        else retire(old[i], true);
    }
}
void recoverAfterReload(){
    recover(panels::marker,true);
    recover(marker,false);
}
bool nativesAvailable() {
    static const bool ok = game::nativeOk(0xCA847381CFB51BD1ull) && // follow
        game::nativeOk(0x37B27ED0E86B4B03ull) && game::nativeOk(0x3BD903475A3C78C9ull) &&
        game::nativeOk(0x5CE1AA79C886F927ull) && game::nativeOk(0xAEF704E212175383ull) &&
        game::nativeOk(0xCCC0F63B0EA170A2ull) && game::nativeOk(0x742054EA53D89812ull);
    return ok;
}
bool supported() {
    return nativesAvailable() && game::modelIsPed(model());
}
int size() { return live; }
Ped bot(int i) { return i >= 0 && i < live ? pack[i].ped : Ped{}; }
bool objectMode(){ return owner.valid()?material:panels::available(); }
Entity prop(int i) { return i>=0 && i<live ? pack[i].panel : Entity{}; }
bool face(int i,Vector3 eye,Vector3& tl,Vector3& tr,Vector3& bl){
    return panels::corners(prop(i),eye,tl,tr,bl);
}
int impacts() { return hits; }
void clear() {
    if (!owner.valid() && !live) return;
    ++generation;
    while (live) dismiss(pack[--live]);
    savePack();
    material=false;
    trail={};
    owner = {};
    bearing = 1;
    wanted = 0;
    retry = nextHit = lastFrame = 0;
}
void tick(double now, int count, float speed, bool lethal) {
    const Ped me = game::me();
    if (me != owner) clear();
    if (count < 1 || !game::exists(me) || ENTITY::IS_ENTITY_DEAD(me) || !std::isfinite(now) ||
        (!owner.valid() && !supported()))
        return clear();
    if(!owner.valid()) material=panels::available();
    owner = me;
    wanted = std::min(count, limit);
    speed = std::isfinite(speed) ? std::clamp(speed, 4.f, 30.f) : 13.f;
    const float dt = std::clamp(float(now - lastFrame), 0.f, .1f);
    lastFrame = now;
    const auto car = game::vehicle();
    const Entity target = game::exists(car) && ENTITY::IS_ENTITY_A_VEHICLE(car) &&
        PED::IS_PED_IN_ANY_VEHICLE(me, FALSE, FALSE, FALSE) ? car : me;
    const auto center = game::coords(target);
    if (!sane(center)) return clear();
    const bool exiting=target!=me && game::nativeOk(0x9FEA8FB799F9C643ull) &&
        AITRANSPORT::IS_PED_EXITING_TRANSPORT(me,car);
    trail.record(target,center,now);

    const int previous = live;
    while (live > wanted) dismiss(pack[--live]);
    for (int i = 0; i < live;) {
        const Ped p = pack[i].ped;
        if (!ours(p) || ENTITY::IS_ENTITY_DEAD(p) || (material&&!panels::ours(pack[i].panel))) {
            dismiss(pack[i]);
            pack[i] = pack[--live];
            retry = std::max(retry, now + 1.);
            continue;
        }
        auto& b=pack[i++];
        pursue(b, now, dt, target, center, speed, lethal,exiting);
        if (material) panels::place(b.panel,p);
    }
    if (live != previous) savePack();
    if (live < wanted && !pending && now >= retry && !jobs::busy()) {
        pending = jobs::post("Nextbots", [ticket = generation] {
            fill(ticket);
            pending = false;
        });
        if (!pending) retry = now + 2.;
    }
}
} // namespace nextbots::chase
