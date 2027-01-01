#include "../src/mango_world.h"
#include "../src/mango_traffic.h"
#include "cast.inc"
#include "storm.inc"
#include "tide.inc"
#include "traffic_scene.h"
extern "C" __declspec(dllimport) TrafficScene* testTrafficScene();
static void checkLoadedTraffic(int area){
    auto& t=*testTrafficScene();
    t={};t.road=util::modelKey("sultan");t.air=util::modelKey("lazer");t.active=true;
    auto& fast=named(area,"Extreme Traffic");
    auto& speed=named(area,"Traffic Speed");
    auto run=[&]{t.time+=33;storm::tick(t.time*.001);assert(t.made==t.destroyed);};
    storm::reset();assert(*speed.i==500);
    run();assert(!t.queries);
    *fast.b=true;fast.fn();run();
    assert(t.queries==1&&t.writes[0]==1);
    for(int i=1;i<=11;++i)assert(!t.writes[i]&&!t.wheels[i]);
    for(int i=12;i<t.count;++i)
        assert(t.writes[i]==1&&t.wheels[i]==1&&std::abs(t.speed[i]-500.f)<.01f);
    ++t.count;t.lateDriver=true;t.owned=95;run();
    assert(t.writes[96]==1&&t.writes[4]==1&&t.writes[95]==1&&t.writes[1]==1);
    assert(std::abs(t.speed[96]-500.f)<.01f&&t.writes[0]==2);
    *speed.i=275;run();
    assert(std::abs(t.speed[96]-275.f)<.01f);
    t.empty=true;run();assert(t.writes[111]==1&&t.writes[96]==2);
    t.empty=false;t.badCount=true;run();assert(t.writes[111]==2&&t.writes[0]==5);
    t.paused=true;run();assert(t.queries==5);
    t.paused=false;t.badCount=false;t.count=32;run();
    assert(t.writes[96]==2&&t.writes[0]==6);
    *fast.b=false;fast.fn();run();assert(t.queries==6&&t.writes[0]==6);
    storm::reset();t={};
    puts("PASS Extreme Traffic scene, 97th spawn, driver arrival, player switch, model filters, fallback and stop");
}

static void checkPlayground(){
    checkCast();checkStorm();
    using streettraffic::pairAllowed;
    assert(pairAllowed(6,6) && pairAllowed(5,1) && pairAllowed(3,5));
    for(unsigned group:{0u,7u,8u,99u})
        assert(!pairAllowed(group,5) && !pairAllowed(5,group) && !pairAllowed(group,group));
    assert(!pairAllowed(5,6)&&!pairAllowed(6,5));
    const Ped guard{100,2},ordinary{200,2};
    auto seated=[&](int i){return i==1?ordinary:i==3?guard:Ped{};};
    auto ok=[&](Ped p){return p!=guard;};
    assert(streettraffic::passengers(0,0,seated,ok));
    assert(streettraffic::passengers(1,3,seated,ok));
    assert(!streettraffic::passengers(2,4,seated,ok));
    assert(!streettraffic::passengers(2,3,seated,ok));
    assert(!streettraffic::passengers(1,17,seated,ok));
    puts("PASS traffic population pairs and protected passengers");
    assert(ui::isOpen() && ui::currentMenu()==0);
    const int funPage=mangoTarget(0,"FUN");
    const int area=mangoTarget(funPage,"Playground");
    const int community=mangoTarget(funPage,"Mango Community");
    assert(area>0 && community==mangoTarget(mangoTarget(0,"Quick Access"),"Workshop"));
    assert(!ui::get(area).remember);
    ui::push(funPage);ui::push(area);
    capture(L"Playground");assert(testInBounds());
    for(auto& row:ui::get(area).items)
        for(const auto* old:{"Traffic Snake","Florida Man Mode","NPC Uber","Police Bodycam","The Floor Is Water","Giant Mode","Vehicle Fusion","Rewind Time","Rewind Now","Rewind Length","NPC Copycat"})
            assert(row.key!=old);
    for(int i=0;i<ui::menuCount();++i)assert(ui::get(i).image!="mx_copy");
    for(const char* item:{"Extreme Traffic","Tornado","Tsunami","NPC Possession","LSPDFR"}){
        auto row=named(area,item);
        if(row.b){assert(!*row.b);continue;}
        assert(row.target>0 && !ui::get(row.target).remember);
        ui::push(row.target);step();assert(testInBounds() && !ui::get(row.target).items.empty());ui::pop();
    }
    checkLoadedTraffic(area);
    checkTide(area);
    const int police=mangoTarget(area,"LSPDFR");
    assert(named(police,"On Duty").b && !*named(police,"On Duty").b);
    assert(named(police,"Backup").fn && named(police,"Traffic Stop").fn);
    assert(!*named(police,"First Person").b);
    ui::push(police);capture(L"Patrol");assert(testInBounds());
    int fleet=mangoTarget(police,"Patrol Vehicles");
    ui::push(fleet);step();
    assert(named(fleet,"Police Stanier").fn && named(fleet,"Police Buffalo").fn);
    assert(named(fleet,"Police Granger").mangoImage=="cars/granger");
    named(fleet,"Police Stanier").fn();assert(!jobs::busy());
    ui::pop();ui::pop();
    puts("PASS patrol vehicle kits, previews and off-duty guard");
    auto& enabled=named(mangoTarget(area,"Tsunami"),"Tsunami");
    assert(!*enabled.b);*enabled.b=true;enabled.fn();
    auto& fast=named(area,"Extreme Traffic");
    *fast.b=true;
    assert(named(funPage,"Playground").value()=="2 active" && named(funPage,"Stop All").value()=="2 active");
    named(area,"Stop All").fn();
    assert(named(funPage,"Playground").value().empty() && named(funPage,"Stop All").value()=="0 active");
    assert(!*enabled.b && !*fast.b && !jobs::busy());
    ui::pop();ui::pop();
    puts("PASS Playground five entry points, default off and cleanup");

    auto token=[](const char* title,int votes){
        return std::string("format=MANGO1\ntype=challenge\ntitle=")+title+"\nauthor=Offline\nevent=Hot Feet\nvotes="+std::to_string(votes)+"\n";
    };
    assert(util::writeFile(util::dataDir()+L"community_cache.txt",token("First pack",7)+"---\n"+token("Popular pack",13)+
        "---\nformat=MANGO1\ntype=form\nauthor=Offline\ntitle=Air time\nmodel=a_c_parrot_01\n"));
    ui::push(community);
    assert(named(community,"Refresh GitHub").value()=="Cached");
    auto order=named(community,"Order");
    *order.i=1;order.fn();step();
    assert(ui::get(community).items[6].key=="Popular pack");
    *order.i=0;order.fn();
    auto category=named(community,"Category");
    *category.i=1;category.fn();step();
    assert(ui::get(community).items.size()==7);
    *category.i=0;category.fn();step();
    capture(L"Community");assert(testInBounds());
    auto form=named(community,"Air time");form.fn();ui::push(form.target);
    assert(named(form.target,"Try Form").fn && named(form.target,"Character").value()=="a_c_parrot_01");ui::pop();
    int exports=mangoTarget(community,"Share Preset");
    ui::push(exports);
    assert(named(exports,"Current Transformation").fn);
    named(exports,"Hot Feet").fn();ui::pop();
    auto local=mangoTarget(community,"Local Packs");ui::push(local);
    auto card=named(local,"Hot Feet");card.fn();ui::push(card.target);
    auto share=mangoTarget(card.target,"Submit Creation");ui::push(share);
    assert(releases::communityOpens==0);
    named(share,"Open GitHub Draft").fn();assert(releases::communityOpens==1);
    ui::pop();ui::pop();ui::pop();
    util::Ini chaos;chaos.set("interval","5");chaos.set("switches","11000");
    assert(!mx::loadChaos(chaos));chaos.set("interval","45");assert(mx::chaosPreset(chaos));
    chaos.set("switches","1100X");assert(!mx::loadChaos(chaos));
    card=named(community,"Rush Hour");card.fn();ui::push(card.target);
    assert(named(card.target,"Round").value()=="15 s");
    ui::pop();ui::pop();
    assert(ui::currentMenu()==0 && ui::isOpen() && !jobs::busy());
    puts("PASS Community cached rankings, filters, import, challenge export, draft and chaos validation");
    const int trials=mangoTarget(funPage,"Challenges");
    const int make=mangoTarget(trials,"Custom Challenge");
    assert(make==mangoTarget(exports,"Custom Challenge"));
    ui::push(make);capture(L"ChallengeBuilder");assert(testInBounds());
    assert(*named(make,"Duration").i==60 && named(make,"Save Challenge").fn);
    ui::pop();
    util::Ini c;c.set("event","Hot Feet");assert(mx::challengePreset(c));
    c.set("duration","620");assert(!mx::loadChallenge(c));
    c.set("duration","90");c.set("modifiers","1x");assert(!mx::loadChallenge(c));
    c.set("modifiers","11");
    const int chaosPage=mangoTarget(funPage,"Chaos Mode");
    auto& roll=named(funPage,"Chaos Roulette");
    assert(roll.b && !*roll.b && roll.fn && !roll.remember);
    assert(roll.b==named(chaosPage,"Chaos Mode").b);
    assert(*named(chaosPage,"Seconds").i==30 && *named(chaosPage,"Show Countdown").b);
    assert(named(chaosPage,"Next Event").fn);
    *roll.b=true;roll.fn();
    assert(mx::rouletteOn());
    ui::push(chaosPage);capture(L"ChaosRoulette");assert(testInBounds());ui::pop();
    named(chaosPage,"Next Event").fn();
    *roll.b=false;roll.fn();
    assert(!mx::rouletteOn());
    puts("PASS Chaos Roulette toggle, settings, skip, 30 second default, layout and stop");
    auto drivers=named(chaosPage,"Angry Drivers").b,gravity=named(chaosPage,"Reverse Gravity").b,hot=named(chaosPage,"Floor Is Lava").b;
    *drivers=true;
    assert(mx::loadChallenge(c) && *drivers && *gravity && *hot && !ui::isOpen());
    named(trials,"End Challenge").fn();
    assert(*drivers && !*gravity && !*hot);
    *drivers=false;ui::open();
    assert(ui::currentMenu()==0);
    puts("PASS custom challenge validation, timer, modifiers and preserving existing effects");
}
