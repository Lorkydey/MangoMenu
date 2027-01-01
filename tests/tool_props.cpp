// Standalone offline host. No game, launcher or ViceHook DLL needed.
// cl /std:c++17 /EHsc /Ithird_party\menu-sdk tests\tool_props.cpp
#include "../src/mango_tool_props.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <functional>
#include <iterator>
#include <unordered_map>
#include <utility>

namespace fixture {
constexpr Entity self{1,1}, car{2,1}, scenery{3,1}, unrelated{4,1};
constexpr uint64_t crate=0x100000011ULL, drum=0x200000011ULL;
constexpr Vector3 ground{2,4,0}, up{0,0,1};
constexpr float rad=.01745329252f;
enum class Kind { Prop, Ped, Vehicle };
struct Actor {
    uint64_t model=0;
    Kind kind=Kind::Prop;
    Vector3 pos{}, angles{}, anchor{}, velocity{};
    Entity parent{};
    bool collision=true, gravity=true, frozen=false, immune=false;
};
Actor world[128];
Actor& get(Entity e) {
    assert(e.b==1 && e.a && e.a<std::size(world) && world[e.a].model);
    return world[e.a];
}
Actor& editable(Entity e) {
    // All placement, rotation, freezing and deletes must target the prop,
    // never the traffic vehicle, a scenery object or the player.
    assert(e.a>3 && get(e).kind==Kind::Prop);
    return get(e);
}
bool rejectNative=false, failLoad=false, failCreate=false, rejectQueue=false;
bool excludes[128][128];
int requests=0, releases=0, created=0, deleted=0, nativeCalls=0, exclusions=0;
std::function<void()> pending, duringStream, duringCreate;
void run(std::function<void()>& cb) {
    if (cb) std::exchange(cb,nullptr)();
}
void flush() { assert(pending);run(pending); }
bool near(Vector3 a,Vector3 b,float eps=.003f) {
    return std::abs(a.x-b.x)<eps && std::abs(a.y-b.y)<eps && std::abs(a.z-b.z)<eps;
}
// Use independent planar rotations for the host, not the Toolgun's matrices.
void rotate(float& x,float& y,float deg) {
    float a=x,b=y,c=std::cos(deg*rad),s=std::sin(deg*rad);
    x=c*a-s*b;y=s*a+c*b;
}
Vector3 toWorld(Vector3 v,const Actor& host) {
    rotate(v.z,v.x,host.angles.y);rotate(v.y,v.z,host.angles.x);rotate(v.x,v.y,host.angles.z);
    return {v.x+host.pos.x,v.y+host.pos.y,v.z+host.pos.z};
}
Vector3 toLocal(Vector3 p,const Actor& host) {
    Vector3 v{p.x-host.pos.x,p.y-host.pos.y,p.z-host.pos.z};
    rotate(v.x,v.y,-host.angles.z);rotate(v.y,v.z,-host.angles.x);rotate(v.z,v.x,-host.angles.y);
    return v;
}
}
namespace game {
using namespace fixture;
bool exists(Entity e) {return e.b==1 && e.a && e.a<std::size(world) && world[e.a].model;}
uint64_t modelOf(Entity e) {return get(e).model;}
Ped me() {return self;}
Vector3 coords(Entity e) {return get(e).pos;}
Vector3 offset(Entity e,float x,float y,float z) {return toWorld({x,y,z},get(e));}
bool modelValid(uint64_t k) {return k==crate || k==drum || k==1 || k==2;}
bool modelIsPed(uint64_t k) {return k==1;}
bool modelIsVehicle(uint64_t k) {return k==2;}
bool loadModel(uint64_t k,int ms) {
    assert(ms>0 && (k==crate || k==drum));
    ++requests;run(duringStream);
    return !failLoad;
}
void releaseModel(uint64_t k) {assert(k==crate || k==drum);++releases;}
bool createObject(uint64_t k,Vector3 p,Object* out) {
    assert(k==crate || k==drum);
    if(failCreate)return false;
    for(unsigned i=5;i<std::size(world);++i) if(!world[i].model) {
        world[i]={k,Kind::Prop,p};*out={i,1};++created;
        run(duringCreate);return true;
    }
    return false;
}
bool deleteEntity(Entity& e) {editable(e)={};e={};++deleted;return true;}
}
namespace jobs {
bool busy() {return bool(fixture::pending);}
bool post(const char*,std::function<void()> cb) {
    if(fixture::rejectQueue || busy())return false;
    fixture::pending=std::move(cb);return true;
}
}
namespace util {
void log(const char*,...) {}
void notify(const char*,...) {}
}
namespace i18n { std::string tr(const char* x) {return x;} }
namespace PHYSICS {
void SET_DISABLE_BREAKING(Entity e,int) {fixture::editable(e);}
void SET_DISABLE_FRAG_DAMAGE(Entity e,int) {fixture::editable(e);}
void ACTIVATE_PHYSICS(Entity e) {fixture::editable(e);}
}
namespace ENTITY {
using namespace fixture;
bool IS_ENTITY_AN_OBJECT(Entity e) {return get(e).kind==Kind::Prop;}
bool IS_ENTITY_ATTACHED(Entity e) {return get(e).parent.valid();}
bool IS_ENTITY_ATTACHED_TO_ENTITY(Entity e,Entity p) {return get(e).parent==p;}
Entity GET_ENTITY_ATTACHED_TO(Entity e) {return get(e).parent;}
void SET_ENTITY_INVINCIBLE(Entity e,int on) {editable(e).immune=on!=0;}
void SET_ENTITY_CAN_BE_DAMAGED(Entity e,int) {editable(e);}
void SET_ENTITY_COLLISION(Entity e,int on,int,int) {editable(e).collision=on!=0;}
void FREEZE_ENTITY_POSITION(Entity e,int on) {editable(e).frozen=on!=0;}
void SET_ENTITY_HAS_GRAVITY(Entity e,int on) {editable(e).gravity=on!=0;}
void SET_ENTITY_VELOCITY(Entity e,Vector3 v) {editable(e).velocity=v;}
void SET_ENTITY_ANGULAR_VELOCITY(Entity e,Vector3) {editable(e);}
void SET_ENTITY_NO_COLLISION_ENTITY(Entity a,Entity b,int frame) {
    get(a);get(b);assert(a!=b);
    excludes[a.a][b.a]=frame!=0;
    if(frame)++exclusions;
}
void SET_ENTITY_COORDS_NO_OFFSET(Entity e,Vector3 p,int,int,int,float) {editable(e).pos=p;}
Vector3 GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(Entity e,Vector3 p) {return toLocal(p,get(e));}
void DETACH_ENTITY(Entity e,int,int on) {editable(e).parent={};editable(e).collision=on!=0;}
void ATTACH_ENTITY_TO_ENTITY(Entity e,Entity p,int,Vector3 local,Vector3,int,int,int contact,int,int order) {
    ++nativeCalls;assert(e!=p && order==2);
    if(rejectNative)return;
    auto& a=editable(e);
    a.parent=p;a.anchor=local;a.pos=toWorld(local,get(p));a.collision=contact!=0;
}
}
namespace spooner {
namespace {
// Narrow stand-in for the editor registry. The placement, weld, undo,
// attachment and follower code below comes directly from production.
using namespace fixture;
Vector3 vec(float x,float y,float z) {return {x,y,z};}
Vector3 add(Vector3 a,Vector3 b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
Vector3 sub(Vector3 a,Vector3 b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
Vector3 mul(Vector3 a,float k) {return {k*a.x,k*a.y,k*a.z};}
float dot(Vector3 a,Vector3 b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
float len(Vector3 v) {return std::sqrt(dot(v,v));}
Vector3 cross(Vector3 a,Vector3 b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
using game::exists;
bool isVeh(Entity e) {return exists(e) && get(e).kind==Kind::Vehicle;}
float degToEnt(float d) {return d*rad;}
void setRotDeg(Entity e,Vector3 angles) {editable(e).angles=angles;}
struct Box {Vector3 mn,mx;bool real;};
Box dims(uint64_t) {return {{-.6f,-.5f,-.2f},{.4f,.7f,1.3f},true};}
constexpr int kObject=0;
struct Item {std::string name;uint64_t key;};
struct Cat {std::string name;std::vector<Item> items;};
std::vector<Cat> g_groups[3];
unsigned g_listsGen=0;
std::unordered_map<uint64_t,std::string> g_objNames;
void loadLists() {
    ++g_listsGen;
    g_groups[0]={{"Crates",{{"box",crate}}},{"Barrels",{{"barrel",drum}}}};
    g_groups[1]={{"Vehicles",{{"car",2}}}};
    g_objNames={{crate,"box"},{drum,"barrel"}};
}
std::string nameOf(uint64_t k) {return g_objNames.count(k)?g_objNames.at(k):"vehicle";}
struct Rec {
    int id=0;Entity e{};uint64_t key=0;std::string name;
    bool spawned=false,frozen=false,collision=true,visible=true;
    Entity att{};Vector3 attOff{},attRot{};bool attCollision=true,solid=true;
    Vector3 carrierWas{};bool haveCarrierWas=false;
    int releaseFrames=0;
    bool toolMade=false;uint64_t toolCarrier=0;int toolParentId=0;
};
std::vector<Rec> g_db;
Entity g_selE{},g_grabE{};
bool g_grabbing=false,g_dbDirty=false,g_pagesDirty=false,g_solidDefault=true;
int g_solidStyle=1;
Rec* find(const Entity& e) {for(auto& r:g_db)if(r.e==e)return &r;return nullptr;}
void prune() {
    g_db.erase(std::remove_if(g_db.begin(),g_db.end(),[](auto& r){return !exists(r.e);}),g_db.end());
    if(!find(g_selE))g_selE={};
}
void select(const Entity& e) {g_selE=e;}
Rec& adopt(const Entity& e,bool spawned,bool frozen) {
    static int next=1;
    if(auto p=find(e))return *p;
    const auto key=game::modelOf(e);
    g_db.push_back({next++,e,key,nameOf(key),spawned,frozen});
    if(frozen) ENTITY::FREEZE_ENTITY_POSITION(e,TRUE);
    return g_db.back();
}
void setSpoonerFrozen(Rec& r,bool b) {r.frozen=b;if(!r.att.valid())ENTITY::FREEZE_ENTITY_POSITION(r.e,b);}
void detach(Rec& r,bool announce=true);
#include "../src/mango_tool_matrix.inc"
#include "../src/mango_tool_attach.inc"
}
#include "../src/mango_tool_props.inc"
}

namespace {
using namespace fixture;
namespace tool = spooner::tool;
void frame() {
    for(auto& row:excludes)for(auto& cell:row)cell=false;
    for(auto& obj:world)if(obj.parent.valid() && game::exists(obj.parent))obj.pos=toWorld(obj.anchor,get(obj.parent));
    tool::maintain();
    spooner::followSolid(1.f/60);
    spooner::prune();
}
void prepare() {
    assert(!pending);
    tool::clear();
    spooner::g_db.clear();spooner::g_selE={};
    for(auto& a:world)a={};
    world[self.a]={1,Kind::Ped};
    world[car.a]={2,Kind::Vehicle,{3,5,0}};
    world[scenery.a]={crate,Kind::Prop,{10,9,2}};
    world[unrelated.a]={drum,Kind::Prop,{5,3,1}};
    spooner::adopt(unrelated,true,false);
    failLoad=failCreate=rejectQueue=rejectNative=false;
    created=deleted=requests=releases=nativeCalls=exclusions=0;
    assert(!tool::count());
}
Entity place(Vector3 where=ground,Entity parent={},bool frozen=false,Vector3 normal=up) {
    auto before=tool::count();
    assert(tool::spawn(crate,where,normal,parent,frozen));
    flush();frame();
    Entity e=spooner::g_selE;
    assert(tool::count()==before+1 && tool::owned(e));
    return e;
}
void drive(bool fallback) {
    prepare();
    rejectNative=fallback;
    const Vector3 roof={3.2f,4.75f,1.3f};
    // Drive off while streaming; the clicked point, not the current world
    // coordinates of the old click, must remain the attachment point.
    duringStream=[] {get(car).pos={12,0,1};get(car).angles.z=90;};
    Entity e=place(roof,car,true);
    auto& p=get(e);
    assert(tool::attached(e) && get(e).immune && !get(car).frozen && get(car).collision);
    auto off=toLocal(p.pos,get(car));
    assert(std::abs(off.x-.3f)<.015f && std::abs(off.y+.35f)<.015f);
    assert(off.z>=1.49f && off.z<1.6f);  // model's min z=-.2
    assert(fallback ? !p.parent.valid() : p.parent==car);
    tool::stop(); // switching tools or entering the vehicle must not drop props
    for(int frameNo=0;frameNo<180;++frameNo) {
        auto& v=get(car);
        v.pos={12+frameNo*.75f,-.2f*frameNo,1+std::sin(.1f*frameNo)};
        v.angles={8*std::sin(.04f*frameNo),6*std::cos(.16f*frameNo),90+frameNo*2.f};
        frame();
        assert(near(p.pos,toWorld(off,v)) && tool::attached(e));
        assert(!get(car).frozen && get(car).collision);
    }
    assert(fallback ? (exclusions>0 || !p.collision) : !p.collision);
    auto parked=p.pos;
    assert(tool::detachProp(e));
    get(car).pos.x+=9;frame();
    assert(!tool::attached(e) && near(p.pos,parked) && !p.immune && p.gravity);
    assert(tool::undo());frame();
    assert(tool::attached(e));
    const auto at=get(e).pos;
    tool::releaseWelds();
    get(car).pos.x+=9;
    spooner::followSolid(1.f/60);
    assert(!tool::attached(e) && near(get(e).pos,at) && !get(e).immune && get(e).gravity);
    assert(tool::count()==1 && game::exists(unrelated) && game::exists(car));
    assert(tool::undo());frame();assert(tool::attached(e));
    tool::clear();
    assert(!game::exists(e) && game::exists(unrelated) && game::exists(scenery) && game::exists(car));
}
void edit() {
    prepare();
    auto options=tool::catalog();
    assert(options.size()==2 && options[0].key!=options[1].key);
    assert(!tool::owned(car) && !tool::owned(scenery) && !tool::owned(self));
    assert(!tool::remove(scenery) && !tool::remove(self) && !tool::collision(car));
    assert(!tool::freeze(scenery) && !tool::weld(scenery,car,ground,up,true));
    auto e=place();
    assert(!get(e).frozen && get(e).collision);
    assert(!tool::keepFrozen(scenery) && !tool::keepFrozen(car));
    assert(tool::keepFrozen(e) && tool::keepFrozen(e) && get(e).frozen);
    assert(tool::undo() && !get(e).frozen);
    assert(tool::freeze(e) && get(e).frozen);
    assert(tool::collision(e) && !get(e).collision);
    assert(tool::undo() && get(e).collision);
    assert(tool::undo() && !get(e).frozen);
    assert(!tool::weld(e,self,ground,up,true));
    assert(!tool::weld(e,e,ground,up,true));
    assert(!tool::weld(e,scenery,ground,up,true));
    auto initial=get(e).pos;
    assert(tool::weld(e,car,ground,up,false));frame();
    assert(near(initial,get(e).pos));
    get(car).pos.x+=2;frame();
    initial.x+=2;
    assert(near(initial,get(e).pos));
    assert(tool::undo() && !tool::attached(e));
    auto second=place({2,4,5});
    assert(tool::weld(e,second,ground,up,false));
    assert(!tool::weld(second,e,ground,up,false));
    assert(tool::remove(second));frame();
    assert(!tool::attached(e) && game::exists(e));
    assert(tool::remove(e) && tool::count()==0);
}
void asynchronous() {
    prepare();
    spooner::g_listsGen=0;spooner::g_objNames.clear();
    rejectQueue=true;
    assert(!tool::spawn(crate,ground,up,{},false));
    rejectQueue=false;
    assert(tool::spawn(crate,ground,up,{},false));
    assert(!tool::spawn(crate,ground,up,{},false));
    tool::stop();flush();
    assert(!created);
    assert(tool::spawn(crate,ground,up,{},false));
    assert(tool::undo());flush();
    assert(!created);
    duringStream=[] {tool::stop();};
    assert(tool::spawn(crate,ground,up,{},false));flush();
    assert(!created && requests==releases);
    duringCreate=[] {tool::stop();};
    assert(tool::spawn(crate,ground,up,{},false));flush();
    assert(created==deleted && !tool::count() && requests==releases);
    failLoad=true;
    assert(tool::spawn(crate,ground,up,{},false));flush();
    assert(!tool::count() && requests==releases);
    failLoad=false;
    failCreate=true;
    assert(tool::spawn(crate,ground,up,{},false));flush();
    assert(!tool::count() && requests==releases);
    failCreate=false;
    duringStream=[] {get(car).model=490;};
    assert(tool::spawn(crate,ground,up,car,false));flush();
    assert(!tool::count() && requests==releases);
    auto e=place();
    assert(tool::undo() && !game::exists(e));
}
void verticalFaces() {
    prepare();
    rejectNative=true;
    for(float side:{1.f,-1.f}) {
        const auto e=place({3,5+2*side,0},car,true,{0,side,0});
        for(float angle:{0.f,90.f,180.f,-90.f}) {
            get(car).angles.z=angle;frame();
            const auto base=toWorld({-.1f,.1f,-.2f},get(e));
            assert(near(toLocal(base,get(car)),{0,2.012f*side,0}));
        }
        assert(tool::remove(e));
        get(car).angles={};
    }
    get(self).angles.x=90;
    assert(tool::owned(place()));
}
void surfaceAndRecovery() {
    prepare();
    const auto e=place();
    auto& host=get(car);
    // Right side of a car already banked on a slope. Put the base of an
    // asymmetric object against the body and simulate a dropped native weld.
    host.angles={-14,8,121};
    const Vector3 side{1.1f,0,.4f}, base{-.1f,.1f,-.2f};
    const auto normal=toWorld({1,0,0},Actor{2,Kind::Vehicle,{},host.angles});
    assert(tool::weld(e,car,toWorld(side,host),normal,true));
    frame();
    get(e).parent={};frame();
    for(float a:{0.f,23.f,179.f,270.f}) {
        host.pos={21,a*.5f,4};host.angles={9,-13,a};
        frame();
        assert(tool::attached(e));
        assert(near(toWorld(base,get(e)),toWorld({1.112f,0,.4f},host)));
    }
    assert(tool::collision(e));frame();
    assert(get(e).collision && exclusions>0);
    assert(tool::undo() && !get(e).collision);
    host.model=912;frame();
    assert(!tool::attached(e) && !get(e).immune && get(e).gravity);
    assert(!tool::weld(e,e,ground,up,true));
    // Simulate a released object handle being recycled for a new model.
    assert(tool::weld(e,car,ground,up,false));
    get(e)={drum,Kind::Prop,{1,2,3}};
    frame();tool::clear();
    assert(game::exists(e) && !tool::owned(e) && near(get(e).pos,{1,2,3}));
}
void nested() {
    prepare();
    rejectNative=true;
    // Records are intentionally allocated in reverse dependency order.
    auto child=place({3,5,4});
    auto root=place({3,5,2},car);
    assert(tool::weld(child,root,ground,up,false));
    auto initial=toLocal(get(child).pos,get(car));
    assert(tool::collision(child));
    for(unsigned i=0;i<120;++i) {
        get(car).angles.z+=11;
        get(car).pos.x+=.6f;
        frame();
        assert(near(get(child).pos,toWorld(initial,get(car))));
        assert(excludes[child.a][root.a] && excludes[root.a][child.a]);
        assert(excludes[child.a][car.a] && excludes[car.a][child.a]);
    }
    assert(!tool::weld(root,child,ground,up,true));
    assert(tool::remove(root));
    frame();
    assert(!tool::attached(child) && !get(child).immune && get(child).gravity);
}
void capacity() {
    prepare();
    assert(!tool::spawn(0,ground,up,{},false));
    assert(!tool::spawn(2,ground,up,{},false));
    assert(!tool::spawn(crate,ground,{},car,false));
    assert(!tool::spawn(crate,{NAN,0,0},up,{},false));
    assert(!tool::spawn(crate,ground,up,self,false));
    assert(!tool::spawn(crate,ground,up,scenery,false));
    for(unsigned i=0;i<64;i++)place();
    assert(!tool::spawn(crate,ground,up,{},false) && !pending);
    assert(tool::undo() && tool::count()==63);
    place();
    tool::clear();
    assert(tool::count()==0 && deleted==created && !tool::undo());
    assert(game::exists(unrelated) && game::exists(scenery) && game::exists(car));
}
}

// Route the actual tool menus and clicks through a minimal offline host.
constexpr int MAPVK_VSC_TO_VK=1,VK_TAB=9;int MapVirtualKeyW(int n,int){return n;}

#include <cstring>
#include <cctype>
namespace game {bool isPed(Entity e){return exists(e)&&get(e).kind==Kind::Ped;}}
namespace ENTITY {bool IS_ENTITY_A_VEHICLE(Entity e){return get(e).kind==Kind::Vehicle;}}
namespace i18n {std::string tr(const std::string& x){return x;}}
namespace util {
struct Pad {unsigned buttons=0;}; bool padState(Pad*){return false;}
std::string lower(std::string s){for(auto&c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return s;}
std::string trim(std::string s){return s;}
std::string fmt(const char* x,...){return x;} double now(){return 10;}
}
namespace ui {
struct Menu{
    bool remember=true;
    std::function<void(Menu&)>rebuild;
    std::string title;std::vector<std::string> items;
    std::vector<std::function<void()>> callbacks;
    Menu& action(std::string label,std::string,std::function<void()> cb){items.push_back(label);callbacks.push_back(cb);return *this;}
    Menu& link(std::string label,int,std::string,std::function<void()> cb={}){items.push_back(label);callbacks.push_back(cb);return *this;}
    template<class...A>Menu& toggle(A...){return *this;}
    template<class...A>Menu& list(A...){return *this;}
    template<class...A>Menu& info(A...){return *this;}
    template<class...A>Menu& onEnter(A...){return *this;}
    template<class...A>Menu& val(A...){return *this;}
    Menu& noSave(){return *this;}
    void click(std::string s){
        auto it=std::find(items.begin(),items.end(),s);assert(it!=items.end());callbacks[it-items.begin()]();
    }
    void enter(){items.clear();callbacks.clear();rebuild(*this);}
};
Menu menus[3];
int create(const char*,const char*){static int n;return n++;}
Menu& get(int id){return menus[id];}
template<class...A>void textInput(A...){}
void close(){}void open(){} void push(int){} void pop(){} bool isOpen(){return false;} int currentMenu(){return -1;} void refresh(){}
constexpr int kPadRT=4,kPadLT=3,kModCtrl=1;
int modsNow(){return 0;} bool keyPressed(int){return false;} bool hidden(){return false;}
std::string padButtonName(int){return "";}
float PX(int){return 0;} unsigned accent(){return 0;} float textWidth(std::string,float){return .2f;}
std::string fitText(std::string s,float,float){return s;}
bool hintsEnabled=true;
int hintDraws=0;
bool gameplayHintsEnabled(){return hintsEnabled;}
template<class...A>void text(A...){++hintDraws;}
template<class...A>void rect(A...){++hintDraws;}
}
namespace physgun {bool on=false;void off(){on=false;} namespace toolbox {void transferPins(){}}}
#include "../src/mango_tool_menu.inc"
namespace physgun {
struct Input{int step=0;bool secondary=false;};
namespace pads {void keepFromGame(){}void blockKey(int){}}
#include "../src/mango_tool_use.inc"
}
void clickTest(){
    using namespace fixture; using namespace physgun::toolbox;
    prepare(); physgun::buildTools();
    ui::get(panel).enter();ui::get(browser).enter();ui::get(browser).click("Crates");
    ui::get(list).enter();ui::get(list).click("Box");
    assert(cfg.pick.key==crate);assert(physgun::toolOn);
    const bool previousShow=cfg.show;
    cfg.show=true;
    ui::hintDraws=0;
    ui::hintsEnabled=false;
    hint(false);
    hint(true);
    assert(ui::hintDraws==0);
    ui::hintsEnabled=true;
    hint(false);
    assert(ui::hintDraws>0);
    cfg.show=previousShow;
    // Disabling drops the catalog but keeps the selected prop. Copy must
    // work again immediately without a separate trip to the Spawn Menu.
    models.clear();physgun::off();
    ui::get(panel).enter();assert(!models.empty() && cfg.pick.key==crate);
    equip();
    assert(!use({},false));assert(!use({self,ground,up,true},false));
    assert(use({{},ground,up,true},false));flush(); frame(); Entity e=spooner::g_selE;
    Contact actor{e,ground,up,true},roof{car,{3,5,1.3f},up,true};
    cfg.setMode(Easy); assert(use(actor,false));assert(use(roof,false));frame();assert(props::attached(e));
    assert(use(actor,true));assert(!props::attached(e));
    cfg.setMode(Weld); assert(use(actor,false));assert(use(roof,false));frame();assert(props::attached(e));
    assert(use(actor,true));assert(!props::attached(e));
    cfg.setMode(Copy);assert(use(actor,false));assert(use(roof,false));flush();frame();
    auto dupe=spooner::g_selE;assert(dupe!=e&&props::attached(dupe));
    cfg.setMode(Freeze);assert(use(actor,false)); assert(fixture::get(e).frozen);
    cfg.setMode(Collision);assert(use(actor,false));assert(!fixture::get(e).collision);
    cfg.setMode(Remove);assert(!use(roof,false));assert(use(actor,false));assert(!props::owned(e));
    cfg.setMode(Spawn);assert(use(roof,false));flush();frame();assert(props::attached(spooner::g_selE));
    ui::get(panel).click("Undo");assert(props::count()==1);
    ui::get(panel).click("Clear Toolgun Props");assert(props::count()==1);
    ui::get(panel).click("Clear Toolgun Props");assert(props::count()==0);
    cfg.autoWeld=false;
    assert(use(roof,false));
    flush(); frame();
    assert(!props::attached(spooner::g_selE));
    undo(); assert(props::count()==0);
    puts("PASS from menu selection through all 7 Toolgun modes, undo and double-confirm clear");
}

int main() {
    clickTest();
    edit();
    asynchronous();
    drive(false);
    drive(true);
    verticalFaces();
    surfaceAndRecovery();
    capacity();
    nested();
    puts("PASS Toolgun catalog, ownership, async cancellation, editing, weld, moving car, fallback and cleanup");
}
