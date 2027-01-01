// One route per pack. All velocities are in world metres/second. No pointers
// to game-owned memory survive a tick, and a new vehicle starts a new route.
struct Trail {
    using Probe=engine::world::Probe;
    struct Point { Vector3 at{}; double time=0; };
    std::array<Point,112> points{};
    int head=0,count=0;
    Entity target{};
    Vector3 previous{},velocity{};
    float speed=0;
    double sampled=0,airSince=-1;
    bool driving=false,boat=false,water=false,flying=false;

    static Probe ray(Vector3 from,Vector3 to,Entity ignore,int mask,
                     Vector3* point=nullptr,Entity* obstacle=nullptr){
        if(!sane(from)||!sane(to))return Probe::Unknown;
        const int h=SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from,to,mask,ignore,4);
        if(h<=0)return Probe::Unknown;
        alignas(16) uint64_t hit[2]{},end[2]{},normal[2]{},other[2]{};
        if(vh::invoke<uint32_t>(0xAEF704E212175383ull,h,hit,end,normal,other,FALSE)!=2)
            return Probe::Unknown;
        if(!(hit[0]&255))return Probe::Clear;
        if(point)std::memcpy(point,end,sizeof(*point));
        if(obstacle)*obstacle=Entity{other[0],other[1]};
        return Probe::Hit;
    }
    // Test the local floor, not the topmost roof at the same XY. A missing
    // tile, steep step, or unknown result leaves navigation to the game.
    static bool floorAt(Vector3& v,Entity ignore,float range){
        auto top=v,bottom=v;
        top.z+=range-.55f;bottom.z-=range+1.15f;
        Vector3 floor{};
        if(ray(top,bottom,ignore,1,&floor)!=Probe::Hit || !sane(floor) ||
           std::abs(floor.z+.90f-v.z)>range || std::hypot(floor.x-v.x,floor.y-v.y)>.2f)
            return false;
        v.z=floor.z+.90f;
        return true;
    }
    const Point& recent(int age) const{
        return points[(head+int(points.size())-1-age)%int(points.size())];
    }
    void record(Entity who,Vector3 center,double now){
        const float delta=float(now-sampled);
        const bool changed=target!=who;
        const bool gap=changed || delta<=0 || delta>.45f ||
            game::dist(previous,center)>std::max(16.f,delta*185.f+4.f);
        if(gap){
            head=count=0;
            speed=0;velocity={};airSince=-1;
            flying=water=false;
        }
        target=who;driving=who!=owner;
        if(changed)boat=driving && game::modelIsBoat(game::modelOf(who));
        if(driving){
            const bool air=ENTITY::IS_ENTITY_IN_AIR(who);
            if(!air)airSince=-1;
            else if(airSince<0)airSince=now;
            water=boat || engine::ped::inWater(toHandle(who));
            // Don't switch to flight for a kerb, bump or small jump.
            flying=!water && air && now-airSince>.55 && engine::ped::heightAboveGround(toHandle(who))>4.f;
            auto v=vh::invoke<Vector3>(0x95BE623A0D24F67Eull,who,FALSE);
            if(!sane(v) || std::hypot(v.x,v.y)>180.f || std::abs(v.z)>150.f)v={};
            if(!gap && delta>.001f){
                // Some hosts give a zero vector in a passenger seat.
                const Vector3 measured{(center.x-previous.x)/delta,(center.y-previous.y)/delta,
                                       (center.z-previous.z)/delta};
                const float travel=std::hypot(measured.x,measured.y);
                if(std::hypot(v.x,v.y)<.2f && travel>1.f && travel<160.f)v=measured;
            }
            if(!flying)v.z=0;
            velocity=v;
            const float mps=std::min(145.f,std::hypot(v.x,v.y,v.z));
            speed=gap?mps:speed+(mps-speed)*std::min(1.f,delta*(mps>speed?10.f:13.f));
        }
        previous=center;sampled=now;
        if(!count || game::dist(center,recent(0).at)>(driving?1.85f:1.05f)){
            points[head]={center,now};
            head=(head+1)%int(points.size());
            count=std::min(count+1,int(points.size()));
        }
    }
    float pace(float current,float base,float distance,float dt) const{
        if(!driving)return base;
        const float lead=std::clamp((distance-3.f)*.21f,0.f,14.f);
        const float closing=std::min(11.f,speed*.12f)+base*.32f+lead;
        const float goal=std::clamp(speed+closing*std::min(speed/6.f,1.f),base,166.f);
        return std::clamp(goal,std::max(base,current-95.f*dt),std::max(base,current+74.f*dt));
    }
    static bool behindCamera(Vector3 v){
        const auto eye=engine::screen::cameraPosition();
        const float a=engine::screen::cameraYaw();
        return (v.y-eye.y)*std::cos(a)-(v.x-eye.x)*std::sin(a)<-2.f;
    }
    // Prefer a place we know the player actually drove through. Keep a
    // separation between pursuers when a pack recovers at the same time.
    bool recover(Vector3 center,Vector3& out,int slot) const{
        const float distance=std::clamp(23.f+speed*.47f+slot*4.f,23.f,87.f);
        int tries=0;
        for(int i=0;i<count;++i){
            const auto& p=recent(i);
            if(sampled-p.time>12.)break;
            auto v=p.at;
            if(game::dist(center,v)<distance || !behindCamera(v))continue;
            if(++tries>4)break;
            if(!flying && !water && !floorAt(v,target,1.8f))continue;
            if(water)v.z+=.45f;
            Vector3 foot=v,top=v;foot.z-=.64f;top.z+=.87f;
            if(ray(foot,top,target,83)!=Probe::Clear)continue;
            out=v;return true;
        }
        return driving && spawn(center,out,slot);
    }
    bool spawn(Vector3 center,Vector3& out,int slot) const{
        if(!driving || (!water && !flying && speed<4.f))return false;
        const float h=std::hypot(velocity.x,velocity.y);
        const float yaw=game::heading(target);
        const float dx=h>1.f?velocity.x/h:-std::sin(yaw),dy=h>1.f?velocity.y/h:std::cos(yaw);
        const float gap=std::clamp(18.f+speed*.48f+slot*4.f,19.f,90.f);
        for(float side:{0.f,3.f,-3.f}){
            Vector3 v{center.x-gap*dx-side*dy,center.y-gap*dy+side*dx,center.z};
            if(!water && !flying && !floorAt(v,target,2.4f))continue;
            if(water)v.z+=.45f;
            Vector3 foot=v,top=v;foot.z-=.66f;top.z+=.88f;
            if(ray(foot,top,target,83)!=Probe::Clear)continue;
            out=v;return true;
        }
        return false;
    }
    Vector3 aim(Vector3 at,Vector3 center,float pace) const{
        float nearest=game::dist(at,center);
        int best=-1;
        for(int i=0;i<count && sampled-recent(i).time<6.;++i){
            const auto gap=game::dist(recent(i).at,at);
            if(gap+.12f<nearest){nearest=gap;best=i;}
        }
        // Follow the bend rather than cutting across the inside of a turn.
        const float look=std::clamp(2.f+pace*.18f,4.f,19.f);
        if(best>=0 && nearest<14.f){
            const auto start=recent(best).at;
            for(int i=best-1;i>=0;--i){
                if(game::dist(recent(i).at,start)>=look)return recent(i).at;
            }
        }
        return center;
    }
    bool advance(Runner& b,Vector3 at,Vector3 center,float d,float dt,Entity car) const{
        if(!(dt>0) || d<(driving?2.55f:1.55f) ||
           (driving && !flying && !water && speed<3.f && b.pace<17.f))return false;
        if(PED::IS_PED_CLIMBING(b.ped)||PED::IS_PED_VAULTING(b.ped)||PED::IS_PED_RAGDOLL(b.ped))return false;
        auto waypoint=aim(at,center,b.pace);
        if(water)waypoint.z+=.45f;
        const bool glide=water || flying;
        const float dx=waypoint.x-at.x,dy=waypoint.y-at.y,dz=glide?waypoint.z-at.z:0.f;
        const float length=std::hypot(dx,dy,dz);
        if(length<.1f || !std::isfinite(length))return false;
        // Account for any native ped motion between ticks. Cap the step
        // even at very low FPS and never cross the target's centre.
        const float moved=b.assisted?std::max(0.f,((at.x-b.sent.x)*dx+(at.y-b.sent.y)*dy+
                          (at.z-b.sent.z)*dz)/length):0.f;
        const float step=std::min({b.pace*std::min(dt,.075f)-moved,7.5f,length,d-(driving?2.25f:1.25f)});
        if(step<=.005f){b.sent=at;b.assisted=true;b.boost=0;return true;}
        const float t=step/length;
        Vector3 to{at.x+dx*t,at.y+dy*t,at.z+dz*t};
        const Entity skip=b.panel.valid()?b.panel:b.ped;
        if(!glide && !floorAt(to,skip,.58f+.50f*step))return false;
        // Check the whole stride, including both sides of the physical
        // panel. Ignore the guide ped via mask 83. Unknown means blocked.
        const float len=std::max(.01f,std::hypot(dx,dy));
        for(float offset:{0.f,-.48f,.48f}){
            Vector3 a=at,z=to;
            a.x-=dy/len*offset;z.x-=dy/len*offset;
            a.y+=dx/len*offset;z.y+=dx/len*offset;
            a.z+=offset==0?-.44f:.08f;z.z+=offset==0?-.44f:.08f;
            Entity hit{};
            const auto test=ray(a,z,skip,83,nullptr,&hit);
            if(test!=Probe::Clear && !(test==Probe::Hit && hit==car && d-step<3.1f)){
                b.blockedUntil=sampled+.12;
                return false;
            }
        }
        if(len>.1f)ENTITY::SET_ENTITY_HEADING(b.ped,std::atan2(-dx,dy));
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(b.ped,to,TRUE,TRUE,TRUE,-1.f);
        b.sent=to;b.assisted=true;b.boost=0;
        return true;
    }
};
Trail trail{};
