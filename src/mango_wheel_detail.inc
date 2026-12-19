// Wheels in high-detail files are separate drawables. Fit each pair at
// the game's hubs, using the stock rolling radius as a scale reference.
inline bool detailedCar(Mesh& dst,const Detail& spec,const Archive& file,const Piece& base,
                        unsigned paint,unsigned trim){
    Piece body;
    if(!body.readDetail(file,spec.body))return false;
    body.draw(dst,paint,true,spec.finish,true);
    if(dst.faces.empty())return false;
    if(spec.bed>=0){
        Piece bed;
        auto it=body.bones.find("mod_bed_attach");
        if(it==body.bones.end() || !bed.readDetail(file,spec.bed))return false;
        bed.world=it->second.inverse();
        bed.draw(dst,paint,true,spec.finish,true);
    }
    const auto& rig=body.bones.empty()?base.bones:body.bones;
    if(spec.rim<0 || spec.tyre<0)return true;
    std::vector<Vec> hubs;
    for(auto& bone:rig){
        const auto& id=bone.first;
        if(id.rfind("wheel_",0)!=0 || id.size()>9)continue;
        auto p=bone.second.inverse().origin;
        if(p.valid())hubs.push_back(p);
    }
    if(hubs.empty())return true;
    Mesh stock;
    base.draw(stock,paint,true);
    if(stock.faces.empty())return false;
    Piece rim,tyre;
    if(!rim.readDetail(file,spec.rim)||!tyre.readDetail(file,spec.tyre))return false;
    Mesh rubber,alloy;
    tyre.draw(rubber,0x1C1F25,true,{},true);
    rim.draw(alloy,trim,true,{},true);
    float unit=(rubber.high.z-rubber.low.z)*.5f;
    if(unit<.05f || unit>3.f || alloy.faces.empty())return false;
    auto transfer=[&](Mesh& piece){
        uint16_t first=uint16_t(dst.maps.size());
        for(auto& map:piece.maps)dst.maps.push_back(std::move(map));
        for(auto& face:piece.faces)if(face.map)face.map+=first;
    };
    transfer(rubber);transfer(alloy);
    for(auto hub:hubs){
        const float radius=hub.z-stock.low.z;
        if(radius<.10f || radius>1.3f || radius>stock.high.z-stock.low.z)continue;
        auto add=[&](Mesh& piece,bool metal){
            const auto center=(piece.low+piece.high)*.5f;
            const float size=radius/unit;
            auto transform=[&](Vertex v){
                v.p=(v.p-center)*size;
                if(hub.x>0){v.p.x=-v.p.x;v.n.x=-v.n.x;}
                v.p=v.p+hub;return v;
            };
            for(auto& f:piece.faces)
                dst.add(transform(f.a),transform(f.b),transform(f.c),metal?trim:0x1C1F25,metal?158:14,f.map);
        };
        add(rubber,false);
        add(alloy,true);
    }
    return true;
}
