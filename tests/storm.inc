#include "../src/mango_storm.h"
#include <cassert>
#include <cstdio>
void checkStorm(){
    using namespace storm::motion;
    const Vehicle car{100,1},mine{101,1};
    const Ped player{200,1},driver{202,1};
    struct TestRoad {
        Ped driver{};
        Vehicle stop{};
        bool dry=true,parkedCar=false,empty=false,approved=true;
        Vector3 direction{0,1,0},velocity{};
        int writes=0,checks=0;
        bool reserved(Vehicle v){return v==stop;}
        Ped driverSeat(Vehicle){return driver;}
        bool emptyAmbient(Vehicle){return empty;}
        bool parked(Vehicle){return parkedCar;}
        bool grounded(Vehicle){return dry;}
        bool allowed(Vehicle v,Ped p){
            ++checks;
            return approved&&v.valid()&&p.valid()&&p==driver;
        }
        Vector3 forward(Vehicle){return direction;}
        void apply(Vehicle,float speed,Vector3 target){
            assert(std::abs(speed-length(target))<.001f);
            velocity=target;++writes;
        }
    } road;
    road.driver=driver;
    auto drive=[&](int speed=500){return forceTraffic(road,car,mine,player,speed);};
    auto funnel=[&]{return eligibleCar(road,car,mine,player,Effect::funnel);};
    assert(drive()&&road.writes==1&&road.checks==1&&std::abs(road.velocity.y*3.6f-500.f)<.001f);
    road.velocity={0,0,0}; // AI brakes at a light on the very next frame.
    road.direction={-3,4,0};
    assert(drive()&&road.writes==2&&std::abs(road.velocity.x*3.6f+300.f)<.001f&&
           std::abs(road.velocity.y*3.6f-400.f)<.001f);
    road.direction={0,4,3};
    assert(drive(100)&&std::abs(road.velocity.z*3.6f-60.f)<.001f);
    assert(drive(999)&&std::abs(length(road.velocity)*3.6f-500.f)<.001f);
    assert(road.checks==4);
    assert(!forceTraffic(road,mine,mine,player,500));
    assert(!eligibleCar(road,mine,mine,player,Effect::funnel));
    road.driver=player;assert(!drive()&&!funnel());
    road.driver=driver;
    road.stop=car;assert(!drive()&&!funnel()&&road.checks==4);
    road.stop={};
    // A car already in the funnel must be released when it becomes a
    // police target or its driver/passengers fail the shared policy.
    assert(funnel());
    road.dry=false;assert(!drive()&&funnel());
    road.stop=car;assert(!funnel());
    road.stop={};road.dry=true;
    road.approved=false;assert(!drive()&&!funnel());
    road.approved=true;assert(funnel());
    road.parkedCar=true;assert(!drive());road.parkedCar=false;
    road.driver={};assert(!drive()&&!funnel());
    road.empty=true;assert(!drive()&&funnel());
    road.stop=car;assert(!funnel());
    road.stop={};road.driver=driver;
    road.approved=false;assert(!drive()&&!funnel()); // no empty fallback on a protected driver
    road.approved=true;road.direction={};assert(!drive()&&road.writes==4);
    assert(energy(0)==0 && energy(3)>0 && energy(3)<1 && energy(30)==1 && energy(48)==0);
    puts("PASS storm instant traffic, driver safeguards and tornado lifecycle");
}
