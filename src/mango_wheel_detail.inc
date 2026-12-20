// The detailed assets use reusable tyres. A wheel bone is a pivot, not a
// measurement: suspension travel and underbody parts change its ground clearance.
struct WheelFit {
    Vec pivot,center;
    float radius=0,halfWidth=0;
};
inline std::vector<WheelFit> wheelPivots(const Bones& rig){
    std::vector<WheelFit> out;
    // The track assembly occupies these pivots instead of road tyres.
    if(rig.count("track_bones_l") || rig.count("track_bones_r"))return out;
    for(const auto& bone:rig){
        std::string_view id=bone.first;
        if(id.substr(0,6)!="wheel_")continue;
        id.remove_prefix(6);
        if(id.size()>=4 && id.substr(id.size()-4)=="_inr")id.remove_suffix(4);
        if(id.size()<2 || (id[0]!='l' && id[0]!='r'))continue;
        if(!(id.size()==2 && (id[1]=='f'||id[1]=='r')) &&
           !(id.size()==3 && id[1]=='m' && id[2]>='0' && id[2]<='9'))continue;
        Vec p=bone.second.inverse().origin;
        if(p.valid())out.push_back({p,p});
    }
    return out;
}
inline void fitWheels(Page sys,std::vector<WheelFit>& wheels){
    // Collision composites point to parallel child and local-transform arrays.
    // Disc bounds describe the actual radius (YZ) and half-width (X) per axle.
    size_t budget=sys.length/8;
    for(size_t a=0;sys.has(a,0xA0);a+=16){
        if(sys.get<uint8_t>(a+0x10)!=6)continue;
        size_t count=sys.u16(a+0x98);
        if(!count || count>1024 || count!=sys.u16(a+0x9A))continue;
        size_t children=sys.link(a+0x70),poses=sys.link(a+0x78);
        if(!sys.has(children,8*count) || !sys.has(poses,64*count))continue;
        if(count>budget)return;
        budget-=count;
        bool matched=false;
        for(size_t i=0;i<count;++i){
            size_t k=sys.link(children+8*i);
            if(!sys.has(k,0x50) || sys.get<uint8_t>(k+0x10)!=8)continue;
            float radius=sys.get<float>(k+0x14),half=sys.get<float>(k+0x2C);
            Vec bounds=sys.get<Vec>(k+0x20),center=sys.get<Vec>(poses+64*i+48);
            if(!(radius>.03f && radius<5.f && half>.001f && half<2.f &&
                 std::abs(bounds.x-half)<.002f && std::abs(bounds.y-radius)<.002f &&
                 std::abs(bounds.z-radius)<.002f && center.valid()))continue;
            for(auto& wheel:wheels){
                Vec d=wheel.pivot-center;
                if(std::abs(d.x)>=.15f || std::abs(d.y)>=.03f || std::abs(d.z)>=.03f)continue;
                // Prefer the tyre over a concentric brake disc, then the
                // nearest lateral center for paired inner and outer tyres.
                if(radius<wheel.radius-.001f || (std::abs(radius-wheel.radius)<.001f &&
                   std::abs(d.x)>=std::abs(wheel.pivot.x-wheel.center.x)))continue;
                wheel.center=center;
                wheel.radius=radius;
                wheel.halfWidth=half;
                matched=true;
            }
        }
        if(matched)return;
    }
}
struct WheelTransform {
    Vec center,hub;
    float lateral,radial;
    Vertex operator()(Vertex v)const{
        auto d=v.p-center;
        v.p=hub+Vec{d.x*lateral,d.y*radial,d.z*radial};
        // Nonuniform scaling and the right-side mirror need the inverse
        // transpose so the shoulder and sidewall retain their shading.
        v.n.x*=radial/lateral;
        v.n=v.n.unit();
        return v;
    }
};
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
    auto wheels=wheelPivots(rig);
    if(wheels.empty())return true;
    fitWheels(Page(body.system),wheels);
    auto missing=[](const WheelFit& w){return w.radius==0;};
    if(std::any_of(wheels.begin(),wheels.end(),missing))fitWheels(Page(base.system),wheels);
    // Helicopter skid rigs can have wheel pivots but no rolling discs.
    if(std::all_of(wheels.begin(),wheels.end(),missing) && rig.count("rotor_main"))return true;
    if(std::any_of(wheels.begin(),wheels.end(),missing))return false;
    Piece rim,tyre;
    if(!rim.readDetail(file,spec.rim)||!tyre.readDetail(file,spec.tyre))return false;
    Mesh rubber,alloy;
    tyre.draw(rubber,0x1C1F25,true,{},true);
    rim.draw(alloy,trim,true,{},true);
    float unit=(rubber.high.z-rubber.low.z)*.5f;
    float half=(rubber.high.x-rubber.low.x)*.5f;
    if(!(unit>.05f && unit<3.f && half>.001f && half<3.f) || alloy.faces.empty())return false;
    auto transfer=[&](Mesh& piece){
        uint16_t first=uint16_t(dst.maps.size());
        for(auto& map:piece.maps)dst.maps.push_back(std::move(map));
        for(auto& face:piece.faces)if(face.map)face.map+=first;
    };
    transfer(rubber);transfer(alloy);
    dst.faces.reserve(std::min<size_t>(520000,dst.faces.size()+wheels.size()*(rubber.faces.size()+alloy.faces.size())));
    for(const auto& wheel:wheels){
        const float radial=wheel.radius/unit;
        const float lateral=wheel.halfWidth/half;
        auto add=[&](Mesh& piece,bool metal){
            const auto center=(piece.low+piece.high)*.5f;
            const WheelTransform transform{center,wheel.center,
                wheel.pivot.x>0 ? -lateral : lateral,radial};
            for(auto& f:piece.faces)
                dst.add(transform(f.a),transform(f.b),transform(f.c),metal?trim:0x1C1F25,metal?158:14,f.map);
        };
        add(rubber,false);
        add(alloy,true);
    }
    return true;
}
