// Two independent, session-only jokes. Everything here is local to the HUD.
// Never debit game cash, alter inventory, stop AI tasks or freeze an entity.
#include "mango_commercials.inc"
namespace parody {
enum Product {
    None, Rifle, Heavy, Sniper, Shells, Smg, Throw, Theft,
    Leap, Cover, Reload, Melee, Climb, Swim, Dive, Duck, Rear,
    Horn, Drift, Radio, Beams, Burnout, Camera, Insurance, Wanted, Count
};
struct Offer { const char *title,*joke,*price; int seconds; };
constexpr Offer offers[]={
    {"","","",0},
    {"Rifle Edition","Full auto. Monthly manual renewal.","19.99",90},
    {"Heavy Metal Pass","Big gun. Bigger terms and conditions.","49.99",90},
    {"Long Distance Plan","Local targets are included.","29.99",90},
    {"Pellet Bundle","Eight pellets. Sold separately.","12.99",90},
    {"Spray Premium","Pray is still free.","9.99",90},
    {"Throwables Plus","Shipping charged on landing.","6.99",60},
    {"Grand Theft Auto","You stole it. We rent it back to you.","59.99",180},
    {"Jump Pass","The ground floor is free.","0.99",35},
    {"Cover Charge","Wall sold separately.","2.99",40},
    {"Reloaded Edition","Your first magazine was a demo.","3.99",60},
    {"Fist Class","Left hand included. Right hand extra.","4.99",45},
    {"Vertical DLC","Ladders are a subscription service.","7.99",45},
    {"Wet Season Pass","Water is free. Buoyancy is extra.","8.99",80},
    {"Deep Dive","Oxygen billed per bubble.","1.99",60},
    {"Crouch Lite","Half the height. Twice the price.","2.99",45},
    {"Hindsight Pro","Unlock the other half of the world.","4.99",45},
    {"Honk Pack","One beep. Unlimited complaints.","0.49",35},
    {"Drift Edition","Pay to go sideways.","14.99",55},
    {"Radio Deluxe","Now with twice the ads.","11.99",80},
    {"Light Subscription","Daylight remains free for now.","5.99",60},
    {"Tire Smoke Pack","Rubber sold separately.","6.99",60},
    {"Camera Plus","Your neck has reached its limit.","1.99",60},
    {"Gravity Insurance","Falling is free. Landing is premium.","99.99",55},
    {"Five Star Upgrade","One star down. Four more to collect.","4.99",60}
};
static_assert(std::size(offers)==Count);
struct Checkout {
    Product current=None;
    double opened=0, toastUntil=0, gap=0;
    bool compact=false;
    double paid[Count]{};
    unsigned down=0;
    uint32_t weapon=0;
    Product gun=None;
    Vehicle jacked{},passCar{},lastCar{};
    double jackUntil=0;
    int stars=-1;
} shop;
struct Schedule {
    std::array<int,commercial::spotCount> order{};
    int cursor=commercial::spotCount,spot=-1,edge=0;
    unsigned sequence=0;
    double due=0,began=0;
} ads;
void resetShop(){shop={};}
void resetAds(){ads={};}
void suspend(){
    resetShop();
    resetAds();
}
bool dismiss(){return ui::keyPressed(VK_BACK) || ui::padComboPressed(0x0202);}
bool agree(){return ui::keyPressed(VK_RETURN) || ui::padComboPressed(0x0201);}

void commercialBreak(double now){
    static std::mt19937 gen{static_cast<unsigned>(GetTickCount64())};
    using namespace commercial;
    if(!ads.due)ads.due=now+3.;
    if(ads.spot<0){
        if(now<ads.due)return;
        if(ads.cursor==spotCount){
            int last=ads.order.back();
            for(int i=0;i<spotCount;++i)ads.order[i]=i;
            std::shuffle(ads.order.begin(),ads.order.end(),gen);
            if(ads.sequence && ads.order[0]==last)std::swap(ads.order[0],ads.order[1]);
            ads.cursor=0;
        }
        ads.spot=ads.order[ads.cursor++];
        constexpr int edges[]={0,3,1,2};
        ads.edge=edges[ads.sequence++%4];
        ads.began=now;
    }
    const double age=now-ads.began;
    if(age>=duration || (age>.15 && dismiss())){
        ads.spot=-1;
        ads.due=now+std::uniform_int_distribution<int>(21,38)(gen);
        return;
    }
    drawSpot(ads.spot,ads.edge,age);
}
void checkout(double now){
    using namespace commercial;
    const auto& item=offers[shop.current];
    const float s=std::min(1/1080.f,.44f*ui::winAspect()/438.f);
    const float width=438*s/ui::winAspect();
    const float left=1-width-.023f+(width+.024f)*glide((now-shop.opened)/.22);
    Card c{left,.295f,s,ui::winAspect()};
    constexpr Ink mint=0x77FFC4FF,slate=0x181B2AFF,dim=0xBDC3D8FF;
    const bool pass=shop.current==None;
    const bool small=pass || shop.compact;
    const float h=small?68.f:296.f;
    c.box(5,6,438,h,0x08081088);
    c.box(0,0,438,h,slate);
    c.box(0,0,5,h,mint);
    if(small){
        c.say(pass?"FREE TRIAL ACTIVE":item.title,24,22,18,mint);
        c.say(pass?"Total charged   $0.00":"Locked    /    Enter or RB + Up to unlock",24,45,15,paper);
        return;
    }
    c.say("EA MOD     /     DELUXE",24,26,15,mint);
    c.say("PARODY",414,26,14,dim,2);
    c.box(24,49,390,1,0x44475CFF);
    c.say(item.title,24,84,29,paper);
    c.say(item.joke,24,118,18,dim);
    c.box(24,144,390,53,0x252A3CFF);
    c.say(util::fmt("%ds TRIAL",item.seconds),38,170,15,paper);
    c.say(std::string("$")+item.price,258,170,17,dim,2);
    c.box(194,170,67,2,0xFF6980FF);
    c.say("$0.00",396,170,26,mint,2);
    c.box(24,214,220,43,mint);
    c.say("UNLOCK FREE",134,235,17,black,1);
    c.say("DECLINE",334,235,16,paper,1);
    c.say("Enter  /  RB + Up",134,275,14,dim,1);
    c.say("Backspace / RB + Down",334,275,13,dim,1);
}
Product classify(uint32_t hash){
    if(!hash || hash==0x5595784Fu)return None;
    const auto g=WEAPON::GET_WEAPONTYPE_GROUP(hash);
    namespace family = weapons::groups;
    switch (family::display(hash,g)) {
        case family::AssaultRifles: case family::Rifles: return Rifle;
        case family::MachineGuns: case family::Launchers: return Heavy;
        case family::Shotguns: return Shells;
        case family::Smgs: return Smg;
        case family::Snipers: return Sniper;
        case family::Throwables: return Throw;
        default: break;
    }
    // Unclassified items stay free. A few known rifle IDs for builds without groups.
    if(!g && (hash==0x5DD5E66Du || hash==0x298D4E30u || hash==0xA13BCF8Eu))return Rifle;
    return None;
}
void mute(uint32_t control){
    PAD::DISABLE_CONTROL_ACTION(0,control,TRUE);
}
// Label hashes are optional across hosts. Check the real ped state as a
// second signal where possible. Never bind a physical movement key here.
struct Action { Product what; uint32_t control; bool driving; };
const Action controls[]={
    {Leap,util::joaat("INPUT_JUMP"),false},
    {Cover,util::joaat("INPUT_COVER"),false},
    {Reload,util::joaat("INPUT_RELOAD"),false},
    {Melee,util::joaat("INPUT_MELEE_ATTACK"),false},
    {Melee,util::joaat("INPUT_MELEE_ATTACK_LIGHT"),false},
    {Melee,util::joaat("INPUT_MELEE_ATTACK_HEAVY"),false},
    {Duck,util::joaat("INPUT_DUCK"),false},
    {Rear,util::joaat("INPUT_LOOK_BEHIND"),false},
    {Camera,util::joaat("INPUT_NEXT_CAMERA"),false},
    {Horn,util::joaat("INPUT_VEH_HORN"),true},
    {Radio,util::joaat("INPUT_VEH_RADIO_WHEEL"),true},
    {Radio,util::joaat("INPUT_VEH_NEXT_RADIO"),true},
    {Radio,util::joaat("INPUT_VEH_PREV_RADIO"),true},
    {Drift,util::joaat("INPUT_VEH_HANDBRAKE"),true},
    {Beams,util::joaat("INPUT_VEH_HEADLIGHT"),true},
    {Rear,util::joaat("INPUT_VEH_LOOK_BEHIND"),true},
    {Camera,util::joaat("INPUT_VEH_CIN_CAM"),true}
};
struct Facts {
    Product gun=None;
    Vehicle car{};
    bool theft=false;
    unsigned events=0;
    void mark(Product p,bool active){if(active)events|=1u<<p;}
};
static_assert(Count<32);
Facts sample(Ped p,double now){
    Facts f;
    alignas(16) uint64_t slot[2]{};
    vh::invoke<uint64_t>(0x465FE2ABC5781BB4ull,p,slot,0,FALSE);
    if(shop.weapon!=uint32_t(slot[0])){
        shop.weapon=uint32_t(slot[0]);
        shop.gun=classify(shop.weapon);
    }
    f.gun=shop.gun;
    // Exempt personal cars, passengers and ordinary entries. A model or the
    // last vehicle alone cannot tell us whether this particular car was stolen.
    if(PED::IS_PED_JACKING(p)){
        auto v=PED::GET_VEHICLE_PED_IS_ENTERING(p,FALSE);
        if(game::exists(v)){
            shop.jacked=v;
            shop.jackUntil=now+9;
        }
    }
    const auto v=PED::GET_VEHICLE_PED_IS_USING(p,FALSE);
    const bool seated=game::exists(v);
    if(seated && VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,-1)==p){
        f.car=v;
        if(v!=shop.lastCar){
            shop.lastCar=v;
            if(v!=shop.passCar)shop.paid[Theft]=0;
        }
        if((shop.jacked==v && shop.jackUntil>=now) || VEHICLE::IS_VEHICLE_STOLEN(v)){
            shop.jacked=v;
            shop.jackUntil=now+1;
            f.theft=true;
        }
        f.mark(Burnout,VEHICLE::IS_VEHICLE_IN_BURNOUT(v));
    }else if(!seated){
        f.mark(Leap,PED::IS_PED_JUMPING(p));
        f.mark(Melee,PED::IS_PED_RUNNING_MELEE_TASK(p));
        f.mark(Climb,PED::IS_PED_CLIMBING(p) || PED::IS_PED_VAULTING(p));
        bool divingNow=PED::IS_PED_DIVING(p) || PED::IS_PED_SWIMMING_UNDER_WATER(p);
        f.mark(Swim,!divingNow && PED::IS_PED_SWIMMING(p));
        f.mark(Dive,divingNow);
        f.mark(Duck,PED::IS_PED_DUCKING(p));
        f.mark(Insurance,PED::IS_PED_RAGDOLL(p));
    }
    f.mark(Reload,PED::IS_PED_RELOADING(p));
    int stars=PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    if(stars>=0 && stars<=5){
        f.mark(Wanted,shop.stars>=0 && stars>shop.stars);
        shop.stars=stars;
    }
    if(!seated || f.car.valid())for(auto& it:controls){
        if(it.driving==f.car.valid() && PAD::IS_CONTROL_JUST_PRESSED(0,it.control))
            f.mark(it.what,true);
    }
    return f;
}
bool premium(Product p){return p>=Rifle && p<=Theft;}
bool blocked(Product p,double now){return p!=None && shop.paid[p]<=now;}
void openOffer(Product p,double now){
    shop.current=p;
    shop.opened=now;
    shop.compact=false;
    shop.toastUntil=0;
}
bool paywalls(Ped p,double now){
    auto f=sample(p,now);
    auto edge=f.events & ~shop.down;
    shop.down=f.events;
    // Never queue a pile of receipts or keep a stale lock after switching.
    Product hard=f.theft && blocked(Theft,now)?Theft:blocked(f.gun,now)?f.gun:None;
    if(hard!=None){
        if(hard!=shop.current)openOffer(hard,now);
    }else{
        if(premium(shop.current))shop.current=None;
        if(!shop.current && now>shop.gap && now>shop.toastUntil){
            for(int i=Leap;i<Count;++i)if((edge&(1u<<i)) && blocked(Product(i),now)){
                openOffer(Product(i),now);break;
            }
        }
    }
    if(shop.current && now-shop.opened>.14){
        const bool decline=dismiss();
        if(agree() && !decline){
            if(shop.current==Theft)shop.passCar=f.car;
            shop.paid[shop.current]=now+offers[shop.current].seconds;
            shop.toastUntil=now+1.35;
            shop.current=None;shop.gap=now+1.6;
        }else if(decline || now-shop.opened>7.){
            if(premium(shop.current))shop.compact=true;
            else{shop.current=None;shop.gap=now+.65;}
        }
    }
    const bool gunLock=blocked(f.gun,now);
    if(gunLock){
        PLAYER::DISABLE_PLAYER_FIRING(game::player(),TRUE);
        mute(util::joaat("INPUT_ATTACK"));mute(util::joaat("INPUT_ATTACK2"));
        if(f.car.valid())mute(util::joaat("INPUT_VEH_ATTACK"));
    }
    if(f.theft && blocked(Theft,now) && ENTITY::GET_ENTITY_SPEED(f.car)<1.5f){
        // Frame-scoped throttle only. No handbrake, engine or velocity writes.
        mute(util::joaat("INPUT_VEH_ACCELERATE"));
    }
    if(shop.current && !premium(shop.current))
        for(auto& it:controls)if(it.what==shop.current && it.driving==f.car.valid())mute(it.control);
    if(shop.current || (now<shop.toastUntil && ui::notificationsEnabled()))checkout(now);
    return gunLock;
}
bool tick(Ped p,double now){
    if(!opt.ea && !opt.ads)return false;
    if(ui::isOpen() || ui::hidden() || ui::textInputActive() || ui::editingLayout() ||
       CAM::IS_SCREEN_FADED_OUT() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()){
        shop.current=None;shop.toastUntil=0;
        if(opt.ads){
            if(ads.spot>=0)ads.due=now+22.;
            ads.spot=-1;ads.due=std::max(ads.due,now+3.);
        }
        return false;
    }
    bool locked=opt.ea && paywalls(p,now);
    if(opt.ads){
        if(shop.current || now<shop.toastUntil){
            if(ads.spot>=0){ads.spot=-1;ads.due=now+8;}
            else if(ads.due && ads.due<now+2)ads.due=now+2;
        }else commercialBreak(now);
    }
    return locked;
}
} // namespace parody
