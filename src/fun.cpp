// FUN: local story effects. All clocks use util::now() (seconds), never frame counts.
#include "kerosene.h"
#include "mango_motion.h"
#include "mango_rapid.h"
#include "mango_world.h"
#include "mango_weapon_groups.h"
#include <array>
#include <cstdlib>
#include <algorithm>
#include <random>
#include "mango_physgun.h"
#include "mango_nextbots.h"
#include "mango_manager.h"
#include "mango_speed_trial.h"
#include "mango_cj_live.inc"

namespace fun {
namespace {
struct Options {
    bool shower = false, jets = false, meteorGun = false, sprint = false, quake = false, disco = false;
    bool ea = false, ads = false, rapid = false;
    int form = 0, traffic = 0;
    int count() const {
        return ea + ads + rapid + shower + jets + meteorGun + sprint + quake + disco + (form != 0) + (traffic != 0);
    }
} opt;

#include "mango_parody.inc"

struct Run {
    Ped owner{};
    Burst burst{};
    bool triggerDown = false, rapidClockSet = false;
    uint32_t rapidClock = 0;
    unsigned rainIndex=0;
    bool shooting = false, melee = false;
    double nextShot = 0, nextRain = 0, nextTraffic = 0, nextPunch = 0, followUp = 0;
    Vector3 impact{}, ring{};
    double waveEnd = 0;
    float waveRadius = 0;
} run;

bool sane(Vector3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
Vector3 step(Vector3 p, Vector3 d, float k) {
    return game::vec(p.x + d.x*k, p.y + d.y*k, p.z + d.z*k);
}
bool ready(Ped p) {
    return game::exists(p) && !ENTITY::IS_ENTITY_DEAD(p) && CAM::IS_GAMEPLAY_CAM_RENDERING() &&
           !freecam::active() && !noclip::active() && !teleport::busy();
}
void light(Vector3 p, int r, int g, int b, float radius, float power) {
    if (game::nativeOk(0xF206D80B2D261FB3ull))
        GRAPHICS::DRAW_LIGHT_WITH_RANGE(p, r, g, b, radius, power);
}

// One short-lived aircraft per detected shot, including misses. A slow model load must
// never block the UI or leave the worker with a long queue of shots from an old fight.
struct Plane { Vehicle entity{}; double until = 0; };
constexpr size_t maxPlanes = 5;
std::vector<Plane> planes;
unsigned generation = 0, pending = 0;
uint64_t jetKey() {
    static const auto key = util::modelKey("lazer");
    return key;
}
bool ours(Vehicle v) {
    return game::exists(v) && ENTITY::IS_ENTITY_A_VEHICLE(v) && game::modelOf(v) == jetKey();
}
void retire(Vehicle v) {
    if (!ours(v) || v == game::vehicle()) return;
    if (!game::deleteEntity(v) && ours(v))
        ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&v));
}
void clearJets() {
    ++generation;
    for (const Plane& plane : planes) retire(plane.entity);
    planes.clear();
}
void ageJets(double now) {
    planes.erase(std::remove_if(planes.begin(), planes.end(), [now](const Plane& plane) {
        if (!ours(plane.entity) || plane.entity == game::vehicle()) return true;
        if (plane.until > now) return false;
        retire(plane.entity);
        return true;
    }), planes.end());
}
void jetError(const char* message) {
    opt.jets = false;
    clearJets();
    util::notify("%s", message);
}
struct Shot {
    Vector3 eye{}, direction{}, hit{};
    bool aimed=false, contact=false;
};
bool aiming() {
    return (game::nativeOk(0x46F61F889670BA90ull) && CAM::IS_AIM_CAM_ACTIVE()) ||
        (game::nativeOk(0xB4913DED09CECB3Aull) && CAM::IS_FIRST_PERSON_AIM_CAM_ACTIVE()) ||
        (game::nativeOk(0xB41E31626C906982ull) && PLAYER::IS_PLAYER_FREE_AIMING(game::player()));
}
Shot sightLine(Vector3 player, bool aimCamera, bool meteor, bool trace = true) {
    Shot s;
    s.aimed=aimCamera && aiming();
    // Sample the final shoulder/scope camera once at trigger time, not after
    // the asynchronous spawn. Hip fire keeps its original gameplay camera.
    if(s.aimed) {
        s.eye=CAM::GET_FINAL_RENDERED_CAM_COORD();
        s.direction=game::rotToDir(CAM::GET_FINAL_RENDERED_CAM_ROT(2));
    }
    if(!s.aimed || !sane(s.eye) || !sane(s.direction) || game::dist(s.eye,player)>12.f) {
        s.eye=CAM::GET_GAMEPLAY_CAM_COORD();
        s.direction=game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));
    }
    if(!sane(s.eye) || game::dist(s.eye,player)>12.f) s.eye=step(player,game::vec(0,0,1),1.6f);
    if(trace && (s.aimed || meteor) && sane(s.direction))
        s.contact=weapons::aimPoint(s.eye,s.direction,&s.hit) && sane(s.hit);
    return s;
}
void jetShot(Ped owner, Vector3 from, double now, const Shot& shot) {
    if (pending >= 3) return;
    const auto key = jetKey();
    if (!game::modelIsVehicle(key)) { jetError("Jet Gun off. Lazer unavailable."); return; }
    const Vector3 dir = shot.direction;
    if (!sane(dir)) return;
    auto origin = step(from, dir, 16.f);
    origin.z += 3.f;
    Vector3 velocity=game::vec(dir.x*110.f,dir.y*110.f,dir.z*110.f-2.f);
    if(shot.aimed) {
        // Keep the fuselage in front of the player but center it on the
        // reticle ray. A shorter lead leaves room for nearby impacts.
        auto depth=[&](Vector3 q) {
            return (q.x-shot.eye.x)*dir.x+(q.y-shot.eye.y)*dir.y+(q.z-shot.eye.z)*dir.z;
        };
        const float playerDepth=depth(from);
        const float range=shot.contact ? depth(shot.hit)-playerDepth : 0.f;
        const float lead=range>0.f ? std::clamp(range-8.f,10.f,16.f) : 16.f;
        origin=step(shot.eye,dir,playerDepth+lead);
        // Never start below a level road when aiming down at a nearby spot.
        if(dir.z>-.45f || (range>0.f && range<=lead+1.f))
            origin.z=std::max(origin.z,from.z+1.55f);
        Vector3 launch=dir;
        if(range>lead+1.f && range<420.f) {
            const auto delta=step(shot.hit,origin,-1.f);
            float distance=game::dist(shot.hit,origin);
            launch=game::vec(delta.x/distance,delta.y/distance,delta.z/distance);
            // Compensate for drop on the initial flight to a confirmed hit.
            launch.z+=.5f*9.81f*distance/(110.f*110.f);
        }
        velocity=game::vec(launch.x*110.f,launch.y*110.f,launch.z*110.f);
    }
    const float yaw=shot.aimed ? std::atan2(-velocity.x,velocity.y) : std::atan2(-dir.x,dir.y);
    const unsigned ticket = generation;
    if (jobs::post("Jet Gun", [=] {
        struct Done { ~Done() { --pending; } } done;
        auto current = [=] {
            return ticket == generation && opt.jets && owner == game::me() && ready(owner) &&
                   game::dist(from, game::coords(owner)) < 9.f;
        };
        if (!current() || util::now() - now > 0.65) return;
        const bool loaded = game::loadModel(key, 1800);
        if (!loaded || !current()) {
            game::releaseModel(key);
            if (!loaded && ticket == generation) jetError("Jet Gun off. Lazer load timed out.");
            return;
        }
        if (planes.size() >= maxPlanes) {
            retire(planes.front().entity);
            planes.erase(planes.begin());
        }
        Vehicle v{};
        const bool made = game::createVehicle(key, origin, yaw, &v);
        game::releaseModel(key);
        if (!made || !ours(v)) {
            if (ticket == generation) jetError("Jet Gun off. Spawn failed.");
            return;
        }
        // createVehicle may have yielded while the player changed mode or pressed Stop.
        if (!current() || util::now() - now > 2.4) { retire(v); return; }
        if (v == game::vehicle()) return;
        if(shot.aimed && game::nativeOk(0x0121BBE16337CEB2ull)) {
            const float pitch=std::atan2(velocity.z,std::hypot(velocity.x,velocity.y));
            ENTITY::SET_ENTITY_ROTATION(v,game::vec(pitch,0,yaw),2,TRUE);
        }
        ENTITY::SET_ENTITY_VELOCITY(v,velocity);
        planes.push_back({v, util::now() + 4.0});
    })) ++pending;
}

#include "mango_meteors.inc"

// Pulses only read the game's nearby lists. Never take ownership of ambient traffic.
enum class Pulse { Slam, Punch, Shield, Twister, Popcorn };
bool heldCar(Vehicle v);
void pulse(Ped who, Vector3 center, Pulse mode, float radius, float power) {
    if (!sane(center)) return;
    if (mode == Pulse::Slam && (opt.form || opt.quake)) {
        run.ring = center;
        run.waveRadius = radius;
        run.waveEnd = util::now() + .27;
    }
    const bool punch = mode == Pulse::Punch;
    const bool blast = mode == Pulse::Slam || punch;
    const float yaw = punch ? game::heading(who) : 0.f;
    auto hit = [&](Entity e) {
        if (ENTITY::GET_ENTITY_POPULATION_TYPE(e) == 7 || ENTITY::IS_ENTITY_ATTACHED(e)) return;
        const auto pos = game::coords(e);
        const float d = game::dist(pos, center);
        if (!sane(pos) || d > radius) return;
        const float dx = pos.x - center.x, dy = pos.y - center.y;
        const float len = std::max(.25f, std::hypot(dx, dy));
        const float x = dx / len, y = dy / len;
        if (punch && -std::sin(yaw)*x + std::cos(yaw)*y < .3f) return;
        const float force = power * (1.f - .58f*d/radius);
        Vector3 f = game::vec(x*force, y*force, .48f*force);
        if (mode == Pulse::Twister)
            f = game::vec((-y-.6f*x)*force, (x-.6f*y)*force, .52f*force);
        if (mode == Pulse::Popcorn)
            f = game::vec(x*3.f, y*3.f, force);
        ENTITY::APPLY_FORCE_TO_ENTITY(e, 1, f, game::vec(0,0,0), 0, FALSE, TRUE, TRUE, FALSE, TRUE);
    };
    for (auto v : game::vehiclesNear(who, 16)) {
        if (!heldCar(v) && std::none_of(planes.begin(), planes.end(), [v](const Plane& j){return j.entity == v;}))
            hit(v);
    }
    if (!blast) return;
    for (auto p : game::pedsNear(who, 16))
        if (p != game::basePed() && !bodyguards::isBodyguard(p) && PED::IS_PED_ON_FOOT(p)) hit(p);
}
void traffic(Ped p, Vector3 at, double now) {
    if (!opt.traffic || now < run.nextTraffic) return;
    run.nextTraffic = now + (opt.traffic == 3 ? 1.15 : .15);
    if (opt.traffic == 1) pulse(p, at, Pulse::Shield, 13.f, 42.f);
    if (opt.traffic == 2) pulse(p, at, Pulse::Twister, 30.f, 23.f);
    if (opt.traffic == 3) pulse(p, at, Pulse::Popcorn, 28.f, 88.f);
}
void wave(double now) {
    if (run.waveEnd <= now || (!opt.form && !opt.quake)) return;
    const float fade = std::clamp(float((run.waveEnd-now)/.27), 0.f, 1.f);
    const float radius = run.waveRadius * (1.f-fade*fade);
    for (int i=0; i<8; ++i) {
        const float a = i * .7853982f;
        const auto pos = game::vec(run.ring.x + radius*std::cos(a), run.ring.y + radius*std::sin(a), run.ring.z + .45f);
        light(pos, opt.form == 1 ? 40 : 255, opt.form == 2 ? 60 : 220, opt.form == 2 ? 12 : 130, 5.f, 2.f*fade);
    }
}
#include "mango_colossus.inc"

bool heldCar(Vehicle v) { return power.hand.car==v; }
void clearPowers() {
    atlas::send();
    power = Powers{};
    for (auto& m : sky) if(m.flare) clearMeteor(m);
}
void powers(Ped p, Vector3 at, double now) {
    if (!opt.form || !mobile(p)) {
        atlas::send();
        power.duration=power.clapAt=0;
        power.hand={};
        power.burst=power.diveUntil=power.finisher=power.last=0;
        run.melee = false;
        run.followUp = 0;
        return;
    }
    controls(p,at,now);
    const bool red = opt.form == 2;
    light(step(at, game::vec(0,0,1), .75f), red ? 255 : 38, red ? 42 : 172, red ? 12 : 255, 3.8f, 1.8f);
    const bool swing = PED::IS_PED_RUNNING_MELEE_TASK(p);
    if (!power.hand.car.valid() && swing && (!run.melee || now >= run.nextPunch)) {
        pulse(p, at, Pulse::Punch, red ? 9.f : 7.f, red ? 118.f : 145.f);
        charge(8.f);
        run.nextPunch = now + .45;
    }
    run.melee = swing;
    if (run.followUp && now >= run.followUp) {
        if (red && now - run.followUp < .35 && game::dist(at, run.impact) < 14.f)
            pulse(p, run.impact, Pulse::Slam, 23.f, 95.f);
        run.followUp = 0;
    }
}
void ride(double now) {
    const Vehicle car = game::vehicle();
    if (!game::exists(car)) return;
    auto channel = [now](float k) { return int(128.f + 126.f * std::sin(float(std::fmod(now, 60.0))*4.18879f + k)); };
    light(game::coords(car), channel(0), channel(2.0944f), channel(4.1888f), 6.f, 4.f);
}
void clearTrigger() {
    run.burst = {};
    run.triggerDown = false;
}
void stopRapid() {
    clearTrigger();
    run.rapidClockSet = false;
    weapons::rapidAmmo();
}

bool attackAction(bool inVehicle) {
    if (!game::nativeOk(0x6A8DA5B50C5DE432ull)) return false;
    static const auto attack = util::joaat("INPUT_ATTACK"), alt = util::joaat("INPUT_ATTACK2");
    static const auto driveBy = util::joaat("INPUT_VEH_ATTACK"), car = util::joaat("INPUT_VEH_CAR_ATTACK"),
                      boat = util::joaat("INPUT_VEH_BOAT_ATTACK");
    // On VODKA foot attack shares RT with vehicle throttle. Check only
    // the vehicle-specific attack bindings while seated.
    if (inVehicle)
        return PAD::IS_CONTROL_PRESSED(0, driveBy) || PAD::IS_CONTROL_PRESSED(0, car) ||
               PAD::IS_CONTROL_PRESSED(0, boat);
    return PAD::IS_CONTROL_PRESSED(0, attack) || PAD::IS_CONTROL_PRESSED(0, alt);
}
bool physicalAttack(bool inVehicle) {
    if (!ui::gameInFront()) { run.triggerDown = false; return false; }
    if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) return true;
    util::Pad pad{};
    run.triggerDown = !inVehicle && util::padState(&pad) && rapidTrigger(pad.rightTrigger, run.triggerDown);
    return run.triggerDown;
}

void rapidFire(Ped p, Vector3 at, double now) {
    const auto owner = toHandle(p);
    const uint32_t gun = engine::weapon::held(owner);
    if (!gun || gun == 0x5595784Fu) { stopRapid(); return; }
    using namespace weapons::groups;
    const auto family = display(gun, WEAPON::GET_WEAPONTYPE_GROUP(gun));
    if (family == Tools || family == Sports || family == Melee || family == Throwables) {
        stopRapid(); return;
    }
    weapons::rapidAmmo(p, gun);
    if (ui::isOpen() || ui::textInputActive() || ui::editingLayout() || ui::capturingKey() ||
        spooner::active() || CAM::IS_SCREEN_FADED_OUT() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() ||
        !ui::padReachesMenu() || (game::nativeOk(0x93551A734004CA67ull) && !PLAYER::IS_PLAYER_PLAYING(game::player())) ||
        !game::nativeOk(0x389F90D37989AB34ull)) {
        clearTrigger();
        return;
    }
    if (game::nativeOk(0x582C0998B0981713ull)) {
        const auto ms = uint32_t(MISC::GET_GAME_TIMER());
        const bool paused = run.rapidClockSet && ms == run.rapidClock;
        run.rapidClockSet = true;
        run.rapidClock = ms;
        if (paused) { clearTrigger(); return; }
    }
    const bool fired = PED::IS_PED_SHOOTING(p) != FALSE;
    const bool seated = PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) != FALSE;
    if (run.burst.gun != gun || run.burst.vehicle != seated) clearTrigger();
    const bool action = attackAction(seated);
    const bool held = action || physicalAttack(seated);
    // Do not require the brief native shooting flag on every weapon. A raw
    // mouse or pad alone must never start a burst from an unrelated click.
    const bool ready = held && !fired && !run.burst.active && (action || aiming()) &&
                       game::nativeOk(0x0D0D98B647F35D6Bull) && WEAPON::IS_PED_WEAPON_READY_TO_SHOOT(p);
    const bool heavy = family == Launchers;
    const int count = run.burst.rounds(gun, seated, held, fired, heavy || family == SpecialGuns, now, ready);
    if (!count) return;

    // Share one camera sample across this frame. Start just ahead of the
    // player on the crosshair ray, outside the body even in third person.
    const Shot view = sightLine(at, true, false, false);
    const Vector3 d = view.direction;
    if (!sane(d) || !sane(view.eye)) return;
    const float length2 = d.x*d.x + d.y*d.y + d.z*d.z;
    if (length2 < .95f || length2 > 1.05f) return;
    const float depth = (at.x-view.eye.x)*d.x + (at.y-view.eye.y)*d.y + (at.z-view.eye.z)*d.z;
    const Vector3 start = step(view.eye, d, std::max(.15f, depth + .55f));
    const Vector3 target = step(start, d, 600.f);
    for (int i=0; i<count; ++i)
        engine::weapon::fireBullet(toVec3(start), toVec3(target), heavy ? 100 : 25, gun, owner);
}

void shoot(Ped p, Vector3 at, double now) {
    if (opt.rapid) rapidFire(p, at, now);
    // Match Mango's normal gun modes for sustained fire, but never miss a new rising edge.
    const bool firing = (opt.jets || opt.meteorGun) && PED::IS_PED_SHOOTING(p);
    if (firing && (!run.shooting || now >= run.nextShot)) {
        run.nextShot = now + .08;
        const Shot shot=sightLine(at,opt.jets,opt.meteorGun);
        if (opt.jets) jetShot(p,at,now,shot);
        if (opt.meteorGun && shot.contact) {
            const float distance = game::dist(at,shot.hit);
            if (distance >= 10.f && distance < 200.f) fall(shot.hit,true,now);
        }
    }
    run.shooting = firing;
}
#include "mango_speed.inc"

void releaseRun() {
    if (run.owner.valid() && game::exists(run.owner) && player::state().runSpeed <= 1.001f)
        PED::SET_PED_MOVE_RATE_OVERRIDE(run.owner, 1.f);
}
void suspend() {
    stopRapid();
    parody::suspend();
    if (run.owner.valid() && runSpeed() > 1.f) releaseRun();
    clearPowers();
    run = {};
    for (auto& m : sky) clearMeteor(m);
    clearJets();
}
void changePowers() {
    clearPowers();
    run.waveEnd = run.followUp = 0;
    run.melee = false;
    if (!opt.form && !opt.sprint) releaseRun();
}
void cancelRain(bool targeted) {
    for (auto& m : sky) if (!m.flare && m.targeted == targeted) clearMeteor(m);
}
} // namespace

bool diving() { return colossus() && power.diveUntil>0; }
int colossus() { return run.owner.valid() ? opt.form : 0; }
float jumpHeight() {
    if (!run.owner.valid()) return 0.f;
    return opt.form == 1 ? 24.f : opt.form == 2 ? 16.f : opt.quake ? 12.f : 0.f;
}
float runSpeed() {
    const float sprint=speed::runner.owner.valid()?float(speed::runner.multiplier):1.f;
    if (!run.owner.valid()) return sprint;
    return std::max(sprint, opt.sprint ? 4.f : opt.form == 2 ? 3.f : opt.form == 1 ? 2.f : 1.f);
}
void landed(Vector3 at) {
    if (!jumpHeight() || !sane(at)) return;
    const bool dive=diving();
    if(opt.form && !power.hand.car.valid())animate(atlas::Action::Land,util::now(),.44);
    power.diveUntil=0;
    if (opt.form) charge(dive ? 25.f : 15.f);
    pulse(run.owner,at,Pulse::Slam,dive ? 30.f : opt.form==1 ? 22.f : 14.f,
          dive ? 175.f : opt.form ? 115.f : 80.f);
    if (opt.form == 2) {
        run.impact = at;
        run.followUp = util::now() + .28;
    }
}
void reset() {
    speed::stopRunner();
    speed::runner={};
    speed::drive={};
    nextbots::stop();
    physgun::off();
    cjlocal::off();
    suspend();
    hints = shortcuts = true;
    opt = {};
}
// Cleanup after an ASI reload runs once, even if the new profile disables CJ.
void recoverSkin(){cjlocal::recover();}
void stopSkin(){
    if(cjlocal::on||cjlocal::active)cjlocal::off();
}
const char* skinIssue(){
    if(!cjlocal::alphaSupported() || !cjlocal::cameraSupported())return "This build lacks required game functions. Check your game and ViceHook versions.";
    // Preflight only the 20-byte header. Decode the model on first use.
    std::ifstream model(cjlocal::path(),std::ios::binary|std::ios::ate);
    return cjskin::Mesh::header(model)?nullptr:"Restore characters/cj.msk from Mango Menu, then enable CJ again.";
}
void disableModule(mango_manager::Module module) {
    switch(module){
    case mango_manager::SuperSpeed: speed::stopRunner(); break;
    case mango_manager::DontStopDriving: speed::disarm(); break;
    case mango_manager::Nextbots: nextbots::unload(); break;
    case mango_manager::Tools: physgun::unload(); break;
    case mango_manager::CJ: cjlocal::unload(); break;
    case mango_manager::Chaos: mx::stopChaosModule(); break;
    case mango_manager::Playground: playground::reset(); break;
    case mango_manager::Powers:
        if(opt.form){opt.form=0;changePowers();}
        break;
    case mango_manager::Parody:
        opt.ea=opt.ads=false;
        parody::suspend();
        break;
    default: break;
    }
}
void tick(double now) {
    speed::runTick();
    speed::driveTick();
    if(mango_manager::enabled(mango_manager::Nextbots))nextbots::tick(now);
    if(mango_manager::enabled(mango_manager::Tools))physgun::tick(now);
    if(mango_manager::enabled(mango_manager::CJ) && (cjlocal::on||cjlocal::active)){
        const auto who=game::me();
        // The aiming camera may take over from the regular gameplay camera.
        // The skin follows the final camera independently of FUN combat effects.
        const bool play=!opt.form&&game::exists(who)&&!ENTITY::IS_ENTITY_DEAD(who)&&!teleport::busy()&&
            (CAM::IS_GAMEPLAY_CAM_RENDERING()||aiming()||freecam::active());
        cjlocal::tick(who,play);
    }
    if (!opt.count()) {
        if (run.owner.valid()) suspend();
        return;
    }
    const Ped p = game::me();
    if (!ready(p)) {
        if (run.owner.valid()) suspend();
        return;
    }
    if (p != run.owner) {
        if (run.owner.valid()) suspend();
        run.owner = p;
    }
    const Vector3 at = game::coords(p);
    if (!sane(at)) { suspend(); return; }
    if (!planes.empty()) ageJets(now);
    const bool interrupted=mango_manager::enabled(mango_manager::Parody) && parody::tick(p,now);
    if (!interrupted && !physgun::active()) shoot(p, at, now);
    else { run.shooting = false; stopRapid(); }
    if (opt.shower) rain(at, now);
    if (opt.shower || opt.meteorGun || opt.form==2) meteors(at, now);
    if(mango_manager::enabled(mango_manager::Powers))powers(p, at, now);
    wave(now);
    traffic(p, at, now);
    if (opt.disco) ride(now);
}

int buildMenu() {
    const int page = ui::create("FUN", "mango_fun");
    const int tools = physgun::buildTools();
    const int bots = nextbots::build();
    const int runnerId=speed::runnerPage(), driveId=speed::drivePage();
    const int moves = ui::create("Colossus Powers", "local_colossus");
    auto& guide = ui::get(moves);
    guide.remember = false;
    auto bind = [&](const char* title,const char* desc, Move move) {
        guide.action(title,desc,[move]{cast(move,util::now());}).val([move]{
            if (!shortcuts) return std::string();
            return std::string(1,char(keys[move]))+"   "+ui::padComboName(combos[move]);
        });
    };
    guide.info("Form","Choose Atlas or Ember on the FUN page.",[]{
        return std::string(!opt.form?"Off":opt.form==1?"Atlas":"Ember");
    });
    bind("Lift / Throw","Near an empty car, press H to lift. Hold H again to charge. Shift+H drops it.",Grab);
    bind("Thunderclap","Push traffic away. Ember strikes twice.",Clap);
    bind("Rush / Dive","Dash forward or dive during a super jump.",Rush);
    bind("Rift / Flare","Atlas launches cars. Ember calls down fire.",Ultimate);
    guide.info("Charge","Recharge by jumping, punching or throwing.",[]{
        return opt.form?util::fmt("%d / 100",int(power.charge)):std::string("-");
    }).action("Drop Car","Lower the car in front of you.",[]{putDown(util::now());})
      .toggle("Power Keys",&shortcuts,"Use H J K L or LB combos with Mango closed.")
      .toggle("Power Bar",&hints,"Show powers and charge while on foot.")
      .action("Return to Normal","Keep the other FUN effects.",[]{
          opt.form=0;
          changePowers();
      });
    auto& m = ui::get(page);
    m.remember = false;
    auto formButton=[&](int form,const char* name,const char* help){
        m.action(name,help,[form] {
            stopSkin();
            opt.form=opt.form==form ? 0 : form;
            changePowers();
            util::notify("%s",!opt.form?"Back to normal":opt.form==1?"Atlas  |  H  J  K  L":"Ember  |  H  J  K  L");
        }).val([form]{return std::string(opt.form==form ? "ACTIVE" : "");});
    };
    formButton(1,"Become Atlas","Titan build, overhead throws and shockwaves.");
    formButton(2,"Become Ember","Red aura, fast rush and double impacts.");
    m.toggle("Become CJ",&cjlocal::on,"CJ replaces Atlas, Ember or the equipped tool. Turn off to restore your look.",[]{
        if(!mango_manager::require(mango_manager::CJ)){cjlocal::on=false;return;}
        cjlocal::change();
        if(cjlocal::on && physgun::active())physgun::off();
        if(cjlocal::on && opt.form){opt.form=0;changePowers();}
    }).noSave();
    util::Pad pgPad{};
    const bool gamepad=util::padState(&pgPad);
    m.link("Colossus Powers",moves,"Lift cars, dive, clap and use your ultimate.")
     .link("Super Speed",runnerId,"Sprint to boost. Release sprint to slow down.")
     .val([]{return speed::runner.on?i18n::tr("On"):std::string{};})
     .link("Don't Stop Driving",driveId,"Stay above the speed limit until time runs out.")
     .val([]{return speed::drive.on?i18n::tr("On"):std::string{};})
     .toggle("Meteor Shower", &opt.shower, "Long, fiery trails across the sky. Best outdoors.", [] {
         cancelRain(false);
         run.nextRain = 0;
         run.rainIndex=0;
     })
     .toggle("Physgun", &physgun::on, gamepad?
         "Hold RT to grab. D-pad: distance. RB: rotate. LB: snap. LT: freeze. X twice: thaw all.":
         "Hold LMB to grab. Wheel: distance. E: rotate. Shift: snap. RMB: freeze. R twice: thaw all.", [] {
         if(physgun::on){
             if(physgun::toolOn){physgun::off();physgun::on=true;}
             stopRapid();
         }
         else physgun::off();
     })
     .link("Toolgun",tools,"Place props, weld them to vehicles and drive your creations.")
     .val([]{return physgun::toolOn?i18n::tr("On"):std::string();})
     .toggle("Jet Gun", &opt.jets, "Fire Lazer jets. Up to five in flight.", [] {
         clearJets();
         run.shooting = false;
     })
     .toggle("Meteor Gun", &opt.meteorGun, "Call a strike on hits 10 to 200 m away.", [] { cancelRain(true); })
     .toggle("Insanely Rapid Fire", &opt.rapid, "Hold fire for full auto. Infinite ammo, no reload.", stopRapid)
     .toggle("Quake Jump", &opt.quake, "Leap 12 m and send cars flying on landing.")
     .toggle("Rocket Run", &opt.sprint, "Run at up to four times normal speed.", [] {
         if (!opt.form && !opt.sprint) releaseRun();
     })
     .list("Traffic", &opt.traffic, {"Off", "Repel", "Twister", "Popcorn"}, "Push cars away, swirl them or toss them up.", [] { run.nextTraffic = 0; })
     .onEnter([] { opt.traffic = (opt.traffic + 1) % 4; run.nextTraffic = 0; })
     .toggle("Disco Ride", &opt.disco, "Light up your ride in shifting colors.")
     .link("Nextbots",bots,"Get chased by your own pictures and voices.")
     .val([]{return nextbots::active()?i18n::tr("On"):std::string{};})
     .action("Shockwave", "Launch nearby cars and people once.", [] {
         const auto p = game::me();
         if (!ready(p)) { util::notify("Return to gameplay"); return; }
         pulse(p, game::coords(p), Pulse::Slam, 19.f, 115.f);
     })
     .toggle("EA Mod", &opt.ea, "Fake paywalls. Enter accepts, Backspace declines.", parody::resetShop)
     .toggle("Mobile Ads", &opt.ads, "Spoof banners. Backspace skips an ad. No links.", parody::resetAds)
     .action("Stop All", "Clear all effects, passes and ads.", [] {
         reset();mx::funReset();
         util::notify("FUN off");
     }).val([] { return util::fmt("%d active", opt.count()+int(speed::runner.on)+int(speed::drive.on)+playground::activeCount()+int(cjlocal::on)+int(physgun::active())+int(mx::rouletteOn())+int(nextbots::active())); });
    return page;
}
} // namespace fun
