// Temporary fits never go through the normal save/upgrade queue. Only a
// confirmed selection is eligible for a favorite update after readback.
namespace bay {
struct Sample {
    Vehicle v{};
    uint64_t model=0;
    uint32_t slot=0,original=0,preview=0;
    double started=0;
} sample;
struct Angle {Vector3 eye{},target{};float fov=44.f;};
Angle camera;
int cam=-1;
bool rendered=false,failed=false;
Vehicle watching{};
uint64_t watchedModel=0;
uint32_t viewSlot=0,hover=0;
double start=0,frame=0,due=0;
float width=1.f,length=2.3f,height=.82f;

void restore(){
    const auto s=sample;
    sample={};
    if(!s.v.valid() || !game::exists(s.v) || game::modelOf(s.v)!=s.model)return;
    const auto actual=readSlot(s.v,s.slot);
    if(wheel::required(s.slot)){
        g_cur.at=0;
        wheel::restore(s.v,s.model,s.slot,s.original,s.preview,actual,s.started);
        return;
    }
    if(actual==s.original)return;
    if(actual!=s.preview && actual!=0)return; // another game edit owns this slot
    if(actual>0)nativeRemove(s.v,uint32_t(actual));
    if(s.original)nativeFit(s.v,s.original);
    g_cur.at=0;
    if(readSlot(s.v,s.slot)!=s.original)
        g_pending.push_back({s.v,s.slot,s.original,util::now()+.4,!s.original,0,false,0,s.model});
}
bool confirm(Vehicle v,uint32_t slot,uint32_t part){
    if(sample.v!=v || sample.slot!=slot || sample.preview!=part ||
       game::modelOf(v)!=sample.model)return false;
    const auto actual=readSlot(v,slot);
    if(wheel::required(slot)){
        if(actual!=part && actual!=sample.original){
            restore();
            util::notify("Wheel change not confirmed");
            return true;
        }
    }else if(actual!=part)return false;
    rememberStock(v,slot,sample.original);
    g_pending.push_back({v,slot,part,util::now()+.4,true,0,true,sample.original,sample.model});
    sample={};
    g_cur.at=0;
    if(!wheel::required(slot))util::notify("Fitted %s",partName(part).c_str());
    return true;
}
void leave(){
    restore();
    if(cam>=0){
        bool owns=CAM::IS_CAM_RENDERING(cam) || !rendered;
        CAM::SET_CAM_ACTIVE(cam,FALSE);
        CAM::DESTROY_CAM(cam,FALSE);
        if(owns && !freecam::active())CAM::RENDER_SCRIPT_CAMS(FALSE,FALSE,0,TRUE,FALSE,0);
    }
    cam=-1;rendered=failed=false;watching={};watchedModel=0;viewSlot=hover=0;
}
void dimensions(uint64_t model){
    width=1.f;length=2.3f;height=.82f;
    if(!game::nativeOk(0x2FAB58182347222Aull))return;
    alignas(16)float a[8]{},b[8]{};
    vh::invoke<void>(0x2FAB58182347222Aull,model,reinterpret_cast<Any>(a),reinterpret_cast<Any>(b));
    float w=(b[0]-a[0])*.5f,l=(b[1]-a[1])*.5f,h=(b[2]-a[2])*.5f;
    if(w>.2f && w<10.f && l>.5f && l<18.f && h>.2f && h<8.f){width=w;length=l;height=h;}
}
Angle angle(uint32_t slot){
    auto it=g_slotIndex.find(slot);
    auto name=it==g_slotIndex.end()?std::string{}:util::lower(g_slots[it->second].name);
    auto has=[&](const char* s){return name.find(s)!=name.npos;};
    const bool rear=has("rear") || has("back") || has("tail") || has("trunk") || has("exhaust") || has("spoiler") || has("diffuser");
    const float sign=rear?-1.f:1.f;
    float w=width,l=length,h=height;
    if(has("rim") || has("wheel") || has("tire") || has("camber") || has("brake") ||
       has("caliper") || has("suspension") || has("ride height") || has("track width"))
        return {{-w-1.95f,l*sign*.90f,.1f,0},{-w*.93f,l*sign*.62f,-h*.35f,0},36};
    if(has("roof") || has("rack") || has("sunroof"))
        return {{-w-1.f,-l*.66f,2*h+1.9f,0},{0,0,h*.8f,0},43};
    if(has("door") || has("skirt") || has("window") || has("mirror") || has("fender"))
        return {{-w-2.85f,l*.38f,.66f,0},{-w*.81f,0,.24f,0},47};
    if(has("hood") || has("engine") || has("bonnet") || has("intake"))
        return {{-w-1.1f,l+1.4f,h+1.42f,0},{0,l*.57f,h*.39f,0},40};
    if(rear || has("front") || has("grille") || has("bumper") || has("light") || has("plate"))
        return {{-w*.9f,sign*(l+2.55f),has("spoiler")?h+1.f:.46f,0},
                {0,sign*l*.87f,has("spoiler")?h*.64f:has("exhaust")?-h*.51f:.05f,0},42};
    return {{-1.68f*l-w,l*1.52f,h+1.1f,0},{0,0,.15f,0},43};
}
Vector3 blend(Vector3 a,Vector3 b,float t){return game::vec(a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t);}
void point(Vehicle v,uint32_t slot,double now){
    if(failed)return;
    const auto dest=angle(slot);
    const bool create=cam<0;
    if(create){
        if(!CAM::IS_GAMEPLAY_CAM_RENDERING() || !game::nativeOk(0x15B993B9A8320786ull) ||
           !game::nativeOk(0xE3C5BF3D6B74C6CBull) || !game::nativeOk(0x1B6BD1B0CCD7EE98ull)){
            failed=true;return;
        }
        cam=CAM::CREATE_CAMERA(util::joaat("DEFAULT_SCRIPTED_CAMERA"),FALSE);
        if(cam<0){failed=true;return;}
        camera=dest;start=now;
        CAM::SET_CAM_ACTIVE(cam,TRUE);
    }
    float t=1.f-std::exp(-11.f*float(std::clamp(now-frame,0.,.25)));
    frame=now;
    camera.eye=blend(camera.eye,dest.eye,t);
    camera.target=blend(camera.target,dest.target,t);
    camera.fov+=(dest.fov-camera.fov)*t;
    auto world=[&](Vector3 q){return game::offset(v,q.x,q.y,q.z);};
    auto eye=world(camera.eye),target=world(camera.target);
    CAM::SET_CAM_COORD(cam,eye,FALSE);
    CAM::POINT_CAM_AT_COORD(cam,target);
    CAM::SET_CAM_FOV(cam,camera.fov);
    if(create)CAM::RENDER_SCRIPT_CAMS(TRUE,TRUE,220,TRUE,FALSE,0);
    rendered=CAM::IS_CAM_RENDERING(cam);
    if(!rendered && now-start>.55){
        CAM::SET_CAM_ACTIVE(cam,FALSE);CAM::DESTROY_CAM(cam,FALSE);
        CAM::RENDER_SCRIPT_CAMS(FALSE,FALSE,0,TRUE,FALSE,0);
        failed=true;cam=-1;
    }
}
void tick(double now){
    const auto row=ui::focused();
    int page=ui::currentMenu();
    if(!row || (page!=g_slotPage && page!=g_fullGroup && page!=g_groupPage && page!=g_wheels && page!=g_moreParts) ||
       freecam::active() || ui::editingLayout() || teleport::busy()){
        if(watching.valid())leave();
        return;
    }
    auto v=game::vehicle();
    uint32_t slot=row->focusSlot?row->focusSlot:row->partSlot;
    if(!slot || !game::exists(v) || v!=g_car.v || game::modelOf(v)!=g_car.model ||
       ENTITY::GET_ENTITY_SPEED(v)>1.5f || ENTITY::IS_ENTITY_DEAD(v)){
        leave();return;
    }
    if(watching!=v || watchedModel!=g_car.model){
        leave();watching=v;watchedModel=g_car.model;dimensions(watchedModel);
    }
    point(v,slot,now);
    uint32_t choice=row->candidate?row->partChoice:0;
    if(slot!=viewSlot || choice!=hover){
        restore();viewSlot=slot;hover=choice;due=now+.10;
    }
    if(sample.v.valid()){
        if(now>due+.35 || wheel::required(slot)){
            const auto actual=readSlot(v,slot);
            if(actual!=sample.preview && (actual==0 || now>due+.35)){
                restore();due=now+3600;
            }
        }
        return;
    }
    if(!choice || now<due || !natives())return;
    for(const auto& pending:g_pending)if(pending.v==v)return;
    hover=choice;
    auto original=readSlot(v,slot);
    if(original<0 || original==choice || choice==kNoWheels || slot==kTireRemoval){due=now+3600;return;}
    if(wheel::required(slot)){
        // An empty slot has no safe return target. Allow explicit repair only.
        if(!wheel::hasOriginal(slot,original) || !wheel::selectable(slot,choice)){
            due=now+3600;return;
        }
        due=now;
        sample={v,watchedModel,slot,uint32_t(original),choice,now};
        wheel::replace(v,choice);
        g_cur.at=0;
        return;
    }
    if(wheelItem(choice) || (original>0 && wheelItem(uint32_t(original)))){
        due=now+3600;return;
    }
    due=now;
    sample={v,watchedModel,slot,uint32_t(original),choice};
    if(original)nativeRemove(v,uint32_t(original));
    nativeFit(v,choice);
    g_cur.at=0;
}
} // namespace bay
