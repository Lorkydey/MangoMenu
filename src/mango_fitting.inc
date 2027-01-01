// Fitting room for the active story lead. Only an explicit selection
// invokes a wardrobe action. Browsing dresses a disposable stand-in.
namespace fitting {
int clothing=-1, advanced=-1, saved=-1, rotation=0;
constexpr float rad=.01745329252f;
struct Frame { float z, range, rise, angle=0; };
Frame framing(int page) {
    // Character origin is at the hips (see visuals' head and foot probes).
    using View=bodyshape::StudioView;
    switch(bodyshape::studioView(page)){
        case View::Head:return {.56f,.85f,.02f,8};
        case View::Jaw:return {.51f,.85f,.01f,31};
        case View::Side:return {.56f,.92f,.02f,71};
        case View::Chest:return {.30f,1.66f,.02f,12};
        case View::Waist:return {.02f,1.64f,.02f,32};
        case View::Legs:return {-.46f,1.93f,.10f,15};
        case View::Arms:return {.19f,1.91f,.04f,51};
        case View::Back:return {.33f,1.79f,.06f,165};
        default:break;
    }
    if(page==closet::rewards || (page==g_catMenu && g_cat==closet::tattooCat)){
        switch(closet::inkCamera){
            case 1:return {.29f,1.67f,.06f};
            case 2:return {.26f,1.84f,.06f,180};
            case 3:return {.18f,1.88f,.06f,73};
            case 4:return {-.46f,1.86f,.08f,15};
            case 5:return {.53f,.95f,.02f,22};
            default:return {-.045f,3.10f,.18f};
        }
    }
    if(page==g_catMenu && g_cat>=0 && g_cat<kCatCount) {
        const auto name=kCats[g_cat].name;
        auto is=[&](const char* s){return !strcmp(name,s);};
        if(is("Nails"))return {-.24f,.78f,.11f,72};
        if(is("Hair Color") || is("Facial Hair & Brow Color") || is("Eyebrows") ||
           is("Makeup") || is("Grills"))return {.53f,.91f,.025f,10};
        if(is("Tattoos") || is("Chest Hair"))return {.08f,2.52f,.06f,24};
        if(is("Shoes") || is("Socks"))return {-.77f,1.18f,.24f,31};
        if(is("Pants") || is("Shorts") || is("Skirts") || is("Leggings") ||
           is("Bikini Bottoms & Leggings"))return {-.42f,2.02f,.14f};
        if(is("Hats & Caps") || is("Helmets") || is("Masks") || is("Glasses") ||
           is("Headphones & Earbuds") || is("Hairstyles") || is("Facial Hair") ||
           is("Piercings & Earrings"))return {.53f,1.01f,.025f};
        if(is("Bags"))return {.22f,2.32f,.11f,150};
        if(is("Watches") || is("Bracelets") || is("Gloves") || is("Rings"))
            return {-.035f,1.88f,.16f,28};
        if(is("T-Shirts & Tops") || is("Shirts") || is("Sweatshirts") || is("Hoodies") ||
           is("Jackets & Coats") || is("Vests & Gilets") || is("Bras & Bikini Tops") ||
           is("Necklaces & Chains") || is("Body Armor"))return {.31f,1.92f,.1f};
    }
    return {-.045f,3.10f,.18f};
}
bool pageVisible(int page) {
    return page>=0 && (modelStudio::page(page) || bodyshape::studioView(page)!=bodyshape::StudioView::Off ||
        page==sets || page==saved || page==closet::rewards || page==closet::studio || page==clothing ||
        page==g_catMenu || page==g_wearingMenu || page==g_outfitsMenu ||
        page==closet::groups[closet::Clothing] || page==closet::groups[closet::Accessories] ||
        page==closet::groups[closet::Beauty] || (page==g_liveLooks && g_liveMode==Live::Story));
}
bool eligible(Ped p) {
    return ui::settings.previews && !ui::editingLayout() && !ui::textInputActive() &&
           !freecam::active() && !spooner::active() && !noclip::active() && !teleport::busy() &&
           !firstperson::on() && !closet::order.running && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() &&
           !CAM::IS_SCREEN_FADED_OUT() && !CAM::IS_SCREEN_FADING_OUT() && !CAM::IS_SCREEN_FADING_IN() &&
           alive(p) && p==game::basePed() && p==persPed() && !game::vehicle().valid() &&
           !PED::IS_PED_RAGDOLL(p) && !PED::IS_PED_FALLING(p);
}
bool hasCamera() {
    for(auto h:{0x15B993B9A8320786ull,0x1B6BD1B0CCD7EE98ull,0x9EC7FF3778D6A435ull,
                0x611B6219061182BEull,0xE3C5BF3D6B74C6CBull,0x77262BD6D89991A6ull,
                0x3AC92C60BBEA0759ull,0x2802AEBAB1981F49ull,
                0x5CE1AA79C886F927ull,0xAEF704E212175383ull})
        if(!game::nativeOk(h))return false;
    return true;
}
struct Camera {
    Ped owner{};
    int handle=-1;
    bool seen=false, failed=false;
    Frame shot{};
    double started=0, last=0, probe=0;
    float wall=10, range=0, side=0;
    Vector3 eye{};
    // The full line from the subject to the lens must be clear. A fixed
    // minimum orbit radius can put the camera behind a close wall.
    Vector3 checkedOrigin{}, checkedEnd{}, lastDirection{};
    float detour=0.f;
    double reevaluate=0;
    bool constrained=false;
    static float clearFraction(Ped p,Vector3 from,Vector3 to) {
        // Map, vehicles, objects and glass, excluding the subject and peds.
        // Keep glass in the test. A pending/invalid synchronous result isn't
        // evidence of an unobstructed view.
        const int h=SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from,to,83,p,4);
        alignas(16) uint64_t hit[2]{},end[2]{},normal[2]{},ent[2]{};
        if(vh::invoke<uint32_t>(0xAEF704E212175383ull,h,hit,end,normal,ent,FALSE)!=2)return 0.f;
        if(!(hit[0]&255))return 1.f;
        Vector3 point{};
        memcpy(&point,end,sizeof point);
        const float d=game::dist(from,point), len=game::dist(from,to);
        return std::isfinite(d) && len>.01f ? std::clamp((d-.18f)/len,0.f,1.f) : 0.f;
    }
    bool place(Ped p,Vector3 origin,Vector3 forward,double now,float k,bool start,Vector3& aim) {
        const float shift=side*shot.range*1.25f;
        auto direction=[&](float extra) {
            const float a=(shot.angle+extra)*rad;
            return game::vec(forward.x*std::cos(a)+forward.y*std::sin(a),
                             forward.y*std::cos(a)-forward.x*std::sin(a),0.f);
        };
        auto endpoint=[&](Vector3 dir,float edge=0.f) {
            return game::vec(origin.x+dir.x*shot.range+dir.y*(shift+edge),
                             origin.y+dir.y*shot.range-dir.x*(shift+edge),origin.z+shot.rise);
        };
        auto clearance=[&](Vector3 dir,float best) {
            float free=clearFraction(p,origin,endpoint(dir));
            // Bracket the lens at doors and corners, not just its centre.
            if(free>best)free=std::min(free,clearFraction(p,origin,endpoint(dir,.095f)));
            if(free>best)free=std::min(free,clearFraction(p,origin,endpoint(dir,-.095f)));
            return free;
        };
        auto dir=direction(detour);
        const auto end=endpoint(dir);
        const bool changed=start || game::dist(checkedOrigin,origin)>.018f ||
            game::dist(checkedEnd,end)>.025f;
        if(changed || now>=probe) {
            probe=now+.10;
            float best=clearance(dir,0.f);
            // Keep a good angle while turning, and return to the requested
            // side only when it is really clear. Never sweep across a wall.
            const bool scanDue=now>=reevaluate;
            if(detour!=0.f && scanDue) {
                reevaluate=now+.45;
                const float front=clearance(direction(0),0.f);
                if(front>=.96f || front>best+.14f){best=front;detour=0.f;}
            }
            if(best<.68f && (start || scanDue || best*shot.range<.55f)) {
                reevaluate=now+.45;
                for(float a:{48.f,-48.f,88.f,-88.f,132.f,-132.f,180.f,0.f}){
                    if(a==detour)continue;
                    const float free=clearance(direction(a),best);
                    if(free>best+.07f || (free>best && best*shot.range<.53f)) {
                        best=free;detour=a;
                    }
                    if(best>.94f)break;
                }
            }
            dir=direction(detour);
            checkedOrigin=origin;checkedEnd=endpoint(dir);
            wall=best*shot.range;
        }
        if(wall<.51f)return false;
        constrained=detour!=0 || wall+.025f<shot.range;
        if(start || game::dist(lastDirection,dir)>.6f)range=shot.range;
        lastDirection=dir;
        range=std::min({wall,shot.range,range+(shot.range-range)*k});
        const float scale=std::min(1.f,range/shot.range);
        aim=game::vec(origin.x+dir.y*shift*scale,origin.y-dir.x*shift*scale,origin.z);
        eye=game::vec(aim.x+dir.x*range,aim.y+dir.y*range,aim.z+shot.rise*scale);
        return true;
    }
    bool ours() const {
        if(handle<0)return false;
        if(CAM::IS_CAM_RENDERING(handle))return true;
        return !CAM::IS_GAMEPLAY_CAM_RENDERING() && game::nativeOk(0x13D4BE90ACAD1FDAull) &&
               game::dist(CAM::GET_FINAL_RENDERED_CAM_COORD(),eye)<.17f;
    }
    void close(bool blend) {
        if(handle>=0) {
            blend=blend && !constrained;
            // A cutscene, Freecam or a different script can already own the view.
            bool release=ours() && !freecam::active() && !spooner::active();
            if(release)CAM::RENDER_SCRIPT_CAMS(FALSE,blend?TRUE:FALSE,blend?210:0,TRUE,FALSE,0);
            CAM::SET_CAM_ACTIVE(handle,FALSE);
            CAM::DESTROY_CAM(handle,FALSE);
        }
        *this=Camera{};
        rotation=0;
    }
    bool update(Ped p,int page,double now) {
        if(owner!=p){close(false);owner=p;}
        if(failed)return false;
        const bool start=handle<0;
        Frame dest=framing(page);
        dest.angle+=float(rotation);
        const float dx=ui::menuX()+ui::menuWidth()*.5f;
        const float bias=dx<.39f?.13f:dx>.61f?-.13f:0.f;
        if(start) {
            if(!CAM::IS_GAMEPLAY_CAM_RENDERING())return false;
            if(!hasCamera()){failed=true;return false;}
            if(now<probe)return false;
            shot=dest; side=bias; started=now;
        }else if(!ours()){
            if(seen || now-started>.65) {
                // Retry a handoff only after the game is rendering again.
                const bool unsupported=!seen;
                close(false);owner=p;failed=unsupported;
                return false;
            }
        }else seen=true;
        const float dt=float(std::clamp(now-last,0.,.20));
        last=now;
        const float k=1.f-std::exp(-11.f*dt);
        auto ease=[k](float& x,float y){x+=(y-x)*k;};
        ease(shot.z,dest.z);ease(shot.range,dest.range);ease(shot.rise,dest.rise);ease(side,bias);
        shot.angle+=std::remainder(dest.angle-shot.angle,360.f)*k;
        Vector3 origin=game::coords(p);
        origin.z+=shot.z;
        Vector3 front=ENTITY::GET_ENTITY_FORWARD_VECTOR(p);
        const float mag=std::hypot(front.x,front.y);
        if(mag>.5f && mag<1.5f){front.x/=mag;front.y/=mag;}
        else {const float h=game::heading(p);front=game::vec(-std::sin(h),std::cos(h),0);}
        Vector3 aim{};
        if(!place(p,origin,front,now,k,start,aim)){
            // In a space too small even for a close-up let the game's own
            // collision-aware view take over. Don't create a lens every tick.
            if(handle>=0)close(false);
            owner=p;probe=now+.44;
            return false;
        }
        const float fov=std::clamp(2.f*std::atan(.384f*shot.range/range)/rad,37.f,86.f);
        if(start){
            handle=CAM::CREATE_CAMERA(util::joaat("DEFAULT_SCRIPTED_CAMERA"),FALSE);
            if(handle<0){failed=true;return false;}
            if(game::nativeOk(0x8D59EC9B56DBFD7Dull))CAM::SET_CAM_NEAR_CLIP(handle,.045f);
        }
        CAM::SET_CAM_COORD(handle,eye,FALSE);
        CAM::POINT_CAM_AT_COORD(handle,aim);
        CAM::SET_CAM_FOV(handle,fov);
        if(start){
            CAM::SET_CAM_ACTIVE(handle,TRUE);
            CAM::RENDER_SCRIPT_CAMS(TRUE,!constrained,constrained?0:235,TRUE,FALSE,0);
        }
        return seen;
    }
} camera;

// Resolve by row identity, never by translated label or by the address of a
// row (search and reload replace them).
using Worn=metaped::Worn;
using Ids=std::vector<uint32_t>;
bool has(const Ids& v,uint32_t id){return std::find(v.begin(),v.end(),id)!=v.end();}
Ids requestFor(int page,uint32_t row,Ped p,int male){
    if(!row)return {};
    if(page==sets){
        if(row>std::size(mangoLooks) || !validLook(mangoLooks[row-1],male))return {};
        const auto& ids=male?mangoLooks[row-1].jason:mangoLooks[row-1].lucia;
        return {ids.begin(),ids.end()};
    }
    if(page==g_catMenu || page==closet::rewards)return {row};
    Ids ids;
    auto add=[&](uint32_t id){if(id && isClothing(id) && !has(ids,id))ids.push_back(id);};
    util::Ini file;
    if(!loadOutfits(file))return {};
    if(page==saved){
        auto slot=readSlot(file,int(row));
        if(slot.empty() || slot.model!=game::modelOf(p))return {};
        if(!slot.o.exact.empty()){for(auto& x:slot.o.exact)add(x.item);}
        else for(auto& k:slot.o.keys)add(uint32_t(k.lo));
    }else if(page==g_outfitsMenu){
        auto list=file.get(util::fmt("%s_%u",male?"jason":"lucia",row));
        for(auto& raw:util::split(list,',')){
            auto h=util::trim(raw);
            if(h.empty() || h.front()=='=' || h.rfind("wear:",0)==0 || h.rfind("look:",0)==0)continue;
            add(uint32_t(strtoul(h.c_str()+(h.rfind("live:",0)==0?5:0),nullptr,16)));
        }
        for(auto& x:decode(list).exact)add(x.item);
    }
    return ids;
}

// Assemble a complete look without writing a single piece to the active
// character. Parts such as an unchanged pair of shoes are deliberately
// carried over for separates. A preset replaces the outfit as a whole.
struct Plan {
    Ids items,required;
    uint32_t service=0;
    bool sameService(const Worn& w) const {
        if(!service || service==w.item)return false;
        const auto* target=catalog(service);
        if(!target || target->cat==closet::tattooCat)return false; // Ink is additive.
        if(target->cat==closet::hairCat && salon::hairSlot(w.cat))return true;
        const auto* c=catalog(w.item);
        return c && c->parts==target->parts && c->cat==target->cat;
    }
    uint32_t outfit=0;
    uint64_t model=0,donor=0;
    int variation=0;
    bool build(int page,uint32_t row,Ped p) {
        const int lead=whoMale();
        model=game::modelOf(p);
        outfit=storyOutfit();
        if(modelStudio::previewPage(page)){
            const auto pick=modelStudio::choice(row);
            if(!model || !modelStudio::canUse(p,pick) || !metaped::canDress(nullptr))return false;
            for(auto native:{0x805BFB3500369134ull,0x37B27ED0E86B4B03ull,0x53E25C7ADC65CCAEull,
                            0x294E68AB82610485ull,0xF6BAC47309907DF6ull,0x066C9A3A33F10EBFull})
                if(!game::nativeOk(native))return false;
            donor=pick.key;variation=pick.index;
            return true;
        }
        auto want=requestFor(page,row,p,lead);
        // Dress only the fitting helper. These are plain catalogue tanks
        // and shorts for each lead. Never apply them with the tattoo.
        if(closet::inkSportswear && (page==closet::rewards || (page==g_catMenu && g_cat==closet::tattooCat)) &&
           want.size()==1 && (lead==0 || lead==1)){
            want.push_back(lead?0x2A7DE5DDu:0x3E570229u);
            want.push_back(lead?0x778E9A99u:0xC3EB6CFBu);
        }
        if(!model || want.empty() || want.size()>32 || !metaped::canDress(nullptr))return false;
        for(auto native:{0x805BFB3500369134ull,0x37B27ED0E86B4B03ull,0x53E25C7ADC65CCAEull,
                        0x294E68AB82610485ull,0xF6BAC47309907DF6ull,0x066C9A3A33F10EBFull})
            if(!game::nativeOk(native))return false;
        std::vector<Worn> worn;
        if(!metaped::worn(p,&worn,nullptr) || worn.empty())return false;
        Ids types,parts;
        uint32_t replace=0;
        const int gender=metaped::bodyGender(p);
        bool different=false;
        for(auto id:want) {
            auto* c=catalog(id);
            if(!c || !closet::wearable(*c) ||
               (!isClothing(id) && (!(page==g_catMenu || page==closet::rewards) || !kCats[c->cat].group)) ||
               (c->gender && c->gender!=(lead?1:2)) || metaped::itemFits(id,gender)==0)return false;
            if(std::none_of(worn.begin(),worn.end(),[&](const Worn& w){return w.item==id;}))different=true;
            if(kCats[c->cat].group){service=id;continue;}
            replace|=placesOf(id).replaces;
            types.push_back(c->parts);
            for(auto cat:partsOf(id))parts.push_back(cat);
        }
        if(!different && (page==g_catMenu || page==closet::rewards))return false;
        items=required=want;
        const bool full=page==sets || (replace&(kTop|kLegs))==(kTop|kLegs);
        for(const auto& w:worn){
            if(!w.item || isBody(w.item) || has(items,w.item) || sameService(w))continue;
            const auto* c=catalog(w.item);
            if(!c || !closet::wearable(*c) || (c->gender && c->gender!=(lead?1:2)))continue;
            const bool cosmetic=kCats[c->cat].group==1 || metaped::hair(w.cat);
            if(!cosmetic){
                if(!isClothing(w.item))continue;
                const auto occupied=placesOf(w.item).places;
                if((occupied & kLegs) && (occupied & kTop) && (occupied & replace) &&
                   (occupied & (kLegs|kTop) & ~replace))return false;
                if(full || has(parts,w.cat) || has(types,c->parts) || (occupied & replace))continue;
                // Don't reveal a half-built character when only the accessory
                // has arrived and the original clothing is still streaming.
                if(occupied & (kTop|kLegs|kFeet))required.push_back(w.item);
            }
            items.push_back(w.item);
        }
        return items.size()<=64;
    }
    // Some hosts layer the requested look over a default outfit on a new
    // ped. Only remove conflicting extras on the stand-in, after delivery.
    bool conflict(const Worn& w) const {
        if(donor || !w.item || has(items,w.item) || metaped::bodyPart(w.cat))return false;
        if(sameService(w))return true;
        if(!isClothing(w.item))return false;
        const auto* old=catalog(w.item);
        const auto slots=placesOf(w.item).places;
        for(auto id:items)if(isClothing(id)){
            if(old->parts==catalog(id)->parts || (slots & placesOf(id).replaces))return true;
        }
        return (slots & (kOuter|kVest|kHead))!=0;
    }
};

// No temporary wear, unequip or restoration requests on the real player.
// A late async response can refer only to a disposable, non-player ped.
bool disposable(Ped h) {
    if(!game::exists(h) || h==game::me() || h==game::basePed())return false;
    for(auto lead:{kJason,kLucia}){
        auto ref=PERSCHAR::VI_GET_PERSISTENT_CHARACTER(lead);
        if(ref.valid() && PERSCHAR::_GET_PERSCHAR_PED_INDEX(ref)==h)return false;
    }
    return true;
}
void retire(Ped& h){
    if(disposable(h)){
        ENTITY::SET_ENTITY_VISIBLE(h,FALSE);
        if(!game::deleteEntity(h) && disposable(h)){
            // Keep a deferred deletion out of the scene and release our handle.
            auto away=game::coords(h);away.z-=25.f;
            game::teleport(h,away);
            ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&h));
        }
    }
    h={};
}
bool hiddenElsewhere(){
    return player::state().invisible || freecam::ghostOn();
}
struct Placement {
    Vector3 pos{};
    float heading=0;
    void align(Ped p,Ped actor,bool first=false){
        const auto here=game::coords(p);
        if(first || game::dist(pos,here)>.012f){
            pos=here;
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor,pos,TRUE,TRUE,FALSE,-1.f);
        }
        const float h=game::heading(p);
        if(first || std::abs(h-heading)>.002f)ENTITY::SET_ENTITY_HEADING(actor,heading=h);
    }
};
struct Display {
    Ped owner{},actor{};
    uint32_t outfit=0,row=0;
    int page=-1;
    Placement placement;
    bool matches(int menu,uint32_t id,Ped p) const {
        return actor.valid() && owner==p && page==menu && row==id;
    }
    void close() {
        // Only undo visibility we changed. Never unhide a ghost/invisible player.
        if(owner.valid() && game::exists(owner) && !hiddenElsewhere())
            ENTITY::SET_ENTITY_VISIBLE(owner,TRUE);
        owner={};
        retire(actor);
    }
    bool present(Ped p,Ped& h,uint32_t base,int menu,uint32_t id,const Placement& ready){
        if(!disposable(h) || hiddenElsewhere() || (!owner.valid() && !ENTITY::IS_ENTITY_VISIBLE(p)))return false;
        ENTITY::SET_ENTITY_VISIBLE(h,TRUE);
        if(!ENTITY::IS_ENTITY_VISIBLE(h)){ENTITY::SET_ENTITY_VISIBLE(h,FALSE);return false;}
        ENTITY::SET_ENTITY_VISIBLE(p,FALSE);
        if(ENTITY::IS_ENTITY_VISIBLE(p)){ENTITY::SET_ENTITY_VISIBLE(h,FALSE);return false;}
        retire(actor);
        owner=p;actor=h;h={};outfit=base;
        page=menu;row=id;placement=ready;
        return true;
    }
    bool maintain(Ped p,bool dressing=false) {
        if(!actor.valid())return true;
        if(owner!=p || !disposable(actor) || !alive(actor) || hiddenElsewhere() ||
           (!dressing && storyOutfit()!=outfit) || !ENTITY::IS_ENTITY_VISIBLE(actor))return false;
        placement.align(p,actor);
        if(ENTITY::IS_ENTITY_VISIBLE(p))ENTITY::SET_ENTITY_VISIBLE(p,FALSE);
        return true;
    }
} display;
struct Staging {
    Ped owner{},helper{};
    Placement placement;
    int page=-1;
    uint32_t row=0;
    size_t queued=0;
    Plan plan;
    Ids removed;
    uint64_t serial=0;
    bool spawning=false,dressed=false,applied=false;
    double accessoryAt=0;
    Ids priorBeard,lastBeard;
    static Ids beard(Ped h){return wearparts::items(beardPieces(h));}
    double expires=0,next=0;
    int stable=0;
    bool active() const {return owner.valid();}
    void cancel(){
        ++serial;
        retire(helper);
        owner={};plan={};removed.clear();priorBeard.clear();lastBeard.clear();spawning=dressed=applied=false;
        next=expires=0;stable=0;
    }
    bool valid() const {
        return active() && game::me()==owner && game::basePed()==owner && alive(owner) &&
               game::modelOf(owner)==plan.model && storyOutfit()==plan.outfit && persPed()==owner;
    }
    void start(Ped p,Plan&& look,double now,int menu,uint32_t id){
        owner=p;plan=std::move(look);
        page=menu;row=id;
        spawning=true;expires=now+3.5;
        const auto token=++serial;
        // The helper model is the loaded lead. Creation still has to wait on
        // some hosts. Check the focus token after every yielding operation.
        if(jobs::post("",[this,token]{
            --queued; // Includes older cancelled requests until the worker reaches them.
            if(token!=serial)return;
            if(!valid()){spawning=false;return;}
            const auto key=plan.model;
            Ped h{};
            if(game::loadModel(key,750) && token==serial && valid()){
                auto pos=game::coords(owner);pos.z-=25.f;
                if(!game::createHelperPed(key,pos,game::heading(owner),&h))h={};
            }
            game::releaseModel(key);
            if(!disposable(h)){if(token==serial)spawning=false;return;}
            ENTITY::SET_ENTITY_VISIBLE(h,FALSE);
            if(token!=serial || !valid() || game::modelOf(h)!=key){
                if(token==serial)spawning=false;
                retire(h);return;
            }
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(h,TRUE,TRUE);
            ENTITY::SET_ENTITY_COLLISION(h,FALSE,FALSE,FALSE);
            ENTITY::SET_ENTITY_INVINCIBLE(h,TRUE);
            ENTITY::FREEZE_ENTITY_POSITION(h,TRUE);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(h,TRUE);
            if(game::nativeOk(0x66DA58F19C8C2ECBull))PED::SET_PED_CAN_PLAY_AMBIENT_ANIMS(h,FALSE);
            if(game::nativeOk(0x126CE6A66E641EC1ull))TASK::TASK_STAND_STILL(h,-1);
            if(plan.donor){
                // h remains local until the worker finishes. An arrow press can
                // invalidate its serial while the game's streaming call yields.
                const auto donor=plan.donor;
                const int variant=plan.variation;
                const auto current=[this,token,h,key]{
                    return token==serial && valid() && disposable(h) && game::modelOf(h)==key &&
                           ui::currentMenu()==page && ui::focused() && ui::focused()->fittingId==row;
                };
                std::string why;
                const auto r=looks::previewFrom(h,donor,variant,current,&why);
                if(r!=looks::Result::Done || !current()){
                    if(token==serial){
                        spawning=false;
                        util::log("3D Model: preview %llX/%d unavailable (%s)",(unsigned long long)donor,variant,why.c_str());
                    }
                    retire(h);return;
                }
                // The game accepted the outfit. Let its components stream in
                // before presentation. Never dress the real lead on focus.
                accessoryAt=util::now()+.22;
                dressed=true;
            }
            spawning=false;
            helper=h;
        }))++queued;
        else spawning=false;
    }
    // Reads only the stand-in. Keep it hidden until the entire outfit has
    // appeared on consecutive ticks. Leave the last complete frame visible.
    bool advance(double now){
        if(!valid() || now>expires)return false;
        if(spawning)return true;
        if(!disposable(helper) || !alive(helper))return false;
        ENTITY::SET_ENTITY_VISIBLE(helper,FALSE);
        if(now<next)return true;
        next=now+.045;
        std::vector<Worn> worn;
        if(!metaped::worn(helper,&worn,nullptr))return true;
        if(plan.donor && (now<accessoryAt || worn.empty()))return true;
        if(!dressed){
            if(plan.service && isFacialHair(plan.service))priorBeard=beard(helper);
            accessoryAt=now+.36;
            if(!metaped::dress(helper,plan.items,nullptr))return false;
            dressed=true;expires=now+2.35;
            return true;
        }
        for(auto id:plan.required){
            if(std::none_of(worn.begin(),worn.end(),[&](const Worn& w){return w.item==id;})){
                if(plan.service && id==plan.service){
                    if(isFacialHair(id)){
                        auto parts=beard(helper);
                        const bool complete=!parts.empty() && parts!=priorBeard && parts==lastBeard;
                        lastBeard=std::move(parts);
                        if(complete)continue;
                    }else if(!applied && now>=accessoryAt){
                        // Some salon overlays stream separately from the base outfit.
                        metaped::PieceKey key;
                        if(!metaped::pieceKey(helper,id,&key,nullptr) || uint32_t(key.lo)!=id)return false;
                        key=allLods(key);
                        if(metaped::pieceLoaded(key)==1){
                            if(!metaped::wearPiece(helper,key))return false;
                            applied=true;
                        }else{
                            if(!metaped::requestPiece(key,nullptr))return false;
                            accessoryAt=now+.16;
                        }
                    }
                }
                stable=0;return true;
            }
        }
        bool overlap=false;
        for(const auto& w:worn)if(plan.conflict(w)){
            overlap=true;
            if(has(removed,w.item))continue;
            if(!metaped::removeItem(helper,w.item,nullptr))return false;
            removed.push_back(w.item);
        }
        if(overlap){stable=0;return true;}
        // Move into place while still hidden. Let the stand pose settle at
        // ground level before showing it, without restarting it on reveal.
        placement.align(owner,helper,stable==0);
        if(++stable<2)return true;
        if(!display.present(owner,helper,plan.outfit,page,row,placement))return false;
        if(plan.donor)util::log("3D Model: double ready %llX/%d",(unsigned long long)plan.donor,plan.variation);
        cancel();
        return true;
    }
} staging;

struct Focus {
    int page=-1;
    uint32_t row=0;
    Ped ped{};
    double since=0;
    bool tried=false,confirmed=false,retried=false;
} focus;
void clearPreview(){
    staging.cancel();
    display.close();
}
void orbit(int step){
    if(camera.handle<0)return;
    rotation+=step*15;
    if(rotation>180)rotation-=360;
    if(rotation< -180)rotation+=360;
}
void bindRow(ui::Menu& m,uint32_t id,bool rotate,bool outfit){
    auto& row=m.items.back();
    row.fittingId=id;
    if(rotate && id)row.browse=orbit;
    auto label=row.value;
    row.value=[label,id]{
        if(focus.row==id && focus.page==ui::currentMenu() && !focus.confirmed &&
           display.matches(focus.page,id,focus.ped) && !staging.active())
            return i18n::tr("Preview");
        if(focus.row==id && focus.page==ui::currentMenu() && !focus.confirmed &&
           (display.actor.valid() || staging.active() || jobs::busy()))return i18n::tr("Loading");
        if(focus.row==id && focus.page==ui::currentMenu() && !focus.confirmed &&
           modelStudio::previewPage(focus.page) && focus.tried && !staging.active() && !display.actor.valid())
            return i18n::tr("Preview unavailable");
        return label?label():std::string{};
    };
    auto choose=row.fn;
    row.fn=[choose,id,outfit]{
        const auto page=ui::currentMenu();
        const auto p=game::me();
        const double now=util::now();
        static double lastConfirm=-1;
        if(focus.confirmed && focus.row==id && focus.page==page && focus.ped==p && now-lastConfirm<.22)return;
        // A complete outfit is applied in a worker over multiple frames.
        // Keep only the matching preview during that job. Individual items
        // and salon actions still hand back the player before their callback.
        const bool cover=outfit && !jobs::busy() && display.matches(page,id,p);
        staging.cancel();
        if(!cover)display.close();
        focus={page,id,p,0,true,true};
        lastConfirm=now;
        if(choose)choose();
        if(cover && !jobs::busy())display.close();
    };
}
void bind(ui::Menu& m,uint32_t id,bool rotate){bindRow(m,id,rotate,false);}
void bindOutfit(ui::Menu& m,uint32_t id,bool rotate){bindRow(m,id,rotate,true);}

void tick(double now) {
    const auto* row=ui::focused();
    const int page=row?ui::currentMenu():-1;
    const bool visible=pageVisible(page);
    const Ped p=visible?game::me():Ped{};
    const bool on=visible && eligible(p);
    bool showing=false;
    if(on)showing=camera.update(p,page,now) || CAM::IS_GAMEPLAY_CAM_RENDERING();
    else if(camera.owner.valid())camera.close(!visible);

    const uint32_t id=visible && row->badge!=ui::Badge::NA?row->fittingId:0;
    if(focus.page!=page || focus.row!=id || focus.ped!=p){
        if(staging.active())staging.cancel();
        if(display.actor.valid() && (focus.page!=page || focus.ped!=p || !id))display.close();
        focus={page,id,p,now};
    }
    const bool busy=*jobs::current() || jobs::queued()>staging.queued;
    const bool allowed=id && showing && !g_keep && !salon::running &&
        (modelStudio::previewPage(page) || !wearlook::active()) && !hiddenElsewhere() && ENTITY::GET_ENTITY_SPEED(p)<=.35f;
    if(allowed && focus.confirmed && busy && display.matches(page,id,p)){
        if(!focus.since)focus.since=now;
        if(now-focus.since<2.5 && display.maintain(p,true))return;
    }
    if(!allowed || focus.confirmed || busy){
        if(staging.active() || display.actor.valid())clearPreview();
        if(!focus.confirmed){focus.tried=false;focus.since=now;}
        return;
    }
    if(!display.maintain(p)){
        clearPreview();focus.tried=true;return;
    }
    // Returning to the visible look while the next one is loading doesn't
    // need a new ped. Keep the last complete look until the bounded retry
    // finishes instead of flashing the original outfit after 650 ms.
    if(display.matches(page,id,p)){focus.tried=true;return;}
    if(staging.active()){
        if(!staging.advance(now)){
            const bool canRetry=staging.valid() && !focus.retried;
            staging.cancel();
            if(canRetry){focus.retried=true;focus.tried=false;focus.since=now+.25;}
            else display.close();
        }
        return;
    }
    if(focus.tried || now-focus.since<(modelStudio::previewPage(page)?.19:.115))return;
    focus.tried=true;
    Plan plan;
    if(!plan.build(page,id,p) || (!display.actor.valid() && !ENTITY::IS_ENTITY_VISIBLE(p))){
        display.close();return;
    }
    staging.start(p,std::move(plan),now,page,id);
}
} // namespace fitting

bool fittingCamera(){return fitting::camera.handle>=0 && fitting::camera.seen;}
