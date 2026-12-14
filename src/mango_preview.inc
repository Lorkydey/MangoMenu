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
void mangoPreview(const Item& it, float x, float y, float width) {
    if (it.mangoImage.empty() || it.mangoImage.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_/") != std::string::npos) return;
    // Skip decoding intermediate models while holding a navigation key.
    static std::string last;
    static double changed = 0, repeat=0;
    static int angle=0,zoom=0;
    const double now = util::now();
    if (last != it.mangoImage) { last = it.mangoImage; changed = now; if(zoom!=mango_scene::zooms-1)angle=zoom=0; repeat=0; }
    if ((g_btn[B_UP].down || g_btn[B_DOWN].down) && now - changed < .055) return;

    const bool car = it.galleryVehicle || it.mangoImage.rfind("cars/",0)==0;
    bool category = it.mangoImage.rfind("groups/",0)==0;
    static Orbit disabled;
    static uint32_t previousRoom=0;
    auto& o=settings.orbit?orbitFor(it.mangoImage):disabled;
    bool live=!o.file.empty();
    PreviewImage pic;
    if(live) {
        if(previousRoom!=o.shape.room) {angle=zoom=0;previousRoom=o.shape.room;}
        const bool prev=keyPressed(VK_PRIOR),next=keyPressed(VK_NEXT);
        if(prev || next || (now>=repeat && (keyDown(VK_PRIOR)||keyDown(VK_NEXT)))) {
            int dir=(prev || keyDown(VK_PRIOR)) ? -1 : 1;
            angle=(angle+dir+mango_scene::angles)%mango_scene::angles;
            repeat=now+((prev||next)?.29:.10);
        }
        if(keyPressed(VK_TAB))zoom=(zoom+1)%mango_scene::zooms;
        pic.id=viewTexture(o,angle+zoom*mango_scene::angles);
        live=pic.id>=0;
    }
    if(!live)pic=galleryImage(it.mangoImage);
    bool similar = false;
    if (pic.id < 0 && it.mangoImage.rfind("items/",0)==0) {
        pic = galleryImage("variants/" + it.mangoImage.substr(6));
        similar = pic.id >= 0;
    }
    if (pic.id < 0 && !category && !it.mangoFamily.empty()) {
        pic = galleryImage(galleryGroup(it.mangoFamily));
        category = true;
    }
    if (pic.id < 0) return;

    const float screen = 1.f/menuScale;
    const float gap = PX(12.f);
    const float side = std::max(x,screen-x-width) - gap - .009f;
    const float w = std::min({width*(live?1.32f:.94f),side,(live?.62f:.49f)*screen/winAspect()});
    const float bx = x+width+gap+w <= screen-.008f ? x+width+gap : x-w-gap;
    if (w < .105f || bx < 0.f) return;
    const float h = w*winAspect()*.55f, pad = .045f*w;
    const float head = .036f, foot = live?.067f:.046f;
    const float by = std::min(y,screen-.009f-h-head-foot);
    rect(bx,by,w,h+head+foot,0x15101EFC);
    hgrad(bx,by,w,PY(2),accent(),accent2());
    const float small = std::min(.013f,w*winAspect()*.06f);
    text(live ? (o.shape.room==1?"HANGAR   /   3D":"WORKBENCH   /   3D") : car ? "GARAGE" : "WORKBENCH",bx+pad,by+head*.55f,small,accent(),0);
    if(live) {
        const float span=o.shape.span();
        auto size=span>=1 ? util::fmt("%.1f m",span) : util::fmt("%.0f cm",span*100);
        text((category?"CATEGORY   /   ":it.galleryBase?"BASE   /   ":"")+size,bx+w-pad,by+head*.55f,small,th::TextDim,2);
    } else text(category ? "CATEGORY" : similar ? "SIMILAR" : it.galleryBase ? "BASE MODEL" : pic.hd ? "HD" : "MODEL",bx+w-pad,by+head*.55f,small,th::TextDim,2);
    menuImage(pic.id,bx,by+head,w,h,g_alpha);
    const float base = by+head+h;
    rect(bx,base+foot*.25f,PX(3),foot*.50f,accent2());
    if(live) {
        text(fit(it.label,w-2*pad-PX(36),.018f),bx+pad,base+foot*.34f,.018f,0xFFF9F2FF,0);
        const char* keys=zoom==mango_scene::zooms-1 ?
            (o.shape.room==1?"Compare   /   100 m wide      Tab   Reset":"Compare   /   4 m wide      Tab   Reset") :
            "PgUp / PgDn   Rotate     Tab   Zoom / Compare";
        text(fit(keys,w-2*pad,small),bx+pad,base+foot*.73f,small,th::TextDim,0);
        for(int i=0;i<mango_scene::zooms;i++)rect(bx+w-pad-(mango_scene::zooms-i)*PX(10.f),base+foot*.31f,PX(7.f),PY(3.f),zoom==i?accent():0x6C6573FF);
        return;
    }
    text(fit(it.label,w-2*pad,.018f),bx+pad,base+foot*.5f,.018f,0xFFF9F2FF,0);
}
