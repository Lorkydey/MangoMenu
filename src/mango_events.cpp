#include "kerosene.h"
#include "mango_world.h"
#include "mango_manager.h"
#include "mango_share.h"
#include "mango_physgun.h"
#include "mango_chaos_deck.h"
#include "mango_chaos_street.h"
#include "mango_chaos_rider.h"
#include "mango_chaos_hud.h"
#include <algorithm>
#include <random>
#include <cmath>
namespace mx {
namespace {
int toys=-1,challenge=-1;
bool chaos=false,votes=false,lava=false,reverse=false,angry=false,tiny=false,randomCars=false,budget=false;
double nextSwap=0,nextLava=0,nextRage=0,nextLift=0,nextVote=0,deadline=0,spentAt=0;
int interval=30,remaining=0,kind=-1,roundId=0,ballots[3]{},lastChoice=-1;
std::mt19937 rng{std::random_device{}()};
std::vector<Ped> chased;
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
 for(auto d:chased)if(game::exists(d)&&d!=game::me()&&streettraffic::civilian(d))TASK::CLEAR_PED_TASKS(d,TRUE,FALSE);
 chased.clear();
}
void releaseSwap(){
 if(game::exists(swapCar)){
  if(swapCar!=game::vehicle()&&!VEHICLE::GET_PED_IN_VEHICLE_SEAT(swapCar,-1).valid()&&
     !VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(swapCar)){Entity e=swapCar;game::deleteEntity(e);}
  else{Entity e=swapCar;ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&e));}
 }
 swapCar={};
}
bool canSwap(){
 const auto v=game::vehicle();
 return game::exists(v)&&game::driverSeat()&&
        (!game::nativeOk(0x9FEA8FB799F9C643ull)||!AITRANSPORT::IS_PED_EXITING_TRANSPORT(game::me(),v))&&
        !VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(v)&&
        (!ENTITY::IS_ENTITY_A_MISSION_ENTITY(v)||game::spawnedByKerosene(v));
}
void swap(){
 if(swapping||jobs::busy()||!canSwap())return;
 static const char* cars[]={"emerus","sultan","stanier","tempesta","schafter3","thrax","furia"};
 unsigned gen=swapToken;auto key=util::modelKey(cars[rng()%std::size(cars)]);auto v=game::vehicle();swapping=true;
 if(!jobs::post("Car roulette",[=]{
  bool ok=game::loadModel(key,3000);Vehicle other{};
  if(ok&&gen==swapToken&&game::vehicle()==v&&canSwap())ok=game::createVehicle(key,game::offset(v,0,8,1),game::heading(v),&other);
  game::releaseModel(key);swapping=false;
  if(!ok||!game::exists(other)||gen!=swapToken||game::vehicle()!=v||!canSwap()){
   if(game::exists(other)){Entity e=other;game::deleteEntity(e);}return;
  }
  auto vel=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,v,FALSE);
  VEHICLE::SET_VEHICLE_DOORS_LOCKED(other,1);PED::SET_PED_INTO_VEHICLE(game::me(),other,-1);
  ENTITY::SET_ENTITY_VELOCITY(other,vel);vnokey::watch(other);releaseSwap();swapCar=other;
 }))swapping=false;
}
// Manual effects and temporary round effects have separate lifetimes. Exporting
// a pack, leaving a round and using Stop All must never save a random outcome.
constexpr int streetStart=int(std::size(roulette::standard));
constexpr int riderStart=streetStart+int(std::size(chaosstreet::names));
constexpr int cardCount=riderStart+int(std::size(chaosrider::names));
using Deck=roulette::Deck<cardCount>;
Deck deck;
roulette::Clock timer;
unsigned effects=0;
double nextPulse=0,lastSuccess=0,pulseStart=0;
float duration=30.f;
bool display=true,forcedNext=false;
std::array<int,3> candidates{-1,-1,-1};
const char* title(int i){
 if(i<0||i>=cardCount)return "Waiting for gameplay";
 if(i<streetStart)return roulette::standard[i].name;
 if(i<riderStart)return chaosstreet::names[i-streetStart];
 return chaosrider::names[i-riderStart];
}
void expire(){
 using namespace roulette;
 sandbox::setRound(0);
 if((effects&Drivers)&&!angry)calm();
 if((effects&Swaps)&&!randomCars){++swapToken;nextSwap=0;releaseSwap();}
 if((effects&Budget)&&!budget)remaining=0;
 effects=0;lastChoice=-1;
}
void stopRolls(){
 expire();timer={};deck={};forcedNext=false;
 candidates.fill(-1);nextVote=0;
}
bool readyForRoll(Ped player){
 return game::exists(player)&&!ENTITY::IS_ENTITY_DEAD(player)&&CAM::IS_GAMEPLAY_CAM_RENDERING()&&
     !teleport::busy()&&!freecam::active()&&!spooner::active()&&!wardrobe::fittingCamera()&&
     !noclip::active()&&!STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()&&!CAM::IS_SCREEN_FADED_OUT()&&
     !CAM::IS_SCREEN_FADING_OUT()&&!tiny&&(!game::nativeOk(0x93551A734004CA67ull)||
      PLAYER::IS_PLAYER_PLAYING(game::player()));
}
// Scan the street once per group, not once per candidate on every frame.
Deck::Set available(){
 using namespace roulette;
 Deck::Set valid;
 const Ped me=game::me();
 const bool driving=chaosrider::eligible(0);
 const bool walking=chaosrider::eligible(chaosrider::Hops);
 const bool cars=!physgun::active()&&chaosstreet::eligible(0);
 const bool crowd=!physgun::active()&&chaosstreet::eligible(7);
 const bool armed=!physgun::active()&&walking&&game::nativeOk(0xF5C1568E3496F097ull)&&WEAPON::IS_PED_ARMED(me,6);
 for(int i=0;i<streetStart;++i){
  auto f=standard[i].flags;
  if((f&Lift)&&reverse || (f&Drivers)&&angry || (f&Lava)&&lava ||
     (f&Budget)&&budget || (f&Swaps)&&randomCars)continue;
  if((f&(Freeze|Floating))&&!armed)continue;
  if((f&(Punch|Lava))&&!walking)continue;
  if((f&Swaps)&&(!driving||!canSwap()))continue;
  if((f&Zombies)&&!crowd)continue;
  if((f&(Drivers|Lift))&&!cars)continue;
  if((f&LightCars)&&!(cars||driving))continue;
  if((f&(Field|Invert))&&!crowd&&!cars)continue;
  if(physgun::active()&&(f&(Hole|Field|Punch|Invert|Twister|LightCars|Quake)))continue;
  if(sandbox::canRoll(f))valid.set(i);
 }
 for(int i=streetStart;i<riderStart;++i)if(i-streetStart<7?cars:crowd)valid.set(i);
 for(int i=riderStart;i<cardCount;++i)
  if((i-riderStart<chaosrider::Hops?driving:walking)&&chaosrider::eligible(i-riderStart))valid.set(i);
 return valid;
}
void apply(int choice){
 lastChoice=choice;
 if(choice<0)return;
 effects=choice<streetStart?roulette::standard[choice].flags:0;
 if(effects&roulette::Drivers)nextRage=0;
 if(effects&roulette::Lift)nextLift=0;
 if(effects&roulette::Lava)nextLava=0;
 if(effects&roulette::Swaps)nextSwap=0;
 if(effects&roulette::Budget)remaining=0;
 sandbox::setRound(effects);
 nextPulse=pulseStart=lastSuccess=timer.elapsed;
}
void round(double now){
 expire();
 duration=float(interval);
 timer.elapsed=0;forcedNext=false;
 auto valid=available();
 const int choice=deck.draw(valid,rng,candidates,votes?ballots:nullptr);
 if(choice<0){timer.pause();return;}
 apply(choice);
 roundId=roundId%999999+1;
 nextVote=now+.6;
 std::fill_n(ballots,3,0);
 candidates=deck.ballot(valid,rng);
 if(votes&&candidates[2]>=0)
  util::writeFileSoon(util::dataDir()+L"chaos_round.txt",util::fmt("%d|%s|%s|%s\n",roundId,
      title(candidates[0]),title(candidates[1]),title(candidates[2])));
 util::log("Chaos Roulette #%d: %s (%d s)",roundId,title(choice),int(duration));
}
void chaosTick(double now){
 if(!chaos){if(lastChoice>=0)stopRolls();return;}
 if(!readyForRoll(game::me())){
  if(lastChoice>=0)expire();
  candidates.fill(-1);timer.pause();
  return;
 }
 if(lastChoice<0 && ui::isOpen())return;
 bool hasTime=game::nativeOk(0x582C0998B0981713ull);
 timer.advance(now,hasTime?uint32_t(MISC::GET_GAME_TIMER()):0,hasTime);
 if(votes&&candidates[2]>=0&&now>=nextVote){
  nextVote=now+.6;util::Ini f;
  if(f.load(util::dataDir()+L"chaos_votes.ini")&&f.geti("round",-1)==roundId)
   for(int i=0;i<3;i++)ballots[i]=std::clamp(f.geti(std::to_string(i+1),0),0,1000000);
 }
 if(lastChoice<0||forcedNext||timer.elapsed+1e-8>=duration)round(now);
 if(lastChoice<0)return;
 if(timer.elapsed>=nextPulse){
  nextPulse=timer.elapsed+.28;
  bool active=true;
  const double t=timer.elapsed-pulseStart;
  if(lastChoice>=riderStart)active=chaosrider::pulse(lastChoice-riderStart,t);
  else if(lastChoice>=streetStart)active=!physgun::active()&&chaosstreet::pulse(lastChoice-streetStart,t);
  else if(effects&roulette::Swaps)active=canSwap()&&chaosrider::eligible(0);
  else if(effects&roulette::Budget)active=remaining>=0;
  else if(effects&roulette::Lava)active=!game::vehicle().valid();
  else if(effects&(roulette::Freeze|roulette::Floating))active=!physgun::active()&&WEAPON::IS_PED_ARMED(game::me(),6);
  else if(effects&roulette::Drivers)active=!chased.empty()||chaosstreet::eligible(0);
  else if(effects&roulette::Lift)active=chaosstreet::eligible(0);
  else if(effects&roulette::Punch)active=!game::vehicle().valid();
  if(active)lastSuccess=timer.elapsed;
  // Give an empty street or a jump time to recover. If still impossible,
  // keep this round's deadline and votes, substituting a playable effect.
  if(!active&&timer.elapsed-lastSuccess>4.5&&duration-timer.elapsed>2.){
   int previous=lastChoice;
   auto valid=available();
   valid.reset(previous);
   int fallback=deck.draw(valid,rng,candidates,nullptr);
   if(fallback>=0){expire();apply(fallback);util::log("Chaos Roulette: %s -> %s",title(previous),title(fallback));}
   else lastSuccess=timer.elapsed;
  }
 }
 if(display){
  const char* names[]={title(candidates[0]),title(candidates[1]),title(candidates[2])};
  bool voting=votes&&candidates[2]>=0;
  chaoshud::draw(roundId,title(lastChoice),title((lastChoice+cardCount-1)%cardCount),title((lastChoice+1)%cardCount),
      float(timer.elapsed),duration,voting?names:nullptr,voting?ballots:nullptr);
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
  if(kind==3)stopRolls();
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
 if(!challengePreset(f)||!mango_manager::require(mango_manager::Chaos))return false;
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
  ui::textInput("Chaos name",i18n::tr("My chaos"),[f](const std::string& name){
   if(!name.empty())pack(f,"chaos",name);
  });
 });
}
bool loadChaos(const File& f){
 if(!chaosPreset(f)||!mango_manager::require(mango_manager::Chaos))return false;
 endChallenge(false);stopRolls();calm();
 auto bits=f.get("switches");interval=f.geti("interval",30);
 angry=bits[0]=='1';reverse=bits[1]=='1';lava=bits[2]=='1';randomCars=bits[3]=='1';budget=bits[4]=='1';
 ++swapToken;releaseSwap();remaining=0;nextSwap=nextLava=nextLift=nextRage=0;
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
  const auto suggested=util::fmt("%s %ds",i18n::tr(f.get("event")).c_str(),length);
  ui::textInput("Challenge name",suggested,[f](auto name){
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
 int id=ui::create("Chaos Roulette","mx_chaos");
 auto toggle=[](){
  stopRolls();
  if(!chaos&&kind==3)endChallenge(false);
 };
 const char* help="Start a random event every 30 seconds. Change the timer in Chaos Settings.";
 auto& m=ui::get(id);m.remember=false;
 m.toggle("Chaos Roulette",&chaos,help,toggle).saveAs("Chaos Mode").noSave()
 .info("Current Event","",[]{return chaos?i18n::tr(title(lastChoice)):i18n::tr("Off");})
 .action("Next Event","Skip the current round.",[]{
    if(!chaos){util::notify("Start Chaos Roulette first");return;}
    forcedNext=true;
 })
 .toggle("Show Countdown",&display,"Show the current effect and time left.").noSave()
 .integer("Seconds",&interval,10,120,5,"%d","Next round length.")
 .toggle("Stream Votes",&votes,"Local file input. Three choices per round.",[]{stopRolls();})
 .toggle("Angry Drivers",&angry,"Nearby drivers give chase.")
 .toggle("Reverse Gravity",&reverse,"Lift street vehicles.")
 .toggle("Floor Is Lava",&lava,"Stay off the ground.")
 .toggle("Tiny World",&tiny,"Miniature overhead camera. Use freecam once first.")
 .toggle("Random Car",&randomCars,"New vehicle every 15 seconds while driving.")
 .toggle("Budget Cut",&budget,"50 pretend credits. No actual cash is spent.");
 auto& root=ui::get(page);
 root.link("Playground",playgroundPage,"Tsunami, LSPDFR, Extreme Traffic and more.")
 .val([]{int n=playground::activeCount();return n?util::fmt("%d active",n):std::string{};})
 .toggle("Chaos Roulette",&chaos,help,toggle).noSave()
 .link("Chaos Settings",id,"Timer, votes and manual effects.").saveAs("Chaos Mode")
 .val([]{return chaos&&lastChoice>=0?util::fmt("%d s",int(std::ceil(duration-timer.elapsed))):std::string{};})
 .link("Sandbox",toys,"Gravity gun, zombies and black hole.")
 .link("Challenges",challenge,"One minute to survive.");
 auto end=std::find_if(root.items.begin(),root.items.end(),[](auto& row){return row.key=="Stop All";});
 if(end!=root.items.end())std::rotate(end,end+1,root.items.end());
}
bool rouletteOn(){return chaos;}
void stopChaosModule(){
 endChallenge(false);stopRolls();chaos=reverse=lava=randomCars=angry=tiny=budget=false;
 nextSwap=0;remaining=0;cameraOff();calm();++swapToken;releaseSwap();
}
void funReset(){
 playground::reset();stopChaosModule();sandbox::reset();
}
void funTick(double now){
 if(mango_manager::enabled(mango_manager::Playground))playground::tick(now);
 // Let an already queued character restore finish after disabling possession.
 else if(castmode::activeCount())castmode::tick(now);
 if(!mango_manager::enabled(mango_manager::Chaos))return;
 auto player=game::me();
 if(!chaos&&lastChoice<0&&!tiny&&tinyCam<0&&kind<0&&!angry&&chased.empty()&&!reverse&&!lava&&!randomCars&&!nextSwap&&!budget&&!remaining)return;
 if(!game::exists(player)){if(tinyCam>=0)cameraOff();if(lastChoice>=0)stopRolls();return;}
 if(kind>=0){
  if(ENTITY::IS_ENTITY_DEAD(player)||(kind==1&&!game::driverSeat()))endChallenge(false);
  else if(now>deadline)endChallenge(true);
  else if(!ui::hidden())ui::text(util::fmt("Challenge   %.0fs",deadline-now),.5f,.91f,.016f,0xFFFFFFFF,1);
 }
 chaosTick(now);if(tiny||tinyCam>=0)mini();
 const bool drivers=angry||(effects&roulette::Drivers);
 const bool lift=reverse||(effects&roulette::Lift);
 const bool hot=lava||(effects&roulette::Lava);
 const bool carsOn=randomCars||(effects&roulette::Swaps);
 const bool credit=budget||(effects&roulette::Budget);
 if(!drivers&&!chased.empty())calm();
 if(drivers&&now>=nextRage)chased.erase(std::remove_if(chased.begin(),chased.end(),[](auto p){return !game::exists(p)||ENTITY::IS_ENTITY_DEAD(p);}),chased.end());
 if(!carsOn&&nextSwap){++swapToken;nextSwap=0;releaseSwap();}
 if(carsOn&&game::driverSeat()){if(!nextSwap)nextSwap=(effects&roulette::Swaps)?now-.1:now+15;if(now>nextSwap&&!jobs::busy()){nextSwap=now+15;swap();}}
 if(!credit)remaining=0;
 if(credit){
  if(!remaining){remaining=50;spentAt=now;}
  if(remaining>0&&now-spentAt>.5){
   spentAt=now;
   remaining-=PED::IS_PED_SHOOTING(player)?4:game::driverSeat()?2:TASK::IS_PED_SPRINTING(player)?1:0;
   if(remaining<=0){
    budget=false;remaining=0;
    if(effects&roulette::Budget){remaining=-1;lastSuccess=timer.elapsed-5.;}
    if(kind==2)endChallenge(false);
    util::notify("Budget exhausted");
   }
  }
  if(!ui::hidden())ui::text(util::fmt("Credits   %d",std::max(remaining,0)),.84f,.14f,.014f,ui::accent(),1);
 }
 if(hot&&now>=nextLava){
  nextLava=now+.9;
  if(PED::IS_PED_ON_FOOT(player)&&!ENTITY::IS_ENTITY_IN_AIR(player)&&!ENTITY::IS_ENTITY_IN_WATER(player))PED::APPLY_DAMAGE_TO_PED(player,8,0,Entity{},FALSE,0);
 }
 if((drivers&&now>=nextRage)||(lift&&now>=nextLift)){
  auto cars=streettraffic::nearby(74,24);
  for(auto& c:cars){
   if(c==game::vehicle()||!game::exists(c)||game::spawnedByKerosene(c))continue;
   if(!chaosstreet::detail::traffic(c))continue;
   if(lift&&now>=nextLift){
    auto v=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,c,FALSE);
    ENTITY::SET_ENTITY_VELOCITY(c,game::vec(v.x,v.y,std::min(16.f,v.z+4)));
   }
   if(drivers&&now>=nextRage&&chased.size()<6){
    auto d=VEHICLE::GET_PED_IN_VEHICLE_SEAT(c,-1);
    if(game::exists(d)&&!bodyguards::isBodyguard(d)&&std::find(chased.begin(),chased.end(),d)==chased.end()){
     TASK::TASK_VEHICLE_MISSION_PED_TARGET(d,c,player,6,24,786603,2,5,FALSE);chased.push_back(d);
    }
   }
  }
  if(now>=nextRage)nextRage=now+3;nextLift=now+.18;
 }
}
}
