// Runs exclusively on the game fiber. No native handles travel to the overlay.
namespace toolbox {
struct Contact {
    Entity entity{};
    Vector3 point{},normal{};
    bool hit=false;
};
bool allowedParent(const Entity& e){
    return props::owned(e) || (game::exists(e) && ENTITY::IS_ENTITY_A_VEHICLE(e));
}
bool reject(const char* reason){util::notify("%s",i18n::tr(reason).c_str());return false;}
bool use(Contact h,bool reload){
    if(reload && (cfg.first.entity.valid() || cfg.copying)){cfg.reset();return true;}
    const Entity e=h.entity;
    const bool prop=h.hit && props::owned(e);
    if(reload){
        if(!prop || !props::attached(e))return reject("Aim at a welded prop");
        return props::detachProp(e);
    }
    if(!h.hit)return reject("Aim at a surface");
    if(cfg.mode==Copy && !cfg.copying){
        if(!prop)return reject("Aim at a placed prop");
        const auto key=game::modelOf(e);
        const auto it=std::find_if(models.begin(),models.end(),[key](const auto& p){return p.key==key;});
        if(it==models.end())return reject("Toolgun: prop unavailable");
        cfg.choose({key,friendly(it->name)});
        cfg.copying=true;
        return true;
    }
    if(cfg.mode==Spawn || cfg.mode==Copy){
        if(!cfg.pick.key)return reject("Pick a prop first");
        if(game::isPed(e))return reject("Aim at a surface");
        const Entity host=cfg.autoWeld && allowedParent(e)?e:Entity{};
        if(!props::spawn(cfg.pick.key,h.point,h.normal,host,cfg.frozen))
            return props::count()<64?reject("Cannot place this prop here"):false;
        return true;
    }
    if(cfg.mode==Easy || cfg.mode==Weld){
        if(!cfg.first.entity.valid()){
            if(!prop)return reject("Aim at a placed prop");
            cfg.first={e,game::modelOf(e)};
            return true;
        }
        if(!cfg.first.valid()){cfg.reset();return reject("Pick a prop first");}
        if(!allowedParent(e)||cfg.first.entity==e)return reject("Aim at a vehicle or another prop");
        if(!props::weld(cfg.first.entity,e,h.point,h.normal,cfg.mode==Easy))return reject("Cannot weld these objects");
        cfg.reset();
        return true;
    }
    if(!prop)return reject("Aim at a placed prop");
    switch(cfg.mode){
        case Freeze:
            if(props::attached(e))return reject("Detach the prop first");
            return props::freeze(e);
        case Collision:return props::collision(e);
        case Remove:return props::remove(e);
        default:return false;
    }
}
const char* prompt(){
    switch(cfg.mode){
        case Easy:case Weld:return cfg.first.entity.valid()?"Aim at a vehicle or another prop":"Choose the first prop";
        case Copy:if(!cfg.copying)return "Choose a prop to copy";break;
        case Freeze:return "Freeze or release";
        case Collision:return "Toggle collision";
        case Remove:return "Remove prop";
    }
    return "Place prop";
}
// Compact bottom strip. Hide it on menu transitions, during capture, and in cars.
void hint(bool pad){
    if(!cfg.show||!ui::gameplayHintsEnabled()||ui::hidden()||ui::isOpen())return;
    const bool placing=cfg.mode==Spawn || (cfg.mode==Copy&&cfg.copying);
    std::string top=i18n::tr(labels[cfg.mode]);
    if(placing)top+="   /   "+cfg.pick.label;
    const auto action=i18n::tr(prompt());
    const std::string bottom=pad ? ui::padButtonName(ui::kPadRT)+"  "+action+"     "+ui::padButtonName(ui::kPadLT)+"  "+i18n::tr("Tool")+"     "+ui::padButtonName(1)+"  "+i18n::tr("Props"):
        "LMB  "+action+"     TAB  "+i18n::tr("Props")+"     R  "+i18n::tr(cfg.first.entity.valid()||cfg.copying?"Cancel":"Detach");
    const float w=std::clamp(std::max(ui::textWidth(top,.016f),ui::textWidth(bottom,.013f))+.032f,.214f,.385f);
    const float x=.5f-w*.5f,y=.898f;
    ui::rect(x,y,w,.061f,0x0C101EE5);
    ui::rect(x,y,ui::PX(3),.061f,cfg.first.entity.valid()?0x4FFFD9FF:ui::accent());
    ui::text(ui::fitText(top,w-.020f,.016f),x+.011f,y+.019f,.016f,0xFFFFFFFF,0);
    ui::text(ui::fitText(bottom,w-.020f,.013f),x+.011f,y+.043f,.013f,0xC6D9EEFF,0);
}
struct PadKeys {
    unsigned previous=0;
    bool armed=false;
    unsigned poll(){
        util::Pad pad{};
        if(!util::padState(&pad)){*this={};return 0;}
        unsigned b=unsigned(pad.buttons)&3u;
        if(b)pads::keepFromGame();
        unsigned edge=armed?(b&~previous):0;
        previous=b;
        armed=true;
        return edge;
    }
} shortcuts;
// Use layout-aware bindings. On AZERTY Q and Z are movement keys.
bool keys(const Input& in){
    const auto pad=shortcuts.poll();
    const bool qwerty=MapVirtualKeyW(0x10,MAPVK_VSC_TO_VK)=='Q'&&MapVirtualKeyW(0x2c,MAPVK_VSC_TO_VK)=='Z';
    const bool ctrl=(ui::modsNow()&ui::kModCtrl)!=0;
    if(qwerty)pads::blockKey('Q');
    if(qwerty||ctrl)pads::blockKey('Z');
    if((pad&1) || ui::keyPressed(VK_TAB) || (qwerty && !ctrl && ui::keyPressed('Q'))){
        openBrowser();
        return true;
    }
    if((pad&2) || ((qwerty||ctrl) && ui::keyPressed('Z'))){undo();return true;}
    if(in.step || in.secondary){cfg.setMode(cfg.mode+(in.step?-in.step:1));return true;}
    return false;
}
} // namespace toolbox
