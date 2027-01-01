// Reuse the game's catalog, axle fit and local material book from the F11 garage.
// The WebView gets vertex data and material classes only. No raw resources.
extern "C" __declspec(dllexport) void* MangoStageCar(
    const wchar_t* game,const wchar_t* id,int* bytes) noexcept {
    if(!bytes)return nullptr;
    *bytes=0;
    try{
        if(!game || !id || !*id || wcslen(id)>64)return nullptr;
        std::wstring name=L"cars/";
        for(auto p=id;*p;++p){
            if((*p<L'a'||*p>L'z')&&(*p<L'0'||*p>L'9')&&*p!=L'_')return nullptr;
            name+=*p;
        }
        const auto* base=find(name);
        if(!base || !base->count)return nullptr;
        const auto dir=mango_game_paths::normalize(game,{});
        if(!mango_game_paths::localPair(dir,local,plain) || !Archive(dir,true) || !Archive(dir,false))
            return nullptr;
        std::lock_guard<std::mutex> lock(reader);
        const auto cache=legacyDir(dir);
        stageRoot=plain(cache.parent_path(),true)&&plain(cache,true)&&plain(cache/L"finishes.mmt",false)
            ?dir:fs::path{};
        if(!stageRoot.empty())usePreviewDir(cache);
        uint32_t hash=2166136261u;
        for(auto ch:name)hash=(hash^uint8_t(ch))*16777619u;
        constexpr unsigned colors[]={0xDD533C,0x3784AF,0xFFA329,0x37A7A0,0x667488,0xCFD6D7,0x7C69B4,0xB42238};
        const unsigned paint=colors[hash%std::size(colors)];
        Mesh mesh;
        if(!build(mesh,dir,*base,true,paint,0x88939F))return nullptr;
        // Byte 13 selects the shader zone. Resolve the glass by finish before
        // applying the tint. The front windscreen has no matching tint slot.
        const float middle=(mesh.high.y+mesh.low.y)*.5f;
        for(auto& f:mesh.faces){
            unsigned zone=0;
            if(f.color==paint)zone=1;
            else if(f.color==0x88939F)zone=6;
            else if(f.color==0x112230 && f.gloss==249){
                auto n=(f.a.n+f.b.n+f.c.n).unit();
                const bool windscreen=f.a.p.y+f.b.p.y+f.c.p.y>3*middle && std::abs(n.y)>std::abs(n.x);
                zone=windscreen?4:2;
            }else if(f.color==0x253241 && f.gloss==248)zone=5;
            else if(f.color==0x1C1F25 || f.color==0x23252A)zone=3;
            f.color|=zone<<24;
        }
        return encode(mesh,base->similar,true,*bytes);
    }catch(...){return nullptr;}
}
