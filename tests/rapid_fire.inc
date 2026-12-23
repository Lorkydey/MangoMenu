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
    p.weapon=0x5875B5DCu;p.group=util::joaat("GROUP_PISTOL");
    const unsigned attack=util::joaat("INPUT_ATTACK");
    double clock=util::now()+250.;
    auto frame=[&](bool shooting,double dt=1./120.){
        const int before=testStreet(27);
        testBegin();testStreet(1,shooting);clock+=dt;
        p.gameMs+=unsigned(dt*1000.+.5);
        fun::tick(clock);weapons::tick(clock);
        const int added=testStreet(27)-before;
        assert(added>=0 && added<=6);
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
    assert(p.primed==1);
    assert(testStreet(28) && testStreet(29)>0 && !*ammo.b && !*clip.b);
    assert(frame(false,.5)==1); // No deferred salvo on the frames after a stall.
    assert(frame(false,.001)<=1 && frame(false,.001)<=1);
    assert(frame(false,.04)>=3);
    p.pressed=0;
    assert(!frame(true,.1) && !frame(false,.1)); // Stale shooting flag on release.
    p.pressed=attack;
    assert(!frame(false,.1));
    // Shot before input, input dropout, real release, transition through
    // pause and loss of player control must never bank extra shots.
    p.pressed=0;
    assert(!frame(true));
    p.pressed=attack;
    assert(frame(false,.04)==1);
    p.pressed=0;assert(!frame(false,.12) && !frame(false,.12));
    assert(!frame(true)); // First shot seen before any input at all.
    p.pressed=attack;assert(frame(false,.04)==1);
    p.pressed=0;
    assert(!frame(false,.04));
    p.pressed=attack;
    assert(frame(false,.04)==1);
    assert(!frame(false,0) && !frame(false,.04));
    p.ready=true;
    assert(frame(false,.06)==1); // Holding through an unseen shot pulse.
    p.inactive=true;assert(!frame(true));p.inactive=false;
    p.background=true;assert(!frame(true));p.background=false;
    p.ready=false;
    assert(!frame(false,.04));
    for (auto h : {0xD1882243u,0xF2FB85F4u}) {
        p.weapon=h;p.group=util::joaat("GROUP_HEAVY");
        assert(!frame(false));
        const int lmg=sustained();
        assert(lmg>=89 && lmg<=91);
        int slow=0;
        for(int i=0;i<15;++i)slow+=frame(false,1./15.);
        assert(slow==90);
    }
    assert(p.primed==3);
    p.weapon=0x1FEF3CBDu;p.group=util::joaat("GROUP_LAUNCHER");
    const int heavy=sustained();
    assert(heavy>=14 && heavy<=16);
    int heavySlow=0;
    for (int i=0;i<20;++i) heavySlow+=frame(false,1./20.);
    assert(heavySlow>=14 && heavySlow<=16);
    for (auto h : {0x7115D13Au,0x9A605B86u,0x5DDF8E20u}) {
        p.weapon=h;
        assert(sustained()==15);
    }
    p.seated=true;
    assert(!frame(true) && !frame(true,.1)); // RT / foot attack is not drive-by fire.
    p.pressed=util::joaat("INPUT_VEH_ACCELERATE");
    assert(!frame(true));
    for(auto button:{"INPUT_VEH_ATTACK","INPUT_VEH_CAR_ATTACK","INPUT_VEH_BOAT_ATTACK"}){
        p.pressed=util::joaat(button);
        assert(frame(true,.12)==1);
        p.pressed=0;assert(!frame(false,.1));
    }
    p.seated=false;p.pressed=attack;
    for(auto group:{"GROUP_MELEE","GROUP_HELD","GROUP_THROWN","GROUP_SPORTS","GROUP_UNARMED"}){
        p.weapon=100;p.group=util::joaat(group);
        assert(!frame(true,.1) && !testStreet(28));
    }
    p.weapon=0x5875B5DCu;p.group=util::joaat("GROUP_PISTOL");
    assert(frame(true)==1 && testStreet(28));
    puts("PASS Rapid Fire missed inputs, LMGs, launchers, vehicle bindings, pause, weapon changes and empty clip");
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
