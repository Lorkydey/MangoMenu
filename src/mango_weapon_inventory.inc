// Inventory-only weapon slots. Layout and transaction conventions adapted
// from Kerosene (ACDevkit and contributors, MIT, licenses/Kerosene-LICENSE.txt).
// Worker only. A drawn object and an independently verified wheel item
// are different targets. Never use another weapon's hand GUID for the latter.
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
// A hand object can report its entire assembly, including e.g. the FRA
// bolt. Ignore only exact, single-option components with no inventory slot
// on this weapon. Keep unknown IDs and alternate variants for validation.
static void excludeFixed(uint32_t weapon,Parts& ids){
    if(ids.empty())return;
    const auto model=listing(weapon);
    if(!model || model->similar || !model->count)return;
    const auto first=firstComponent(weapon);
    auto last=first;
    while(last!=std::end(components) && last->weapon==weapon)++last;
    ids.erase(std::remove_if(ids.begin(),ids.end(),[&](uint32_t id){
        if(lookup(weapon,id))return false;
        auto part=std::find_if(first,last,[&](const Component& c){return c.mod==id;});
        if(part==last)return false;
        auto mount=mango_native::mountFor(model,part->model);
        if(!mount || !mount->socket)return false;
        return std::none_of(first,last,[&](const Component& c){
            auto other=mango_native::mountFor(model,c.model);
            return c.mod!=id && other && other->socket==mount->socket;
        });
    }),ids.end());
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
    const bool container=parent.item()==0x7A2BBA25 || parent.item()==0x4F31C2D3;
    if(n>(container?512u:128u))return false;
    const auto owner=parent.id();
    out.clear();
    for(uint32_t i=0;i<n;++i){
        Record child;
        alignas(16) uint64_t id[4]{owner[0],owner[1]};
        if(!vh::invoke<BOOL>(childInfo,inv,id,int(i),child.bytes) ||
           child.id()==Guid{} || child.id(0x14)!=owner){
            util::log("Workbench: incomplete inventory branch %08X, child %u of %u",parent.item(),i+1,n);
            return false;
        }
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
    bool clear=false;
};
// Bind each edit to a single gun and a slot owner that actually belongs
// to it. Never operate on a different copy after a draw or an async wait.
struct Session {
    const Carrier& actor;
    uint32_t weapon;
    int inv;
    Guid gun{},base{},locker{},lockerOwner{};
    std::vector<Record> parts;
    bool wheelOnly=false;
    bool reject(const char* stage)const{
        util::log("Workbench %08X: inventory %08X, %s",weapon,uint32_t(inv),stage);
        return false;
    }
    bool findLocker(){
        if(!game::nativeOk(0xE7A37576779202C1ull))return reject("wardrobe query unavailable");
        // PERSCHAR and Ped are distinct handles. Resolve the live story
        // character explicitly, including when its record is temporarily parked.
        int male=game::lead();
        if(male<0 && game::nativeOk(0xC2AFEF69CD5E1C47ull) && game::nativeOk(0xE14D40F7F7B2B95Dull)){
            const auto pc=PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(actor.p);
            if(pc.valid()){
                auto id=uint32_t(PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(pc));
                if(id==0x072B3FF4u || id==0xD058819Fu)male=int(id==0x072B3FF4u);
            }
        }
        if(male<0)return reject("unknown story character");
        wardrobe::Contents bag;
        std::string why;
        if(!wardrobe::load(actor.p,&bag,&why,male) || bag.inv!=inv || bag.male!=male)
            return reject(why.empty()?"wardrobe owner mismatch":why.c_str());
        Record clothes,character;
        if(!record(inv,{bag.wardrobe[0],bag.wardrobe[1]},clothes) || clothes.item()!=0x350BCC77 ||
           !record(inv,clothes.id(0x14),character) || character.item()!=0x4F31C2D3 ||
           character.slot()!=bag.characterSlot)return reject("character branch mismatch");
        std::vector<Record> entries;
        if(!children(inv,character,entries))return reject("incomplete character inventory");
        Guid unique{};
        for(auto& child:entries)if(child.item()==0x7A2BBA25 && child.slot()==0x5FF915FB){
            if(unique!=Guid{})return reject("ambiguous locker");
            unique=child.id();
        }
        if(unique==Guid{})return reject("weapon locker missing");
        locker=unique;lockerOwner=character.id();
        return true;
    }
    bool resolve(Record& row){
        if(!actor.valid() || vh::invoke<int>(getInventory,actor.p)!=inv)return false;
        if(wheelOnly){
            if(!carried(actor.p,weapon))return false;
        }else if(!held(weapon).valid())return false;
        alignas(16) uint64_t guid[4]{};
        if(!wheelOnly && game::nativeOk(getGuid) && vh::invoke<BOOL>(getGuid,actor.p,guid) && (guid[0]|guid[1])){
            if(!record(inv,{guid[0],guid[1]},row))return false;
        }else{
            // The equipped flag is often clear on a holstered gun. Use
            // this lead's locker only, never a stash or the other lead.
            if(locker==Guid{} && (gun!=Guid{} || !findLocker()))return false;
            Record parent;
            std::vector<Record> entries;
            if(!record(inv,locker,parent) || parent.item()!=0x7A2BBA25 ||
               parent.slot()!=0x5FF915FB || parent.id(0x14)!=lockerOwner || !children(inv,parent,entries))
                return reject("locker changed or incomplete");
            const Record *single=nullptr,*worn=nullptr;
            unsigned copies=0,equipped=0;
            uint32_t otherSlot=0;
            for(const auto& r:entries)if(r.item()==weapon){
                if(!carriedSlot(r.slot()) && r.slot()!=0x2AE8F328){otherSlot=r.slot();continue;}
                single=&r;
                ++copies;
                if(r.on()){worn=&r;++equipped;}
            }
            const auto* pick=equipped==1?worn:copies==1?single:nullptr;
            if(!pick || gun==Guid{})
                util::log("Workbench %08X: locker %zu items, %u carried, %u equipped, slot %08X",
                          weapon,entries.size(),copies,equipped,pick?pick->slot():otherSlot);
            if(!pick)return reject(copies?"ambiguous carried copies":"no carried copy");
            row=*pick;
        }
        // The secondary selector is accepted only with confirmed locker
        // parentage, even when the GUID came directly from the hand.
        if(row.slot()==0x2AE8F328 && locker==Guid{} && !findLocker())return false;
        const bool secondary=row.slot()==0x2AE8F328 && row.id(0x14)==locker;
        if(row.id()==Guid{} || (gun!=Guid{} && gun!=row.id()) ||
           row.item()!=weapon || (!carriedSlot(row.slot()) && !secondary))return reject("wrong weapon, slot or copy");
        gun=row.id();
        return true;
    }
    bool read(const Step& step){
        Record row;
        if(!resolve(row))return false;
        auto& spec=*step.spec;
        std::vector<Record> roots;
        if(!children(inv,row,roots))return false;
        // A weapon can have several base records, and a slot can belong
        // to an attachment hanging off a base. Stay within this copy.
        // On reread follow the pinned owner even when the slot is full.
        wallet::SlotOwner slots[32]{};
        int n=step.owner==Guid{}?wallet::slotOwners(actor.p,spec.mod,spec.slot,slots,32):0;
        Guid owner{},standard{};
        int64_t best=-1;
        bool tied=false;
        auto inspect=[&](const Record& r){
            if(step.owner!=Guid{}){
                if(r.id()==step.owner)owner=step.owner;
                return;
            }
            for(int i=0;i<n && i<32;++i)if(slots[i].slot==spec.slot &&
               r.id()==Guid{slots[i].guid[0],slots[i].guid[1]} && slots[i].fits>=0){
                if(slots[i].fits>best){
                    best=slots[i].fits;owner=r.id();tied=false;
                }else if(slots[i].fits==best && owner!=r.id())tied=true;
            }
        };
        for(auto& r:roots)if(r.slot()==spec.baseSlot){
            if(r.item()==spec.basePart){
                if(standard!=Guid{})return reject("duplicate standard base");
                standard=r.id();
            }
            inspect(r);
        }
        // Only walk deeper when necessary. Require the exact offered
        // owner below a known base, never a sibling weapon or the gun itself.
        if(owner==Guid{} && (step.owner!=Guid{} || n>0)){
            for(auto& root:roots)if(root.slot()==spec.baseSlot && root.word(0x38)){
                std::vector<Record> nested;
                if(!children(inv,root,nested))return false;
                for(auto& r:nested)inspect(r);
            }
        }
        if(tied)return reject("ambiguous part owner");
        // An already owned part can still be equipped in a full slot
        // without a fresh offer. plan() requires an offer for a new one.
        if(owner==Guid{} && step.owner==Guid{})owner=standard;
        if(owner==Guid{})return reject("part owner missing");
        Record node;
        if(!record(inv,owner,node) || !children(inv,node,parts))return false;
        base=owner;
        return true;
    }
    bool offered(const Spec& spec,bool* busy=nullptr)const{
        wallet::SlotOwner slots[32]{};
        int n=wallet::slotOwners(actor.p,spec.mod,spec.slot,slots,32);
        if(busy)*busy=n<0;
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
    bool plan(Step& step,bool deferOffer=false,bool* busy=nullptr)const{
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
        return step.target!=Guid{} || deferOffer || offered(spec,busy);
    }
    bool install(Step& step){
        const auto& s=*step.spec;
        if(!read(step) || !exact(step,step.before))return false;
        if(step.clear){
            // Unequip this specific owned attachment. Never remove the
            // inventory item or retry a queued request.
            if(step.before==Guid{} || step.target!=Guid{} || s.isDefault)return false;
            wardrobe::equip(inv,step.before.data(),false,0);
            for(int i=0;i<12;++i){
                WAIT(i?50:0);
                if(!read(step))return false;
                if(exact(step,Guid{}))return true;
                if(!exact(step,step.before))return false;
            }
            return false;
        }
        for(int attempt=0;step.target==Guid{};++attempt){
            // Between attachments, a submitted transaction can still be
            // settling. Recheck ownership before retrying an unqueued add.
            if(attempt){
                WAIT(50);
                if(!read(step) || !exact(step,step.before))return false;
            }
            Step fresh{&s};
            bool busy=false;
            if(!plan(fresh,false,&busy)){
                if(busy && attempt<8)continue;
                return false;
            }
            if(fresh.target!=Guid{}){step.target=fresh.target;break;}
            int result=wallet::addItemTo(actor.p,s.mod,base.data(),s.slot);
            if(result==1 && attempt<8)continue;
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
            break; // A queued request must never be resubmitted.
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
int storyInventory(const Carrier& actor){
    if(!actor.valid() || !game::nativeOk(itemInfo) || !game::nativeOk(childInfo) ||
       !game::nativeOk(getInventory))return 0;
    int inv=vh::invoke<int>(getInventory,actor.p);
    // IDs are per session. The actor, inventory, locker and copy are
    // checked separately, including after any wait.
    if(!inv || inv==-1){
        util::log("Workbench: invalid inventory %08X",uint32_t(inv));
        return 0;
    }
    return inv;
}

// Inspect the standard base and its attachment owners on exactly one
// carried copy. A missing base is not evidence that the gun is bare.
// Inventory ownership alone never counts as a fitted part.
static bool fittedSlots(Session& session,std::vector<Step>& active,Guid& base){
    const auto hash=session.weapon;
    auto first=std::lower_bound(std::begin(specs),std::end(specs),hash,
        [](const Spec& s,uint32_t key){return s.weapon<key;});
    if(first==std::end(specs) || first->weapon!=hash)return false;
    Record gun;
    std::vector<Record> roots;
    if(!session.resolve(gun) || !children(session.inv,gun,roots))return false;
    const Record* standard=nullptr;
    for(auto& row:roots)if(row.slot()==first->baseSlot){
        if(row.item()!=first->basePart){
            if(row.on())return false;
            continue;
        }
        if(standard)return false;
        standard=&row;
    }
    if(!standard || standard->id()==gun.id())return false;
    base=standard->id();
    std::vector<Guid> seen{gun.id(),base};
    auto collect=[&](const Record& owner,std::vector<Record>& items){
        if(!children(session.inv,owner,items))return false;
        if(seen.size()+items.size()>512)return false;
        for(auto& item:items){
            if(std::find(seen.begin(),seen.end(),item.id())!=seen.end())return false;
            seen.push_back(item.id());
            if(!item.on())continue;
            const auto* spec=lookup(hash,item.item());
            if(!spec){
                // Ignore cosmetics outside the accessory slots. Unknown
                // items occupying a known slot make that slot unreadable.
                for(auto it=first;it!=std::end(specs) && it->weapon==hash;++it)
                    if(it->slot==item.slot())return false;
                continue;
            }
            if(spec->basePart!=standard->item() || spec->baseSlot!=standard->slot() ||
               spec->slot!=item.slot() || active.size()>=limit ||
               std::any_of(active.begin(),active.end(),[&](const Step& old){
                   return old.spec->slot==spec->slot;
               }))return false;
            active.push_back({spec,item.id(),{},owner.id()});
        }
        return true;
    };
    std::vector<Record> items,nested;
    if(!collect(*standard,items))return false;
    for(auto& item:items)if(item.on() && item.word(0x38) && !collect(item,nested))return false;
    return true;
}

static bool verifiedSlots(Session& session,std::vector<Step>& active){
    Guid base{},again{};
    std::vector<Step> check;
    if(!fittedSlots(session,active,base) || !fittedSlots(session,check,again) ||
       base!=again || check.size()!=active.size())return false;
    for(auto& step:active)if(std::none_of(check.begin(),check.end(),[&](const Step& other){
        return other.spec==step.spec && other.owner==step.owner && other.before==step.before;
    }))return false;
    return true;
}

static bool snapshot(const Carrier& actor,uint32_t hash,Setup& out){
    const auto menu=archiveChoices(hash);
    if(menu.empty())return false;
    Session session{actor,hash,storyInventory(actor)};
    // A drawn gun can expose its own GUID even when the item catalog
    // and the character locker are both unavailable.
    session.wheelOnly=!held(hash).valid();
    std::vector<Step> active;
    if(!session.inv || !verifiedSlots(session,active))return false;
    Setup result;
    for(auto& step:active){
        if(!contains(menu,step.spec->mod))return false;
        result.push_back(step.spec->mod);
    }
    out=std::move(result);
    return true;
}

// A hash draw can be ignored while finishing a pickup. Resolve exactly one
// carried wheel item and retain this binding through the entire retry.
bool selectCopy(Session& session){
    constexpr uint64_t selectGuid=0xC2A86DC7ED046A01ull;
    Record row;
    if(!session.inv || !session.wheelOnly || !session.resolve(row))return false;
    if(!game::nativeOk(selectGuid))return false;
    alignas(16) uint64_t id[4]{session.gun[0],session.gun[1]};
    vh::invoke<void>(selectGuid,session.actor.p,id,TRUE,0,FALSE,FALSE,0);
    return true;
}

// Exact loadouts omit unselected accessories. Preflight every removal
// before any writes, including the empty ('-') case. Leave factory slots
// alone and prefer an owned stock replacement over an empty slot.
static bool planResets(Session& session,std::vector<Step>& steps){
    std::vector<Step> active,resets;
    if(!verifiedSlots(session,active))return false;
    for(auto step:active){
        const auto slot=step.spec->slot;
        auto requested=std::find_if(steps.begin(),steps.end(),[&](const Step& next){
            return next.spec->slot==slot;
        });
        if(requested!=steps.end()){
            if(requested->owner!=step.owner || requested->before!=step.before)return false;
            continue;
        }
        if(step.spec->isDefault)continue;
        if(!session.read(step) || !session.exact(step,step.before))return false;
        for(auto& row:session.parts)if(row.slot()==slot){
            auto standard=lookup(session.weapon,row.item());
            if(!standard || !standard->isDefault)continue;
            if(standard->slot!=slot || step.target!=Guid{})return false;
            step.spec=standard;
            step.target=row.id();
        }
        step.clear=step.target==Guid{};
        resets.push_back(step);
    }
    // The scan visits parent slots first. Take off their dependents
    // before replacing a mount. Undo then restores the mount first.
    for(auto& step:steps){
        // A requested child may still be bound to the old mount. Do
        // not fit it onto a mount that this loadout will detach.
        auto detachesOwner=[&](const Step& old){
            return old.before==step.owner && old.before!=old.target;
        };
        if(std::any_of(resets.begin(),resets.end(),detachesOwner) ||
           std::any_of(steps.begin(),steps.end(),detachesOwner))return false;
    }
    steps.insert(steps.begin(),resets.rbegin(),resets.rend());
    return true;
}

Result apply(const Carrier& actor,const Preset& p,Parts* fitted,Session* pinned=nullptr,bool exactLoadout=false){
    if((p.parts.empty() && !exactLoadout) || !game::nativeOk(equipInfo) ||
       !compatible(p,archiveChoices(p.weapon)))return Result::Unsupported;
    const int inv=storyInventory(actor);
    if(!inv)return Result::Unsupported;
    Session drawn{actor,p.weapon,inv};
    if(pinned && (&pinned->actor!=&actor || pinned->weapon!=p.weapon || pinned->inv!=inv ||
                  !pinned->wheelOnly || pinned->gun==Guid{}))return Result::NotReady;
    Session& session=pinned?*pinned:drawn;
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
            util::log("Workbench %08X: missing owner for part %08X, slot %08X",p.weapon,id,s->slot);
            return Result::Unsupported;
        }
        bool pendingProvider=s->needs && std::any_of(p.parts.begin(),p.parts.end(),[&](uint32_t other){
            auto provider=lookup(p.weapon,other);
            return other!=id && provider && (provider->gives & s->needs);
        });
        if(!session.plan(step,pendingProvider)){
            util::log("Workbench %08X: no unique slot %08X for %08X on selected gun",p.weapon,s->slot,id);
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
    if(exactLoadout && !planResets(session,steps))return Result::NotReady;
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
    if(changed && !session.wheelOnly){
        if(!session.read(steps.front()))return Result::NotReady;
        WEAPON::SET_CURRENT_PED_WEAPON(actor.p,kUnarmed,TRUE,0,FALSE,FALSE,0);
        WAIT(0);WAIT(0);
        if(!actor.valid())return Result::Changed;
        auto cur=currentWeapon(actor.p);
        if(cur!=p.weapon && cur!=kUnarmed)return Result::NotReady;
        if(!actor.draw(p.weapon))return Result::NotReady;
    }
    // A pickup can block both draw requests until the last transaction
    // settles. Retry once with the exact modified GUID if still unarmed.
    // Leave another gun in hand alone. Recheck all slots after the draw.
    if(changed && session.wheelOnly && actor.valid() && currentWeapon(actor.p)==kUnarmed && selectCopy(session)){
        for(int i=0;i<12 && actor.valid() && currentWeapon(actor.p)==kUnarmed;++i)WAIT(0);
    }
    int verified=0;
    for(int i=0;i<24;++i){
        WAIT(0);
        if(!actor.valid())return Result::Changed;
        if(!session.wheelOnly && !held(p.weapon).valid()){verified=0;continue;}
        Guid checked{};
        for(const auto& step:steps){
            if(checked!=step.owner && !session.read(step))return Result::NotReady;
            checked=step.owner;
            if(!session.exact(step,step.target))return undo();
        }
        if(++verified==3){
            if(exactLoadout){
                // Recheck the whole active assembly, including an empty
                // loadout. Slot-local reads alone can see detached owners.
                Guid base{};
                std::vector<Step> active;
                if(!fittedSlots(session,active,base))return Result::NotReady;
                for(auto& step:active)if(!step.spec->isDefault && !contains(p.parts,step.spec->mod))return undo();
                for(auto id:p.parts)if(std::none_of(active.begin(),active.end(),[&](const Step& step){
                    return step.spec->mod==id;
                }))return undo();
            }
            if(fitted)*fitted=p.parts;
            util::log("Workbench %08X: verified %zu inventory slots (%s)",p.weapon,steps.size(),
                      session.wheelOnly?"wheel":"drawn");
            return Result::Fitted;
        }
    }
    return Result::NotReady;
}
} // namespace rack
