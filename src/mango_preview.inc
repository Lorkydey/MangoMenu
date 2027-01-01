// File resolution is separate from loading the game model. No network access.
struct PreviewImage {
    int id = -1;
    bool hd = false;
};
PreviewImage galleryImage(const std::string& path) {
    static std::map<std::string,PreviewImage> cache;
    auto found = cache.find(path);
    if (found != cache.end()) return found->second;
    PreviewImage result;
    result.id = loadTexture("gallery/hd/" + path + ".png");
    result.hd = result.id >= 0;
    if (!result.hd) result.id = loadTexture("gallery/" + path + ".png");
    cache.emplace(path,result);
    return result;
}

struct Orbit {
    mango_scene::Header shape{};
    std::wstring file;
    std::map<int,int> views;
};
Orbit& orbitFor(const std::string& path) {
    static std::map<std::string,Orbit> index;
    auto entry=index.try_emplace(path);
    auto& object=entry.first->second;
    if(entry.second) {
        auto file=util::dataDir()+L"gallery\\3d\\"+util::toWide(path)+L".m3d";
        if(util::fileExists(file) && mango_scene::inspect(file,object.shape))object.file=file;
    }
    return object;
}
int viewTexture(Orbit& o, int view) {
    auto entry=o.views.try_emplace(view,-1);
    if(entry.second)entry.first->second=createTexture(util::toUtf8(o.file+L"#"+std::to_wstring(view)).c_str());
    return entry.first->second;
}
// The virtual path includes the selection as well as the paint. Models with
// the same style must never reuse another vehicle's cached camera frames.
Orbit& illustration(const Item& it,bool car,const mango_native::Listing* native=nullptr) {
    using namespace mango_models;
    static std::map<std::string,Orbit> index;
    const auto family=util::lower(it.mangoFamily);
    const auto title=util::lower(it.studioTitle.empty()?it.label:it.studioTitle);
    auto has=[&](const char* part){return family.find(part)!=family.npos;};
    auto named=[&](const char* word){return title.find(word)!=title.npos;};
    unsigned kind;
    // Several aircraft are filed under emergency services, not Aviation.
    const auto& image=it.mangoImage;
    const bool rotor=has("heli") || image=="cars/buzzard" || image=="cars/cargobob" ||
        image=="cars/maverick" || image=="cars/polmav" || image=="cars/valkyrie" || image=="cars/crake";
    if(car) kind=rotor?Heli:has("plane") || image=="groups/planes" || image=="cars/lazer"?Jet:
        has("boat") || image=="cars/coastguard"?Boat:has("cycle")?Bike:has("van")? (named("bus")?Bus:Van):
        has("utility")||has("trailer")?Van:has("suv")||has("off-road")?
        (named("pickup")||named("bison")||named("sandking")?Pickup:Utility):
        has("super")||has("sports")?Sport:Saloon;
    else kind=has("sports & toys")?Club:has("special guns")?(image=="items/9C7767FE"?LongGun:Sidearm):
        has("melee")? (named("bat")||named("club")?Club:named("hammer")||named("wrench")?Tool:Blade):
        has("throw")?Grenade:has("heavy")?Launcher:has("tools")?Tool:has("revol")?Revolver:has("pistol")?Sidearm:
        has("sniper")||has("shotgun")||family=="rifles"?LongGun:Carbine;
    unsigned hash=2166136261u;
    for(char c:it.mangoImage) hash=(hash^uint8_t(c))*16777619u;
    unsigned base=it.studioPaint>=0?unsigned(it.studioPaint):car?vehiclePaint(hash):native?0x41474D:hash%3==0?0x967451:0x626F7D;
    unsigned trim=it.studioTrim>=0?unsigned(it.studioTrim):car?vehicleTrim:0xD69752;
    const auto id=util::fmt("%02u_%06X_%06X_%02X_%u",kind,base&0xFFFFFF,trim&0xFFFFFF,it.studioFlags&15,(hash>>4)%8);
    bool workshop=!it.kit.empty() && it.kit.front()=='-';
    auto& o=index[native?it.mangoImage+"/"+it.kit+"/"+id:workshop?"workshop/"+id:id];
    if(o.file.empty()) {
        std::wstring folder=L"@studio\\";
        if(native) {
            // Send a real model ID even to hooks installed before new category aliases.
            folder=std::wstring(L"@game\\")+native->id+L"\\";
            std::replace(folder.begin(),folder.end(),L'/',L'\\');
        }
        if(!native && workshop)folder+=L"kit_-\\";
        if(native && !it.kit.empty())folder+=L"kit_"+util::toWide(it.kit=="stock"?"":it.kit)+L"\\";
        o.file=util::dataDir()+L"gallery\\3d\\"+folder+util::toWide(id)+L".m3d";
        o.shape.room=car?1:2;
    }
    return o;
}
void mangoPreview(const Item& it, float x, float y, float width) {
    if (it.mangoImage.empty() || it.mangoImage.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_/") != std::string::npos) return;
    // Skip decoding intermediate models while holding a navigation key.
    static std::string last;
    static double changed = 0, repeat=0;
    static int angle=0,zoom=0;
    const double now = util::now();
    if (last != it.mangoImage) { last = it.mangoImage; changed = now; if(zoom!=mango_scene::zooms-1)angle=zoom=0; repeat=0; }
    static uint32_t prevStyle=0;
    const auto style=uint32_t(it.studioPaint)^uint32_t(it.studioTrim)*31u^it.studioFlags;
    if(prevStyle!=style){prevStyle=style;changed=now;}
    const bool car = it.galleryVehicle || it.mangoImage.rfind("cars/",0)==0;
    const bool scrolling=(g_btn[B_UP].down || g_btn[B_DOWN].down) && now-changed<.055;
    if(scrolling && !car)return;
    bool category = it.mangoImage.rfind("groups/",0)==0;
    static uint32_t previousRoom=0;
    Orbit* custom=nullptr;
    PreviewImage pic;
    bool similar=false, demo=false, live=false;
    // The part list is part of the virtual texture path.
    // A clean install needs neither a gallery folder nor an extra download.
    if(car || !it.studioDemo || !it.studioFlags) {
        if(auto entry=mango_native::find(util::toWide(it.mangoImage))) {
            auto& candidate=illustration(it,car,entry);
            if(viewTexture(candidate,0)>=0) {
                custom=&candidate;
                similar=entry->similar;
            }
        }
    }
    if(scrolling){
        using Ready=BOOL (*)(int);
        static auto ready=reinterpret_cast<Ready>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"),"mangoViewReady"));
        // Don't start an expensive 3D load for a passing row. Older hooks
        // and uncached comparison angles keep the original short delay.
        if(!custom || !ready || !ready(viewTexture(*custom,settings.orbit?angle+zoom*mango_scene::angles:0)))return;
    }
    if(!custom && settings.orbit && it.kit.empty() && !it.studioDemo){
        auto& user=orbitFor(it.mangoImage);
        if(!user.file.empty())custom=&user;
    }
    if(!custom && !it.studioDemo) {
        pic=galleryImage(it.mangoImage);
        if(pic.id<0 && it.mangoImage.rfind("items/",0)==0) {
            pic=galleryImage("variants/"+it.mangoImage.substr(6));
            similar=pic.id>=0;
        }
    }
    if(!custom && !it.studioDemo && pic.id<0 && !category && !it.mangoFamily.empty()){
        pic=galleryImage(galleryGroup(it.mangoFamily));
        category=pic.id>=0;
    }
    if(pic.id<0){
        demo=!custom;
        auto& o=custom?*custom:illustration(it,car);
        live=settings.orbit;
        if(previousRoom!=o.shape.room) {angle=zoom=0;previousRoom=o.shape.room;}
        if(live) {
            const bool prev=keyPressed(VK_PRIOR),next=keyPressed(VK_NEXT);
            const int axis=g_open && !g_capturing ? int(g_menuPad.rx) : 0;
            if(prev || next || (now>=repeat && (keyDown(VK_PRIOR)||keyDown(VK_NEXT)||std::abs(axis)>16000))) {
                int dir=(prev || keyDown(VK_PRIOR) || axis < -16000) ? -1 : 1;
                angle=(angle+dir+mango_scene::angles)%mango_scene::angles;
                repeat=now+((prev||next)?.29:.10);
            }
            if(keyPressed(VK_TAB) || (g_open && padTap(0x8000)))zoom=(zoom+1)%mango_scene::zooms;
        }
        pic.id=viewTexture(o,live?angle+zoom*mango_scene::angles:0);
        if(pic.id<0)return;
    }
    const bool baseOnly=it.galleryBase || (car && custom && it.studioDemo && it.studioFlags);
    auto title=i18n::tr(it.studioTitle.empty()?it.label:it.studioTitle);
    const float screen = 1.f/menuScale;
    const float gap = PX(12.f);
    const float side = std::max(x,screen-x-width) - gap - .009f;
    const float w = std::min({width*(live?1.32f:.94f),side,(live?.62f:.49f)*screen/winAspect()});
    const float bx = x+width+gap+w <= screen-.008f ? x+width+gap : x-w-gap;
    if (w < .105f || bx < 0.f) return;
    const float h = w*winAspect()*.55f, pad = .045f*w;
    const float head=live?0.f:.036f, foot=live?.062f:.046f;
    const float by = std::min(y,screen-.009f-h-head-foot);
    rect(bx,by,w,h+head+foot,0x15101EFC);
    const float small = std::min(.013f,w*winAspect()*.06f);
    if (!live) {
        const auto section=i18n::heading(car?"Garage":"Workbench");
        const auto kind=i18n::heading(demo?"Illustration":category?"Category":similar?"Similar":baseOnly?"Base model":pic.hd?"HD":"Model");
        const auto left=fit(section,.44f*w,small);
        text(left,bx+pad,by+head*.55f,small,accent(),0);
        text(fit(kind,w-3*pad-estW(left,small),small),bx+w-pad,by+head*.55f,small,th::TextDim,2);
    }
    menuImage(pic.id,bx,by+head,w,h,g_alpha);
    hgrad(bx,by,w,PY(2),accent(),accent2());
    const float base = by+head+h;
    rect(bx,base+foot*.25f,PX(3),foot*.50f,accent2());
    // Keep the summary attached to the preview, including on right-docked
    // menus. At high zoom drop rows before letting the card leave the screen.
    if(!it.studioParts.empty()){
        const float row=.032f, gapY=.007f;
        const float start=base+foot+gapY;
        const int room=int((screen-start-.01f)/row)-1;
        const int count=int(it.studioParts.size());
        const int lines=std::min({room,5,count});
        if(lines>=1){
            auto labelSize=std::min(.0155f,w*winAspect()*.063f);
            rect(bx,start,w,row*(1+lines),0x15101EF8);
            const int n=int(std::count_if(it.studioParts.begin(),it.studioParts.end(),
                [](auto& part){return part.second!="No match";}));
            const auto total=util::fmt("%d / %d",n,count);
            text(fit(i18n::heading(it.studioSummary),w-3*pad-estW(total,small),small),bx+pad,start+row*.54f,small,accent(),0);
            text(total,bx+w-pad,start+row*.54f,small,th::TextDim,2);
            for(int i=0;i<lines;i++){
                const float cy=start+row*(1.5f+i);
                if(i%2==0)rect(bx,cy-row*.5f,w,row,0xFFFFFF0B);
                if(i==lines-1 && count>lines){
                    text(util::fmt("+ %d more",count-i),bx+pad,cy,small,th::TextDim,0);
                    break;
                }
                const auto& part=it.studioParts[i];
                auto color=part.second=="No match"?0xFCB885FFu:0x81E1BDFFu;
                rect(bx+pad,cy-.005f,PX(3.f),.01f,color);
                const auto status=fit(car?part.second:i18n::tr(part.second),.42f*w,small);
                const float space=w-3*pad-PX(11.f)-estW(status,small);
                text(fit(part.first,space,labelSize),bx+pad+PX(11.f),cy,labelSize,0xFFF9F2FF,0);
                text(status,bx+w-pad,cy,small,color,2);
            }
        }
    }
    if(live) {
        auto label=demo || similar?title+"  /  "+i18n::tr(demo?"Concept":"Similar"):
                   baseOnly?util::fmt("%s  (base)",title.c_str()):title;
        text(fit(label,w-2*pad-PX(40),.018f),bx+pad,base+foot*.34f,.018f,0xFFF9F2FF,0);
        const bool compare=zoom==mango_scene::zooms-1;
        const auto keys=g_usingPad?
            i18n::tr("R-stick  Rotate")+"     "+padButtonName(0x8000)+"   "+i18n::tr(compare?"Reset":"Zoom / Compare"):
            i18n::tr(compare?"Compare     Tab   Reset":"PgUp / PgDn   Rotate     Tab   Zoom / Compare");
        text(fit(keys,w-2*pad,small),bx+pad,base+foot*.73f,small,th::TextDim,0);
        for(int i=0;i<mango_scene::zooms;i++)rect(bx+w-pad-(mango_scene::zooms-i)*PX(10.f),base+foot*.31f,PX(7.f),PY(3.f),zoom==i?accent():0x6C6573FF);
        return;
    }
    text(fit(title,w-2*pad,.018f),bx+pad,base+foot*.5f,.018f,0xFFF9F2FF,0);
}
