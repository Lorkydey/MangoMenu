// A loadout is a request to the active story character. Never clear a
// whole carry class to free one slot. Only count the final wheel readback.
struct Carrier {
    Ped p;
    uint64_t model;
    bool valid()const{
        return p==game::me() && game::exists(p) && game::modelOf(p)==model && !ENTITY::IS_ENTITY_DEAD(p);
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
struct ReleaseLoadout { ~ReleaseLoadout(){g_applying=false;g_bodyAt=-1;} };
void apply(Loadout lo,bool keepRest) {
    if(g_applying || jobs::busy() || busyBench())return util::notify("Wait for the current job");
    auto p=game::me();
    Carrier actor{p,game::modelOf(p)};
    if(!actor.valid())return util::notify("Character unavailable");
    classify();
    Setup want[kKinds],order;
    std::string extra;
    plan(lo.weapons,want,&extra);
    for(int k=0;k<kOther;++k)order.insert(order.end(),want[k].begin(),want[k].end());
    if(order.empty())return util::notify("No compatible weapons in this build");
    report="Equipping...";
    g_applying=jobs::post("Equipping loadout",[=]{
        ReleaseLoadout release;
        auto changed=[] {report="Character changed";util::notify("%s",report.c_str());};
        if(!actor.valid())return changed();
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
        if(order.size()>1)for(auto h:configured){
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
        if(!missing.empty())report+="  -  Missing "+missing;
        if(!failed.empty())report+="  -  Check parts on "+shownName(failed.front());
        if(unspecified)report+="  -  No parts saved for "+shownName(unspecified);
        if(skipped)report+=util::fmt("  -  %zu skipped",skipped);
        if(lost)report+="  -  A kept slot changed";
        if(first && (!drawn || currentWeapon(p)!=first))report+="  -  Draw refused";
        util::notify("%s  /  %s",lo.name.c_str(),report.c_str());
        util::log("Loadout %s: %s",lo.name.c_str(),report.c_str());
    });
    if(!g_applying)report="Worker busy";
}
