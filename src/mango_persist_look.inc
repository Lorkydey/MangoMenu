// Included in wardrobe.cpp. Use the same live fitting, mesh preflight and
// recheck as Workshop. No purchases, inventory writes or outfit slot edits.
bool snapshotReady() {
    return !g_keep && !salon::running && !closet::order.running && !fitting::staging.active() &&
        !fitting::display.actor.valid() && !fittingCamera() && !fun::colossus() &&
        (!g_dressAt || util::now()-g_dressAt>=kBuildLands);
}

void snapshotAppearance(mango_persist::Snapshot& snapshot) {
    const auto p=game::me();
    if(wearlook::active()){
        const auto donor=wearlook::model();
        auto m=models::find(models::PEDS,donor);
        const int index=wearlook::look();
        if(m && modelStudio::fits(*m,snapshot.lead) && index>=0 && index<128){
            snapshot.donor=donor;
            snapshot.look=index;
        }
        return;
    }
    // Keep only clothing, salon and accessory choices. A transient weapon,
    // a gameplay prop or a body layer must not prevent a later fitting.
    Outfit saved;
    uint32_t covered=0;
    for(const auto& item:everyPiece(p)){
        if(isBody(item.item) || metaped::buildPart(item.cat))continue;
        const auto c=catalog(item.item);
        const uint32_t pack=item.keyAt>=0?uint32_t(item.key.lo>>32):0;
        if(c){
            if(c->flags&kFlagNever || !salon::fitsLead(c->gender,snapshot.lead))continue;
            covered|=placesOf(item.item).places;
        }else if(!extra(item.item,pack) || !metaped::listable(item.cat))continue;
        // Only item and pack IDs are durable. The active body must resolve
        // each key afresh. No executable pointers or streamed keys on disk.
        saved.keys.push_back({(uint64_t(pack)<<32)|item.item,0,-1});
    }
    if(saved.keys.size()>128 || (covered&(kTop|kLegs))!=(kTop|kLegs))return;
    std::sort(saved.keys.begin(),saved.keys.end(),[](auto a,auto b){return a.lo<b.lo;});
    snapshot.outfit=(snapshot.lead?"player_jason|":"player_lucia|")+encode(saved);
}

bool restoreAppearance(const mango_persist::Snapshot& snapshot,const std::function<bool()>& current) {
    if(!current() || !snapshotReady())return false;
    if(snapshot.donor){
        auto m=models::find(models::PEDS,snapshot.donor);
        if(!m || !modelStudio::fits(*m,snapshot.lead) || !game::modelIsPed(snapshot.donor))return false;
        return wearlook::wearForSnapshot(snapshot.lead,snapshot.donor,snapshot.look) && current();
    }
    if(snapshot.outfit.empty() || wearlook::active())return false;
    mango_persist::Snapshot worn;
    worn.lead=snapshot.lead;
    snapshotAppearance(worn);
    if(worn.outfit==snapshot.outfit)return true;
    mx::File file;
    file.set("look",snapshot.outfit);
    WorkshopLook plan;
    if(!readWorkshopLook(file,plan))return false;
    auto& outfit=plan.slot.o;
    if(outfit.look>=0 || !outfit.exact.empty() || !outfit.kept.empty() ||
       std::any_of(outfit.keys.begin(),outfit.keys.end(),[](auto k){return k.hi!=0;}))return false;
    // The local snapshot describes all the clothes the lead wore. Retire
    // extra clothing layers only after the replacement has been streamed.
    outfit.minus.clear();
    for(const auto& w:everyPiece(plan.owner)){
        if(!isClothing(w.item) || metaped::bodyPart(w.cat))continue;
        if(std::none_of(plan.keys.begin(),plan.keys.end(),[&](auto k){return uint32_t(k.lo)==w.item;}))
            outfit.minus.push_back(w.item);
    }
    return current() && runWorkshopLook(plan,++g_outfitPress,current);
}
