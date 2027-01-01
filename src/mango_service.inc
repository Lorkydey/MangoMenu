// Included by vehsaved.cpp in vsaved. Keeps service cars separate from the spawner's auto-delete queue.
namespace {
const phonesdk::App mechanic("mango_mechanic");
unsigned serviceToken=0;
Vehicle rental{},previousCar{};
Ped customer{};
Vector3 pickup{};
int previousSeat=-2,choice=0;
bool pendingService=false;
double lastPoll=0;
void park(){
 openGarage();auto car=game::vehicle();if(!game::exists(car))return util::notify("Park from inside your car");
 if(!linked(car))favoriteCurrent();
 auto id=linked(car);if(!id)return;
 auto p=game::coords(car);util::Ini f;auto file=util::dataDir()+L"parking.ini";
 f.load(file);f.set(std::to_string(id),util::fmt("%016llX %.4f %.4f %.4f %.5f",garage[id].key,p.x,p.y,p.z,game::heading(car)));
 if(f.save(file,"# Mango parking positions\n"))util::notify("Parking location saved");
}
void finishDrive(){
 ++serviceToken;pendingService=false;
 if(!rental.valid())return;
 bool same=customer==game::me()&&game::exists(customer)&&!ENTITY::IS_ENTITY_DEAD(customer);
 if(same&&(game::vehicle()==rental||!game::vehicle().valid())){
  if(game::exists(previousCar)&&previousSeat>=-1&&VEHICLE::IS_VEHICLE_SEAT_FREE(previousCar,previousSeat))
   PED::SET_PED_INTO_VEHICLE(customer,previousCar,previousSeat);
  else if(!game::vehicle().valid())game::teleport(customer,pickup);
 }
 if(game::exists(rental)){
  if(!VEHICLE::GET_PED_IN_VEHICLE_SEAT(rental,-1).valid()&&game::vehicle()!=rental){Entity e=rental;game::deleteEntity(e);}
  else if(same&&game::vehicle()==rental){util::notify("Step out, then select Return Test Car");return;}
 }
 rental={};customer={};previousCar={};
}
void deliver(int id,bool parked,bool trial){
 if(pendingService||rental.valid())return util::notify("Finish the current request first");
 if(!garage.count(id)||!game::exists(game::me()))return;
 auto me=game::me();auto s=garage.at(id);
 auto p=game::offset(me,4.5f,6.f,.5f);float heading=game::heading(me);
 if(parked){
  util::Ini file;file.load(util::dataDir()+L"parking.ini");unsigned long long key=0;
  auto raw=file.get(std::to_string(id));
  if(sscanf(raw.c_str(),"%llx %f %f %f %f",&key,&p.x,&p.y,&p.z,&heading)!=5||key!=s.key||
     !std::isfinite(p.x+p.y+p.z+heading)||game::dist(p,game::coords(me))>180)return util::notify("Save a parking spot and get within 180 m");
 }
 for(auto b:bindings)if(!trial&&b.id==id&&game::exists(b.car)&&game::modelOf(b.car)==s.key){
  if(game::vehicle()==b.car||VEHICLE::GET_PED_IN_VEHICLE_SEAT(b.car,-1).valid())return util::notify("Vehicle in use");
  game::teleport(b.car,p);ENTITY::SET_ENTITY_HEADING(b.car,heading);VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(b.car,TRUE,0,FALSE);
  return util::notify("Vehicle recalled");
 }
 auto ticket=++serviceToken;
 pendingService=jobs::post("Mechanic",[=]{
  if(ticket!=serviceToken)return;
  Vehicle car{};
  bool ready=game::modelIsVehicle(s.key)&&game::loadModel(s.key,4000);
  bool ok=ready&&ticket==serviceToken&&game::createVehicle(s.key,p,heading,&car);game::releaseModel(s.key);
  if(ok)restore(car,s);
  if(ticket==serviceToken)pendingService=false;
  if(!ok||ticket!=serviceToken||!game::exists(car)||game::me()!=me||!game::exists(me)||!garage.count(id)||s.key!=garage[id].key){
   if(game::exists(car)){Entity e=car;game::deleteEntity(e);}return util::notify("Delivery cancelled");
  }
  VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(car,TRUE,0,FALSE);
  VEHICLE::SET_VEHICLE_DOORS_LOCKED(car,1);vnokey::watch(car);
  if(trial){
   customer=me;pickup=game::coords(me);previousCar=game::vehicle();previousSeat=-2;
   if(game::exists(previousCar))for(int k=-1;k<=6;k++)if(VEHICLE::GET_PED_IN_VEHICLE_SEAT(previousCar,k)==me)previousSeat=k;
   rental=car;PED::SET_PED_INTO_VEHICLE(me,car,-1);ui::close();util::notify("Test drive / Return via Personal Garage");
  }else{
   bindCar(id,car);util::notify("%s delivered",s.name.c_str());
   if(ui::notificationsEnabled())mechanic.notifyFrom("Now","Mechanic","Your ride is ready.");
  }
 });
}
}
int personal(){
 int id=ui::create("Personal Garage","mx_garage");
 ui::get(id).remember=false;
 ui::get(id).rebuild=[](ui::Menu& m){
  openGarage();
  m.action("Park Here","Save this car and its location.",park)
   .link("Favorite Vehicles",favoriteMenu(),"Add or remove builds.");
  if(rental.valid())m.action("Return Test Car","Step out to return on foot.",[]{finishDrive();ui::refresh();});
  for(auto& [slot,s]:garage){
   int k=slot;
   m.action(s.name,"Enter delivers. Space starts a test drive.",[k]{deliver(k,false,false);})
    .right([k]{deliver(k,false,true);},"Test Drive");
   m.items.back().storeRow=true;vshop::studio(m.items.back(),s.key,s.slots);
   m.action("At Parking Spot","Recall within 180 m.",[k]{deliver(k,true,false);});
  }
 };
 return id;
}
void serviceTick(double now){
 if(now<lastPoll)return;lastPoll=now+.2;
 static uint32_t rev=1;static std::string displayed;static int lastId=0;
 if(!mechanic.open()){lastId=0;displayed.clear();return;}
 openGarage();
 if(!garage.count(choice))choice=garage.empty()?0:garage.begin()->first;
 auto command=mechanic.poll(rev);
 if(command==0||command==1){
  auto i=garage.find(choice);
  if(i!=garage.end()){
   if(command==0){if(i==garage.begin())i=garage.end();--i;}
   else if(++i==garage.end())i=garage.begin();
   choice=i->first;
  }
 }else if(command==2&&choice&&choice==lastId)deliver(choice,false,false);
 else if(command==3)park();
 auto label=choice&&garage.count(choice)?garage.at(choice).name.substr(0,22):std::string("No favorites");
 if(displayed!=label||lastId!=choice){
  if(mechanic.view(++rev,{"Garage",label,"Prev","Next","Deliver","Park"})){displayed=label;lastId=choice;}
 }
}
void serviceReset(){finishDrive();}
