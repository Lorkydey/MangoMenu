#include "../src/mango_tide.h"
#include "../src/mango_flood.h"
static void checkFlood(){
    using namespace tide::ocean;
    static Area sea[capacity]{};
    static Table table{};
    table.regions=sea;table.room=capacity;table.count=capacity-slots;
    Window area;
    assert(!area.cover(&table,0,0,5));
    table.ready=1;
    assert(!area.cover(&table,0,0,5));
    sea[1].sea=1;sea[1].flags=0x45;sea[1].right=512;sea[1].top=512;sea[1].z=.25f;
    sea[capacity-1].flags=123;
    table.grid[0]={-2,4,2,1};
    auto verifyGrid=[&]{
        assert(table.count==capacity-slots && sea[capacity-1].flags==123);
        assert(table.grid[0].size==2&&table.grid[0].high==4);
        for(int i=1;i<columns*rows;i++)assert(table.grid[i].size==0);
    };
#include "tide_bore.inc"
    table.count++;
    assert(!area.cover(&table,1810,1305,12));table.count--;
    for(auto at:{std::pair<float,float>{1810.f,1305.f},{2160.f,-275.f},{float(west),float(south)},{11263.f,17407.f}}){
        assert(area.cover(&table,at.first,at.second,12)&&area.owns(&table));
        auto current=table.grid[int((at.first-west)/span)*rows+int((at.second-south)/span)];
        assert(current.size==1&&current.first>=capacity-slots&&current.high==12.25f);
        auto box=sea[current.first];
        assert(box.left<=at.first&&box.right>at.first&&box.bottom<=at.second&&box.top>at.second);
        assert(box.flags==0x45&&box.sea==1);
        int n=0;
        for(auto tile:table.grid)if(tile.size==1)n++;
        assert(n==columns*rows);
    }
    assert(!area.cover(&table,NAN,0,10));verifyGrid();
    assert(area.cover(&table,1,1,3));
    assert(!area.cover(&table,1,1,0));verifyGrid();
    assert(area.cover(&table,1,1,5));table.grid[1]={1,2,2,1};
    assert(!area.cover(&table,10,10,50));
    assert(table.grid[38*rows+34].size==0);
    int preserved=0;
    for(int i=1;i<columns*rows;i++)if(table.grid[i].size){assert(table.grid[i].high==2);++preserved;table.grid[i]={};}
    assert(preserved==1);verifyGrid();
    puts("PASS city flood: 4080 shared wet tiles, map corners, restoration, incompatible and occupied tables");
}
extern "C" __declspec(dllimport) float testTide(int,unsigned=0);
static void checkTide(int area){
    checkFlood();
    using namespace tide::physics;
    for(int s=0;s<3;++s)for(int h:{3,18,64,180})for(int count:{1,2,3,4,5})for(int hold:{0,35,180}){
        Plan p{h,s,hold,12,count};
        assert(sample(p,p.retreat()).level<0 && std::abs(sample(p,p.crest()).level-h)<.01f);
        assert(sample(p,0).level==0 && sample(p,p.end()).stage==Stage::Off);
        for(int i=0;i<count;++i){
            assert(std::abs(sample(p,p.start(i)+p.surge()).level-p.top(i))<.01f);
            assert(std::abs(sample(p,p.start(i)).level-p.bottom(i))<.01f);
            assert(sample(p,p.start(i)+p.surge()*.5f).current()>.9f);
            if(i+1<count)assert(sample(p,p.start(i+1)-p.ebb()*.5f).current()<0);
        }
        float last=0;
        for(float t=0;t<p.end()+1;t+=.04f){
            auto f=sample(p,t);
            assert(f.level>=-9.001f && f.level<=h+.001f && std::abs(f.level-last)<2.1f);
            assert(f.level+lift(p,f)<h+.001f);
            last=f.level;
        }
    }
    for(float side:{-35000.f,-2048.f,0.f,2048.f,35000.f}){
        float x=front(0,side);
        for(int i=1;i<=2000;i++){
            const float u=i/2000.f,y=front(u,side);
            assert(std::isfinite(y)&&y<=x+.001f&&x-y<.55f);
            assert(std::abs(y-front(u,0))<=3.501f);
            x=y;
        }
        assert(front(0,side)-front(1,side)>919 && std::abs(front(.5f,side))<3.51f);
    }
    for(float reach:{480.f,21616.f,34816.f})for(int speed=0;speed<3;++speed){
        Plan distance{70,speed,35,12,1,reach};
        float impact=distance.retreat()+distance.approach()*.5f;
        auto at=[&](float t){return sample(distance,t);};
        assert(std::abs(front(at(impact),0))<.01f);
        assert(std::abs(front(at(impact+distance.crossing()),0)+reach)<.02f);
        float prev=0;
        for(float t=impact;t<impact+distance.crossing();t+=.05f){
            auto f=at(t);
            const float x=front(f,0);
            assert(x<=prev+.01f && prev-x<16.f && f.level<1 && lift(distance,f)>69);
            assert(f.velocity>0 && f.velocity<=315.f);
            prev=x;
        }
        for(float t:{impact,impact+distance.crossing()})
            assert(std::abs(at(t-.001f).velocity-at(t+.001f).velocity)<.6f);
        assert(at(distance.end()+1).stage==Stage::Off);
    }
    puts("PASS map crossing, held wall height, velocity and shoreline timing");
    Plan beach{70,1,35,12,1};
    auto face=sample(beach,beach.start(0)+beach.surge()*.3f);
    assert(lift(beach,face)>65 && face.level<1 && front(face.progress,0)>100);
    Plan plan;
    assert(sample(plan,NAN).level==0 && sample(plan,-1).level==0);
    assert(front(0,0)>70 && front(.86f,0)<-60 && front(.5f,25)>front(.5f,0));
    assert(flightLift(0,16,.1f)>0 && flightLift(0,180,4.f)<=2.81f && flightLift(30,18,.1f)==0);
    puts("PASS 180 tsunami plans, crest timing, backwash, surface and velocity limits");

    int id=mangoTarget(area,"Tsunami");
    ui::push(id);step();assert(testInBounds());
    auto water=named(id,"Tsunami");
    assert(named(id,"Go to Rooftop").fn && *named(id,"Flood Streets").b);
    assert(*named(id,"Cross Map").b);
    auto keep=named(id,"Keep Flooded");
    auto fx=named(id,"Breaking Foam");
    const auto moving=named(id,"Wave Front (Beta)");assert(moving.b && *moving.b);
    assert(water.b&&!*water.b&&!tide::active() && !*keep.b && *fx.b);
    auto count=named(id,"Waves"),peak=named(id,"Crest Height");
    assert(*count.i==1 && *peak.i==70 && named(id,"Water Renderer").value()=="Native");
    *count.i=3;*peak.i=64;
    testTide(0,1);
    *water.b=true;water.fn();assert(tide::active() && testTide(2)==12);
    int ms=0;
    auto advance=[&](int n){
        for(int i=0;i<n;++i){testTide(1,100);ms+=100;tide::tick(ms*.001);}
    };
    advance(70);assert(testTide(1)<-8);
    advance(int(std::round(plan.surge()*10)));assert(std::abs(testTide(1)-plan.top(0))<.01f);
    assert(testTide(5)>50 && testTide(5)<=250 && testTide(7)>95.f);
    advance(50);assert(std::abs(testTide(1)-plan.bottom(1))<.01f);
    advance(int(std::round(plan.surge()*10)));assert(std::abs(testTide(1)-plan.top(1))<.01f);
    advance(int(std::round((plan.ebb()+plan.surge())*10)));assert(std::abs(testTide(1)-64)<.01f && testTide(4)>1);
    // The global sea stops rising while the visible front crosses open water.
    int expectedWrites=0;
    float expectedLevel=0;
    for(int i=1;i<=ms/100;++i){
        float next=sample(plan,float(i*.1)).level;
        if(next!=expectedLevel)++expectedWrites;
        expectedLevel=next;
    }
    assert(expectedWrites<ms/100 && testTide(3)==expectedWrites);
    assert(named(id,"Local Surface").value()!="--");
    capture(L"Tsunami");
    *keep.b=true;advance(1450);assert(tide::active() && testTide(1)>54);
    assert(named(id,"Phase").value()=="Holding");
    *keep.b=false;advance(810);
    assert(!*water.b&&!tide::active() && testTide(1)==0 && testTide(2)==-1 && testTide(4)==1);
    auto before=testTide(5);
    testTide(6,1);
    *water.b=true;water.fn();advance(200);
    assert(named(id,"Local Surface").value()=="--" && testTide(5)==before);
    assert(tide::flightLift(0,.1f)==0);
    testTide(6,0);*moving.b=false;*fx.b=false;advance(120);assert(testTide(5)==before);
    *fx.b=true;*moving.b=true;
    named(id,"Restore Ocean").fn();
    assert(!*water.b && !tide::active() && testTide(1)==0 && testTide(2)==-1 && testTide(4)==1);
    *water.b=true;water.fn();testTide(1,50000);tide::tick(ms*.001);
    assert(tide::active() && testTide(1)>-.1f);
    advance(int(std::ceil(plan.end()*10)));
    assert(!tide::active() && testTide(1)==0 && testTide(2)==-1);
    auto writes=testTide(3);
    tide::recoverAfterReload();assert(testTide(3)==writes);
    for(const wchar_t* suffix:{L"+",L"+c"}){
        std::wstring tag=std::to_wstring(GetCurrentProcessId())+suffix;
        assert(SetEnvironmentVariableW(L"MANGOMENU_STORY_OCEAN_OWNER",tag.c_str()));
        tide::recoverAfterReload();++writes;
        assert(testTide(3)==writes && testTide(2)==-1 && testTide(4)==1);
        tide::recoverAfterReload();assert(testTide(3)==writes);
    }
    testTide(0,0);ui::pop();
    puts("PASS native tsunami ABI, progressive waves, moving foam, dry zones, hold, drain and hot reload");
}
