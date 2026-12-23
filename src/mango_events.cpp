#include "kerosene.h"
#include "mango_world.h"
#include "mango_share.h"
#include <algorithm>
#include <random>
#include <cmath>
namespace mx {
namespace {
int toys=-1,challenge=-1;
bool chaos=false,votes=false,lava=false,reverse=false,angry=false,tiny=false,randomCars=false,budget=false;
double nextSwap=0,nextLava=0,nextRage=0,nextLift=0,nextChoice=0,nextVote=0,deadline=0,spentAt=0;
int interval=30,remaining=0,kind=-1,result=0,roundId=0,picks[3]{},ballots[3]{},lastChoice=-1;
std::mt19937 rng{std::random_device{}()};
const char* events[]={"Black Hole","Zombie Mode","Gravity Gun","Fire Trail","Tornado","Earthquake","Low-Gravity Cars","Freeze Gun","Reverse Gravity","Angry Drivers","Floor Is Lava","Random Car","Budget Cut"};
std::vector<Ped> chased;
bool* owned=nullptr;std::function<void()> changed;
unsigned swapToken=0;Vehicle swapCar{};bool swapping=false;
int tinyCam=-1;
void cameraOff(){
 if(tinyCam>=0){CAM::SET_CAM_ACTIVE(tinyCam,FALSE);CAM::RENDER_SCRIPT_CAMS(FALSE,FALSE,0,TRUE,FALSE,0);CAM::DESTROY_CAM(tinyCam,FALSE);tinyCam=-1;}
}
void mini(){
 if(!tiny){cameraOff();return;}
 if(spooner::active()||freecam::active()){tiny=false;cameraOff();return;}
 if(tinyCam<0){
  util::Ini cfg;cfg.load(util::dataDir()+L"settings.ini");
  uint32_t hash=uint32_t(strtoul(cfg.get("freecam_cam_hash","0").c_str(),nullptr,0));
  if(!hash||(tinyCam=CAM::CREATE_CAMERA(hash,FALSE))<0){tiny=false;return util::notify("Use detached freecam once first");}
  CAM::SET_CAM_ACTIVE(tinyCam,TRUE);CAM::RENDER_SCRIPT_CAMS(TRUE,FALSE,0,TRUE,FALSE,0);
 }
 auto p=game::coords(game::mover());p.z+=46;p.y-=22;
 CAM::SET_CAM_COORD(tinyCam,p,FALSE);CAM::SET_CAM_FOV(tinyCam,31.f);
 CAM::SET_CAM_ROT(tinyCam,game::vec(game::rotIsDegrees()?-64.4f:-1.124f,0,0),2,FALSE);
}
void calm(){
 for(auto d:chased)if(game::exists(d)&&d!=game::me()&&game::streetEntity(d))TASK::CLEAR_PED_TASKS(d,TRUE,FALSE);
 chased.clear();
}
void releaseSwap(){
 if(game::exists(swapCar)){
  if(swapCar!=game::vehicle()&&!VEHICLE::GET_PED_IN_VEHICLE_SEAT(swapCar,-1).valid()){Entity e=swapCar;game::deleteEntity(e);}
  else{Entity e=swapCar;ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&e));}
 }
 swapCar={};
}
void swap(){
 if(swapping||jobs::busy()||!game::driverSeat())return;
 static const char* cars[]={"emerus","sultan","stanier","tempesta","schafter3","thrax","furia"};
 unsigned gen=swapToken;auto key=util::modelKey(cars[rng()%std::size(cars)]);auto v=game::vehicle();swapping=true;
 jobs::post("Car roulette",[=]{
  bool ok=game::loadModel(key,3000);Vehicle other{};
  if(ok&&gen==swapToken&&game::vehicle()==v&&game::driverSeat())ok=game::createVehicle(key,game::offset(v,0,8,1),game::heading(v),&other);
  game::releaseModel(key);swapping=false;
  if(!ok||!game::exists(other)||gen!=swapToken||game::vehicle()!=v||!game::driverSeat()){
   if(game::exists(other)){Entity e=other;game::deleteEntity(e);}return;
  }
  auto vel=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,v,FALSE);
  VEHICLE::SET_VEHICLE_DOORS_LOCKED(other,1);PED::SET_PED_INTO_VEHICLE(game::me(),other,-1);
  ENTITY::SET_ENTITY_VELOCITY(other,vel);vnokey::watch(other);releaseSwap();swapCar=other;
 });
}
void expire(){
 if(owned&&*owned){*owned=false;if(changed)changed();}
 owned=nullptr;changed={};lastChoice=-1;
}
void apply(int choice){
 expire();lastChoice=choice;
 bool* modes[]={&reverse,&angry,&lava,&randomCars,&budget};
 bool* on=nullptr;
 if(choice>=8&&choice<=12)on=modes[choice-8];
 else if(choice>=0&&choice<8)for(auto& it:ui::get(toys).items)if(it.key==events[choice]&&it.b){on=it.b;changed=it.fn;break;}
 if(on&&!*on){owned=on;*on=true;if(changed)changed();}
}
void round(double now){
 roundId=(roundId+1)%999999;nextChoice=now+interval;nextVote=0;
 for(int i=0;i<3;i++){ballots[i]=0;do picks[i]=int(rng()%std::size(events));while(std::find(picks,picks+i,picks[i])!=picks+i);}
 if(votes)util::writeFileSoon(util::dataDir()+L"chaos_round.txt",util::fmt("%d|%s|%s|%s\n",roundId,events[picks[0]],events[picks[1]],events[picks[2]]));
}
void chaosTick(double now){
 if(!chaos){if(nextChoice){expire();nextChoice=0;}return;}
 if(!nextChoice){apply(int(rng()%std::size(events)));round(now);}
 if(votes&&now>=nextVote){
  nextVote=now+.6;util::Ini f;
  if(f.load(util::dataDir()+L"chaos_votes.ini")&&f.geti("round",-1)==roundId)
   for(int i=0;i<3;++i)ballots[i]=std::clamp(f.geti(std::to_string(i+1),0),0,1000000);
 }
 if(now>=nextChoice){
  int i=int(rng()%3);if(votes)for(int j=0;j<3;++j)if(ballots[j]>ballots[i])i=j;
  apply(picks[i]);round(now);
 }
 if(!ui::hidden()&&lastChoice>=0){
  ui::text(util::fmt("%s   %.0fs",events[lastChoice],nextChoice-now),.5f,.037f,.017f,ui::accent(),1);
  if(votes)for(int i=0;i<3;i++)ui::text(util::fmt("%d  %s   %d",i+1,events[picks[i]],ballots[i]),.35f+i*.15f,.063f,.012f,0xFFFFFFFF,1);
 }
}
constexpr const char* objectives[]={"Hot Feet","Car Roulette","Last 50 Credits","Survive Chaos"};
int editor=-1,objective=0,length=60;
bool chase=false,lowGravity=false;
struct ChallengeChanges {
 bool main=false,drivers=false,gravity=false;
} temporary;
bool& challengeFlag(int id){
 if(id==0)return lava;
 if(id==1)return randomCars;
 if(id==2)return budget;
 return chaos;
}
void endChallenge(bool won){
 if(kind<0)return;
 if(temporary.main){
  challengeFlag(kind)=false;
  if(kind==3){expire();nextChoice=0;}
  if(kind==1){++swapToken;nextSwap=0;releaseSwap();}
  if(kind==2)remaining=0;
 }
 if(temporary.drivers){angry=false;calm();}
 if(temporary.gravity)reverse=false;
 temporary={};
 kind=-1;deadline=0;util::notify(won?"Challenge complete":"Challenge stopped");
}
void playChallenge(int id,int seconds=60,bool drivers=false,bool gravity=false){
 endChallenge(false);kind=id;
 temporary={!challengeFlag(id),drivers&&!angry,gravity&&!reverse};
 challengeFlag(id)=true;
 if(kind==2&&temporary.main)remaining=0;
 if(drivers)angry=true;
 if(gravity)reverse=true;
 deadline=util::now()+seconds;ui::close();
}
File draftChallenge(){
 File f;f.set("event",objectives[std::clamp(objective,0,3)]);f.seti("duration",length);
 f.set("modifiers",std::string(chase?"1":"0")+(lowGravity?"1":"0"));
 return f;
}
}
int challengeEditor(){return editor;}
bool challengePreset(const File& f){
 const auto event=f.get("event"),s=f.get("duration","60"),flags=f.get("modifiers","00");
 if(s.empty()||s.size()>3||s.find_first_not_of("0123456789")!=s.npos||
    flags.size()!=2||flags.find_first_not_of("01")!=flags.npos)return false;
 const int n=std::atoi(s.c_str());
 return n>=15&&n<=600&&n%15==0&&std::find(std::begin(objectives),std::end(objectives),event)!=std::end(objectives);
}
bool loadChallenge(const File& f){
 if(!challengePreset(f))return false;
 const auto flags=f.get("modifiers","00");
 int id=int(std::find(std::begin(objectives),std::end(objectives),f.get("event"))-std::begin(objectives));
 if(id==1 && !game::driverSeat()){util::notify("Drive a car first");return false;}
 playChallenge(id,std::atoi(f.get("duration","60").c_str()),flags[0]=='1',flags[1]=='1');
 return true;
}
bool chaosPreset(const File& f){
 const auto sec=f.get("interval"),flags=f.get("switches");
 if(sec.empty()||sec.size()>3||sec.find_first_not_of("0123456789")!=sec.npos)return false;
 int n=std::atoi(sec.c_str());
 return n>=10 && n<=120 && n%5==0 && flags.size()==5 && flags.find_first_not_of("01")==flags.npos;
}
void exportChaos(ui::Menu& m){
 m.action("Chaos Setup","Save the timer, traffic, gravity, lava, car swaps and budget.",[]{
  File f;
  f.seti("interval",interval);
  std::string bits;for(bool flag:{angry,reverse,lava,randomCars,budget})bits+=flag?'1':'0';
  f.set("switches",bits);
  ui::textInput("Chaos name","My chaos",[f](const std::string& name){
   if(!name.empty())pack(f,"chaos",name);
  });
 });
}
bool loadChaos(const File& f){
 if(!chaosPreset(f))return false;
 endChallenge(false);expire();calm();
 auto bits=f.get("switches");interval=f.geti("interval",30);
 angry=bits[0]=='1';reverse=bits[1]=='1';lava=bits[2]=='1';randomCars=bits[3]=='1';budget=bits[4]=='1';
 ++swapToken;releaseSwap();remaining=0;nextChoice=nextSwap=nextLava=nextLift=nextRage=0;
 chaos=true;
 return true;
}
int challenges(){
 challenge=ui::create("Challenges","mx_challenges");
 editor=ui::create("Custom Challenge","mx_trial_builder");
 ui::get(editor).remember=false;
 ui::get(editor)
 .list("Objective",&objective,std::vector<std::string>(std::begin(objectives),std::end(objectives)),
       "Survive lava, stay behind the wheel, keep your credits or face random effects.").noSave()
 .integer("Duration",&length,15,600,15,"%d s","How long you need to survive.").noSave()
 .toggle("Angry Drivers",&chase,"Nearby drivers give chase.").noSave()
 .toggle("Reverse Gravity",&lowGravity,"Lift surrounding traffic.").noSave()
 .action("Play","Start with these rules.",[]{loadChallenge(draftChallenge());})
 .action("Save Challenge","Save to Mango Community > Local Packs.",[]{
  auto f=draftChallenge();
  ui::textInput("Challenge name",f.get("event")+" "+std::to_string(length)+"s",[f](auto name){
   if(!name.empty())pack(f,"challenge",name);
  });
 });
 auto& m=ui::get(challenge);m.remember=false;
 m.action("Hot Feet","Survive the floor for 60 s.",[]{playChallenge(0);})
 .action("Car Roulette","Stay behind the wheel for 60 s.",[]{if(game::driverSeat())playChallenge(1);else util::notify("Drive a car first");})
 .action("Last 50 Credits","Sprinting, firing and driving cost credits. Last 60 s.",[]{playChallenge(2);})
 .action("Survive Chaos","Stay alive for one minute.",[]{playChallenge(3);})
 .link("Custom Challenge",editor,"Pick a timer and extra hazards. Play or share your rules.")
 .action("End Challenge","Keep playing normally.",[]{endChallenge(false);});
 return challenge;
}
void addFun(int page){
 const int playgroundPage=playground::build();
 toys=sandbox::buildMenu();
 int id=ui::create("Chaos Mode","mx_chaos");
 auto& m=ui::get(id);m.remember=false;
 m.toggle("Chaos Mode",&chaos,"One random effect per round.",[]{if(!chaos){expire();nextChoice=0;}})
 .integer("Seconds",&interval,10,120,5,"%d","Next round length.")
 .toggle("Stream Votes",&votes,"Local file input. Three choices per round.",[]{expire();nextChoice=0;})
 .toggle("Angry Drivers",&angry,"Nearby drivers give chase.")
 .toggle("Reverse Gravity",&reverse,"Lift street vehicles.")
 .toggle("Floor Is Lava",&lava,"Stay off the ground.")
 .toggle("Tiny World",&tiny,"Miniature overhead camera. Use freecam once first.")
 .toggle("Random Car",&randomCars,"New vehicle every 15 seconds while driving.")
 .toggle("Budget Cut",&budget,"50 pretend credits. No actual cash is spent.");
 auto& root=ui::get(page);
 root.link("Playground",playgroundPage,"Tsunami, LSPDFR, Extreme Traffic and more.")
 .val([]{int n=playground::activeCount();return n?util::fmt("%d active",n):std::string{};})
 .link("Chaos Mode",id,"Random events and viewer votes.").link("Sandbox",toys,"Gravity gun, zombies and black hole.")
 .link("Challenges",challenge,"One minute to survive.");
 auto end=std::find_if(root.items.begin(),root.items.end(),[](auto& row){return row.key=="Stop All";});
 if(end!=root.items.end())std::rotate(end,end+1,root.items.end());
}
void funReset(){
 playground::reset();
 endChallenge(false);expire();chaos=reverse=lava=randomCars=angry=tiny=budget=false;
 nextChoice=nextSwap=0;remaining=0;cameraOff();calm();++swapToken;releaseSwap();sandbox::reset();
}
void funTick(double now){
 playground::tick(now);
 auto player=game::me();
 if(!chaos&&!nextChoice&&!tiny&&tinyCam<0&&kind<0&&!angry&&chased.empty()&&!reverse&&!lava&&!randomCars&&!nextSwap&&!budget&&!remaining)return;
 if(!game::exists(player)){if(tinyCam>=0)cameraOff();return;}
 if(kind>=0){
  if(ENTITY::IS_ENTITY_DEAD(player)||(kind==1&&!game::driverSeat()))endChallenge(false);
  else if(now>deadline)endChallenge(true);
  else if(!ui::hidden())ui::text(util::fmt("Challenge   %.0fs",deadline-now),.5f,.91f,.016f,0xFFFFFFFF,1);
 }
 chaosTick(now);if(tiny||tinyCam>=0)mini();
 if(!angry&&!chased.empty())calm();
 if(angry&&now>=nextRage)chased.erase(std::remove_if(chased.begin(),chased.end(),[](auto p){return !game::exists(p)||ENTITY::IS_ENTITY_DEAD(p);}),chased.end());
 if(!randomCars&&nextSwap){++swapToken;nextSwap=0;releaseSwap();}
 if(randomCars&&game::driverSeat()){if(!nextSwap)nextSwap=now+15;if(now>nextSwap&&!jobs::busy()){nextSwap=now+15;swap();}}
 if(!budget)remaining=0;
 if(budget){
  if(!remaining){remaining=50;spentAt=now;}
  if(now-spentAt>.5){
   spentAt=now;
   remaining-=PED::IS_PED_SHOOTING(player)?4:game::driverSeat()?2:TASK::IS_PED_SPRINTING(player)?1:0;
   if(remaining<=0){budget=false;if(kind==2)endChallenge(false);util::notify("Budget exhausted");}
  }
  if(!ui::hidden())ui::text(util::fmt("Credits   %d",remaining),.84f,.14f,.014f,ui::accent(),1);
 }
 if(lava&&now>=nextLava){
  nextLava=now+.9;
  if(PED::IS_PED_ON_FOOT(player)&&!ENTITY::IS_ENTITY_IN_AIR(player)&&!ENTITY::IS_ENTITY_IN_WATER(player))PED::APPLY_DAMAGE_TO_PED(player,8,0,Entity{},FALSE,0);
 }
 if((angry&&now>=nextRage)||(reverse&&now>=nextLift)){
  auto cars=game::nearbyVehicles(50,16);
  for(auto& c:cars){
   if(c==game::vehicle()||!game::streetEntity(c)||game::spawnedByKerosene(c))continue;
   if(reverse&&now>=nextLift){
    auto v=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,c,FALSE);
    ENTITY::SET_ENTITY_VELOCITY(c,game::vec(v.x,v.y,std::min(16.f,v.z+4)));
   }
   if(angry&&now>=nextRage&&chased.size()<6){
    auto d=VEHICLE::GET_PED_IN_VEHICLE_SEAT(c,-1);
    if(game::exists(d)&&game::streetEntity(d)&&!bodyguards::isBodyguard(d)&&std::find(chased.begin(),chased.end(),d)==chased.end()){
     TASK::TASK_VEHICLE_MISSION_PED_TARGET(d,c,player,6,24,786603,2,5,FALSE);chased.push_back(d);
    }
   }
  }
  if(now>=nextRage)nextRage=now+3;nextLift=now+.18;
 }
}
}
