// Real FUN loop with synthetic game actions and the actual overlay draw list.
#include "parody.h"
extern "C" __declspec(dllimport) SpoofGame* testSpoof();
extern "C" __declspec(dllimport) bool testCopy(const wchar_t*);
extern "C" __declspec(dllimport) int testBanner();
extern "C" __declspec(dllimport) int testAdSheet(int);
static void checkParody() {
    auto toggle=[](const char* label){auto it=byName(label);*it.b=!*it.b;if(it.fn)it.fn();};
    auto& p=*testSpoof(); p={};p.active=true;
    auto stop=[](){byName("Stop All").fn();};
    auto enable=[](){assert(byName("Stop All").value()=="1 active");};
    double clock=util::now()+150;
    auto frame=[&](double dt=.06){
        testBegin();clock+=dt;p.fire=0;p.muted=0;
        fun::tick(clock);
    };
    auto key=[&](int k){
        ui::onKeyboard(k,1,0,FALSE,FALSE,FALSE,FALSE);step();frame(.25);
        ui::onKeyboard(k,1,0,FALSE,FALSE,TRUE,TRUE);step();frame();
    };
    auto empty=[](){return testStreet(26)==0;};
    auto shot=[](const wchar_t* name){
        assert(testInBounds());
        assert(testSave(name,1920,1080));
    };
    toggle("EA Mod"); enable();
    p.weapon=0x5DD5E66D;p.group=util::joaat("GROUP_RIFLE");
    frame();assert(empty() && !p.fire); // F11 gets first use of input
    ui::close();step();step();
    frame();frame(.45);
    assert(testCopy(L"Rifle Edition") && testCopy(L"$0.00") && p.fire && p.muted);
    shot(L"SpoofRifle.png");
    key(VK_BACK);assert(testCopy(L"Locked") && p.fire);
    p.weapon=0x5875B5DC;p.group=util::joaat("GROUP_PISTOL");
    frame();assert(!p.muted && !p.fire && empty());
    p.weapon=0x298D4E30;p.group=util::joaat("GROUP_RIFLE");
    frame();key(VK_RETURN);assert(!p.fire && testCopy(L"FREE TRIAL ACTIVE"));
    frame(60);assert(!p.fire && empty());
    frame(32);assert(p.fire);
    p.weapon=0x7115D13Au;p.group=util::joaat("GROUP_LAUNCHER");
    frame();frame(.5);assert(testCopy(L"Heavy Metal Pass") && p.fire);
    p.weapon=0;p.group=0;frame();assert(empty() && !p.fire);
    testCar(2);frame();assert(empty() && !p.muted); // honest ride
    p.stolen=true;testCar(3);frame();assert(empty() && !p.muted); // passenger
    testCar(2);frame();frame(.4);assert(p.muted==util::joaat("INPUT_VEH_ACCELERATE"));
    assert(testCopy(L"Grand Theft Auto"));shot(L"SpoofJoyride.png");
    p.speed=12;frame();assert(!p.muted);
    p.speed=0;key(VK_RETURN);assert(!p.muted);
    frame(4);assert(empty() && !p.muted);
    testCar(0);p.stolen=false;frame();
    p.pressed=util::joaat("INPUT_JUMP");frame();assert(testCopy(L"Jump Pass") && p.muted==p.pressed);
    p.pressed=0;frame(.45);key(VK_BACK);assert(empty());
    frame(1);testCar(2);
    p.pressed=util::joaat("INPUT_VEH_HORN");frame();assert(testCopy(L"Honk Pack"));
    p.pressed=0;testCar(0);
    toggle("EA Mod");toggle("EA Mod");
    testCar(1);p.jacking=true;frame();p.jacking=false;testCar(2);frame();
    assert(testCopy(L"Grand Theft Auto") && p.muted);
    testCar(0);frame();assert(!p.muted && empty());
    toggle("EA Mod");frame();assert(empty() && !p.muted);
    toggle("Mobile Ads");enable();frame();assert(empty());
    ui::settings.cleanMode=true;frame(4);assert(empty());
    ui::settings.cleanMode=false;
    // The full 16-card deck, one edge at a time. Capture the four shapes.
    for(int i=0;i<16;++i){
        frame(i==0?3.5:40.);frame(.65);
        constexpr int edges[]={1,4,2,3};
        assert(testBanner()==edges[i%4] && testInBounds() && !p.muted && !p.fire);
        assert(testAdSheet(i));
        if(i<4)shot((std::wstring(L"SpoofAd")+std::to_wstring(i)+L".png").c_str());
        if(i==1)key(VK_BACK);else frame(7);
        assert(empty());
    }
    assert(testAdSheet(16));shot(L"SpoofCollection.png");
    frame(41);frame(.5);assert(testBanner()==1);
    toggle("EA Mod");p.weapon=0x298D4E30;p.group=util::joaat("GROUP_RIFLE");
    frame();frame(.45);assert(p.fire && testCopy(L"Rifle Edition") && !testCopy(L"SPOOF"));
    ui::settings.cleanMode=true;frame();assert(!p.fire && !p.muted && empty());
    ui::settings.cleanMode=false;frame();assert(p.fire);
    testStreet(10,1);frame();assert(empty() && !p.fire);
    testStreet(10,0);frame();assert(p.fire);
    stop();frame();assert(!p.fire && !p.muted && empty());
    assert(!*byName("EA Mod").b && !*byName("Mobile Ads").b);
    p={};ui::open();step();
    puts("PASS EA trials, refusal, expiry, pistol, stolen vs personal car, 16 spoofs on four edges, arbitration and reset");
}
