// Drive the live FUN and Weapons loops in their normal order against the offline bridge.
static void checkRapidFire() {
    auto rapid=byName("Insanely Rapid Fire");
    auto stop=byName("Stop All");
    assert(rapid.type==ui::Type::Toggle && rapid.b && !*rapid.b);
    ui::push(mangoTarget(mangoTarget(0,"Weapons"),"Ammo"));
    auto ammo=byName("Infinite Ammo"),clip=byName("No Reload");
    ui::pop();
    assert(!*ammo.b && !*clip.b);
    auto toggle=[](ui::Item row){*row.b=!*row.b;if(row.fn)row.fn();};
    auto& p=*testSpoof();p={};p.active=true;
    p.weapon=0x857A5CD9u;p.group=util::joaat("GROUP_PISTOL");
    const unsigned attack=util::joaat("INPUT_ATTACK");
    double clock=util::now()+250.;
    auto frame=[&](bool shooting,double dt=1./120.){
        const int before=testStreet(27);
        testBegin();testStreet(1,shooting);clock+=dt;
        fun::tick(clock);weapons::tick(clock);
        const int added=testStreet(27)-before;
        assert(added>=0 && added<=4);
        return added;
    };
    auto sustained=[&]{
        // A semi-automatic weapon reports a single shot, then only the held control.
        frame(true);
        int shots=0;
        for(int i=0;i<120;++i)shots+=frame(false);
        return shots;
    };
    p.pressed=attack;
    toggle(rapid);
    assert(stop.value()=="1 active" && ui::isOpen());
    assert(!frame(true) && !frame(true,.1)); // Menu owns input.
    ui::close();step();step();
    assert(!frame(false,.1)); // A held control alone cannot start a burst.
    const int pistol=sustained();
    assert(pistol>=89 && pistol<=91);
    int lowFps=0;
    for (int i=0;i<24;++i) lowFps+=frame(false,1./24.);
    assert(lowFps>=89 && lowFps<=91);
    assert(testStreet(28) && testStreet(29)>0 && !*ammo.b && !*clip.b);
    frame(false,.5); // No deferred salvo on the frames after a stall.
    assert(frame(false,.001)<=1 && frame(false,.001)<=1);
    p.pressed=0;
    assert(!frame(true,.1) && !frame(false,.1)); // Stale shooting flag on release.
    p.pressed=attack;
    assert(!frame(false,.1));
    p.weapon=0xFFE8A461u;p.group=util::joaat("GROUP_HEAVY");
    const int heavy=sustained();
    assert(heavy>=14 && heavy<=16);
    int heavySlow=0;
    for (int i=0;i<20;++i) heavySlow+=frame(false,1./20.);
    assert(heavySlow>=14 && heavySlow<=16);
    toggle(rapid);
    const int filled=testStreet(29);
    assert(!frame(true,.5) && !frame(true,.5));
    assert(!testStreet(28) && testStreet(29)==filled && stop.value()=="0 active");

    // User-selected ammo options must survive ending a FUN effect.
    toggle(ammo);toggle(clip);toggle(rapid);
    frame(true,.5);
    stop.fn();
    assert(!*rapid.b && stop.value()=="0 active" && !frame(true,.5));
    assert(*ammo.b && *clip.b && testStreet(28) && testStreet(29)>filled);
    toggle(ammo);toggle(clip);
    assert(!frame(false) && !testStreet(28));
    p={};ui::open();step();
    puts("PASS Insanely Rapid Fire, semi-auto hold, release, pistol and heavy rates, stall cap, ammo and Stop All");
}
