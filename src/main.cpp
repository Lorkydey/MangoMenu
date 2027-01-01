// Mango Menu - entry point. Two script fibers: the UI fiber (input, menu, per-frame features, HUD) never
// waits; the worker fiber (jobs.cpp) runs anything that has to wait for the game. Only one copy of Mango runs a
// game (instance.cpp): any other copy's UI fiber waits in instance::waitForTurn and does nothing.
#include "kerosene.h"
#include "mango_next_chase.h"
#include "mango_manager.h"
#include "mango_health.h"
#include "mango_credit.h"
#include "mango_world.h"
#include "release_feed.h"

#include <chrono>
#include "mango_navigation.inc"

HMODULE g_module = nullptr;
bool g_unloaded = false;

// Keep the Mango Menu version readable without loading the plugin.
// Force the linker to retain this marker even when unused by the code.
extern "C" {
extern const char mango_version_marker[];
const char mango_version_marker[] = "MANGO-MENU:" MANGO_VERSION ":";
}
#ifdef _MSC_VER
#pragma comment(linker, "/include:mango_version_marker")
#endif

namespace {
// ---- Per-frame timings (0.11.1, settings.ini perf_log=1) -------------------------------------------------------------
// What each of Kerosene's per-frame steps costs on the game's script thread, logged every 10 s (ViceHook.log, "perf:"):
// the whole frame's average and worst, and the five steps that took the most. Off: nothing is timed (one flag read a step).
namespace perf {
bool g_on = false;
struct Step { const char* name; double sum, worst; };
Step g_steps[64];
int g_count = 0;
double g_frameSum = 0, g_frameWorst = 0, g_since = -1;
int g_frames = 0;
std::chrono::steady_clock::time_point g_frameStart;
void addMs(const char* name, double ms) {
    for (int i = 0; i < g_count; ++i)
        if (g_steps[i].name == name) {
            g_steps[i].sum += ms;
            g_steps[i].worst = std::max(g_steps[i].worst, ms);
            return;
        }
    if (g_count < 64) g_steps[g_count++] = {name, ms, ms};
}
void add(const char* name, std::chrono::steady_clock::time_point t0) {
    addMs(name, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
}
void frameStart() { if (g_on) g_frameStart = std::chrono::steady_clock::now(); }
void frameEnd(double now) {
    if (!g_on) return;
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - g_frameStart).count();
    g_frameSum += ms;
    g_frameWorst = std::max(g_frameWorst, ms);
    ++g_frames;
    if (g_since < 0) g_since = now;
    if (now - g_since < 10.0 || g_frames == 0) return;
    Step top[5] = {};
    for (int i = 0; i < g_count; ++i) {
        Step s = g_steps[i];
        for (int k = 0; k < 5; ++k)
            if (!top[k].name || s.sum > top[k].sum) std::swap(s, top[k]);
    }
    std::string line;
    for (const Step& t : top)
        if (t.name) line += util::fmt("%s%s %.3f ms avg, %.2f worst", line.empty() ? "" : "; ", t.name, t.sum / g_frames, t.worst);
    util::log("perf: %d frames in %.0f s (%.1f a second): Mango Menu %.3f ms a frame on average, %.2f ms at worst. Most: %s", g_frames,
              now - g_since, g_frames / (now - g_since), g_frameSum / g_frames, g_frameWorst, line.c_str());
    g_count = 0;
    g_frameSum = g_frameWorst = 0;
    g_frames = 0;
    g_since = now;
}
}  // namespace perf
#define PERF(name, call) \
    do { \
        if (!perf::g_on) { call; break; } \
        const auto perfT0_ = std::chrono::steady_clock::now(); \
        call; \
        perf::add(name, perfT0_); \
    } while (0)

#include "mango_home.inc"
// Main pages. Reuse the native menu callbacks and preferences.
void buildMenus() {
    const int home = ui::create("Main Menu", "main_menu");  // id 0: where the menu opens
    const int wardrobeM = wardrobe::buildMenu();
    const int animsM = anims::buildMenu();
    const int modelChangerM = peds::buildMenu();
    const int playerM = player::buildMenu(wardrobeM, modelChangerM, animsM);
    const int weaponsM = weapons::buildMenu();
    const int vehicleM = vehicles::buildOptions();
    const int locs = locations::buildMenu();
    const int teleportM = bookmarks::buildMenu();
    const int vspawner = vehicles::buildSpawner();
    const int guardsM = bodyguards::buildMenu();
    const int timeM = world::buildTime();
    const int worldM = world::buildWorld(timeM);
    const int npcM = npc::buildMenu();
    const int visualsM = visuals::buildMenu();
    const int creator = freecam::buildMenu();
    const int mission = world::buildMission();
    addons::buildMenu();
    const int settingsM = settingsm::buildMenu();
    (void)locs;

    ui::get(creator)
        .toggle("Clean Recording Mode", &ui::settings.cleanMode,
                "For OBS: while the menu is closed, Mango Menu draws nothing (no marker, freecam bar or notifications). Hotkey: "
                "Settings > Hotkeys.")
        .noSave();  // always starts off, so a fresh game never hides the menu's notifications
    mangoPlayer(playerM,weaponsM);
    mangoVehicles(vehicleM,vspawner);
    mangoWeapons(weaponsM);
    ui::get(weaponsM).link("Weapon Locker",wardrobe::lockerMenuId(),"Store all missing weapons without changing your loadout.");
    const int explore=ui::create("World","mango_world");
    ui::get(explore)
        .link("Time & Weather",timeM,"Day, night, rain and storms.")
        .link("Teleport",teleportM,"Waypoints and saved places.")
        .link("Free Camera",creator,"Move the camera independently.")
        .link("Traffic & World",worldM,"Traffic, gravity and crowds.")
        .link("Spawn NPCs",peds::spawnerMenu(),"People and animals.")
        .link("Bodyguards",guardsM,"Manage your crew.")
        .link("Nearby NPCs",npcM,"Edit nearby characters.")
        .link("Visuals",visualsM,"HUD, markers and reticle.")
        .link("Mission",mission,"Mission controls.");
    const int funPage=fun::buildMenu();
    const int loadouts=ui::create("Loadouts","mango_loadouts");
    const int cars=vsaved::buildMenu();
    ui::get(loadouts).link("Cars",cars,"Saved builds and favorites.")
        .link("Guns",mangoTarget(weaponsM,"Loadouts"),"Weapon sets and attachments.")
        .link("Accessory Presets",mangoTarget(weaponsM,"Accessory Presets"),"Individual weapon builds.");
    const int editor=spooner::buildMenu();
    const int scene=spooner::scenes();
    const int path=freecam::tracks();
    const int garage=vsaved::personal(), drive=mx::driveMenu(), crew=mx::crewMenu();
    const int challenges=mx::challenges();
    mx::addFun(funPage);
    const int workshop=mx::workshop();
    ui::get(funPage).link("Mango Community",workshop,"Explore and share creations.");
    auto& playRows=ui::get(funPage).items;
    std::iter_swap(playRows.end()-1,playRows.end()-2);
    auto play=std::find_if(playRows.begin(),playRows.end(),[](auto& row){return row.key=="Playground";});
    if(play!=playRows.end())std::rotate(playRows.begin(),play,play+1);
    const int createM=ui::create("Mango Creator","mx_creator");
    ui::get(createM).link("Scene Editor",editor,"Place, move and attach objects.")
      .link("Scene Library",scene,"Save, restore and direct NPCs.")
      .link("Free Camera",creator,"Set up your camera.")
      .link("Camera Tracks",path,"Record and play camera moves.")
      .link("Animations",animsM,"Preview and select a scenario.")
      .link("Workshop",workshop,"Share scenes and presets.");
    ui::get(editor).link("Scene Library",scene,"Save, load and direct.");
    ui::get(explore).link("Mango Creator",createM,"Scenes and camera tracks.")
      .link("Squad & Convoy",crew,"Crew cars, escorts and a personal driver.");
    ui::get(vehicleM).link("Personal Garage",garage,"Delivery, parking and test drives.")
      .link("Driving",drive,"Handling, controls, neon and time trials.");
    auto& vehicleRows=ui::get(vehicleM).items;
    const auto modify=std::find_if(vehicleRows.begin(),vehicleRows.end()-2,[](const auto& row){return row.key=="Modify";});
    if(modify!=vehicleRows.end()-2)std::rotate(modify+1,vehicleRows.end()-2,vehicleRows.end());
    int perf=mangoTarget(vehicleM,"Performance");
    if(perf>=0)ui::get(mangoTarget(drive,"Handling")).link("Performance",perf,"Power, speed, grip and braking.");
    ui::get(loadouts).link("Workshop",workshop,"Import and export data packs.");
    const int credits=ui::create("Lorkydey","mango_credits");
    for (const auto& entry : mango::contacts) {
        auto address = [text=entry.address]{return std::string(text);};
        if (!entry.url) {
            ui::get(credits).info(entry.label,"",address);
            continue;
        }
        ui::get(credits).action(entry.label,"Open in your browser.",[url=entry.url]{
            if (!releases::openContact(url)) util::notify("Could not open link. Check your default browser.");
        }).val(address).noSave();
    }
    mango_nav::prepare(wardrobeM,mangoTarget(playerM,"Outfits"));
    const int quick=mx::quickMenu();
    ui::get(quick).link("Mango Creator",createM,"Place objects, record shots and build scenes.")
      .link("Workshop",workshop,"Local packs and community catalog.")
      .link("Challenges",challenges,"One-minute events.");
    mango_manager::build(funPage,quick,workshop);
    const int playerMore=mangoTarget(playerM,"More");
    {
        auto& m=ui::get(mango_nav::legacyHome());
        m.link("Player",playerM,"Fly, health, ammo and money.")
         .link("Vehicles",vehicleM,"Spawn, unlock and customize.")
         .link("Weapons",weaponsM,"Inventory and attachments.")
         .link("Loadouts",loadouts,"Cars and guns.")
         .link("World",explore,"Time, weather and teleport.")
         .link("FUN",funPage,"Playground, powers and community creations.")
         .link("Settings",settingsM,"Controls and appearance.")
         .link("Quick Access",quick,"Ctrl+F search  /  Ctrl+P pin.");
        mango_manager::addHomeLink(m);
        m.link(mango::byline,credits,"View links.");
    }
    mango_nav::build(playerM,playerMore,mangoTarget(playerMore,"Wanted Level"),vehicleM,weaponsM,
        mangoTarget(playerM,"Money"),explore,funPage,settingsM,quick);
    ui::get(home).rebuild = [=](ui::Menu& m) {
        if (updates::hasAlert()) {
            // Point players to the Windows asset even when the source archive
            // is listed first. The action still opens the verified release page.
            const auto tag=updates::latestText();
            const auto version=tag.substr(!tag.empty() && tag.front()=='v' ? 1 : 0);
            m.action(updates::alertLabel, "MangoMenu-"+version+"-win64.zip  →  mods/MangoMenu.asi", updates::openRelease)
             .val(updates::latestText).noSave();
        }
        if(mango_nav::modern()){
            mango_nav::home(m);
            m.link(mango::byline,credits,"View links.");
            return;
        }
        const auto& original=ui::get(mango_nav::legacyHome()).items;
        m.items.insert(m.items.end(),original.begin(),original.end());
    };
}

// ViceHook resolves its native table before dispatching script fibers. Never
// inspect it under the Windows loader lock or queue work on an invalid build.
mango_health::Issue startupIssue() {
    static const auto issue = mango_health::checkGame(getGameVersion(), KEROSENE_GAME_BUILD, nativeExists);
    return issue;
}

void startWorker() {
    if (startupIssue() == mango_health::Issue::None) jobs::workerMain();
}

void uiMain() {
    // One UI per copy: a host that starts this script twice gets one menu, not two that both act on every key.
    static bool started = false;
    if (started) {
        util::log("UI script started a second time in this copy: the second one stops");
        return;
    }
    started = true;
    if (const auto issue = startupIssue(); issue != mango_health::Issue::None) {
        // Read the preference without creating the data directory or loading a
        // profile. The hook's toast renderer does not execute game natives.
        util::Ini prefs;
        const auto dir = util::moduleDir();
        if (!dir.empty()) prefs.load(dir + L"MangoMenu\\settings.ini");
        const auto* warning = mango_health::message(issue, prefs.get("language", "en-US"));
        util::log("%s (game %u, ViceHook %06X)", warning, getGameVersion(), getHookVersion());
        if (ui::allowsNotifications(ui::messageMode(prefs.geti("mango_messages", ui::MessagesAll))))
            showNotification(warning);
        return;
    }
    instance::waitForTurn();  // wait only for another active copy of Mango Menu
    srand(GetTickCount());
    settingsm::load();
    {
        util::Ini ini;
        ini.load(util::dataDir() + L"settings.ini");
        perf::g_on = ini.geti("perf_log", 0) != 0;
        if (perf::g_on) {
            util::log("perf: perf_log=1: Mango Menu's per-frame steps are timed and logged every 10 s");
            // ViceHook 0.3.4 times its own share too (the overlay's repaints, keys and pads): one switch for both.
            if (HMODULE vh = GetModuleHandleW(L"ViceHook.dll"))
                if (auto on = reinterpret_cast<void (*)(BOOL)>(reinterpret_cast<void*>(GetProcAddress(vh, "setPerfLog"))))
                    on(TRUE);
        }
    }
    keybinds::load();
    remember::load();
    speedometer::load();
    visuals::load();
    models::load();
    bookmarks::load();
    locations::load();
    buildMenus();
    remember::snapshotDefaults();  // every module has loaded its own settings: what the rows hold now is their default

    // Keep diagnostics and the current binding in the log only.
    const uint32_t ver = getGameVersion();
    const std::string key = ui::keyName(ui::hotkey(ui::Hotkey::Menu));
    util::log("v%s ready (game %u, ViceHook %06X, %s): %s opens the menu", MANGO_VERSION, ver, getHookVersion(),
              ui::layerName(), key.c_str());
    ui::Startup welcome;

    bool recovered = false;
    double last = util::now();
    for (;;) {
        const double now = util::now();
        const float dt = float(std::min(0.1, std::max(0.0, now - last)));
        last = now;
        if (!instance::heartbeat(now)) {  // another copy took this game over: stand by until it's ours again
            instance::waitForTurn();
            last = util::now();
            continue;
        }
        if (!g_unloaded) {
            perf::frameStart();
            if (!recovered && game::me().valid()) {
                freecam::recoverAfterReload();
                spooner::recoverAfterReload();
                sandbox::recoverAfterReload();
                tide::recoverAfterReload();
                nextbots::chase::recoverAfterReload();
                fun::recoverSkin();
                noclip::recoverAfterReload();
                recovered = true;
            }
            PERF("pads::tick", pads::tick());       // the pad reader's log lines; the game's GameInput filter (pads.cpp)
            PERF("mango_manager::tick", mango_manager::tick(now));
            PERF("mango_nav::tick", mango_nav::tick(now));
            PERF("ui::tick", ui::tick(now, dt));  // input first: features below read this frame's keys
            if (ui::hotkeyPressed(ui::Hotkey::CleanMode)) {
                ui::settings.cleanMode = !ui::settings.cleanMode;
                if (!ui::settings.cleanMode) util::notify("Clean recording mode off");
            }
            // Reload Plugins' pad combo (0.11.0): its key is ViceHook's own, which reloads by itself.
            if (ui::hotkeyPressed(ui::Hotkey::ReloadPlugins)) {
                util::log("hotkeys: Reload Plugins (pad)");
                if (!ui::vhReload())
                    util::notify("Use the ViceHook.dll included with Mango Menu to reload plugins with a controller.");
            }
            PERF("keybinds::tick", keybinds::tick(now));  // Key Bindings (0.11.0): after the menu, which had this frame's keys first
            PERF("bookmarks::tickHotkeys", bookmarks::tickHotkeys());
            PERF("models::validateSome", models::validateSome(40));
            PERF("game::learnRotationUnits", game::learnRotationUnits());
            PERF("game::trackAim", game::trackAim(now));
            PERF("mx::tick", mx::tick(now));
            PERF("sandbox::tick", sandbox::tick(now));
            PERF("fun::tick", fun::tick(now));
            PERF("player::tick", player::tick(now));
            PERF("criminal::tick", criminal::tick(now));
            PERF("relation::tick", relation::tick(now));
            PERF("heat::tick", heat::tick(now));
            PERF("remember::tick", remember::tick(now));
            PERF("updates::tick", updates::tick(now));
            PERF("weapons::tick", weapons::tick(now));
            PERF("vehicles::tick", vehicles::tick(now));
            PERF("wardrobe::tick", wardrobe::tick(now));
            PERF("teleport::tick", teleport::tick(now));
            PERF("speedometer::tick", speedometer::tick(now));
            PERF("visuals::tick", visuals::tick(now));
            PERF("peds::tick", peds::tick(now));
            PERF("wearlook::tick", wearlook::tick(now));  // Wear Their Look: the look put back when the game dresses Jason or Lucia again (0.11.0)
            PERF("game::transformTick", game::transformTick(now));
            PERF("npc::tick", npc::tick(now));
            PERF("bodyguards::tick", bodyguards::tick(now));
            bool managerPaused = false;
            PERF("world::tick", managerPaused = world::tick(now, mango_manager::overlayRunning()));
            PERF("noclip::tick", noclip::tick(now, dt));
            PERF("animals::tick", animals::tick(now));
            PERF("freecam::tick", freecam::tick(now, dt));
            PERF("spooner::tick", spooner::tick(now,dt));
            PERF("firstperson::tick", firstperson::tick(now));
            PERF("selftest::tick", selftest::tick(now));
            PERF("lab::tick", lab::tick(now));
            PERF("bodyshape::tick", bodyshape::tick(now));
            PERF("addons::tick", addons::tick(now, dt));
            PERF("npc::drawHud", npc::drawHud());
            PERF("spooner::drawHud", spooner::drawHud());
            PERF("freecam::drawHud", freecam::drawHud());
            PERF("noclip::drawHud", noclip::drawHud());
            PERF("visuals::draw", visuals::draw());
            PERF("speedometer::draw", speedometer::draw());
            if(!welcome.done)welcome.tick(util::now());
            perf::frameEnd(now);
            if (managerPaused) mango_manager::idleBehindOverlay();
        }
        WAIT(0);
    }
}
}  // namespace

namespace perflog {
bool on() { return perf::g_on; }
void add(const char* name, double ms) { if (perf::g_on) perf::addMs(name, ms); }
}  // namespace perflog

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        g_module = module;
        DisableThreadLibraryCalls(module);
        scriptRegister(module, uiMain);
        scriptRegister(module, startWorker);
        keyboardHandlerRegister(ui::onKeyboard);
        break;
    case DLL_PROCESS_DETACH:
        if(!reserved)tide::unload();
        if(!reserved)ui::releaseArmory();
        spooner::shutdown();
        pads::shutdown();         // the game gets every pad button back; the HID reader ends (no natives)
        bodyshape::shutdown(reserved != nullptr);  // our pose callbacks off, once no game thread is inside them (no natives)
        firstperson::shutdown();  // puts the game's camera call and view request back (no natives)
        keyboardHandlerUnregister(ui::onKeyboard);
        scriptUnregister(module);
        instance::release();      // a copy that waits can take the game over (no natives)
        break;
    }
    return TRUE;
}
