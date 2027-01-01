// A loadout is a request to the active story character. Never clear a
// whole carry class to free one slot. Only count the final wheel readback.
struct Carrier {
    Ped p;
    uint64_t model;
    uint64_t deadline=0; // Only a Workshop request has a deadline.
    bool valid()const{
        return (!deadline || GetTickCount64()<deadline) &&
            p==game::me() && game::exists(p) && game::modelOf(p)==model && !ENTITY::IS_ENTITY_DEAD(p);
    }
    bool draw(uint32_t hash,int frames=60)const{
        if(!valid() || !carried(p,hash))return false;
        // The game can ignore a draw while finishing a pickup or holster.
        for(int i=0;i<frames && valid() && carried(p,hash);++i){
            if(currentWeapon(p)==hash)return true;
            if(i%15==0)WEAPON::SET_CURRENT_PED_WEAPON(p,hash,TRUE,0,FALSE,FALSE,0);
            WAIT(0);
        }
        return valid() && carried(p,hash) && currentWeapon(p)==hash;
    }
    bool put(uint32_t hash,const Setup& wanted,bool allowSwap=true)const{
        if(!valid())return false;
        if(carried(p,hash))return true;
        // Already-owned items can be stored away. Try drawing first.
        if(has(p,hash)){
            WEAPON::SET_CURRENT_PED_WEAPON(p,hash,TRUE,0,FALSE,FALSE,0);
            for(int i=0;i<12 && valid();++i){if(carried(p,hash))return true;WAIT(0);}
        }
        for(auto mode:{Fit::Keep,Fit::SwapRemove}){
            if(!valid())return false;
            if(mode==Fit::SwapRemove){
                if(!allowSwap)return false;
                // Prefer replacing a weapon outside the requested set.
                auto held=carriedOfKind(p,kindOf(hash));
                for(auto other:held)if(std::find(wanted.begin(),wanted.end(),other)==wanted.end()){
                    draw(other);break;
                }
            }
            if(!valid())return false;
            std::string why;
            bool sent=vspawn::giveItemRaw(p,hash,kGiveCount1,kGiveReason,uint64_t(mode),&why);
            if(!valid() || why=="still running")return false;
            for(int i=0;sent && i<48 && valid() && !carried(p,hash);++i)WAIT(0);
            if(valid() && carried(p,hash))return true;
            util::log("Loadout %08X: %s",hash,why.empty()?"not carried":why.c_str());
        }
        return false;
    }
};
bool snapshotParts(const Carrier& actor,uint32_t hash,Setup& out,const Setup* known=nullptr);
bool restoreParts(const Carrier& actor,uint32_t hash,const Setup& parts,bool preferWheel=false);
bool confirmParts(const Carrier& actor,uint32_t hash,const Setup& expected);
std::string report;
// The UI and jobs run on separate fibers of the same script thread. A queued
// request is pending until the worker has inspected the actual carried copies.
struct CarryCheckpoint {
    Ped owner{};
    uint64_t model=0;
    Loadout loadout;
    bool captured=false;
} priorKit;
int workshopState=0;
uint64_t workshopDeadline=0;
struct ReleaseLoadout {
    bool workshop=false;
    ~ReleaseLoadout(){
        if(workshop && workshopState==1)workshopState=-1;
        g_applying=false;g_bodyAt=-1;
    }
};
bool apply(Loadout lo,bool keepRest,bool workshop=false) {
    if(g_applying || jobs::busy() || busyBench()){util::notify("Wait for the current job");return false;}
    auto p=game::me();
    if(!game::exists(p)){util::notify("Character unavailable");return false;}
    Carrier actor{p,game::modelOf(p),workshop?workshopDeadline:0};
    if(!actor.valid()){util::notify("Character unavailable");return false;}
    classify();
    Setup want[kKinds],order;
    std::string extra;
    plan(lo.weapons,want,&extra);
    for(int k=0;k<kOther;++k)order.insert(order.end(),want[k].begin(),want[k].end());
    if(order.empty() || (workshop && order.size()!=lo.weapons.size())){
        util::notify("No compatible weapons in this build");return false;
    }
    report="Equipping...";
    g_applying=jobs::post("Equipping loadout",[=]{
        ReleaseLoadout release{workshop};
        auto changed=[] {report=i18n::tr("Character changed");util::notify("%s",report.c_str());};
        if(!actor.valid())return changed();
        if(workshop && !priorKit.captured && priorKit.owner==p && priorKit.model==actor.model){
            auto& prev=priorKit.loadout;
            for(auto h:prev.weapons){
                // Only those already carried and about to be refitted need
                // a live attachment read. Other items keep their original parts.
                if(!lo.parts.count(h) || (kindOf(h)!=kLong && kindOf(h)!=kHand))continue;
                Setup parts;
                if(!snapshotParts(actor,h,parts) || !actor.valid()){
                    if(actor.valid() && prev.drawn && prev.drawn!=kUnarmed)actor.draw(prev.drawn);
                    util::log("Mango workshop: cannot back up %08X, no grants made",h);
                    return;
                }
                prev.parts[h]=std::move(parts);
            }
            priorKit.captured=true;
        }
        Setup before=carriedAll(p);
        for(auto h:order){
            if(!actor.valid())return changed();
            if(actor.put(h,order))fillAmmo(p,h);
        }
        // An automatic swap can evict an earlier selection. Retry once
        // only if an unrelated weapon still occupies that class.
        for(auto h:order){
            if(!actor.valid())return changed();
            if(carried(p,h))continue;
            for(auto other:carriedOfKind(p,kindOf(h)))
                if(std::find(order.begin(),order.end(),other)==order.end()){
                    if(actor.put(h,order))fillAmmo(p,h);
                    break;
                }
        }
        if(!actor.valid())return changed();
        uint32_t first=0;
        for(auto h:order)if(carried(p,h) && (!first || h==lo.drawn))first=h;
        Setup configured,failed;
        uint32_t unspecified=0;
        for(auto h:order)if(carried(p,h)){
            if(lo.parts.count(h))configured.push_back(h);
            else if(!lo.parts.empty() && !unspecified && (kindOf(h)==kLong || kindOf(h)==kHand))unspecified=h;
        }
        // Fit secondary copies first, keeping the lead gun drawn when possible.
        auto lead=std::find(configured.begin(),configured.end(),first);
        if(lead!=configured.end())std::rotate(lead,lead+1,configured.end());
        for(auto h:configured){
            if(!restoreParts(actor,h,lo.parts.at(h),h!=first))failed.push_back(h);
            if(!actor.valid())return changed();
        }
        bool drawn=first && actor.draw(first);
        WAIT(0);
        if(!actor.valid())return changed();
        // The hand can confirm the edit and then discard it on holster.
        // Prefer a stable inventory read. If unavailable, redraw the gun
        // for inspection and return to the requested hand before moving on.
        if(workshop || order.size()>1)for(auto h:configured){
            if(std::find(failed.begin(),failed.end(),h)!=failed.end())continue;
            bool confirmed=false;
            for(int check=0;check<2;++check){
                if(check && !restoreParts(actor,h,lo.parts.at(h),h!=first))break;
                if(h!=first && first && !actor.draw(first))break;
                WAIT(0);
                confirmed=confirmParts(actor,h,lo.parts.at(h));
                if(confirmed || !actor.valid())break;
            }
            if(!actor.valid())return changed();
            if(!confirmed)failed.push_back(h);
            if(first && currentWeapon(p)!=first)drawn=actor.draw(first);
            if(!actor.valid())return changed();
        }
        size_t count=0;
        std::string missing;
        for(auto h:order){
            if(carried(p,h))++count;
            else if(missing.empty())missing=shownName(h);
        }
        size_t skipped=lo.weapons.size()-order.size();
        bool lost=false;
        if(keepRest)for(auto h:before)if(!carried(p,h) && want[kindOf(h)].size()<size_t(kKindCap[kindOf(h)]))lost=true;
        report=util::fmt("%zu/%zu carried",count,order.size());
        if(!missing.empty())report+="  -  "+util::fmt("Missing %s",missing.c_str());
        if(!failed.empty())report+="  -  "+util::fmt("Check parts on %s",shownName(failed.front()).c_str());
        if(unspecified)report+="  -  "+util::fmt("No parts saved for %s",shownName(unspecified).c_str());
        if(skipped)report+="  -  "+util::fmt("%zu skipped",skipped);
        if(lost)report+="  -  "+i18n::tr("A kept slot changed");
        if(first && (!drawn || currentWeapon(p)!=first))report+="  -  "+i18n::tr("Draw refused");
        // A successful post or inventory grant is not proof of fitment.
        // Confirm every declared setup, including a one-gun Workshop preset.
        if(workshop && workshopState==1){
            const bool confirmed=count==lo.weapons.size() && configured.size()==lo.parts.size() &&
                failed.empty() && !skipped && !lost && first && (!lo.drawn || first==lo.drawn) &&
                drawn && currentWeapon(p)==first && actor.valid();
            workshopState=confirmed?2:-1;
        }
        util::notify("%s  /  %s",lo.name.c_str(),report.c_str());
        util::log("Loadout %s: %s",lo.name.c_str(),report.c_str());
    });
    if(!g_applying)report="Worker busy";
    return g_applying;
}
