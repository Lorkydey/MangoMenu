// Quick physique editor. Shares the existing guarded story-body controls and
// bodyshape.ini. The native ranks below are independent of visual presets.
namespace {
int physiquePage=-1, regionPage=-1;
int displayed=-1;
Ped displayedPed{};
double nextProfileCheck=0;

struct Build { const char* name; float muscle, fat; };
constexpr Build builds[]={
    {"Lean Build",5,-35}, {"Athletic",35,-20}, {"Muscular",70,-10},
    {"Powerhouse",85,25}, {"Heavy Build",10,65}
};
int presetChoice[2]={1,1};

// VIper's ePedAttribute indices, also used in asplayer.cpp. Save only an
// in-session undo point, never a rank override to be replayed on another save.
struct Attribute { int id; const char* name; const char* hint; };
constexpr Attribute training[]={
    {19,"Strength","In-game strength rank. Changes can carry into a save."},
    {1,"Stamina","Cardio rank. Infinite Stamina remains separate."},
    {2,"Melee Stamina","Endurance in close combat."},
    {20,"Grit","The character's grit rank."}
};
constexpr auto rankCount=std::size(training);
struct RankChange { int original=-1, last=-1; };
struct Fitness {
    Ped owner{};
    RankChange undo[rankCount]{};
    int rank[rankCount]{};
    // Slider values are scratch copies. Never bind a stale row directly
    // to another protagonist's Shape when the story changes characters.
    float level[G_COUNT+1][2]{};
};
Fitness fitness[2];

int physiqueWho(bool fresh) {
    if(g_simOn)return g_simWho;
#if defined(_WIN32) && defined(_MSC_VER)
    if(getGameVersion()!=KEROSENE_GAME_BUILD)return -1;
    if(fresh)g_whoAt=0;
    return playedWho();
#else
    return -1;
#endif
}
bool canShape() {
    if(g_simOn)return true;
#if defined(_WIN32) && defined(_MSC_VER)
    return supported() && !g_coreFault.load();
#else
    return false;
#endif
}
bool stillPlaying(int who) {
    if(who>=0 && who==displayed && who==physiqueWho(true) &&
       game::exists(displayedPed) && displayedPed==game::me())return true;
    ui::refresh();
    return false;
}
bool beginPhysique(ui::Menu& m,bool regions) {
    displayed=physiqueWho(true);
    displayedPed=game::me();
    m.title=i18n::tr(regions?"Fine Tune":"Physique");
    if(displayed<0 || !game::exists(displayedPed)) {
        m.info("Story character required","Play as Jason or Lucia to edit their physique.");
        return false;
    }
    m.title+=" / "+i18n::tr(whoName(displayed));
    auto& data=fitness[displayed];
    if(data.owner!=displayedPed) {
        data=Fitness{};
        data.owner=displayedPed;
    }
    return true;
}
void watchPhysique(double now) {
    if(!ui::isOpen() || physiquePage<0 || now<nextProfileCheck)return;
    const int page=ui::currentMenu();
    if(page!=physiquePage && page!=regionPage)return;
    nextProfileCheck=now+.35;
    if(game::me()!=displayedPed || physiqueWho(true)!=displayed)ui::refresh();
}
bool rankApi() {
    return game::nativeOk(0xD6FBF21F5B371DC1ull) && game::nativeOk(0xA2B82B1AA25ED1FDull);
}
int readRank(const Ped& p,int index) {
    int value=ATTRIBUTE::GET_ATTRIBUTE_RANK(p,training[index].id);
    return value>=0 && value<=10?value:-1;
}
void adjustRank(int who,int i) {
    if(!stillPlaying(who) || !rankApi())return;
    auto& data=fitness[who];
    auto& point=data.undo[i];
    int& value=data.rank[i];
    const int before=readRank(displayedPed,i);
    if(before<0){ui::refresh();return;}
    value=std::clamp(value,0,10);
    if(before==value)return;
    ATTRIBUTE::SET_ATTRIBUTE_BASE_RANK(displayedPed,training[i].id,value);
    int got=readRank(displayedPed,i);
    if(got<0){ui::refresh();return;}
    if(got!=value)util::notify("The game kept %s at %d",i18n::tr(training[i].name).c_str(),got);
    value=got;
    if(got==before)return;
    if(point.last!=before)point.original=before;
    point.last=got;
    if(point.original==got)point={};
}
void restoreRanks(int who) {
    if(!stillPlaying(who) || !rankApi())return;
    bool skipped=false;
    for(int i=0;i<int(rankCount);++i){
        auto& point=fitness[who].undo[i];
        if(point.original<0)continue;
        // Don't erase progress from a mission, training or a different save.
        if(readRank(displayedPed,i)!=point.last){skipped=true;point={};continue;}
        ATTRIBUTE::SET_ATTRIBUTE_BASE_RANK(displayedPed,training[i].id,point.original);
        if(readRank(displayedPed,i)==point.original)point={};
        else skipped=true;
    }
    if(skipped)util::notify("Some ranks changed in game or could not be restored.");
    ui::refresh();
}
void rankRow(ui::Menu& m,int who,int i) {
    auto& data=fitness[who];
    auto& v=data.rank[i];
    v=readRank(displayedPed,i);
    if(v<0) {
        m.info(training[i].name,"The game did not report a supported rank.").na();
        return;
    }
    m.integer(training[i].name,&v,0,10,1,"%d / 10",training[i].hint,[who,i]{adjustRank(who,i);}).noSave();
}
void markShape() {
    // The existing body tick will read the protagonist's baseline first.
    g_bodyDirty=true;
    touch();
}
void shapeSlider(ui::Menu& m,int who,int group,int kind,const std::string& title) {
    auto& v=fitness[who].level[group][kind-1];
    const auto& s=g_s[who];
    float sum=0;
    int count=0;
    for(int i=0;i<NC;++i) {
        const auto& c=kControls[i];
        if(c.kind==kind && (group==G_COUNT || c.group==group)){sum+=s.body[i];++count;}
    }
    if(!count)return;
    v=sum/count;
    const char* hint=group==G_COUNT?
        (kind==2?"Visible muscle across all areas. Strength stays separate.":
                 "Relative body fat. Zero is your original shape."):
                 "Adjust this area only. Zero restores its original shape.";
    // The unqualified "Muscle" label translates as the vehicle class. Preserve the binding key.
    m.real(title=="Muscle"?"Body Muscle":title,&v,kind==1?-100.f:-40.f,120.f,5.f,"%+.0f%%",hint,[who,group,kind]{
        if(!stillPlaying(who) || !canShape())return;
        const float amount=fitness[who].level[group][kind-1];
        for(int i=0;i<NC;++i) {
            const auto& c=kControls[i];
            if(c.kind==kind && (group==G_COUNT || c.group==group))g_s[who].body[i]=amount;
        }
        markShape();
    }).noSave().saveAs(title);
}
void composition(int who,float muscle,float fat) {
    if(!stillPlaying(who) || !canShape())return;
    setAll(g_s[who],2,muscle);
    setAll(g_s[who],1,fat);
    markShape();
    ui::refresh();
}
void regions(ui::Menu& m) {
    if(!beginPhysique(m,true))return;
    if(!canShape()){m.info("Body controls unavailable","Check game compatibility.");return;}
    constexpr const char* areas[]={"Chest","Core","Hips","Legs","Arms","Back"};
    static_assert(std::size(areas)==G_COUNT,"Region count");
    for(int group:{G_CHEST,G_ARMS,G_BELLY,G_BACK,G_HIPS,G_LEGS}){
        shapeSlider(m,displayed,group,2,std::string(areas[group])+" Muscle");
        shapeSlider(m,displayed,group,1,std::string(areas[group])+" Fat");
    }
}
void physique(ui::Menu& m) {
    if(!beginPhysique(m,false))return;
    const int who=displayed;
    const bool ranks=rankApi();
    if(ranks)rankRow(m,who,0);
    else m.info("Ranks unavailable","The game did not expose attribute controls.");
    if(canShape()) {
        shapeSlider(m,who,G_COUNT,2,"Muscle");
        shapeSlider(m,who,G_COUNT,1,"Body Fat");
        std::vector<std::string> names;
        for(auto& build:builds)names.emplace_back(build.name);
        m.list("Apply Build",&presetChoice[who],std::move(names),"Choose with arrows. Enter applies muscle and fat only.")
            .onEnter([who]{
                const auto& build=builds[presetChoice[who]];
                composition(who,build.muscle,build.fat);
            }).noSave();
        m.link("Fine Tune",regionPage,"Muscle and fat for six areas.");
        m.action("Reset Physique","Restore original muscle and fat. Keep other edits.",[who]{composition(who,0,0);});
    } else m.info("Body controls unavailable","The current build cannot safely apply visual edits.");
    if(ranks) {
        for(int i=1;i<int(rankCount);++i)rankRow(m,who,i);
        m.action("Restore Ranks","Undo this session's rank edits on this character.",[who]{restoreRanks(who);});
    }
    if(g_root>=0 && canShape() && !g_simOn)
        m.link("Advanced Body Shape",g_root,"Existing experimental controls for size, face and fit.").exp();
}
} // namespace

int buildPhysique() {
    if(physiquePage>=0)return physiquePage;
    load();
    physiquePage=ui::create("Physique","mango_physique");
    regionPage=ui::create("Fine Tune","mango_physique_detail");
    ui::get(physiquePage).remember=false;
    ui::get(regionPage).remember=false;
    ui::get(physiquePage).rebuild=physique;
    ui::get(regionPage).rebuild=regions;
    return physiquePage;
}
