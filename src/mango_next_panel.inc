// The guide ped navigates. A separate, visible game object provides the
// actual geometry, side edges, shadow, obstruction and collision. The scene
// callback can only recolour visible fragments of that object.
namespace panels {
constexpr char marker[]="MANGOMENU_NEXTBOT_PANELS";
constexpr float quarterTurn=1.570796327f;
uint64_t key(){
    static const auto k=util::modelKey("prop_am_wall_board_cork_01a");
    return k;
}
bool available(){
    char s[4]{};
    return GetEnvironmentVariableA("MANGO_NEXTBOT_OBJECT",s,4)==1 && s[0]=='1';
}
bool ours(Entity e,bool recovered=false){
    return e.valid() && game::exists(e) && ENTITY::IS_ENTITY_AN_OBJECT(e) && game::modelOf(e)==key() &&
        (recovered ? ENTITY::DOES_ENTITY_BELONG_TO_THIS_SCRIPT(e) && !ENTITY::GET_ENTITY_CAN_BE_DAMAGED(e)
                   : game::spawnedByKerosene(e));
}
void remove(Entity e,bool recovered=false){
    if (!ours(e,recovered) || game::deleteEntity(e) || !ours(e,recovered)) return;
    ENTITY::FREEZE_ENTITY_POSITION(e,FALSE);
    ENTITY::SET_ENTITY_HAS_GRAVITY(e,TRUE);
    PHYSICS::SET_DISABLE_BREAKING(e,FALSE);
    PHYSICS::SET_DISABLE_FRAG_DAMAGE(e,FALSE);
    engine::entity::setInvincible(toHandle(e),false);
    ENTITY::SET_ENTITY_CAN_BE_DAMAGED(e,TRUE);
    ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&e));
}
struct Geometry {
    float x0,x1,y0,y1,z0,z1;
};
Geometry bounds{};
bool measure(){
    constexpr uint64_t dims=0x2FAB58182347222Aull;
    if (!game::nativeOk(dims)) return false;
    alignas(16) float mn[8]{},mx[8]{};
    vh::invoke<void>(dims,key(),reinterpret_cast<Any>(mn),reinterpret_cast<Any>(mx));
    const auto h=mx[0]-mn[0],d=mx[1]-mn[1],w=mx[2]-mn[2];
    if (!(h>1.7f && h<2.1f && d>.01f && d<.24f && w>1.1f && w<1.7f)) return false;
    bounds={mn[0],mx[0],mn[1],mx[1],mn[2],mx[2]};
    return true;
}
void place(Entity e,Ped p){
    const auto pos=game::coords(p);
    const auto yaw=game::heading(p);
    if(!sane(pos)||!std::isfinite(yaw))return;
    ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(e,p,TRUE);
    ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(p,e,TRUE);
    // Rotate the long side upwards. Use the actual model pivot, which
    // for this wall board is well below its bottom edge.
    ENTITY::SET_ENTITY_ROTATION(e,Vector3{0,quarterTurn,yaw},2,TRUE);
    const auto& g=bounds;
    auto origin=game::coords(e);
    auto mid=game::offset(e,(g.x0+g.x1)*.5f,(g.y0+g.y1)*.5f,(g.z0+g.z1)*.5f);
    if(!sane(mid)||!sane(origin)||game::dist(mid,origin)>2.f)return;
    const Vector3 pivot{pos.x-(mid.x-origin.x),pos.y-(mid.y-origin.y),
                        pos.z-.9f+.5f*(g.x1-g.x0)-(mid.z-origin.z)};
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e,pivot,FALSE,FALSE,FALSE,-1.f);
}
bool create(Ped p,Entity& e){
    Object ob{};
    const auto at=game::coords(p);
    if (!sane(at)||!game::createObject(key(),at,&ob)||!ours(ob))return false;
    e=ob;
    engine::entity::keep(toHandle(e));
    PHYSICS::SET_DISABLE_BREAKING(e,TRUE);
    PHYSICS::SET_DISABLE_FRAG_DAMAGE(e,TRUE);
    ENTITY::SET_ENTITY_CAN_BE_DAMAGED(e,FALSE);
    engine::entity::setInvincible(toHandle(e),true);
    ENTITY::SET_ENTITY_HAS_GRAVITY(e,FALSE);
    ENTITY::FREEZE_ENTITY_POSITION(e,TRUE);
    ENTITY::SET_ENTITY_COLLISION(e,TRUE,TRUE,FALSE);
    ENTITY::SET_ENTITY_VISIBLE(e,TRUE);
    return true;
}
bool corners(Entity e,Vector3 eye,Vector3& tl,Vector3& tr,Vector3& bl){
    if(!ours(e))return false;
    const auto& g=bounds;
    const auto front=game::offset(e,0,g.y1,0),back=game::offset(e,0,g.y0,0);
    const bool positive=game::dist(eye,front)<game::dist(eye,back);
    const float y=positive?g.y1:g.y0;
    // Leave the physical rim alone. Face both broad sides of the object.
    const float za=g.z0+.026f,zb=g.z1-.026f;
    const float left=positive?zb:za,right=positive?za:zb;
    tl=game::offset(e,g.x0+.025f,y,left);
    tr=game::offset(e,g.x0+.025f,y,right);
    bl=game::offset(e,g.x1-.025f,y,left);
    return sane(tl)&&sane(tr)&&sane(bl);
}
} // namespace panels
