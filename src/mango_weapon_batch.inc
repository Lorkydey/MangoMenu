// Shared workbench setup. Snapshot a small carried list for review. Only the
// held object has a verified attachment API, so advance one draw at a time
// on the script thread. Never give, drop, reload or replace an inventory item.
namespace multi {
int page=-1,matchPage=-1;
struct Owner {
    Ped ped{};
    uint64_t model=0;
    bool valid() const {
        return ped.valid() && ped==game::me() && game::exists(ped) && game::modelOf(ped)==model;
    }
};
using Names=std::map<uint32_t,std::string>;
using Overrides=std::map<std::pair<uint32_t,uint32_t>,uint32_t>;
struct Rule {
    Preset source;
    bool exact=false;
    Parts excluded;
    Names aliases;
    Overrides custom;
};
struct Target {
    uint32_t hash=0;
    Parts menu;
};
struct Review {
    Owner owner;
    std::vector<Preset> sources;
    std::vector<std::string> names;
    std::vector<Target> targets;
    int index=0,mode=0,scope=0;
    Parts excluded;
    Overrides custom;
};
struct Change {
    Parts before,after;
};
struct Batch {
    Owner owner;
    Rule rule;
    Parts todo;
    size_t pos=0,ok=0;
    bool running=false,undo=false,restore=false,cancelled=false;
    uint32_t initial=0,previous=0,wanted=0;
    Entity seen{};
    double deadline=0;
    std::map<uint32_t,Change> history;
    std::map<uint32_t,std::string> results;
};
struct Future {
    bool enabled=false;
    double next=0;
    uint32_t last=0;
    Entity seen{};
};
Review review;
Batch batch;
Future future;

void refreshPage(){
    if(ui::isOpen() && (ui::currentMenu()==page || ui::currentMenu()==bench))ui::refresh();
}
void manualEdit(uint32_t hash){
    if(future.enabled){future.last=hash;future.seen={};}
}
bool locked(){
    if(g_applying){util::notify("Wait for the current loadout");return true;}
    if(!batch.running)return false;
    util::notify("Wait for Mod All or cancel the batch");
    return true;
}
bool eligible(uint32_t hash){
    auto w=find(hash);
    return w && w->group!=util::joaat("GROUP_MELEE") && w->group!=util::joaat("GROUP_THROWN");
}
// Prefer identical IDs. Weapon-specific variants may be explicitly paired by
// naming them the same in the workbench. Never guess from a model or slot.
uint32_t match(uint32_t id,const Parts& menu,const Names& names){
    if(contains(menu,id))return id;
    auto from=names.find(id);
    if(from==names.end())return 0;
    uint32_t found=0;
    for(auto other:menu){
        auto to=names.find(other);
        if(to!=names.end() && util::lower(to->second)==util::lower(from->second)){
            if(found)return 0;
            found=other;
        }
    }
    return found;
}
uint32_t resolve(const Rule& rule,uint32_t hash,uint32_t id,const Parts& menu){
    auto it=rule.custom.find({hash,id});
    if(it==rule.custom.end())return match(id,menu,rule.aliases);
    return contains(menu,it->second)?it->second:0;
}
Parts matched(const Rule& rule,uint32_t hash,const Parts& menu){
    Parts out;
    for(auto part:rule.source.parts){
        auto id=resolve(rule,hash,part,menu);
        if(id && !contains(out,id))out.push_back(id);
    }
    return out;
}
bool ready(const Rule& rule,uint32_t hash,const Parts& matches){
    return !matches.empty() && (!rule.exact || matches.size()==rule.source.parts.size()) &&
           !contains(rule.excluded,hash);
}
Rule selection(){
    return {review.sources.at(review.index),review.mode==1,review.excluded,labels,review.custom};
}
void resetReview(bool draftSource){
    validate();reload();
    review={};
    batch.results.clear();
    auto ped=game::me();
    if(!game::exists(ped) || !supported())return;
    review.owner={ped,game::modelOf(ped)};
    auto add=[](const Preset& p,const std::string& name){
        review.sources.push_back(p);
        review.names.push_back(name);
    };
    if(draftSource && draft.weapon)add(draft,"Workbench");
    uint32_t current=currentWeapon(ped);
    if(eligible(current)){
        auto obj=held(current);
        if(obj.valid())add({current,shownName(current),readParts(obj,heldChoices(current,obj))},"Equipped");
    }
    for(bool star:{true,false})for(const auto& row:library){
        const auto& p=row.second;
        if(p.favorite==star && eligible(p.weapon) && !p.parts.empty())
            add(p,star?util::fmt("Fav / %s",p.name.c_str()):p.name);
    }
    if(!draftSource && review.sources.size()>1 && review.sources.front().parts.empty())
        review.index=1;
    for(const auto& w:g_all)if(eligible(w.hash) && carried(ped,w.hash))
        review.targets.push_back({w.hash,w.hash==current?heldChoices(current,held(current)):catalog(w.hash)});
}
void finish(bool stopped=false){
    batch.running=false;
    if(stopped)future.enabled=false;
    const auto status=i18n::tr(stopped?"Stopped":batch.undo?"Restored":"Fitted");
    const std::string suffix=future.enabled?"  + "+i18n::tr("Auto-Fit"):"";
    util::notify("%s  %zu / %zu%s",status.c_str(),batch.ok,batch.todo.size(),suffix.c_str());
    refreshPage();
}
void stopAuto(){
    future={};
    util::notify("Auto-Fit off");
    refreshPage();
}
void switchTo(uint32_t hash,double now){
    batch.wanted=hash;
    batch.deadline=now+1.6;
    batch.seen={};
    if(currentWeapon(batch.owner.ped)!=hash)
        WEAPON::SET_CURRENT_PED_WEAPON(batch.owner.ped,hash,TRUE,0,FALSE,FALSE,0);
}
void returnToInitial(double now,bool cancel=false){
    auto p=batch.owner.ped;
    if(cancel){future.enabled=false;batch.cancelled=true;}
    if(batch.owner.valid() && currentWeapon(p)!=batch.initial &&
       (batch.initial==kUnarmed || carried(p,batch.initial))){
        batch.restore=true;
        switchTo(batch.initial,now);
    }else finish(cancel);
}
// Re-read the destination at the time of fitting. Undo is conditional so a
// later manual edit can't be silently replaced by an old snapshot.
bool modify(uint32_t hash,const Entity& obj,bool undo){
    // Keep matching, undo history and the actual write on one snapshot.
    auto menu=heldChoices(hash,obj);
    if(menu.empty() || !(held(hash)==obj))return false;
    auto before=readParts(obj,menu);
    if(before.size()>limit)return false;
    auto saved=batch.history.find(hash);
    if(undo){
        if(saved==batch.history.end())return false;
        if(!same(before,saved->second.after)){
            batch.history.erase(saved); // a subsequent edit invalidates this snapshot
            return false;
        }
        if(!fitChecked({hash,"",saved->second.before},obj,menu,before))return false;
        batch.history.erase(saved);
        return true;
    }
    auto want=matched(batch.rule,hash,menu);
    if(!ready(batch.rule,hash,want))return false;
    if(!batch.rule.exact)for(auto part:before)if(!contains(want,part))want.push_back(part);
    if(want.size()>limit || !fitChecked({hash,"",want},obj,menu,before))return false;
    if(!same(before,want)){
        if(saved!=batch.history.end() && same(saved->second.after,before))
            before=saved->second.before;
        batch.history[hash]={before,want};
    }
    return true;
}
void begin(bool undo){
    if(locked())return;
    if(jobs::busy() || g_applying)return util::notify("Wait for the current job");
    if(!review.owner.valid() || !supported())return util::notify("Reopen Mod All Weapons");
    auto ped=review.owner.ped;
    auto start=currentWeapon(ped);
    if(!start || (start!=kUnarmed && !carried(ped,start)))return util::notify("Draw a carried weapon first");
    Batch next;
    next.owner=review.owner;
    next.initial=next.previous=start;
    next.undo=undo;
    if(undo){
        if(!batch.owner.valid())return util::notify("No changes for this character");
        next.history=batch.history;
        for(auto& row:next.history)if(carried(ped,row.first))next.todo.push_back(row.first);
        if(next.todo.empty())return util::notify("Carry the modified weapons first");
    }else{
        if(review.sources.empty())return;
        next.rule=selection();
        auto& p=next.rule.source;
        if(p.parts.empty() || !compatible(p,heldChoices(p.weapon,held(p.weapon))))return util::notify("Pick a compatible setup");
        for(const auto& t:review.targets){
            auto parts=matched(next.rule,t.hash,t.menu);
            if(ready(next.rule,t.hash,parts) && carried(ped,t.hash))next.todo.push_back(t.hash);
        }
        if(next.todo.empty() && !review.scope)return util::notify("No compatible weapons selected");
    }
    // Fit the weapon already in hand first and restore it at the end.
    auto it=std::find(next.todo.begin(),next.todo.end(),start);
    if(it!=next.todo.end())std::iter_swap(it,next.todo.begin());
    batch=std::move(next);
    future={};
    future.enabled=!undo && review.scope==1;
    future.last=start;
    live=false;
    batch.running=!batch.todo.empty();
    if(!batch.running)util::notify("Auto-Fit on for future weapons");
    refreshPage();
}
void stepBatch(double now){
    auto ped=batch.owner.ped;
    auto current=currentWeapon(ped);
    if(batch.restore){
        if(current==batch.initial)finish(batch.cancelled);
        else if(now>batch.deadline){finish(true);util::notify("Reselect your original weapon");}
        return;
    }
    if(jobs::busy() || g_applying)return finish(true);
    if(!batch.wanted){
        if(current!=batch.previous && current!=kUnarmed)return finish(true);
        if(batch.pos==batch.todo.size())return returnToInitial(now);
        auto h=batch.todo[batch.pos];
        if(!carried(ped,h)){
            batch.results[h]="Not carried";++batch.pos;return;
        }
        switchTo(h,now);
        return;
    }
    auto hash=batch.wanted;
    if(current && current!=hash && current!=batch.previous && current!=kUnarmed)return finish(true);
    if(now>batch.deadline || !carried(ped,hash)){
        batch.results[hash]="Skipped";
    }else{
        auto obj=held(hash);
        if(!obj.valid() || !(batch.seen==obj)){batch.seen=obj;return;}
        bool ok=modify(hash,obj,batch.undo);
        batch.results[hash]=ok?(batch.undo?"Restored":"Fitted"):(batch.undo?"Unchanged":"Refused");
        batch.ok+=ok;
    }
    batch.previous=current;
    ++batch.pos;
    batch.wanted=0;
}
void tick(double now){
    if(!batch.running && (!future.enabled || now<future.next))return;
    if(!batch.owner.valid() || !supported()){
        future={};batch={};
        util::notify("Mod All stopped. Character changed.");
        refreshPage();return;
    }
    if(batch.running)return stepBatch(now);
    // Auto-Fit is opt-in and scoped to this session. Poll at most five
    // times per second. Inspect only a newly drawn, stable weapon.
    future.next=now+.2;
    if(g_applying || jobs::busy())return;
    auto ped=batch.owner.ped;
    auto hash=currentWeapon(ped);
    if(hash==future.last){future.seen={};return;}
    if(!eligible(hash) || contains(batch.rule.excluded,hash)){
        future.last=hash;future.seen={};return;
    }
    auto obj=held(hash);
    if(!obj.valid() || !(future.seen==obj)){future.seen=obj;return;}
    future.last=hash;future.seen={};
    if(!carried(ped,hash) || (ui::isOpen() && ui::currentMenu()==bench))return;
    bool ok=modify(hash,obj,false);
    batch.results[hash]=ok?"Fitted":"Skipped";
    refreshPage();
}

// The same studio illustration is used in the workbench and in the review.
// Part names are more useful than a generic illustration for unknown IDs.
void show(ui::Item& row,const Rule& rule,const Target* target=nullptr){
    if(target)art(row,Preset{target->hash,"",matched(rule,target->hash,target->menu)});
    else art(row,rule.source);
    row.studioParts.clear();
    row.studioSummary=target?"COMPATIBILITY":"COPYING FROM";
    Parts seen;
    for(auto id:rule.source.parts){
        auto part=target?resolve(rule,target->hash,id,target->menu):id;
        bool ok=part && !contains(seen,part);
        if(ok)seen.push_back(part);
        bool manual=target && rule.custom.count({target->hash,id});
        row.studioParts.emplace_back(manual && ok?label(id)+"  /  "+label(part):label(id),
                                    ok?(manual?"Custom":target?"Fits":"Selected"):"No match");
    }
}
void changed(){
    batch.results.clear();
    ui::refresh();
}
// Manual equivalents live only in this review and the rule confirmed from it.
// Clearing them never edits a preset or the alias file.
uint32_t editing=0;
int choices[limit]={};
void buildMatches(ui::Menu& m){
    auto it=std::find_if(review.targets.begin(),review.targets.end(),
        [](const Target& t){return t.hash==editing;});
    if(!review.owner.valid() || review.sources.empty() || it==review.targets.end() ||
       it->menu.empty() || batch.running){
        m.info("Setup changed","Go back and refresh your weapons.");return;
    }
    const auto& t=*it;
    auto rule=selection();
    m.title="Match Parts";
    if(rule.source.parts.size()>limit)return;
    for(size_t i=0;i<rule.source.parts.size();i++){
        const auto id=rule.source.parts[i];
        const auto key=std::make_pair(editing,id);
        const auto automatic=match(id,t.menu,rule.aliases);
        const auto choice=automatic?label(automatic):i18n::tr("None");
        std::vector<std::string> opts{util::fmt("Auto / %s",choice.c_str()),"Skip"};
        choices[i]=0;
        auto found=rule.custom.find(key);
        if(found!=rule.custom.end() && !found->second)choices[i]=1;
        for(auto part:t.menu){
            if(found!=rule.custom.end() && part==found->second)choices[i]=int(opts.size());
            opts.push_back(label(part));
        }
        m.list(label(id),&choices[i],std::move(opts),"Choose an equivalent for this weapon only.",[i,key]{
            if(!review.owner.valid())return;
            auto current=std::find_if(review.targets.begin(),review.targets.end(),
                [key](const Target& target){return target.hash==key.first;});
            if(current==review.targets.end())return;
            const int pick=choices[i];
            if(pick==0)review.custom.erase(key);
            else if(pick==1)review.custom[key]=0;
            else if(size_t(pick-2)<current->menu.size())review.custom[key]=current->menu[pick-2];
            changed();
        }).noSave().onEnter([]{ui::pop();});
    }
    m.action("Reset Matches","Restore automatic matching on this weapon.",[]{
        if(!review.owner.valid() || review.sources.empty())return;
        for(auto id:review.sources.at(review.index).parts)review.custom.erase({editing,id});
        changed();
    });
    m.action("Back to Setup","Return to the list. No weapons have been changed.",[]{ui::pop();});
    for(auto& row:m.items)show(row,rule,&t);
}
void build(ui::Menu& m){
    if(batch.running){
        m.info(batch.restore?"Returning to weapon":batch.undo?"Restoring parts":"Fitting weapons","Each weapon is checked after fitting.",[]{
            return util::fmt("%zu / %zu",batch.pos,batch.todo.size());
        });
        if(!batch.restore)m.action("Cancel","Keep completed changes. Undo is available afterward.",[]{
            if(batch.running && !batch.restore)returnToInitial(util::now(),true);
        });
        return;
    }
    if(!review.owner.valid())resetReview(false);
    if(future.enabled)m.action("Stop Auto-Fit","Leave the parts already fitted.",stopAuto)
        .val([]{return batch.rule.source.name;});
    if(!review.owner.valid()){
        m.info("Unavailable","Load a supported story character first.");
        return;
    }
    const size_t top=m.items.size();
    if(!review.sources.empty()){
        auto rule=selection();
        auto& p=rule.source;
        bool usable=!p.parts.empty() && compatible(p,heldChoices(p.weapon,held(p.weapon)));
        size_t count=0;
        for(auto& t:review.targets)if(usable && ready(rule,t.hash,matched(rule,t.hash,t.menu)))++count;
        m.list("Copy From",&review.index,review.names,"Choose the equipped setup, a favorite or a preset.",changed).noSave()
          .onEnter([]{review.index=(review.index+1)%int(review.sources.size());changed();});
        if(usable){
            m.list("Fit Mode",&review.mode,{"Add Only","Match Setup"},review.mode?
                   "Replace other parts only on full matches.":"Keep existing parts. Add compatible ones.",changed).noSave();
            m.list("Apply To",&review.scope,{"Carried","Carried + Future"},review.scope?
                   "Also fit weapons you draw this session.":"Only weapons on your wheel right now.",changed).noSave();
            if(count || review.scope)
                m.action(count?"Apply Mods":"Enable Auto-Fit",
                         count?"Cycle through matches, then return to your weapon.":"Fit compatible parts as you draw weapons.",
                         []{begin(false);}).val([count]{return util::fmt("%zu ready",count);});
            else m.info("No matches","Try Add Only, another setup or include a weapon.");
        }else{
            m.info(p.parts.empty()?"No parts selected":"Setup unavailable",
                   "Choose another source or select parts in the store.");
        }
        for(size_t i=top;i<m.items.size();++i)show(m.items[i],rule);
        if(usable)for(const auto& t:review.targets){
            auto hash=t.hash;
            auto parts=matched(rule,t.hash,t.menu);
            bool excluded=contains(rule.excluded,hash);
            bool fits=!parts.empty() && (!rule.exact || parts.size()==p.parts.size());
            auto status=parts.empty()?std::string("No match"):
                !fits?std::string("Partial only"):excluded?std::string("Excluded"):
                util::fmt("%zu / %zu fit",parts.size(),p.parts.size());
            auto result=batch.results.find(hash);
            if(result!=batch.results.end())status=result->second;
            if(fits)m.action(shownName(hash),excluded?"Include in this setup.":"Exclude from this setup.",[hash]{
                auto& out=review.excluded;
                if(contains(out,hash))out.erase(std::find(out.begin(),out.end(),hash));else out.push_back(hash);
                changed();
            });
            else m.info(shownName(hash),t.menu.empty()?"No supported accessories for this weapon.":parts.empty()?"No shared parts. This weapon will be skipped.":"Switch to Add Only to use partial matches.");
            if(!t.menu.empty())m.right([hash]{
                editing=hash;ui::push(matchPage);
            },"Match Parts");
            m.val([status]{return status;});
            show(m.items.back(),rule,&t);
        }
    }else m.info("No setup yet","Equip a weapon or save a preset in the store.");
    if(!batch.history.empty() && batch.owner.valid())
        m.action("Undo Last Batch","Stop Auto-Fit and undo unchanged builds you carry.",[]{begin(true);})
         .val([]{return util::fmt("%zu saved",batch.history.size());});
    if(review.sources.empty() || review.sources.at(review.index).parts.empty())
        m.link("Choose a Weapon",choose,"Select parts in the store, then use Copy to All.");
    m.action("Refresh Weapons","Read your current weapon, presets and wheel again.",[]{
        resetReview(false);ui::refresh();
    });
}
} // namespace multi
