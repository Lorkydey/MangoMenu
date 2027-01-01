// Included in wardrobe::closet. The catalog groups every tattoo into one
// clothing slot. setPiece/unequipReplaced would remove *all* the other ink,
// and a wardrobe's worn bit alone does not say what is on the character.
int inkCamera=0;
bool inkSportswear=false;
bool accessibleInk(const CatItem& c){
    return c.cat==tattooCat && wearable(c) && genderFits(c,g_male==1,g_storyKey) &&
           (local(c) || owned(c.id) || (!g_ownedOnly && !challenge(c)));
}

bool readInk(const Ped& p,std::set<uint32_t>& ids){
    std::vector<metaped::Worn> worn;
    ids.clear();
    if(!metaped::worn(p,&worn,nullptr) || worn.empty())return false;
    for(const auto& part:worn)if(part.item)ids.insert(part.item);
    return true;
}

// Keep the target pinned across resource streaming and every asynchronous read.
// No story/challenge flags are written. Access-only designs remain live pieces.
void changeInk(Owner target,uint32_t id,bool putOn){
    const Ped p=target.ped;
    auto active=[&]{return target.active() && whoMale()==target.male && alive(p);};
    auto allowed=[&]{
        if(!active() || !reload() || g_c.inv!=target.inv || g_c.male!=target.male ||
           g_c.wardrobe[0]!=target.guid[0] || g_c.wardrobe[1]!=target.guid[1])return false;
        const auto* c=catalog(id);
        return c && accessibleInk(*c) && !wearingLook();
    };
    if(!allowed())return util::notify("Reopen Tattoos on your current character");
    metaped::PieceKey k;
    if(putOn){
        if(!metaped::pieceKey(p,id,&k,nullptr) || uint32_t(k.lo)!=id)
            return util::notify("Tattoo unavailable for this character");
        k=allLods(k);
        if(!loadAll({k},kLoadWait,p,nullptr)[0])return util::notify("Tattoo did not load");
    }
    if(!allowed())return util::notify("Character changed");
    std::set<uint32_t> ids;
    if(!readInk(p,ids))return util::notify("Cannot read the current look");
    if(bool(ids.count(id))==putOn)return;
    snapshot(p);
    if(putOn?!metaped::wearPiece(p,k):!metaped::removeItem(p,id,nullptr))
        return util::notify("Tattoo change refused");

    // Two consecutive reads prevent a transient/empty look or a change to an
    // unrelated component from being recorded as a successful application.
    unsigned matched=0;
    for(int i=0;i<30 && matched<2;++i){
        WAIT(100);
        if(!active())return;
        matched=readInk(p,ids) && bool(ids.count(id))==putOn ? matched+1 : 0;
    }
    if(matched<2)return util::notify("Tattoo change not confirmed");
    if(!allowed())return;
    // A tattoo is a live overlay. Never flip a salon inventory flag.
    if(!readInk(p,ids) || bool(ids.count(id))!=putOn)return util::notify("Look changed. Try again in free roam.");
    auto& added=addedOn(p);
    added.erase(std::remove(added.begin(),added.end(),id),added.end());
    if(putOn)added.push_back(id);
}

void tattooList(ui::Menu& m,bool rewardsOnly){
    if(!ready() || !reload() || g_c.male!=g_male || persPed()!=game::me() || game::basePed()!=game::me()){
        m.info("Unavailable","Switch to your active story character.");return;
    }
    Owner target;
    target.ped=game::me();target.model=game::modelOf(target.ped);
    target.inv=g_c.inv;target.male=g_male;target.guid={g_c.wardrobe[0],g_c.wardrobe[1]};
    const int pageId=rewardsOnly?rewards:g_catMenu;
    m.title=rewardsOnly?"Reward Tattoos":"Tattoos";
    m.action("Search","Find a tattoo.",[pageId]{search(pageId);});
    if(!m.filter.empty())m.action("Clear Search","Show all.",[pageId]{ui::get(pageId).filter.clear();ui::refresh();});
    if(ui::settings.previews){
        m.list("Preview Camera",&inkCamera,{"Full Body","Chest","Back view","Arms","Legs","Head"},
               "Use left and right on a tattoo to rotate.").noSave();
        m.toggle("Preview in sportswear",&inkSportswear,"Show more skin on the preview only.").noSave();
    }
    const auto filter=util::lower(m.filter);
    std::set<uint32_t> live;
    readInk(target.ped,live);
    for(const auto& c:kItems){
        if(c.cat!=tattooCat || (rewardsOnly && !challenge(c)) || !accessibleInk(c))continue;
        const auto text=label(c);
        if(!filter.empty() && util::lower(text).find(filter)==std::string::npos)continue;
        const uint32_t id=c.id;
        const bool on=live.count(id)!=0;
        m.action(text,on?"Remove only this tattoo.":"Apply here. Shop requirements stay unchanged.",[target,id,on]{
            if(!target.active())return util::notify("Character changed");
            if(jobs::busy() || !jobs::post(on?"Removing tattoo":"Applying tattoo",[=]{
                changeInk(target,id,!on);
                ui::refresh();
            }))util::notify("Wait for the current change");
        }).val([on,stored=bool(owned(id)),rewardsOnly]{
            return on?"Wearing":stored?"Owned":rewardsOnly?"Wear":"Mango";
        });
        if(on)m.items.back().browse=[](int step){fitting::orbit(step);};
        if(!on){
            fitting::bind(m,id,true);
            // Reject stale rows before consuming the preview confirmation.
            auto apply=m.items.back().fn;
            m.items.back().fn=[target,apply]{
                if(!target.active())return util::notify("Character changed");
                apply();
            };
        }
    }
}

bool tattooCategory(ui::Menu& m){
    if(g_cat!=tattooCat || persPed()!=game::me())return false;
    tattooList(m,false);
    return true;
}
