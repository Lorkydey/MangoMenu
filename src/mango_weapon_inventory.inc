// Inventory-only weapon slots. Layout and transaction conventions adapted
// from Kerosene (ACDevkit and contributors, MIT, licenses/Kerosene-LICENSE.txt).
// Called only on the worker, when both live sources stayed empty on draw.
namespace rack {
using Guid=std::array<uint64_t,2>;
struct Spec {
    uint32_t weapon,mod,baseSlot,basePart,slot;
    uint16_t needs,gives;
    bool isDefault;
};
constexpr Spec specs[]={
#include "mango_weapon_slots.inc"
};
const Spec* lookup(uint32_t weapon,uint32_t mod){
    auto it=std::lower_bound(std::begin(specs),std::end(specs),weapon,
        [](const Spec& s,uint32_t key){return s.weapon<key;});
    for(;it!=std::end(specs) && it->weapon==weapon;++it)if(it->mod==mod)return it;
    return nullptr;
}
constexpr uint64_t itemInfo=0x3B546F7668FF1710ull,childInfo=0xD4C7C4BB3265B7A0ull,
                   equipInfo=0x7AD89F2F8CBCEE1Dull;
struct Record {
    alignas(16) uint8_t bytes[128]{};
    uint32_t word(int off)const{uint32_t v;memcpy(&v,bytes+off,4);return v;}
    Guid id(int off=0)const{Guid v;memcpy(v.data(),bytes+off,16);return v;}
    uint32_t item()const{return word(0x10);}
    uint32_t slot()const{return word(0x24);}
    bool on()const{return bytes[0x28]!=0;}
};
bool children(int inv,const Record& parent,std::vector<Record>& out){
    const auto n=parent.word(0x38);
    if(n>128)return false;
    alignas(16) auto owner=parent.id();
    out.clear();
    for(uint32_t i=0;i<n;++i){
        Record child;
        if(!vh::invoke<BOOL>(childInfo,inv,owner.data(),i,child.bytes) ||
           child.id()==Guid{} || child.id(0x14)!=owner)return false;
        out.push_back(child);
    }
    return true;
}
bool record(int inv,Guid guid,Record& row){
    alignas(16) uint64_t id[4]{guid[0],guid[1]};
    return guid!=Guid{} && vh::invoke<BOOL>(itemInfo,inv,id,row.bytes,FALSE) && row.id()==guid;
}
bool carriedSlot(uint32_t slot){
    return slot==0x7A78C04D || slot==0xB0D77466 || slot==0x1D2757A5;
}
struct Step {
    const Spec* spec;
    Guid before{},target{},owner{};
};
// Bind each edit to a single gun and a slot owner that actually belongs
// to it. Never operate on a different copy after a draw or an async wait.
struct Session {
    const Carrier& actor;
    uint32_t weapon;
    int inv;
    Guid gun{},base{},locker{};
    std::vector<Record> parts;
    bool findLocker(){
        constexpr uint64_t persistent=0xE14D40F7F7B2B95Dull;
        if(!game::nativeOk(persistent) || !game::nativeOk(0xE7A37576779202C1ull))return false;
        uint32_t id=vh::invoke<uint32_t>(persistent,actor.p);
        if(id!=0x072B3FF4u && id!=0xD058819Fu)return false;
        wardrobe::Contents bag;
        std::string why;
        if(!wardrobe::load(actor.p,&bag,&why) || bag.inv!=inv || bag.male!=int(id==0x072B3FF4u))return false;
        Record clothes,character;
        if(!record(inv,{bag.wardrobe[0],bag.wardrobe[1]},clothes) || clothes.item()!=0x350BCC77 ||
           !record(inv,clothes.id(0x14),character) || character.item()!=0x4F31C2D3 ||
           character.slot()!=bag.characterSlot)return false;
        std::vector<Record> entries;
        if(!children(inv,character,entries))return false;
        for(auto& child:entries)if(child.item()==0x7A2BBA25){
            if(locker!=Guid{})return false;
            locker=child.id();
        }
        return locker!=Guid{};
    }
    bool resolve(Record& row){
        if(!actor.valid() || !held(weapon).valid() || vh::invoke<int>(getInventory,actor.p)!=inv)return false;
        alignas(16) uint64_t guid[4]{};
        if(game::nativeOk(getGuid) && vh::invoke<BOOL>(getGuid,actor.p,guid) && (guid[0]|guid[1])){
            if(!record(inv,{guid[0],guid[1]},row))return false;
        }else{
            // A missing hand GUID is not permission to pick the first copy.
            // Only a unique equipped copy in this character's locker qualifies.
            if(locker==Guid{} && (gun!=Guid{} || !findLocker()))return false;
            Record parent;
            std::vector<Record> entries;
            if(!record(inv,locker,parent) || parent.item()!=0x7A2BBA25 || !children(inv,parent,entries))return false;
            for(auto& r:entries)if(r.on() && r.item()==weapon && carriedSlot(r.slot())){
                if(row.id()!=Guid{})return false;
                row=r;
            }
        }
        if(row.id()==Guid{} || (gun!=Guid{} && gun!=row.id()) ||
           row.item()!=weapon || !carriedSlot(row.slot()))return false;
        gun=row.id();
        return true;
    }
    bool read(const Step& step){
        Record row;
        if(!resolve(row))return false;
        auto& spec=*step.spec;
        std::vector<Record> roots;
        if(!children(inv,row,roots))return false;
        // A gun can expose several children in the base slot. Mango
        // should never swap bases. Prefer one exact offer on this very gun.
        const Record *standard=nullptr,*owner=nullptr;
        for(auto& r:roots)if(r.slot()==spec.baseSlot){
            if(r.item()==spec.basePart){
                if(standard)return false;
                standard=&r;
            }
            if(r.id()==step.owner)owner=&r;
        }
        if(!standard)return false;
        if(step.owner==Guid{}){
            wallet::SlotOwner slots[32]{};
            int n=wallet::slotOwners(actor.p,spec.mod,spec.slot,slots,32);
            for(auto& r:roots)if(r.slot()==spec.baseSlot){
                for(int i=0;i<n && i<32;++i)if(slots[i].slot==spec.slot &&
                   r.id()==Guid{slots[i].guid[0],slots[i].guid[1]}){
                    if(owner && owner!=&r)return false;
                    owner=&r;
                }
            }
            // An already owned part can still be equipped in a full slot.
            if(!owner && standard->on())owner=standard;
        }
        if(!owner || !children(inv,*owner,parts))return false;
        base=owner->id();
        return true;
    }
    bool offered(const Spec& spec)const{
        wallet::SlotOwner slots[32]{};
        int n=wallet::slotOwners(actor.p,spec.mod,spec.slot,slots,32);
        for(int i=0;i<n && i<32;++i)if(slots[i].slot==spec.slot &&
            slots[i].guid[0]==base[0] && slots[i].guid[1]==base[1])return true;
        return false;
    }
    bool worn(const Step& step,Guid which)const{
        for(auto& r:parts)if(r.slot()==step.spec->slot && r.id()==which)return r.on();
        return false;
    }
    bool exact(const Step& step,Guid which)const{
        bool seen=which==Guid{};
        for(auto& r:parts)if(r.slot()==step.spec->slot && r.on()){
            if(seen || r.id()!=which || (which==step.target && r.item()!=step.spec->mod))return false;
            seen=true;
        }
        return seen;
    }
    bool plan(Step& step,bool deferOffer=false)const{
        step.owner=base;
        const auto& spec=*step.spec;
        for(auto& r:parts)if(r.slot()==spec.slot){
            if(r.on()){
                if(step.before!=Guid{})return false;
                step.before=r.id();
            }
            if(r.item()==spec.mod){
                if(step.target!=Guid{})return false;
                step.target=r.id();
            }
        }
        return step.target!=Guid{} || deferOffer || offered(spec);
    }
    bool install(Step& step){
        const auto& s=*step.spec;
        if(!read(step) || !exact(step,step.before))return false;
        if(step.target==Guid{}){
            // A previous queued request may have settled since preflight.
            Step fresh{&s};
            if(!plan(fresh))return false;
            step.target=fresh.target;
        }
        if(step.target==Guid{}){
            int result=wallet::addItemTo(actor.p,s.mod,base.data(),s.slot);
            // An occupied slot can't take a second purchase. Only use the
            // alternate request if nothing was queued for that exact slot.
            if((result==6 || result==3) && read(step) && exact(step,step.before) && offered(s))
                result=wallet::addItemAt(actor.p,s.mod,base.data(),s.slot);
            if(result!=0){
                util::log("Workbench %08X: inventory add %08X returned %d",weapon,s.mod,result);
                return false;
            }
            for(int i=0;i<21 && step.target==Guid{};++i){
                WAIT(i?100:0);
                if(!read(step))return false;
                for(auto& r:parts)if(r.slot()==s.slot && r.item()==s.mod){
                    if(step.target!=Guid{})return false;
                    step.target=r.id();
                }
            }
        }
        if(step.target==Guid{} || std::none_of(parts.begin(),parts.end(),[&](const Record& r){
            return r.id()==step.target && r.item()==s.mod && r.slot()==s.slot;
        }))return false;
        if(!worn(step,step.target)){
            if(!exact(step,step.before))return false;
            wardrobe::equip(inv,step.target.data(),true,s.slot);
            for(int i=0;i<12 && !worn(step,step.target);++i){
                WAIT(i?50:0);
                if(!read(step))return false;
            }
        }
        if(!worn(step,step.target))return false;
        if(step.before!=Guid{} && step.before!=step.target && worn(step,step.before)){
            wardrobe::equip(inv,step.before.data(),false,0);
            WAIT(0);
            if(!read(step))return false;
        }
        return exact(step,step.target);
    }
    bool restore(const Step& step){
        if(!read(step))return false;
        if(exact(step,step.before))return true;
        // Never undo another selection or remove items from the inventory.
        for(auto& r:parts)if(r.slot()==step.spec->slot && r.on() &&
           r.id()!=step.before && r.id()!=step.target)return false;
        if(step.before!=Guid{} && !worn(step,step.before)){
            if(std::none_of(parts.begin(),parts.end(),[&](const Record& r){
                return r.slot()==step.spec->slot && r.id()==step.before;
            }))return false;
            wardrobe::equip(inv,step.before.data(),true,step.spec->slot);
            WAIT(0);
            if(!read(step) || !worn(step,step.before))return false;
        }
        if(step.target!=Guid{} && step.target!=step.before && worn(step,step.target)){
            wardrobe::equip(inv,step.target.data(),false,0);
            WAIT(0);
            if(!read(step))return false;
        }
        return exact(step,step.before);
    }
};
Result apply(const Carrier& actor,const Preset& p,Parts* fitted){
    if(p.parts.empty() || !actor.valid() || !game::nativeOk(itemInfo) || !game::nativeOk(childInfo) ||
       !game::nativeOk(equipInfo) || !game::nativeOk(getInventory) ||
       !compatible(p,archiveChoices(p.weapon)))return Result::Unsupported;
    int inv=vh::invoke<int>(getInventory,actor.p);
    if(uint32_t(inv)!=0xC0000002u && uint32_t(inv)!=0xC0000003u)return Result::Unsupported;
    Session session{actor,p.weapon,inv};
    std::vector<Step> steps;
    for(auto id:p.parts){
        auto s=lookup(p.weapon,id);
        if(!s || !s->slot || !s->baseSlot || !s->basePart || s->slot==s->baseSlot ||
            std::any_of(steps.begin(),steps.end(),[&](const Step& prev){
                return prev.spec->slot==s->slot || prev.spec->baseSlot!=s->baseSlot ||
                       prev.spec->basePart!=s->basePart;
            }))return Result::Unsupported;
        Step step{s};
        if(!session.read(step)){
            util::log("Workbench %08X: no carried standard base for held GUID",p.weapon);
            return Result::Unsupported;
        }
        bool pendingProvider=s->needs && std::any_of(p.parts.begin(),p.parts.end(),[&](uint32_t other){
            auto provider=lookup(p.weapon,other);
            return other!=id && provider && (provider->gives & s->needs);
        });
        if(!session.plan(step,pendingProvider)){
            util::log("Workbench %08X: no unique slot %08X for %08X on held gun",p.weapon,s->slot,id);
            return Result::Unsupported;
        }
        steps.push_back(step);
    }
    // Respect dependencies within the request. Some factory parts are
    // absent from the model index, so the game's slot offer remains decisive.
    // Do not install unselected upgrades to satisfy a dependency.
    uint16_t provided=0;
    for(auto at=steps.begin();at!=steps.end();++at){
        auto first=std::find_if(at,steps.end(),[&](const Step& step){
            return step.spec->gives && !(step.spec->needs & ~provided);
        });
        if(first==steps.end())break;
        std::rotate(at,first,first+1);
        provided|=at->spec->gives;
    }
    size_t done=0;
    auto undo=[&]{
        bool complete=true;
        while(done)if(!session.restore(steps[--done]))complete=false;
        return complete?Result::Refused:Result::RestoreFailed;
    };
    bool changed=false;
    for(auto& step:steps){
        ++done;
        if(!session.install(step)){
            util::log("Workbench %08X: could not fit %08X on its inventory copy",p.weapon,step.spec->mod);
            return undo();
        }
        changed|=step.before!=step.target;
    }
    // Refresh the drawn model after the inventory confirms the edits.
    if(changed){
        if(!session.read(steps.front()))return Result::NotReady;
        WEAPON::SET_CURRENT_PED_WEAPON(actor.p,kUnarmed,TRUE,0,FALSE,FALSE,0);
        WAIT(0);WAIT(0);
        if(!actor.valid())return Result::Changed;
        auto cur=currentWeapon(actor.p);
        if(cur!=p.weapon && cur!=kUnarmed)return Result::NotReady;
        if(!actor.draw(p.weapon))return Result::NotReady;
    }
    int verified=0;
    for(int i=0;i<24;++i){
        WAIT(0);
        if(!actor.valid())return Result::Changed;
        if(!held(p.weapon).valid()){verified=0;continue;}
        Guid checked{};
        for(const auto& step:steps){
            if(checked!=step.owner && !session.read(step))return Result::NotReady;
            checked=step.owner;
            if(!session.exact(step,step.target))return undo();
        }
        if(++verified==3){
            if(fitted)*fitted=p.parts;
            util::log("Workbench %08X: verified %zu inventory slots after draw",p.weapon,steps.size());
            return Result::Fitted;
        }
    }
    return Result::NotReady;
}
} // namespace rack
