// Offline ViceHook bridge only. Keep the game timer stationary throughout.
static void checkMenuPause() {
    using Phase = StartupPhase;
    const int settings = mangoTarget(0, "Settings");
    const int worldPage = mangoTarget(0, "World");
    const int time = mangoTarget(worldPage, "Time & Weather");
    auto& pause = named(settings, "Smart Pause");
    auto& legacy = named(time, "Menu Slow Motion");
    auto& speed = named(time, "Game Speed");
    assert(pause.i && !*pause.i && !pause.remember && pause.fn && ui::isOpen());
    assert((pause.opts == std::vector<std::string>{"Off", "Slow Motion 10%", "Freeze"}));
    auto& player = *testSpoof();
    player = {};
    player.active = true;  // make the simulated window visible
    double now = util::now();
    bool managerOpen = false;
    auto frame = [&](Phase phase, int percent, double elapsed = .05) {
        testStartupState(phase, 500);
        now += elapsed;
        const bool idle = world::tick(now, managerOpen);
        assert(idle == (managerOpen && percent == 0));
        assert(testTime(3) == unsigned(percent));
    };
    auto choose = [&](int mode) { *pause.i = mode; pause.fn(); };

    frame(Phase::Ready, 100);
    *speed.f = .25f;
    choose(1);
    frame(Phase::Ready, 10);
    choose(2);
    frame(Phase::Ready, 0);
    ui::close();
    frame(Phase::Ready, 25);
    assert(*pause.i == 2 && *speed.f == .25f);
    ui::open();
    frame(Phase::Ready, 0);

    // Synchronous actions should release before executing. A worker job
    // must keep the simulation moving even after that grace period expires.
    const int noon = int(&named(time, "Noon 12:00") - ui::get(time).items.data());
    assert(ui::runRow(time, noon));
    assert(testTime(3) == 25);
    frame(Phase::Ready, 25);
    assert(!jobs::busy() && jobs::post("fixture", [] {}));
    frame(Phase::Ready, 25, 1.);
    jobs::runNext();
    frame(Phase::Ready, 0, 1.);
    ui::push(mangoTarget(mangoTarget(worldPage, "Mango Creator"), "Animations"));
    frame(Phase::Ready, 25);
    ui::pop();
    frame(Phase::Ready, 0);

    for (auto phase : {Phase::Dead, Phase::Missing, Phase::Inactive, Phase::Loading,
                       Phase::ScriptCam, Phase::Handoff, Phase::LuciaShot, Phase::FadeIn,
                       Phase::FadeOut, Phase::Black, Phase::Switch})
        frame(phase, 25);
    frame(Phase::NoPed, 100);
    frame(Phase::Ready, 0);
    frame(Phase::Teleport, 25);
    frame(Phase::Ready, 25, 2.);
    frame(Phase::Ready, 0, 1.);

    *legacy.i = 4;
    legacy.fn();
    assert(!*pause.i);
    frame(Phase::Ready, 50);
    choose(1);
    assert(!*legacy.i);
    frame(Phase::Ready, 10);
    choose(0);
    frame(Phase::Ready, 25);
    choose(2);
    frame(Phase::Ready, 0);
    named(settings, "Turn Everything Off").fn();
    assert(!*pause.i && testTime(3) == 100);
    frame(Phase::Ready, 100);

    // F11 is closed during a Manager session and Windows focus is elsewhere.
    ui::close();
    player.active = false;
    managerOpen = true;
    frame(Phase::Ready, 0);
    frame(Phase::Ready, 0, 10.);
    managerOpen = false;
    frame(Phase::Ready, 100);
    *speed.f = .25f;
    choose(1);
    managerOpen = true;
    frame(Phase::Ready, 0);
    for (auto phase : {Phase::Loading, Phase::Black, Phase::Switch, Phase::Dead, Phase::Teleport})
        frame(phase, 25);
    frame(Phase::Ready, 0, 3.);
    managerOpen = false;
    frame(Phase::Ready, 25);
    assert(*pause.i == 1 && *speed.f == .25f);
    player.active = true;
    ui::open();
    puts("PASS Manager pauses without F11 focus and restores normal and custom speed");
    named(settings, "Turn Everything Off").fn();
    frame(Phase::Ready, 100);
    player = {};
    testStartupState(Phase::Off, 0);
    puts("PASS Smart Pause restores speed on close, actions, transitions, previews and reset");
}
