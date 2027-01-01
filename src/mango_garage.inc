// Included from vehsaved.cpp. Reuse its serializer and full restore path.
// A favorite is bound to the exact vehicle saved or spawned, never just a
// model. Editing a second copy of the same model cannot change the first.
namespace {
using Garage = std::map<int,Saved>;
std::wstring garagePath() { return util::dataDir()+L"vehicle_favorites.ini"; }
struct Binding { Vehicle car{}; int id=0; bool pending=false; };
std::vector<Binding> bindings;
Garage garage;
bool loaded=false;
void openGarage() {
    if(loaded)return;
    util::Ini file;
    file.load(garagePath());
    for(int i=1;i<=kMaxSlots;++i) {
        auto line=file.get(util::fmt("favorite.%d",i));
        if(line.empty() || line.size()>65536)continue;
        auto entry=decode(line);
        if(!entry.key || entry.model.empty() || entry.name.empty() ||
           entry.slots.size()>1024 || entry.parts.size()>2048 || !std::isfinite(entry.dirt))continue;
        garage.emplace(i,std::move(entry));
    }
    loaded=true;
}
bool commitGarage(Garage next) {
    util::Ini file;
    for(const auto& row:next)file.set(util::fmt("favorite.%d",row.first),encode(row.second));
    if(!file.save(garagePath(),"# Mango | Favorite vehicles, separate from manual save slots\n")){
        util::notify("Can't save vehicle favorites");
        return false;
    }
    garage.swap(next);
    return true;
}
void bindCar(int id,const Vehicle& car) {
    bindings.erase(std::remove_if(bindings.begin(),bindings.end(),[&](const Binding& b){
        return b.id==id || b.car==car;
    }),bindings.end());
    if(car.valid() && garage.count(id))bindings.push_back({car,id});
}
int linked(const Vehicle& car) {
    for(auto& b:bindings)if(b.car==car && garage.count(b.id) && game::exists(car)
        && game::modelOf(car)==garage.at(b.id).key)return b.id;
    return 0;
}
int addFavorite(const Saved& entry) {
    openGarage();
    int id=1;
    while(garage.count(id))++id;
    if(id>kMaxSlots){util::notify("Favorites full");return 0;}
    Garage next=garage;
    next[id]=entry;
    if(!commitGarage(std::move(next)))return 0;
    util::notify("Favorited %s",entry.name.c_str());
    return id;
}
void removeFavorite(int id) {
    Garage next=garage;
    if(!next.erase(id) || !commitGarage(std::move(next)))return;
    bindCar(id,{});
    util::notify("Favorite removed");
    ui::refresh();
}
void favoriteCurrent() {
    Vehicle car=game::vehicle();
    if(!game::exists(car))return util::notify("Get in a vehicle first");
    if(linked(car))return util::notify("Already favorited");
    Saved s;
    std::string warning;
    if(!capture(car,&s,&warning) || !s.key)return util::notify("Could not read this model");
    const int id=addFavorite(s);
    if(!id)return;
    bindCar(id,car);
    if(!warning.empty())util::notify("%s",warning.c_str());
    ui::refresh();
}
void spawnFavorite(int id) {
    if(!garage.count(id))return;
    const auto s=garage.at(id);
    vpresets::Setup setup;
    setup.name=s.name; setup.preset=s.preset;
    vehicles::spawnWith(s.key,s.name,vpresets::encode(setup),[id,s](const Vehicle& car){
        Saved copy=s;
        copy.preset=0;
        restore(car,copy);
        if(garage.count(id) && encode(s)==encode(garage.at(id)) && game::exists(car) &&
           game::modelOf(car)==s.key)bindCar(id,car);
    });
}
void buildGarage(ui::Menu& m) {
    openGarage();
    favoriteRow(m);
    if(garage.empty())m.info("No favorites yet","Save your car or use Space in Versions.");
    for(const auto& pair:garage) {
        const int id=pair.first;
        const Saved& s=pair.second;
        m.action(s.name,"Spawn with saved parts. Space removes this favorite.",[id]{spawnFavorite(id);})
            .right([id]{removeFavorite(id);},"Remove")
            .val([n=s.slots.size()+s.customCount()]{return n?util::fmt("%zu slots",n):std::string("Stock");});
        auto& row=m.items.back();
        row.storeRow=true;
        garageStudio(row,s);
    }
}
} // namespace

int favoriteMenu() {
    static int id=-1;
    if(id<0) {
        id=ui::create("Favorite Vehicles","vehicle_favorites");
        ui::get(id).remember=false;
        ui::get(id).rebuild=buildGarage;
    }
    return id;
}
void favoriteRow(ui::Menu& menu) {
    openGarage();
    const auto v=game::vehicle();
    int id=linked(v);
    if(!id)menu.action("Favorite Current Vehicle","Save this build and remember future shop changes.",favoriteCurrent);
    else menu.action("Remove Current Favorite","Stop saving this vehicle and remove its favorite.",[id]{removeFavorite(id);})
             .val([]{return std::string("Auto-save on");});
}
void favoriteModel(uint64_t key,const std::string& name,uint32_t preset) {
    const auto* model=models::find(models::VEHICLES,key);
    if(!model || model->state<0)return util::notify("Unavailable model");
    openGarage();
    for(const auto& pair:garage) {
        const auto& s=pair.second;
        if(s.key==key && s.preset==preset && s.slots.empty() && s.parts.empty() && !s.customCount())
            return util::notify("Already in favorites");
    }
    Saved entry;
    entry.key=key;entry.name=name;entry.model=model->name;entry.preset=preset;
    addFavorite(entry);
}
void shopChanged(const Vehicle& car) {
    int id=linked(car);
    if(!id)return;
    // Fit verification can finish after the overlay has opened. Wait until
    // the file is current before committing a whole-library autosave.
    if(mango_manager::overlayRunning()){
        for(auto& b:bindings)if(b.id==id)b.pending=true;
        return;
    }
    Saved fresh;
    std::string why;
    const auto& prev=garage.at(id);
    if(!capture(car,&fresh,&why) || !why.empty() || fresh.key!=prev.key ||
       (fresh.slots.empty() && fresh.parts.empty()) ||
       (!prev.parts.empty() && fresh.parts.empty()) || (prev.kit && !fresh.kit))
        return util::notify("Incomplete vehicle data. Favorite unchanged.");
    // Refuse to replace a complete capture with a partial read of the same kit.
    if(prev.kit==fresh.kit)for(const auto& item:prev.slots)
        if(item.first!=vshop::kTireRemoval && item.second!=vshop::kNoWheels &&
           std::none_of(fresh.slots.begin(),fresh.slots.end(),[&](auto& p){return p.first==item.first;}))
            return util::notify("Missing slots. Favorite unchanged.");
    fresh.name=prev.name;
    if(!fresh.preset && fresh.kit==prev.kit)fresh.preset=prev.preset;
    if(encode(fresh)==encode(prev))return;
    Garage next=garage;
    next[id]=std::move(fresh);
    if(commitGarage(std::move(next)))util::notify("Favorite updated");
}
void afterManager(bool slotsChanged,bool favoritesChanged){
    if(slotsChanged){g_count=0;g_used=-1;}
    if(loaded && favoritesChanged){
        Garage previous;
        previous.swap(garage);
        loaded=false;
        openGarage();
        // A reused ID can refer to a new build of the very same model.
        bindings.erase(std::remove_if(bindings.begin(),bindings.end(),[&](const Binding& b){
            return !previous.count(b.id) || !garage.count(b.id) ||
                   encode(previous.at(b.id))!=encode(garage.at(b.id));
        }),bindings.end());
    }
    for(auto& b:bindings)if(b.pending){
        b.pending=false;
        shopChanged(b.car);
    }
}
