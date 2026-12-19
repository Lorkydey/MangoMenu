#include "kerosene.h"
#include <algorithm>
namespace mx {
namespace {
struct Crew {Vehicle car;Ped driver;bool chauffeur=false;};
std::vector<Crew> fleet;
unsigned ticket=0;
int fleetSize=2,ride=0,hire=2,escortSpacing=14;
bool busy=false;double recheck=0;
void clear(Crew c){
 if(game::exists(c.driver)&&game::me()!=c.driver){
  Entity e=c.driver;game::deleteEntity(e);
 }
 if(game::exists(c.car)&&game::vehicle()!=c.car&&!VEHICLE::GET_PED_IN_VEHICLE_SEAT(c.car,-1).valid()){
  Entity e=c.car;game::deleteEntity(e);
 }
}
void command(Crew& c){
 if(c.chauffeur){
  if(!HUD::IS_WAYPOINT_ACTIVE()){TASK::CLEAR_PED_TASKS(c.driver,TRUE,FALSE);return;}
  TASK::TASK_VEHICLE_DRIVE_TO_COORD(c.driver,c.car,MAP::_GET_WAYPOINT_COORDS(),21.f,1,0,786603,6.f,-1.f);
 }else if(game::exists(game::vehicle())&&game::vehicle()!=c.car)TASK::TASK_VEHICLE_ESCORT(c.driver,c.car,game::vehicle(),-1,27.f,786603,float(escortSpacing));
}
void order(bool driver){
 if(busy||int(fleet.size())>=4)return util::notify("Dismiss convoy first");
 if(driver&&(game::vehicle().valid()||!HUD::IS_WAYPOINT_ACTIVE()))return util::notify("On foot, set a GPS waypoint first");
 if(!driver&&!game::vehicle().valid())return util::notify("Get into the lead vehicle");
 auto who=game::me();if(!game::exists(who))return;
 auto k=util::modelKey(ride==0?"schafter3":ride==1?"sultan":"stanier");
 unsigned gen=ticket;
 int count=driver?1:std::min(fleetSize,4-int(fleet.size()));
 busy=jobs::post("Dispatching",[=]{
  for(int n=0;n<count&&gen==ticket;++n){
   auto guard=bodyguards::driverModel(n);
   if(!guard||!game::modelIsPed(guard)||!game::modelIsVehicle(k)||game::me()!=who)break;
   bool loaded=game::loadModel(k,4000)&&game::loadModel(guard,4000);
   Crew c{};c.chauffeur=driver;
   auto p=game::offset(game::mover(),driver?4.f:0.f,driver?4.f:-10.f*float(fleet.size()+1),.6f);
   float h=game::heading(game::mover());
   bool made=loaded&&gen==ticket&&game::createVehicle(k,p,h,&c.car)&&game::createHelperPed(guard,p,h,&c.driver);
   game::releaseModel(k);game::releaseModel(guard);
   if(!made||game::me()!=who||gen!=ticket||!game::exists(c.car)||!game::exists(c.driver)){clear(c);break;}
   VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(c.car,TRUE,0,FALSE);
   VEHICLE::SET_VEHICLE_DOORS_LOCKED(c.car,1);
   PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(c.driver,TRUE);
   PED::SET_PED_INTO_VEHICLE(c.driver,c.car,-1);
   if(driver)PED::SET_PED_INTO_VEHICLE(who,c.car,0);
   WAIT(0);
   if(gen!=ticket||!game::exists(c.driver)||!game::exists(c.car)||VEHICLE::GET_PED_IN_VEHICLE_SEAT(c.car,-1)!=c.driver){clear(c);break;}
   command(c);fleet.push_back(c);
  }
  busy=false;
  if(gen==ticket)util::notify("%d / 4 crew cars",int(fleet.size()));
 });
}
}
int crewMenu(){
 int id=ui::create("Squad & Convoy");
 ui::get(id).integer("Bodyguards",&hire,1,6,1,"%d","Use the guard type, toughness and weapons under Hire.")
 .action("Deploy Squad","Spawn a squad with the current loadout.",[]{bodyguards::spawnSquad(hire);})
 .list("Crew Car",&ride,{"Schafter V12","Sultan","Stanier"},"For new crew vehicles.")
 .action("Personal Driver","Set a waypoint on foot. Ride in the passenger seat.",[]{order(true);})
 .integer("Escort Cars",&fleetSize,1,3,1,"%d","Four crew vehicles total.")
 .integer("Spacing",&escortSpacing,8,36,2,"%d m","Escort following distance.")
 .action("Send Convoy","Follow your current car.",[]{order(false);})
 .action("Update Orders","New GPS destination and spacing.",[]{for(auto& c:fleet)if(game::exists(c.car)&&game::exists(c.driver))command(c);})
 .action("Dismiss Vehicles","Keeps any car you occupy.",crewReset);
 return id;
}
void crewTick(double now){
 if(fleet.empty()||now<recheck)return;recheck=now+1;
 fleet.erase(std::remove_if(fleet.begin(),fleet.end(),[](Crew c){
  if(game::exists(c.car)&&game::exists(c.driver)&&!ENTITY::IS_ENTITY_DEAD(c.driver)&&
    VEHICLE::GET_PED_IN_VEHICLE_SEAT(c.car,-1)==c.driver&&(!c.chauffeur||game::vehicle()==c.car))return false;
  clear(c);return true;
 }),fleet.end());
}
void crewReset(){++ticket;for(auto& c:fleet)clear(c);fleet.clear();}
}
