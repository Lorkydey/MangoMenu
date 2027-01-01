// The first two columns are the legacy format. A missing attachment
// record means "leave as fitted", an explicit '-' requests no parts.
uint32_t parseId(std::string text){
    text=util::trim(text);
    if(text.size()>2 && (text.substr(0,2)=="0x" || text.substr(0,2)=="0X"))text.erase(0,2);
    if(text.empty() || text.size()>8 || text.find_first_not_of("0123456789abcdefABCDEF")!=text.npos)return 0;
    return uint32_t(strtoul(text.c_str(),nullptr,16));
}
bool includes(const Setup& v,uint32_t h){return std::find(v.begin(),v.end(),h)!=v.end();}
void loadSaved(){
    if(g_savedLoaded)return;
    g_savedLoaded=true;
    for(auto line:util::readLines(loadoutPath())){
        line=util::trim(line);
        if(line.empty() || line[0]=='#')continue;
        auto f=util::split(line,'|');
        if(f.size()<2 || util::trim(f[0]).empty())continue;
        Loadout lo{util::trim(f[0]),{}};
        for(auto& text:util::split(f[1],','))if(auto h=parseId(text))
            if(!includes(lo.weapons,h))lo.weapons.push_back(h);
        if(lo.weapons.empty())continue;
        if(f.size()>2 && includes(lo.weapons,parseId(f[2])))lo.drawn=parseId(f[2]);
        if(f.size()>3)for(auto& data:util::split(f[3],';')){
            auto pair=util::split(data,':');
            if(pair.size()!=2 || pair[1].empty())continue;
            auto h=parseId(pair[0]);
            if(!includes(lo.weapons,h))continue;
            Setup pieces;
            bool valid=true;
            if(pair[1]!="-")for(auto& text:util::split(pair[1],',')){
                auto id=parseId(text);
                if(!id || includes(pieces,id) || pieces.size()>=40){valid=false;break;}
                pieces.push_back(id);
            }
            if(valid && (!pieces.empty() || pair[1]=="-"))lo.parts[h]=pieces;
        }
        g_saved.push_back(lo);
    }
}
std::string ids(const Setup& list){
    std::string s;
    for(auto h:list)s+=util::fmt("%s%08X",s.empty()?"":",",h);
    return s;
}
bool saveSaved(){
    std::string out="# Mango | name|weapons|drawn|attachments\n";
    for(auto& lo:g_saved){
        out+=lo.name+"|"+ids(lo.weapons)+util::fmt("|%08X|",lo.drawn);
        bool first=true;
        for(auto& it:lo.parts){
            if(!includes(lo.weapons,it.first))continue;
            out+=util::fmt("%s%08X:",first?"":";",it.first);
            out+=it.second.empty()?"-":ids(it.second);
            first=false;
        }
        out+="\n";
    }
    const auto temp=loadoutPath()+L".tmp";
    if(util::writeFile(temp,out) && MoveFileExW(temp.c_str(),loadoutPath().c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    g_saved.clear();g_savedLoaded=false;loadSaved();
    util::notify("Cannot save loadouts.txt");
    return false;
}
void saveLoadout(Loadout snapshot,int index=-1,bool fromWheel=false){
    if(g_applying || jobs::busy() || busyBench())return util::notify("Wait for the current job");
    auto p=game::me();
    Carrier actor{p,game::modelOf(p)};
    if(!actor.valid())return util::notify("Character unavailable");
    if(snapshot.weapons.empty())return util::notify("Nothing carried");
    g_applying=jobs::post("Reading loadout",[actor,p,index,fromWheel,revision=g_savedRevision,snapshot=std::move(snapshot)]()mutable{
        ReleaseLoadout release;
        auto cancelled=[](const std::string& reason){
            report=util::fmt("Not saved - %s",reason.c_str());
            util::notify("%s",report.c_str());
            util::log("Loadout: %s",report.c_str());
        };
        auto changed=[&] {cancelled(i18n::tr("Character changed"));};
        if(!actor.valid())return changed();
        // An edited builder can have a different lead gun from the one
        // currently drawn. Restore the player's hand, not the builder slot.
        const auto original=currentWeapon(p);
        Setup pending;
        auto order=snapshot.weapons;
        auto hand=std::find(order.begin(),order.end(),original);
        if(hand!=order.end())std::rotate(order.begin(),hand,hand+1);
        for(auto h:order){
            if(!actor.valid())return changed();
            if(kindOf(h)!=kLong && kindOf(h)!=kHand)continue;
            // Keep explicit workshop edits (including stock) and never
            // give an unowned selection just to populate the builder.
            if(snapshot.parts.count(h) || (!fromWheel && !carried(p,h)))continue;
            pending.push_back(h);
        }
        uint32_t missed=0;
        for(auto h:pending){
            if(!actor.valid())return changed();
            Setup prior;
            if(index>=0 && index<int(g_saved.size()) && g_saved[index].parts.count(h))
                prior=g_saved[index].parts.at(h);
            Setup parts;
            if(!snapshotParts(actor,h,parts,&prior)){missed=h;break;}
            snapshot.parts[h]=std::move(parts);
        }
        if(!actor.valid())return changed();
        if(original && currentWeapon(p)!=original){
            if(original==kUnarmed)WEAPON::SET_CURRENT_PED_WEAPON(p,kUnarmed,TRUE,0,FALSE,FALSE,0);
            else if(!actor.draw(original) && !missed)missed=original;
        }
        if(!actor.valid())return changed();
        for(auto h:pending)if(!carried(p,h)){missed=h;break;}
        if(missed)return cancelled(util::fmt("Check %s and retry",shownName(missed).c_str()));
        // Reading parts yields to the UI fiber. Never commit an old index
        // while Manager owns the file or after a deletion moved the rows.
        if(mango_manager::overlayRunning() || revision!=g_savedRevision)
            return cancelled(i18n::tr("Loadout changed. Save again."));
        if(index<0)g_saved.push_back(snapshot);
        else if(index<int(g_saved.size()) && g_saved[index].name==snapshot.name){
            for(auto& entry:g_saved[index].parts)if(includes(snapshot.weapons,entry.first))snapshot.parts.insert(entry);
            g_saved[index]=snapshot;
        }else return util::notify("Loadout changed. Save again.");
        if(saveSaved()){
            report=util::fmt("Saved %s",snapshot.name.c_str());
            util::notify("%s",report.c_str());
            if(ui::isOpen())ui::refresh();
        }else report="Save failed";
    });
}
void saveCarried(std::string name,int index=-1){
    saveLoadout(current(game::me(),name),index,true);
}
void loadoutCard(ui::Item& row,const Loadout& lo){
    uint32_t lead=find(lo.drawn)?lo.drawn:0;
    for(auto h:lo.weapons)if(!lead && find(h))lead=h;
    if(!lead)return;
    showWeapon(row,lead,lo.parts.count(lead)?lo.parts.at(lead):Setup{});
    row.studioTitle=lo.name;
    row.studioSummary="ON THE WHEEL";
    row.studioParts.clear();
    for(auto h:lo.weapons)if(find(h)){
        auto parts=lo.parts.find(h);
        row.studioParts.emplace_back(shownName(h),parts==lo.parts.end()?"":partCount(parts->second.size()));
    }
}
