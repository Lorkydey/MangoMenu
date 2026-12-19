// Placed entities only. No mission entities, player swaps or recorded handles in scene files.
namespace {
struct ActorPath { Entity e; std::vector<Vector3> way;size_t next=0;double reissue=0;bool running=false; };
std::vector<ActorPath> paths;
unsigned revision=0;bool restoring=false;
int sceneSlot=1;
float sceneScale=1;
std::wstring sceneFile(){return util::dataDir()+L"scene_"+std::to_wstring(sceneSlot)+L".ini";}
ActorPath* pathFor(Entity e,bool create){
 for(auto& path:paths)if(path.e==e)return &path;
 if(!create||paths.size()>=64)return nullptr;
 paths.push_back({e});return &paths.back();
}
struct Entry {SpawnReq req;int parent=0;bool solid=false,hit=false;std::vector<Vector3> route;};
bool finitePoint(Vector3 p){return std::isfinite(p.x+p.y+p.z)&&std::abs(p.x)<20000&&std::abs(p.y)<20000&&std::abs(p.z)<20000;}
void storeScene(){
 if(restoring)return;
 prune();std::vector<Rec> made;
 for(auto& r:g_db)if(r.spawned&&exists(r.e))made.push_back(r);
 if(made.empty()||made.size()>96)return util::notify("Save 1 to 96 spawned objects");
 util::Ini file;file.seti("count",int(made.size()));
 for(int i=0;i<int(made.size());++i){
  auto& r=made[i];auto p=game::coords(r.e),d=rotDeg(r.e);
  int parent=0;for(int j=0;j<int(made.size());++j)if(made[j].e==r.att)parent=j+1;
  auto k="object."+std::to_string(i);
  file.set(k,util::fmt("%016llX %.5f %.5f %.5f %.4f %.4f %.4f %d %d %d %d %d %d %d",r.key,p.x,p.y,p.z,d.x,d.y,d.z,
      int(r.frozen),int(r.collision),int(r.visible),r.alpha,parent,int(r.solid),int(r.attCollision)));
  if(auto a=pathFor(r.e,false)){
   int j=0;for(auto v:a->way)file.set(k+".path."+std::to_string(j++),util::fmt("%.4f %.4f %.4f",v.x,v.y,v.z));
  }
 }
 if(!file.save(sceneFile(),"# Mango scene 1\n"))return util::notify("Cannot save scene");
 util::notify("Saved %d objects",int(made.size()));
}
bool parseScene(const util::Ini& file,std::vector<Entry>& out){
 int count=file.geti("count",0);
 if(count<1||count>96)return false;
 out.clear();
 for(int i=0;i<count;++i){
  Entry e;auto k="object."+std::to_string(i);auto data=file.get(k);
  auto& q=e.req;int f,c,v,s,h;int n=0;
  if(sscanf(data.c_str(),"%llx %f %f %f %f %f %f %d %d %d %d %d %d %d%n",&q.key,&q.pos.x,&q.pos.y,&q.pos.z,&q.rot.x,&q.rot.y,&q.rot.z,
     &f,&c,&v,&q.alpha,&e.parent,&s,&h,&n)!=14||n!=int(data.size())||!q.key||!finitePoint(q.pos)||!finitePoint(q.rot)||q.alpha<0||q.alpha>255||
     e.parent<0||e.parent>count||e.parent==i+1||(f|c|v|s|h)&~1)return false;
  e.solid=s!=0;e.hit=h!=0;q.rotGiven=q.copy=true;q.frozen=f!=0;q.collision=c!=0;q.visible=v!=0;
  for(int j=0;j<32;++j){
   auto line=file.get(k+".path."+std::to_string(j));if(line.empty())break;Vector3 at{};
   if(sscanf(line.c_str(),"%f %f %f%n",&at.x,&at.y,&at.z,&n)!=3||n!=int(line.size())||!finitePoint(at))return false;
   e.route.push_back(at);
  }
  out.push_back(e);
 }
 for(auto& e:out){
  int depth=0;for(int j=e.parent;j;j=out[j-1].parent)if(++depth>count)return false;
 }
 return true;
}
void restoreScene(bool relative){
 util::Ini file;std::vector<Entry> list;
 if(restoring||!game::me().valid())return;
 if(!file.load(sceneFile())||!parseScene(file,list))return util::notify("No valid scene here");
 auto anchor=list.front().req.pos;auto dest=relative?game::offset(game::me(),0,9,0):anchor;
 if(!relative&&game::dist(anchor,game::coords(game::me()))>300)return util::notify("Go closer or choose Place Near Me");
 auto relocate=[=](Vector3& v){v=vec(dest.x+(v.x-anchor.x)*sceneScale,dest.y+(v.y-anchor.y)*sceneScale,dest.z+(v.z-anchor.z)*sceneScale);};
 for(auto& e:list){
  relocate(e.req.pos);
  for(auto& pt:e.route){relocate(pt);if(!finitePoint(pt)||game::dist(dest,pt)>500)return util::notify("Route leaves the scene area");}
  if(!finitePoint(e.req.pos)||!game::modelValid(e.req.key)||game::dist(dest,e.req.pos)>500)return util::notify("Invalid model or placement");
  e.req.name=nameOf(e.req.key);
 }
 unsigned token=++revision;
 restoring=jobs::post("Loading scene",[list,token]{
  std::vector<Entity> entities;int total=0;
  for(auto& e:list){
   if(token!=revision||!game::me().valid())break;
   int before=g_nextId;spawnJob(e.req);
   auto r=sel();Entity created{};
   if(r&&r->id>=before&&r->spawned&&r->key==e.req.key){
    created=r->e;total++;
    if(!e.route.empty()&&game::isPed(created))if(auto a=pathFor(created,true))a->way=e.route;
   }
   entities.push_back(created);WAIT(0);
  }
  if(token==revision)for(size_t i=0;i<entities.size();++i){
   auto& e=list[i];auto r=find(entities[i]);int j=e.parent-1;
   if(!r||j<0||size_t(j)>=entities.size()||!exists(entities[j])||!ENTITY::IS_ENTITY_A_VEHICLE(entities[j]))continue;
   attach(*r,entities[j]);r->solid=e.solid;r->attCollision=e.hit;applyAttach(*r);
  }
  restoring=false;util::notify("Placed %d / %d",total,int(list.size()));
 });
}
Rec* actor(){
 Rec* r=sel();
 if(!r||!r->spawned||!game::isPed(r->e)||r->att.valid()){util::notify("Select a spawned NPC first");return nullptr;}
 return r;
}
void actorSwitch(bool on){
 for(auto& a:paths)if(auto r=find(a.e)){
  if(a.way.empty()||!game::exists(a.e))continue;
  if(on)setSpoonerFrozen(*r,false);else if(a.running)TASK::CLEAR_PED_TASKS(a.e,TRUE,FALSE);
  a.next=0;a.reissue=0;a.running=on;
 }
}
}
void sceneStop(){++revision;actorSwitch(false);}
void sceneTick(double now){
 if(paths.empty())return;
 static double next=0;if(now<next)return;next=now+.25;
 paths.erase(std::remove_if(paths.begin(),paths.end(),[](auto& a){return !exists(a.e)||!find(a.e);}),paths.end());
 for(auto& a:paths)if(a.running&&!a.way.empty()){
  auto dest=a.way[a.next];if(game::dist(game::coords(a.e),dest)<1.5f){a.next=(a.next+1)%a.way.size();a.reissue=0;dest=a.way[a.next];}
  if(now>=a.reissue){engine::ped::goToCoord(toHandle(a.e),toVec3(dest),1.5f);a.reissue=now+5;}
 }
}
int scenes(){
 int id=ui::create("Scene Library");auto& m=ui::get(id);m.remember=false;
 m.integer("Slot",&sceneSlot,1,16,1,"%d","16 local scene slots.")
 .action("Save Scene","Replace this slot with spawned objects and routes.",storeScene)
 .action("Load Scene","Add objects at saved coordinates.",[]{restoreScene(false);})
 .action("Place Near Me","Add this setup nearby.",[]{restoreScene(true);})
 .real("Layout Scale",&sceneScale,.5f,3,.1f,"%.1fx","Spacing between placements. Models keep their size.")
 .action("Add Route Point","Selected NPC walks to your current position.",[]{
   auto r=actor();if(!r)return;auto a=pathFor(r->e,true);
   if(!a||a->way.size()>=32)return util::notify("Route full");
   a->way.push_back(game::coords(game::me()));util::notify("Point %d",int(a->way.size()));})
 .action("Clear Route","Selected NPC.",[]{if(auto r=actor())if(auto a=pathFor(r->e,false)){TASK::CLEAR_PED_TASKS(a->e,TRUE,FALSE);*a={a->e};}})
 .action("Run Routes","Start all recorded actors.",[]{actorSwitch(true);})
 .action("Stop Routes","Pause actor movement.",[]{actorSwitch(false);})
 .action("Play Last Animation","Use the last scenario from Animations.",[]{
   if(auto r=actor()){setSpoonerFrozen(*r,false);anims::lastOn(r->e);}
 });
 return id;
}
