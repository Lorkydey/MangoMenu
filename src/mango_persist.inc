// Included from vehsaved.cpp to share its canonical vehicle format and fit
// checks. The SDK has no reliable active-mission flag. A restore always needs
// an explicit press in free roam. Auto Save only samples and writes sidecars.
namespace mango_persist {
namespace {
enum Slot { Manual, Automatic, Previous, Count };
struct Record {
    Snapshot data;
    bool replica=false; // only a vehicle created by this snapshot may be refitted
    Vehicle live{}; // weak reference to the exact car, never serialized
};
struct Profile {
    bool loaded=false, enabled=false;
    Record records[Count];
    Record recent; // car encountered between writes, including passenger rides
    AutoClock clock;
    Vehicle seen{};
    uint64_t seenKey=0;
    bool warned=false;
};
Profile profiles[2];
int page=-1;
double poll=0;
bool restoring=false;
bool optionsRead=false;

std::wstring path(int lead,Slot slot) {
    return util::dataDir()+(lead?L"resume_jason":L"resume_lucia")+
        (slot==Manual?L".mms":slot==Automatic?L"_auto.mms":L"_previous.mms");
}
std::wstring options(){return util::dataDir()+L"resume_options.ini";}
void readOptions() {
    if(optionsRead)return;
    optionsRead=true;
    util::Ini file;
    file.load(options());
    profiles[0].enabled=file.get("lucia")=="1";
    profiles[1].enabled=file.get("jason")=="1";
}
void changed(int lead) {
    auto& p=profiles[lead];
    util::Ini file;
    file.seti("lucia",profiles[0].enabled);
    file.seti("jason",profiles[1].enabled);
    if(!file.save(options(),"# Mango Menu | Automatic character snapshots\n")){
        p.enabled=!p.enabled;
        util::notify("Could not save snapshot");
    }
    p.clock={};
    p.warned=false;
}
Profile& open(int lead) {
    readOptions();
    auto& p=profiles[lead];
    if(p.loaded)return p;
    p.loaded=true;
    for(auto slot:{Manual,Automatic,Previous}){
        const auto file=path(lead,slot);
        WIN32_FILE_ATTRIBUTE_DATA attr{};
        if(!GetFileAttributesExW(file.c_str(),GetFileExInfoStandard,&attr) ||
            attr.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT) ||
            attr.nFileSizeHigh || attr.nFileSizeLow>maxBytes)continue;
        std::string text;
        for(auto& line:util::readLines(file))text+=line+"\n";
        if(text.size()!=attr.nFileSizeLow || !parse(text,lead,p.records[slot].data))
            util::log("Snapshot: invalid sidecar (%d, %d)",lead,int(slot));
    }
    return p;
}
bool write(Profile& p,Slot slot,Record record) {
    const auto& s=record.data;
    const auto data=serialize(s);
    if(data.empty())return false;
    auto& old=p.records[slot];
    if(slot==Automatic && rollPrevious(old.data,s)){
        if(!util::writeFile(path(s.lead,Previous),serialize(old.data)))return false;
        p.records[Previous]=old;
    }
    if(!util::writeFile(path(s.lead,slot),data))return false;
    old=std::move(record);
    return true;
}
Vector3 at(const Pose& p){return game::vec(p.x,p.y,p.z);}
Pose pose(Entity e){
    const auto v=game::coords(e);
    return {v.x,v.y,v.z,game::heading(e)};
}
bool gameplay(int lead,Ped p) {
    return unsigned(lead)<2 && game::exists(p) && game::me()==p && game::lead()==lead &&
        !game::transformed() && game::basePed()==p && game::modelOf(p)==storyBody(lead) &&
        !ENTITY::IS_ENTITY_DEAD(p) && !PED::IS_PED_DEAD_OR_DYING(p,TRUE) &&
        !PED::IS_PED_RAGDOLL(p) && !PED::IS_PED_FALLING(p) && !PED::IS_PED_CLIMBING(p) &&
        !PED::IS_PED_SWIMMING(p) && !PED::IS_PED_GETTING_INTO_A_VEHICLE(p) &&
        !DLC::GET_IS_LOADING_SCREEN_ACTIVE() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() &&
        !PLAYER::IS_PLAYER_TELEPORT_ACTIVE() && !CAM::IS_SCREEN_FADED_OUT() &&
        !CAM::IS_SCREEN_FADING_OUT() && !CAM::IS_SCREEN_FADING_IN() &&
        CAM::IS_GAMEPLAY_CAM_RENDERING() && !CAM::IS_INTERPOLATING_FROM_SCRIPT_CAMS() &&
        !CAM::IS_INTERPOLATING_TO_SCRIPT_CAMS() &&
        (!game::nativeOk(0x93551A734004CA67ull) || PLAYER::IS_PLAYER_PLAYING(game::player())) &&
        (!game::nativeOk(0xCE552407408387F8ull) || !CAM::IS_CINEMATIC_CAM_RENDERING()) &&
        !mango_manager::overlayOpen() && !vshop::inspecting() && !teleport::busy() &&
        !freecam::active() && !freecam::ghostOn() && !noclip::active() && !spooner::active() &&
        !player::state().freeze && !fun::colossus() && !wardrobe::fittingCamera();
}
bool standing(Ped p) {
    // GET_VEHICLE_PED_IS_USING sometimes names a car after exit. Wait until
    // both natives agree so teleport::land never moves that car instead.
    return !game::vehicle().valid() && !PED::IS_PED_IN_ANY_VEHICLE(p,FALSE,FALSE,FALSE) &&
        PED::IS_PED_ON_FOOT(p) && !ENTITY::IS_ENTITY_IN_AIR(p);
}
bool ready(int lead,Ped p) {
    return !jobs::busy() && !restoring && gameplay(lead,p) && wardrobe::snapshotReady() &&
        !vsaved::rental.valid() && !vsaved::pendingService &&
        (wearlook::active() || !wardrobe::heldOutfit());
}
bool usable(Vehicle v) {
    return game::exists(v) && ENTITY::IS_ENTITY_A_VEHICLE(v) && !ENTITY::IS_ENTITY_DEAD(v) &&
        !ENTITY::IS_ENTITY_UPSIDEDOWN(v) && !ENTITY::IS_ENTITY_IN_AIR(v);
}
int seatOf(Ped p,Vehicle v) {
    if(!usable(v))return onFoot;
    const int seats=std::clamp(VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v),0,maxSeat+1);
    for(int n=-1;n<seats;++n)if(VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,n)==p)return n;
    return onFoot;
}
const Record* latest(const Profile& profile,bool vehicle) {
    const Record* found=vehicle && profile.recent.data.stamp?&profile.recent:nullptr;
    for(auto& record:profile.records){
        const auto& s=record.data;
        if(!s.stamp || (vehicle && s.car.empty()))continue;
        if(!found || s.stamp>found->data.stamp)found=&record;
    }
    return found;
}
bool captureCar(Record& out,Profile& profile,Ped player) {
    auto& s=out.data;
    const bool seated=PED::IS_PED_IN_ANY_VEHICLE(player,FALSE,FALSE,FALSE)!=FALSE;
    Vehicle car=game::vehicle();
    if(seated){
        s.seat=seatOf(player,car);
        if(s.seat==onFoot)return false; // entering, leaving or unable to verify
    }else{
        if(!PED::IS_PED_ON_FOOT(player) || ENTITY::IS_ENTITY_IN_AIR(player))return false;
        car=game::nativeOk(0xF4F4E615D069188Dull)?PLAYER::GET_PLAYERS_LAST_VEHICLE():Vehicle{};
        // A global "last car" can still point at the other lead's ride.
        if(car==profiles[1-s.lead].seen && car!=profile.seen)car={};
        if(!usable(car) && usable(profile.seen) && game::modelOf(profile.seen)==profile.seenKey)car=profile.seen;
    }
    const Record* prior=latest(profile,true);
    auto fallback=[&]{
        if(seated)return false;
        if(prior){
            s.car=prior->data.car;
            s.parked=prior->data.parked;
            out.live=prior->live;
            out.replica=prior->replica;
        }
        return true;
    };
    if(!usable(car))return fallback();
    const auto key=game::modelOf(car);
    if(!key || !models::find(models::VEHICLES,key) || !game::modelIsVehicle(key))return fallback();
    vsaved::Saved saved;
    std::string warning;
    if(!vsaved::capture(car,&saved,&warning) || saved.key!=key || saved.slots.size()>1024 ||
       saved.parts.size()>2048 || !usable(car) || game::modelOf(car)!=key)return fallback();
    if(prior && prior->live==car){
        const auto old=vsaved::decode(prior->data.car);
        if(old.key==saved.key && ((!old.parts.empty() && saved.parts.empty()) ||
           (old.kit && !saved.kit) || (old.kit==saved.kit && old.slots.size()>saved.slots.size())))return fallback();
    }
    const auto parked=pose(car);
    if(!parked.valid())return fallback();
    s.parked=parked;
    s.car=vsaved::encode(saved);
    profile.seen=out.live=car;
    profile.seenKey=key;
    return true;
}
void save(int lead,Slot slot) {
    const Ped p=game::me();
    const bool manual=slot==Manual;
    if(!ready(lead,p)){
        if(manual)util::notify("Wait for free roam");
        return;
    }
    auto& profile=open(lead);
    Record record;
    auto& s=record.data;
    s.lead=lead;
    s.session=util::gameSessionId();
    s.stamp=std::time(nullptr);
    s.player=pose(p);
    wardrobe::snapshotAppearance(s);
    const bool dressed=s.donor || !s.outfit.empty();
    if(!captureCar(record,profile,p) || !s.valid()){
        if(manual)util::notify("Snapshot incomplete");
        return;
    }
    // A wardrobe refresh can temporarily leave the player with no readable
    // clothing. An unattended write must not replace a complete capture.
    if(!manual && !dressed && (profile.records[Automatic].data.donor ||
       !profile.records[Automatic].data.outfit.empty()))return;
    if(!manual){
        const auto& before=profile.records[Automatic].data;
        if(before.session==s.session){
            const auto time=s.stamp;
            s.stamp=before.stamp;
            if(serialize(before)==serialize(s))return; // unchanged while idle
            s.stamp=time;
        }
    }
    if(!write(profile,slot,std::move(record))){
        if(manual)util::notify("Could not save snapshot");
        else if(!profile.warned){profile.warned=true;util::notify("Auto save failed");}
        return;
    }
    profile.warned=false;
    if(manual){
        util::notify(dressed?"Character and vehicle saved":"Snapshot saved without appearance");
        ui::refresh();
    }
}

// Resolve the build against this installation. A changed parts catalog can
// lose individual entries without preventing a viable vehicle from returning.
bool build(const Snapshot& snapshot,vsaved::Saved& saved,bool& missing) {
    saved=vsaved::decode(snapshot.car);
    const auto* model=models::find(models::VEHICLES,saved.key);
    if(!model || !saved.key || model->state<0 || saved.model!=model->name ||
       !game::modelIsVehicle(saved.key) || !mx::safeName(saved.name) || saved.customCount() ||
       saved.dirt!=-1.f || saved.slots.size()>1024 || saved.parts.size()>2048 ||
       vsaved::encode(saved)!=snapshot.car)return false;
    // The engine also returns hundreds of internal slots that have no
    // entry in the mod shop (empty nodes, security, material channels...).
    // Only named modifiable slots belong to the garage. Never reinterpret
    // a filtered slot as a loose part, or issue a removal for an unknown slot.
    std::unordered_set<uint32_t> seen,assigned;
    const auto hadSlots=!saved.slots.empty();
    for(const auto& part:saved.slots)if(part.second)assigned.insert(part.second);
    saved.slots.erase(std::remove_if(saved.slots.begin(),saved.slots.end(),[&](const auto& pair){
        const auto slot=pair.first,part=pair.second;
        return !slot || slot==UINT32_MAX || part==UINT32_MAX || slot==vshop::kTireRemoval ||
               part==vshop::kNoWheels || part==vshop::kTireRemoval ||
               !seen.insert(slot).second || !vshop::known(slot,part);
    }),saved.slots.end());
    if(hadSlots && saved.slots.empty()){
        util::log("Snapshot: no compatible slots. Check vehicle_parts.txt before restoring.");
        return false;
    }
    saved.parts.erase(std::remove_if(saved.parts.begin(),saved.parts.end(),[&](uint32_t part){
        if(assigned.count(part))return true;
        const bool ok=part && part!=UINT32_MAX && part!=vshop::kNoWheels &&
            part!=vshop::kTireRemoval && vshop::known(0,part);
        missing|=!ok;
        return !ok;
    }),saved.parts.end());
    if(saved.preset){
        bool known=false;
        for(auto& kit:vshop::kitsOf(saved.model))
            if(std::find(kit.presets.begin(),kit.presets.end(),saved.preset)!=kit.presets.end())known=true;
        if(!known){saved.preset=0;missing=true;}
    }
    return true;
}
bool clearCar(Vehicle car,uint64_t key) {
    return usable(car) && game::modelOf(car)==key && ENTITY::GET_ENTITY_SPEED(car)<.5f &&
        !VEHICLE::GET_PED_IN_VEHICLE_SEAT(car,-1).valid() &&
        game::nativeOk(0x8832864DA60C0E9Aull) && VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(car)==0;
}

bool restoreCar(Record& record,vsaved::Saved saved,bool only,bool& missing,const std::function<bool()>& current) {
    const auto& s=record.data;
    const auto p=game::me();
    Vehicle car=record.live;
    bool nearby=only;
    bool create=true,needsFit=true;
    if(game::exists(car) && game::modelOf(car)==saved.key && game::dist(game::coords(car),game::coords(p))<40.f){
        if(!clearCar(car,saved.key))return false;
        vsaved::Saved actual;
        std::string warning;
        if(!vsaved::capture(car,&actual,&warning) || actual.key!=saved.key)return false;
        needsFit=(saved.kit && actual.kit!=saved.kit);
        for(const auto& slot:saved.slots){
            if(vtrackers::enabled() && game::spawnedByKerosene(car) && vtrackers::isTrackerPart(slot.first,slot.second))continue;
            if(vshop::readSlot(car,slot.first)!=int64_t(slot.second)){needsFit=true;break;}
        }
        for(const auto part:saved.parts){
            if(vtrackers::enabled() && game::spawnedByKerosene(car) && vtrackers::isTrackerPart(0,part))continue;
            if(std::find(actual.parts.begin(),actual.parts.end(),part)==actual.parts.end())needsFit=true;
        }
        // Never undo a player's new paint on a personal/street car.
        create=needsFit && !(record.replica && game::spawnedByKerosene(car));
        if(create || (!only && game::dist(game::coords(car),at(s.parked))>2.5f))nearby=true;
    }
    if(create){
        if(!game::loadModel(saved.key,5000))return false;
        Vector3 position=at(s.parked);
        float heading=s.parked.heading;
        car={};
        const bool made=current() && vehicles::snapshotParking(saved.key,position,heading,nearby) &&
                        game::createVehicle(saved.key,position,heading,&car);
        game::releaseModel(saved.key);
        if(!made || !game::exists(car) || game::modelOf(car)!=saved.key || !game::spawnedByKerosene(car))return false;
        record.live=car;
        record.replica=true;
        if(!current())return false;
        if(!game::modelIsBoat(saved.key))VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(car,TRUE,0,FALSE);
        for(int i=0;i<5 && current();++i)WAIT(0);
        if(!current() || !game::exists(car) || game::modelOf(car)!=saved.key ||
           VEHICLE::GET_PED_IN_VEHICLE_SEAT(car,-1).valid() ||
           VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(car)!=0)return false;
    }
    if(needsFit){
        if(!current() || !record.replica || !game::spawnedByKerosene(car) || !clearCar(car,saved.key))return false;
        if(saved.preset && vehicles::snapshotPreset(car,saved.preset))saved.preset=0;
        else if(saved.preset){missing=true;saved.preset=0;}
        if(!current() || !game::exists(car) || game::modelOf(car)!=saved.key)return false;
        if(!clearCar(car,saved.key))return false;
        vsaved::Fits expected;
        vsaved::restore(car,saved,&expected);
        if(!current() || !game::exists(car) || game::modelOf(car)!=saved.key)return false;
        VEHICLE::SET_VEHICLE_DOORS_LOCKED(car,1);
        vnokey::watch(car);
        // Keep autosave off until deferred fit verification has settled.
        for(int i=0;i<12 && current();++i)WAIT(100);
        if(!current() || !game::exists(car) || game::modelOf(car)!=saved.key)return false;
        int failed=0;
        for(const auto& part:expected)
            if(vshop::readSlot(car,part.first)!=int64_t(part.second)){
                if(++failed<=4)util::log("Snapshot: slot %08X did not confirm %08X",part.first,part.second);
            }
        if(!saved.parts.empty()){
            vsaved::Saved readback;
            std::string warning;
            if(!vsaved::capture(car,&readback,&warning))missing=true;
            else for(auto part:saved.parts)if(!(vtrackers::enabled() && vtrackers::isTrackerPart(0,part)) &&
                std::find(readback.parts.begin(),readback.parts.end(),part)==readback.parts.end())missing=true;
        }
        missing|=failed!=0;
        util::log("Snapshot: %zu garage slots checked, %d unconfirmed",expected.size(),failed);
    }
    if(!current() || !clearCar(car,saved.key))return false;
    auto& owner=profiles[s.lead];
    owner.seen=car;
    owner.seenKey=saved.key;
    if(nearby && !only)util::notify("Your vehicle was parked nearby");
    if(only || s.seat==onFoot)return true;
    if(s.seat>=VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car) ||
       !VEHICLE::IS_VEHICLE_SEAT_FREE(car,s.seat) || VEHICLE::GET_PED_IN_VEHICLE_SEAT(car,s.seat).valid())return false;
    PED::SET_PED_INTO_VEHICLE(p,car,s.seat);
    for(int i=0;i<20 && gameplay(s.lead,p);++i){
        if(game::vehicle()==car && seatOf(p,car)==s.seat)return true;
        WAIT(0);
    }
    return false;
}
void restore(int lead,Slot slot,bool only) {
    if(game::vehicle().valid())return util::notify("Get out of the vehicle first");
    const Ped p=game::me();
    if(!ready(lead,p) || !standing(p))return util::notify("Wait for free roam");
    const auto& s=open(lead).records[slot].data;
    if(!s.valid() || s.lead!=lead || (only && s.car.empty()))return util::notify("Snapshot unavailable");
    if(!only && !s.outfit.empty() && wearlook::active())
        return util::notify("Switch back to your original appearance first.");
    const auto current=[lead,p]{return gameplay(lead,p) && standing(p);};
    if(!jobs::post("Restore Snapshot",[=]{
        struct Running {
            Running(){restoring=true;}
            ~Running(){restoring=false;}
        } running;
        auto& record=profiles[lead].records[slot];
        const Snapshot& saved=record.data;
        if(!current() || !wardrobe::snapshotReady() || saved.lead!=lead ||
           (!wearlook::active() && wardrobe::heldOutfit()))return util::notify("Wait for free roam");
        vsaved::Saved car;
        bool missing=false;
        const bool hasCar=!saved.car.empty();
        if(hasCar && !build(saved,car,missing))return util::notify("Vehicle unavailable");
        if(!only){
            teleport::Request r;
            r.mode=teleport::Mode::Exact;
            r.label=i18n::tr("Saved Position");
            r.quiet=r.heading=true;
            r.to=at(saved.player);
            r.headingRad=saved.player.heading;
            if(saved.seat!=onFoot){
                r.to=vehicles::snapshotArrival(car.key,at(saved.parked),saved.parked.heading);
                r.headingRad=saved.parked.heading;
            }
            if(!current() || !teleport::land(r).ok)return util::notify("Snapshot unavailable");
            for(int i=0;i<15 && gameplay(lead,p) && !standing(p);++i)WAIT(100);
            if(!current() || game::dist(game::coords(p),r.to)>4.f)return util::notify("Snapshot incomplete");
            if(saved.donor || !saved.outfit.empty()){
                if(!wardrobe::restoreAppearance(saved,current)){
                    util::notify("Appearance unavailable");
                    missing=true;
                }
            }else missing=true;
            if(!current() || game::dist(game::coords(p),r.to)>4.f)return util::notify("Snapshot incomplete");
        }
        if(hasCar && !restoreCar(record,std::move(car),only,missing,current))
            return util::notify("Vehicle unavailable");
        util::notify(missing?"Snapshot restored with missing parts":"Snapshot restored");
    }))return;
    ui::close();
}
std::string date(const Snapshot& s) {
    std::tm local{};
    const std::time_t stamp=s.stamp;
    if(!stamp || localtime_s(&local,&stamp))return i18n::tr("No snapshot");
    return util::fmt("%04d-%02d-%02d  %02d:%02d",1900+local.tm_year,1+local.tm_mon,local.tm_mday,local.tm_hour,local.tm_min);
}
std::string carName(const Snapshot& s){
    if(s.car.empty())return i18n::tr("On foot");
    return vsaved::decode(s.car).name;
}
void rows(ui::Menu& m) {
    const auto lead=game::lead();
    if(unsigned(lead)>1){
        m.info("Character & Vehicle","Change back to your story character first.");
        return;
    }
    auto& profile=open(lead);
    m.action("Save Snapshot","Replace this character's manual snapshot with the current position, outfit and last vehicle.",
             [lead]{save(lead,Manual);}).val([lead]{return i18n::tr(lead?"Jason":"Lucia");});
    auto add=[&](Slot slot,const char* label,const char* description){
        auto& record=profile.records[slot];
        m.action(label,description,[lead,slot]{restore(lead,slot,false);})
            .val([lead,slot]{return date(profiles[lead].records[slot].data);});
        if(!record.data.stamp)return;
        if(!record.data.car.empty()){
            m.right([lead,slot]{restore(lead,slot,true);},"Vehicle only");
            m.items.back().desc=i18n::tr(description)+" "+i18n::tr("Restore the last vehicle near you without moving your character.");
        }
    };
    add(Manual,"Restore Snapshot","Restore on foot in free roam. If the parking spot is blocked or far away, the car appears nearby.");
    m.toggle("Auto Save",&profile.enabled,"Save every 15 seconds during play. Manual snapshots stay separate.",[lead]{changed(lead);}).noSave();
    add(Automatic,"Restore Auto Save","Restore the last automatic snapshot for this character.");
    if(profile.records[Previous].data.stamp)
        add(Previous,"Restore Previous Session","Restore the automatic snapshot from your previous game session.");
    auto details=[lead]()->const Snapshot&{
        auto& profile=profiles[lead];
        const auto* it=ui::focused();
        if(it && it->key=="Restore Auto Save")return profile.records[Automatic].data;
        if(it && it->key=="Restore Previous Session")return profile.records[Previous].data;
        if(!profile.records[Manual].data.stamp && profile.records[Automatic].data.stamp)return profile.records[Automatic].data;
        return profile.records[Manual].data;
    };
    m.info("Saved Position",help,[details]{
        const auto& s=details();
        if(!s.stamp)return i18n::tr("No snapshot");
        return util::fmt("%.1f / %.1f / %.1f",s.player.x,s.player.y,s.player.z);
    });
    m.info("Saved Look",help,[details]{
        const auto& s=details();
        if(!s.stamp)return i18n::tr("No snapshot");
        if(s.donor)return models::prettyName(peds::nameOf(s.donor))+" #"+std::to_string(s.look);
        return s.outfit.empty()?i18n::tr("Appearance unavailable"):i18n::tr(s.lead?"Jason":"Lucia");
    });
    m.info("Last Vehicle","Use only in free roam. The game may save changes during play.",[details]{
        const auto& s=details();
        if(!s.stamp)return i18n::tr("No snapshot");
        auto text=carName(s);
        if(!s.car.empty())text+=" / "+i18n::tr(s.seat==onFoot?"On foot":s.seat==-1?"Driver":"Passenger");
        return text;
    });
}
} // namespace

int menu() {
    if(page<0){
        page=ui::create("Character & Vehicle","mango_resume");
        ui::get(page).remember=false;
        ui::get(page).rebuild=rows;
    }
    return page;
}
void tick(double now) {
    if(now<poll)return;
    poll=now+.5;
    readOptions();
    if(!profiles[0].enabled && !profiles[1].enabled)return;
    const int lead=game::lead();
    for(int i=0;i<2;++i){
        auto& profile=profiles[i];
        if(!profile.enabled || i!=lead){profile.clock.reset();continue;}
        const auto p=game::me();
        const bool safe=!ui::isOpen() && ready(i,p);
        if(profile.clock.due(now,safe))save(i,Automatic);
        else if(safe && PED::IS_PED_IN_ANY_VEHICLE(p,FALSE,FALSE,FALSE) && game::vehicle()!=profile.seen){
            // The car may have streamed out by the next 15-second sample.
            Record ride;
            ride.data.lead=i;
            ride.data.stamp=std::time(nullptr);
            if(captureCar(ride,profile,p) && !ride.data.car.empty())profile.recent=std::move(ride);
        }
    }
}
} // namespace mango_persist
