// Included inside vshop. Never feed an empty wheel, removal command or a part
// from another slot into the shop, even from a legacy favorite or Random Look.
namespace wheel {
constexpr uint32_t rims=0x975AC445u, factory=0x9377C44Bu, tires=0x90C4FF07u, rear=0x113E14BBu;
constexpr uint64_t preload=0x813BB26FB97959B2ull;

bool required(uint32_t slot){
    return slot==rims || slot==factory || slot==tires || slot==rear;
}
bool concrete(uint32_t slot,uint32_t item){
    // Restore Wheels/Tires are operations, not interchangeable mesh IDs.
    return item && item!=UINT32_MAX && item!=slot && item!=kNoWheels && item!=kTireRemoval &&
           item!=0x94B4B4BCu && item!=0x94DD81F3u && item!=0x74B1193Bu && item!=0xBB95F893u;
}
bool matches(uint32_t slot,uint32_t item){
    return concrete(slot,item) && game::nativeOk(kItemSlot) &&
           vh::invoke<uint32_t>(kItemSlot,uint64_t(item))==slot;
}
bool selectable(uint32_t slot,uint32_t item){
    if(!matches(slot,item))return false;
    if(slot!=rims && slot!=factory)return true;
    // Unnamed references are only usable as a return to the original fit.
    load();
    return g_parts.count(item)!=0;
}
bool hasOriginal(uint32_t slot,int64_t cur){
    return cur>0 && matches(slot,uint32_t(cur));
}
bool waiting(Vehicle v,uint32_t slot){
    return std::any_of(g_pending.begin(),g_pending.end(),[&](const Pending& p){
        return p.v==v && p.slot==slot;
    });
}
void replace(Vehicle v,uint32_t item){
    if(game::nativeOk(preload))vh::invoke<void>(preload,uint64_t(item));
    nativeFit(v,item); // the game replaces the existing item in the same slot
}

// Only run when opening the wheel group. Keep the vehicle's order and
// separate aftermarket rims, factory layouts and tire presets throughout.
void prepare(){
    if(g_car.wheelsReady || !g_car.readable)return;
    g_car.wheelsReady=true;
    std::vector<vmods::CatalogItem> kit;
    if(const auto* info=infoOf(g_car.v))vmods::kitWheels(*info,&kit);
    for(uint32_t slot:{rims,factory,tires,rear}){
        if(!hasSlot(slot))continue;
        auto& choices=g_car.parts[slot];
        std::vector<uint32_t> filtered;
        std::unordered_set<uint32_t> seen;
        auto append=[&](uint32_t item){
            if(seen.insert(item).second && selectable(slot,item))filtered.push_back(item);
        };
        const auto current=readSlot(g_car.v,slot);
        if(current>0)append(uint32_t(current));
        if(auto stock=stockOf(g_car.v,false)){
            auto it=stock->items.find(slot);
            if(it!=stock->items.end())append(it->second);
        }
        for(auto item:choices)append(item);
        const size_t fromList=filtered.size();
        if(slot==rims || slot==factory){
            for(const auto& item:kit)if(item.slot==slot)append(item.hash);
            for(auto item:modelParts(slot))append(item);
        }
        util::log("Mango wheels: %016llX slot=%08X current=%08llX listed=%zu verified=%zu options=%zu",
                  (unsigned long long)g_car.model,slot,(unsigned long long)current,
                  choices.size(),fromList,filtered.size());
        choices.swap(filtered);
    }
}

// Re-read a cancelled preview even when its native had not landed at Back.
// A delayed write must neither stay equipped nor be captured by Favorites.
void restore(Vehicle v,uint64_t model,uint32_t slot,uint32_t original,uint32_t preview,int64_t actual,double started){
    if(!matches(slot,original))return;
    if(actual==preview || actual==0){
        replace(v,original);
        if(readSlot(v,slot)==original)return;
    }else if(actual>0 && actual!=original)return; // external edit
    g_pending.push_back({v,slot,original,std::max(started,util::now())+.4,true,0,false,preview,model,true});
}
} // namespace wheel
