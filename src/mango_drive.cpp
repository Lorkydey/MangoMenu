#include "kerosene.h"
#include <algorithm>
#include <cmath>
namespace mx {
namespace {
struct Pose{float t;Vector3 at,rot;};
struct Run{uint64_t model=0;std::vector<Pose> frames;};
Run recording,best;
Vector3 start{},finish{};bool hasStart=false,hasFinish=false,timing=false,armed=false,replay=false;
double t0=0,nextFrame=0,ghostStart=0;size_t cursor=0;
unsigned generation=0;Vehicle racer{},ghost{},lamps{};
int drift=0,lights=0,glow=0;
float slide=1,steer=1,neon=1,speed=1;
double previous=0;
void clearGhost(){
 ++generation;replay=false;
 if(game::exists(ghost)){
  if(!VEHICLE::GET_PED_IN_VEHICLE_SEAT(ghost,-1).valid()){Entity e=ghost;game::deleteEntity(e);}
  else {ENTITY::FREEZE_ENTITY_POSITION(ghost,FALSE);ENTITY::SET_ENTITY_COLLISION(ghost,TRUE,TRUE,FALSE);ENTITY::SET_ENTITY_ALPHA(ghost,255,FALSE);}
 }
 ghost={};
}
void stopRace(){
 timing=armed=false;clearGhost();recording={};racer={};
}
void lightsOff(){if(game::exists(lamps)){VEHICLE::SET_VEHICLE_LIGHTS(lamps,0);VEHICLE::SET_VEHICLE_FULLBEAM(lamps,FALSE);}lamps={};}
void lamp(){auto car=game::vehicle();lightsOff();if(!lights||!game::exists(car)){lights=0;return;}
 lamps=car;VEHICLE::SET_VEHICLE_LIGHTS(car,lights==1?1:2);VEHICLE::SET_VEHICLE_FULLBEAM(car,lights==3);
}
void turn(int slot,bool open){
 auto v=game::vehicle();if(!game::exists(v))return util::notify("Get in first");
 if(open)VEHICLE::SET_VEHICLE_DOOR_OPEN(v,slot,FALSE,FALSE);
 else VEHICLE::SET_VEHICLE_DOOR_SHUT(v,slot,FALSE);
}
void prepareGhost(bool race){
 clearGhost();if(best.frames.size()<2)return;
 auto ticket=generation;
 jobs::post("Preparing ghost",[ticket,race]{
  if(ticket!=generation)return;
  auto first=best.frames.front();auto model=best.model;
  if(!game::modelIsVehicle(model)||!game::loadModel(model,4000)){game::releaseModel(model);return util::notify("Ghost unavailable");}
  Vehicle v{};auto at=first.at;at.z-=12;
  bool ok=game::createVehicle(model,at,0,&v);game::releaseModel(model);
  if(!ok||!game::exists(v))return util::notify("Ghost unavailable");
  if(ticket!=generation){Entity e=v;game::deleteEntity(e);return;}
  ghost=v;ENTITY::FREEZE_ENTITY_POSITION(v,TRUE);ENTITY::SET_ENTITY_COLLISION(v,FALSE,FALSE,FALSE);
  ENTITY::SET_ENTITY_ALPHA(v,96,FALSE);ENTITY::SET_ENTITY_INVINCIBLE(v,TRUE);
  VEHICLE::SET_VEHICLE_DOORS_LOCKED(v,2);
  game::teleport(v,first.at);cursor=0;
  if(!race){ghostStart=util::now();replay=true;}
 });
}
void begin(double now,Vehicle v){
 racer=v;recording={game::modelOf(v),{}};timing=true;t0=nextFrame=ghostStart=now;armed=false;cursor=0;
 replay=game::exists(ghost);util::notify("GO");
}
void playGhost(double now){
 if(!replay||!game::exists(ghost))return;
 float t=float(now-ghostStart)*(timing?1:speed);auto& f=best.frames;
 while(cursor+1<f.size()&&f[cursor+1].t<=t)cursor++;
 if(cursor+1>=f.size()){clearGhost();return;}
 auto a=f[cursor],b=f[cursor+1];float k=std::clamp((t-a.t)/std::max(.0001f,b.t-a.t),0.f,1.f);
 auto lerp=[=](float x,float y){return x+(y-x)*k;};
 auto rot=[=](float x,float y){return x+std::remainder(y-x,game::rotIsDegrees()?360.f:6.2831853f)*k;};
 auto p=game::vec(lerp(a.at.x,b.at.x),lerp(a.at.y,b.at.y),lerp(a.at.z,b.at.z));
 ENTITY::SET_ENTITY_COORDS_NO_OFFSET(ghost,p,FALSE,FALSE,FALSE,0);
 ENTITY::SET_ENTITY_ROTATION(ghost,game::vec(rot(a.rot.x,b.rot.x),rot(a.rot.y,b.rot.y),rot(a.rot.z,b.rot.z)),2,FALSE);
}
void raceTick(double now,Vehicle car){
 playGhost(now);if(!timing&&!armed)return;
 if(!game::exists(car)||!game::driverSeat()||(timing&&racer!=car)){stopRace();return util::notify("Trial stopped");}
 auto p=game::coords(car);float ds=game::dist(start,p),df=game::dist(finish,p);
 if(armed&&ds<7&&(!best.model||ghost.valid()||!jobs::busy()))begin(now,car);
 float elapsed=float(now-t0);
 if(!ui::hidden())ui::text(armed?util::fmt("START   %.0f m",ds):util::fmt("%.2f s    /    %.0f m",elapsed,df),.5f,.085f,.020f,0xFFFFFFFF,1);
 if(!timing)return;
 bool complete=elapsed>1&&df<8;
 if(now>=nextFrame||complete){
  if(elapsed>600||recording.frames.size()>=15000)return stopRace();
  recording.frames.push_back({elapsed,p,ENTITY::GET_ENTITY_ROTATION(car,2)});nextFrame=now+.04;
 }
 if(complete){
  bool pb=best.frames.empty()||elapsed<best.frames.back().t;
  if(pb)best=std::move(recording);
  stopRace();util::notify(pb?"Personal best  %.2f s":"Finish  %.2f s",elapsed);
 }
}
void setGate(bool first){
 if(!game::me().valid())return;stopRace();best={};
 auto pos=game::coords(game::mover());if(first){start=pos;hasStart=true;}else{finish=pos;hasFinish=true;}
 util::notify(first?"Start placed":"Finish placed");
}
void driveAssist(Vehicle car,double now,float dt){
 if(glow&&game::nativeOk(0xF206D80B2D261FB3ull)){
  float a=glow==1?float(fmod(now*2,6.2831853)):glow==2?3.3f:5.7f;
  auto col=[=](float x){return int(128+127*cosf(a+x));};
  Vector3 lo,hi;vehicles::bodyBounds(car,lo,hi);
  for(float f:{-.65f,0.f,.65f})GRAPHICS::DRAW_LIGHT_WITH_RANGE(game::offset(car,0,hi.y*f,-.72f*std::abs(lo.z)),col(0),col(-2.0944f),col(2.0944f),2.1f,neon*2.f);
 }
 if(!drift||dt<=0||dt>.15||!game::driverSeat()||ui::isOpen()||ENTITY::IS_ENTITY_IN_AIR(car)||ENTITY::IS_ENTITY_IN_WATER(car))return;
 auto vel=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,car,FALSE);
 auto fwd=ENTITY::GET_ENTITY_FORWARD_VECTOR(car);
 float f=vel.x*fwd.x+vel.y*fwd.y;
 float side=vel.x*fwd.y-vel.y*fwd.x;
 if(f<4||f>95)return;
 util::Pad pad{};util::padState(&pad);
 float input=std::clamp(float(ui::keyDown('D'))-float(ui::keyDown('A')||ui::keyDown('Q'))+pad.lx/32767.f,-1.f,1.f);
 float desired=std::abs(input)<.12f?0.f:-input*std::min(17.f,f*.48f)*slide*(drift==1?.5f:drift==2?1.f:1.45f);
 float impulse=std::clamp(desired-side,-9.f,9.f)*std::min(.6f,dt*steer*2.f);
 float scale=std::min(1.f,std::hypot(f,side)/std::max(.1f,std::hypot(f,side+impulse)));
 ENTITY::SET_ENTITY_VELOCITY(car,game::vec((vel.x+fwd.y*impulse)*scale,(vel.y-fwd.x*impulse)*scale,vel.z));
}
}
int driveMenu(){
 int id=ui::create("Driving"),doors=ui::create("Doors"),seats=ui::create("Seats"),trial=ui::create("Time Trial"),handling=ui::create("Handling");
 auto engine=vengine::build(),windows=vwindows::build();
 for(auto i:{doors,seats,trial,id})ui::get(i).remember=false;
 const char* names[]={"Front Left","Rear Left","Front Right","Rear Right","Hood","Trunk"};
 for(int i=0;i<6;i++)ui::get(doors).action(names[i],"Enter opens. Space closes.",[i]{turn(i,true);}).right([i]{turn(i,false);},"Close");
 for(int k=-1;k<=2;++k)ui::get(seats).action(k<0?"Driver":k==0?"Front Passenger":k==1?"Rear Left":"Rear Right","Move to a free seat.",[k]{
  auto v=game::vehicle();if(!game::exists(v)||!VEHICLE::IS_VEHICLE_SEAT_FREE(v,k))return util::notify("Seat unavailable");
  PED::SET_PED_INTO_VEHICLE(game::me(),v,k);
 });
 ui::get(trial).action("Set Start","At your current position. Clears this track's best.",[]{setGate(true);})
 .action("Set Finish","At least 25 m from start.",[]{setGate(false);})
 .action("Race Ghost","Drive within 7 m of start. Max 10 minutes.",[]{
   if(!hasStart||!hasFinish||game::dist(start,finish)<25)return util::notify("Set two gates at least 25 m apart");
   if(!game::driverSeat())return util::notify("Drive a car first");
   stopRace();armed=true;if(!best.frames.empty())prepareGhost(true);ui::close();
 }).val([]{return best.frames.empty()?std::string("First lap"):util::fmt("%.2fs",best.frames.back().t);})
 .action("Replay Best","Play the fastest run as a ghost.",[]{if(best.frames.empty())return util::notify("Finish a trial first");stopRace();prepareGhost(false);})
 .real("Replay Speed",&speed,.25f,2,.25f,"%.2fx","Change before playback.")
 .action("Stop","End race or replay.",stopRace);
 ui::get(handling).list("Drift Mode",&drift,{"Off","Street","Circuit","Slide"},"Steering-driven lateral slip. Use on the road.")
 .real("Slip",&slide,.25f,1.5f,.05f,"%.2f","Target slide angle.")
 .real("Response",&steer,.25f,2,.05f,"%.2f","How quickly the car changes direction.");
 ui::get(id).link("Handling",handling,"Drift tuning, grip and power.").link("Time Trial",trial,"Record a run and race it.")
 .link("Engine",engine,"Ignition and repair.").link("Doors",doors,"Hood and trunk included.")
 .link("Windows",windows,"Raise or lower.").link("Seats",seats,"Change seats.")
 .list("Headlights",&lights,{"Auto","Off","Low","High"},"Current vehicle.",lamp)
 .list("Neon",&glow,{"Off","RGB Wave","Ice","Sunset"},"Dynamic underbody lights.")
 .real("Brightness",&neon,.25f,3,.25f,"%.2f","Neon intensity.");
 return id;
}
void driveTick(double now){
 if(!glow&&!drift&&!lights&&!timing&&!armed&&!replay){previous=now;return;}
 auto v=game::vehicle();
 if(lights&&v!=lamps){lightsOff();lights=0;}
 if((drift||glow)&&game::exists(v))driveAssist(v,now,float(now-previous));previous=now;raceTick(now,v);
}
void driveReset(){drift=lights=glow=0;lightsOff();stopRace();}
}
