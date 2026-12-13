// A thumbnail is looked up only when that model gets focus. Texture IDs refer to
// ViceHook's cache and are reused on future visits. No network or in-game spawns.
void mangoPreview(const Item& it, float x, float y, float width) {
    if (it.mangoImage.empty() || it.mangoImage.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_/") != std::string::npos) return;
    static std::map<std::string,int> ids;
    auto getPic = [](const std::string& path) {
        auto slot = ids.emplace(path,-1);
        if (slot.second) slot.first->second = loadTexture("gallery/" + path + ".png");
        return slot.first->second;
    };
    bool vehicle = it.mangoImage.rfind("cars/",0)==0;
    int id = getPic(it.mangoImage);
    bool exact = id >= 0;
    if (!exact) {
        std::string family;
        for (char c : util::lower(it.mangoFamily)) if (c >= 'a' && c <= 'z') family.push_back(c);
        id = getPic("groups/" + family);
    }
    // The public package has no game artwork. Keep the menu compact until a local gallery is supplied.
    if (id < 0) return;
    const float gap = PX(12.f);
    const float available = std::max(x, 1.f-x-width) - gap - .01f;
    const float w = std::min({width * .84f,available,.435f / winAspect()});
    const float bx = x+width+gap+w < 1.f ? x+width+gap : x-w-gap;
    if (w < .125f || bx < 0.f) return;
    const float h = w*winAspect()*.55f, pad = .045f*w;
    const float by = std::min(y,.98f-h-.091f);
    rect(bx,by,w,h+.091f,0x15101EF8);
    hgrad(bx,by,w,PY(2),accent(),accent2());
    text(vehicle ? "GARAGE" : "INVENTORY", bx+pad,by+.022f,.0135f,accent(),0);
    text(exact ? "MODEL" : "CATEGORY",bx+w-pad,by+.022f,.0125f,th::TextDim,2);
    vgrad(bx,by+.04f,w,h,0x321C36FF,0x1C1424FF);
    drawImage(id,bx,by+.04f,w,h,g_alpha);
    text(fit(it.label,w-2*pad,.018f),bx+pad,by+h+.065f,.018f,0xFFF9F2FF,0);
}