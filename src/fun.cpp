// FUN: local story effects. All clocks use util::now() (seconds), never frame counts.
#include "kerosene.h"
#include <array>
#include <cstdlib>

namespace fun {
namespace {
struct Options {
    bool shower = false, jets = false, meteorGun = false, sprint = false, quake = false, disco = false;
    int form = 0, traffic = 0;
    int count() const {
        return shower + jets + meteorGun + sprint + quake + disco + (form != 0) + (traffic != 0);
    }
} opt;

struct Run {
    Ped owner{};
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
void jetShot(Ped owner, Vector3 from, double now) {
    if (pending >= 3) return;
    const auto key = jetKey();
    if (!game::modelIsVehicle(key)) { jetError("Jet Gun off. Lazer unavailable."); return; }
    const Vector3 dir = game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));
    if (!sane(dir)) return;
    auto origin = step(from, dir, 16.f);
    origin.z += 3.f;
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
        const bool made = game::createVehicle(key, origin, std::atan2(-dir.x, dir.y), &v);
        game::releaseModel(key);
        if (!made || !ours(v)) {
            if (ticket == generation) jetError("Jet Gun off. Spawn failed.");
            return;
        }
        // createVehicle may have yielded while the player changed mode or pressed Stop.
        if (!current() || util::now() - now > 2.4) { retire(v); return; }
        if (v == game::vehicle()) return;
        ENTITY::SET_ENTITY_VELOCITY(v, game::vec(dir.x*110.f, dir.y*110.f, dir.z*110.f - 2.f));
        planes.push_back({v, util::now() + 4.0});
    })) ++pending;
}

// A moving light and a tapered trail follow the same course down to the actual hit.
// No permanent objects, scripted fires, or dependency on a particular rock model.
struct Meteor {
    Vector3 end{}, path{};
    double start = 0;
    bool targeted = false, active = false;
};
std::array<Meteor, 8> sky{};
constexpr double flight = 0.94;
float randomUnit() { return float(std::rand()) / RAND_MAX; }
void fall(Vector3 at, bool targeted, double now) {
    if (!sane(at)) return;
    for (auto& m : sky) if (!m.active) {
        m = {at, game::vec(12.f + 12.f*randomUnit(), -12.f + 24.f*randomUnit(), 68.f),
             now, targeted, true};
        break;
    }
}
void rain(Vector3 center, double now) {
    if (now < run.nextRain) return;
    run.nextRain = now + .32 + randomUnit()*.38;
    const float angle = 6.2831853f * randomUnit(), distance = 17.f + 29.f * randomUnit();
    auto at = game::vec(center.x + distance*std::cos(angle), center.y + distance*std::sin(angle), center.z);
    float ground = 0;
    if (!game::groundZ(at, &ground) || std::fabs(ground - center.z) > 60.f) return;
    at.z = ground + .3f;
    fall(at, false, now);
}
void trail(Vector3 head, Vector3 path, float distance) {
    if (ui::hidden() || ui::isOpen()) return;
    float x, y, tx, ty;
    if (!game::worldToScreen(head, &x, &y) || !std::isfinite(x) || !std::isfinite(y)) return;
    const float size = std::clamp(360.f / std::max(distance, 1.f), 4.f, 19.f);
    // Reuse the bundled soft glows. Load once and keep a fallback for minimal installs.
    auto sprite = [](const wchar_t* name) {
        auto path = util::dataDir() + L"xmas\\" + name;
        return util::fileExists(path) ? createTexture(util::toUtf8(path).c_str()) : -1;
    };
    static const int gold = sprite(L"glow_gold.png"), red = sprite(L"glow_red.png"), hot = sprite(L"dot.png");
    auto dot = [](float x, float y, float side, int texture, float opacity, uint32_t fallback) {
        const float w = ui::PX(side), h = ui::PY(side);
        if (texture >= 0) drawImage(texture, x-w/2, y-h/2, w, h, opacity);
        else drawRect(x-w/4, y-h/4, w/2, h/2, fallback);
    };
    if (game::worldToScreen(step(head, path, .12f), &tx, &ty) && std::isfinite(tx) && std::isfinite(ty)) {
        for (int i = 16; i >= 1; --i) {
            const float k = i / 16.f;
            dot(x + (tx-x)*k, y + (ty-y)*k, size*(2.5f-2*k), i > 7 ? red : gold,
                .85f*(1.f-k), i > 7 ? 0xFF471529u : 0xFF921C99u);
        }
    }
    dot(x, y, size*5.f, red, .7f, 0xFF4F1344u);
    dot(x, y, size*2.7f, gold, 1.f, 0xFF9B1FFFu);
    dot(x, y, size*.75f, hot, 1.f, 0xFFF9BFFFu);
}
void meteors(Vector3 center, double now) {
    for (auto& m : sky) if (m.active) {
        const double age = now - m.start;
        if (!(m.targeted ? opt.meteorGun : opt.shower) || age < 0 || age > flight + .45) {
            m.active = false;
            continue;
        }
        if (age >= flight) {
            m.active = false;
            const float d = game::dist(center, m.end);
            if (d >= 10.f && d < 220.f)
                FIRE::ADD_EXPLOSION(m.end, 0, 1.15f, TRUE, FALSE, .36f);
            continue;
        }
        const float t = float(age / flight);
        const auto head = step(m.end, m.path, 1.f - t*(.65f + .35f*t));
        light(head, 255, 104, 22, 14.f, 6.f);
        trail(head, m.path, game::dist(center, head));
    }
}

// Pulses only read the game's nearby lists. Never take ownership of ambient traffic.
enum class Pulse { Slam, Punch, Shield, Twister, Popcorn };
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
        if (std::none_of(planes.begin(), planes.end(), [v](const Plane& j){return j.entity == v;}))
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
void powers(Ped p, Vector3 at, double now) {
    if (!opt.form || !PED::IS_PED_ON_FOOT(p)) {
        run.melee = false;
        run.followUp = 0;
        return;
    }
    const bool red = opt.form == 2;
    light(step(at, game::vec(0,0,1), .75f), red ? 255 : 42, red ? 42 : 255, red ? 12 : 100, 3.8f, 1.8f);
    const bool swing = PED::IS_PED_RUNNING_MELEE_TASK(p);
    if (swing && (!run.melee || now >= run.nextPunch)) {
        pulse(p, at, Pulse::Punch, red ? 9.f : 7.f, red ? 118.f : 145.f);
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
void shoot(Ped p, Vector3 at, double now) {
    // Match Mango's normal gun modes for sustained fire, but never miss a new rising edge.
    const bool firing = (opt.jets || opt.meteorGun) && PED::IS_PED_SHOOTING(p);
    if (firing && (!run.shooting || now >= run.nextShot)) {
        run.nextShot = now + .08;
        if (opt.jets) jetShot(p, at, now);
        Vector3 hit{};
        if (opt.meteorGun && weapons::aimPoint(&hit)) {
            const float distance = game::dist(at, hit);
            if (distance >= 10.f && distance < 200.f) fall(hit, true, now);
        }
    }
    run.shooting = firing;
}
void releaseRun() {
    if (run.owner.valid() && game::exists(run.owner) && player::state().runSpeed <= 1.001f)
        PED::SET_PED_MOVE_RATE_OVERRIDE(run.owner, 1.f);
}
void suspend() {
    if (run.owner.valid() && runSpeed() > 1.f) releaseRun();
    run = {};
    sky = {};
    clearJets();
}
void changePowers() {
    run.waveEnd = run.followUp = 0;
    run.melee = false;
    if (!opt.form && !opt.sprint) releaseRun();
}
void cancelRain(bool targeted) {
    for (auto& m : sky) if (m.targeted == targeted) m.active = false;
}
} // namespace

int colossus() { return run.owner.valid() ? opt.form : 0; }
float jumpHeight() {
    if (!run.owner.valid()) return 0.f;
    return opt.form == 1 ? 24.f : opt.form == 2 ? 16.f : opt.quake ? 12.f : 0.f;
}
float runSpeed() {
    if (!run.owner.valid()) return 1.f;
    return opt.sprint ? 4.f : opt.form == 2 ? 3.f : opt.form == 1 ? 2.f : 1.f;
}
void landed(Vector3 at) {
    if (!jumpHeight() || !sane(at)) return;
    pulse(run.owner, at, Pulse::Slam, opt.form == 1 ? 22.f : 14.f, opt.form ? 115.f : 80.f);
    if (opt.form == 2) {
        run.impact = at;
        run.followUp = util::now() + .28;
    }
}
void reset() {
    suspend();
    opt = {};
}
void tick(double now) {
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
    shoot(p, at, now);
    if (opt.shower) rain(at, now);
    if (opt.shower || opt.meteorGun) meteors(at, now);
    powers(p, at, now);
    wave(now);
    traffic(p, at, now);
    if (opt.disco) ride(now);
}

int buildMenu() {
    const int page = ui::create("FUN", "mango_fun");
    auto& m = ui::get(page);
    m.remember = false;
    m.toggle("Meteor Shower", &opt.shower, "Rain fire around you. Best outdoors.", [] {
         cancelRain(false);
         run.nextRain = 0;
     })
     .toggle("Jet Gun", &opt.jets, "Fire Lazer jets. Up to five in flight.", [] {
         clearJets();
         run.shooting = false;
     })
     .toggle("Meteor Gun", &opt.meteorGun, "Call a strike on hits 10 to 200 m away.", [] { cancelRain(true); })
     .list("Colossus", &opt.form, {"Off", "Jade", "Ember"}, "Punch to launch. Jump to slam. Ember hits twice.", changePowers)
     .onEnter([] { opt.form = (opt.form + 1) % 3; changePowers(); })
     .toggle("Quake Jump", &opt.quake, "Leap 12 m and send cars flying on landing.")
     .toggle("Rocket Run", &opt.sprint, "Run at up to four times normal speed.", [] {
         if (!opt.form && !opt.sprint) releaseRun();
     })
     .list("Traffic", &opt.traffic, {"Off", "Repel", "Twister", "Popcorn"}, "Push cars away, swirl them or toss them up.", [] { run.nextTraffic = 0; })
     .onEnter([] { opt.traffic = (opt.traffic + 1) % 4; run.nextTraffic = 0; })
     .toggle("Disco Ride", &opt.disco, "Light up your ride in shifting colors.")
     .action("Shockwave", "Launch nearby cars and people once.", [] {
         const auto p = game::me();
         if (!ready(p)) { util::notify("Return to gameplay"); return; }
         pulse(p, game::coords(p), Pulse::Slam, 19.f, 115.f);
     })
     .action("Stop All", "Stop FUN and clear its jets and meteors.", [] {
         reset();
         util::notify("FUN off");
     }).val([] { return util::fmt("%d active", opt.count()); });
    return page;
}
} // namespace fun
