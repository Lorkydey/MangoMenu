// Run without game files in CI. --installed also checks the local archives,
// one selection at a time, without running a game or creating gallery files.
#define MANGO_ARCHIVE_VIEW
#include "../src/mango_models.h"
#include "../src/mango_vehicle_views.h"
#include <cassert>
#include <chrono>
#include <cstdio>

using namespace mango_native;
template<class T> void put(Bytes& bytes,size_t off,T value) {
    assert(off+sizeof(T)<=bytes.size());
    memcpy(bytes.data()+off,&value,sizeof value);
}
static void wheelFixture(){
    Bones rig;
    rig["wheel_lr"]={};
    rig["wheel_lr_drive"]={};
    rig["wheel_lm1_inr"].origin={1,0,0};
    rig["wheel_turn_lf"]={};
    auto wheels=wheelPivots(rig);
    assert(wheels.size()==2);
    rig["track_bones_l"]={};
    assert(wheelPivots(rig).empty());

    Bytes sys(0x400);
    put(sys,0x10,uint8_t(6));
    put(sys,0x70,uint64_t(0x500000A0));
    put(sys,0x78,uint64_t(0x50000100));
    put(sys,0x98,uint16_t(4));put(sys,0x9A,uint16_t(4));
    auto disc=[&](size_t i,float x,float r,float w){
        size_t k=0x200+i*0x60;
        put(sys,0xA0+i*8,uint64_t(0x50000000+k));
        put(sys,0x100+i*64+48,Vec{x,0,0});
        put(sys,k+0x10,uint8_t(8));
        put(sys,k+0x14,r);put(sys,k+0x20,Vec{w,r,r});put(sys,k+0x2C,w);
    };
    disc(0,-1,1.3822f,.4162f);
    disc(1,.12f,.268f,.02f);
    disc(2,0,.268f,.02f);
    disc(3,0,.13f,.01f); // brake disc on the same axis
    fitWheels(Page(sys.data(),0x120),wheels);
    for(auto& w:wheels)assert(!w.radius);
    fitWheels(Page(sys),wheels);
    assert(wheels[0].radius==1.3822f && wheels[0].halfWidth==.4162f);
    auto bike=wheels[1];
    assert(bike.center.x==0 && bike.radius==.268f && bike.halfWidth==.02f);
    WheelTransform t{{},{},-bike.halfWidth/.44f,bike.radius/.62f};
    auto v=t({{.44f,0,.62f},{1,0,1}});
    assert(std::abs(v.p.x+.02f)<.00001f && std::abs(v.p.z-.268f)<.00001f);
    assert(v.n.x<-.98f && std::abs(v.n.length()-1.f)<.0001f);
    put(sys,0x78,~uint64_t(0));
    for(auto& w:wheels)w.radius=0;
    fitWheels(Page(sys),wheels);
    for(auto& w:wheels)assert(!w.radius);
    puts("PASS independent tyre width, brake rejection, twin hubs, oversize truck and track exclusions");
}

static void checkTyres(const Listing& item){
    Mesh mesh,tyres;
    assert(build(mesh,root(),item,true,0x445C6C,0xCDD0D4) && mesh.highDetail);
    for(auto& face:mesh.faces)if(face.color==0x1C1F25 && face.gloss==14){
        tyres.include(face.a.p);tyres.include(face.b.p);tyres.include(face.c.p);
    }
    auto size=tyres.high-tyres.low;
    std::wstring_view id=item.id;
    if(id==L"cars/bmx")assert(std::abs(size.x-.04f)<.002f && std::abs(size.z-.536f)<.002f);
    if(id==L"cars/sanchez")assert(std::abs(size.x-.1022f)<.002f);
    if(id==L"cars/dump")assert(size.z>2.75f && size.z<2.8f);
    if(id==L"cars/rhino")assert(size.x<0);
}
// Two intersecting plates with marks at the pivot, above it and near
// the tip. End-on, the centre marks should remain at the same scale,
// even though the visible width changes dramatically.
static void orbitFixture() {
    using namespace mango_scene;
    Mesh mesh;
    auto quad=[&](Vertex a,Vertex b,Vertex c,Vertex d){
        mesh.add(a,b,c,0x806854,80);
        mesh.add(c,d,a,0x806854,80);
    };
    quad({{-.5f,0,-.12f}},{{.5f,0,-.12f}},{{.5f,0,.12f}},{{-.5f,0,.12f}});
    quad({{.5f,-.05f,-.12f}},{{.5f,.05f,-.12f}},{{.5f,.05f,.12f}},{{.5f,-.05f,.12f}});
    mesh.anchors={{1,{0,0,0}},{2,{0,0,.08f}},{3,{.47f,0,.08f}}};
    Model model;
    assert(sample(mesh,false,model,true));
    model.key=L"fixture\\kit_-\\orbit.m3d";
    std::vector<Pixel> pixels;
    std::vector<mango_inspect::Point> pins;
    auto capture=[&](float yaw,bool fine=false){
        Turn turn(yaw,0.f);
        assert(model.project(fine?Turn::fine:0,pixels,nullptr,&pins,&turn));
        int r=fine?2:1;
        assert(pixels.size()==N*r*r && pins.size()==3);
        assert(std::abs(pins[0].x-.5f)<.002f && std::abs(pins[0].y-.5f)<.002f);
        for(auto q:pins){
            assert(q.x>=0 && q.x<1 && q.y>=0 && q.y<1);
            assert(pixels[int(q.y*H*r)*W*r+int(q.x*W*r)].a>0);
        }
        return pins;
    };
    const auto side=capture(0.f);
    const auto almost=capture(89.7f);
    const auto previous=pixels;
    const auto front=capture(90.f);
    assert(std::abs(side[1].y-front[1].y)<.003f);
    assert(front[2].y<front[1].y-.02f); // the near end comes closer
    assert(almost[2].x>front[2].x+.001f); // neither pose rounds to a whole degree
    assert(memcmp(previous.data(),pixels.data(),pixels.size()*sizeof(Pixel)));
    const auto fine=capture(89.7f,true);
    for(size_t i=0;i<fine.size();++i){
        assert(std::abs(fine[i].x-almost[i].x)<.002f);
        assert(std::abs(fine[i].y-almost[i].y)<.003f);
    }
    puts("PASS continuous sub-degree orbit, fixed pivot and scale, near-end perspective and fine anchors");
}
static void fixture() {
    orbitFixture();
    {
        mango_inspect::Motion cmd;
        cmd.dragging=1;cmd.height=1080;cmd.x=cmd.y=150;cmd.yaw=179.9f;
        mango_scene::OrbitFilter camera;
        assert(camera.tick(cmd,0.,true,true,150,150));
        assert(camera.tick(cmd,.01,false,true,151,150));
        assert(camera.frame.yaw<-179.f); // cross the seam on a sub-degree drag
        assert(camera.tick(cmd,.02,false,true,158,150));
        const float target=std::remainder(179.9f+8*mango_scene::Drag::horizontalGain/1080,360.f);
        assert(camera.frame.yaw<target);
        cmd.dragging=0;cmd.yaw=target;cmd.vx=50;
        camera.tick(cmd,.03,true,false,0,0);
        camera.tick(cmd,.05,false,false,0,0);
        assert(camera.frame.yaw>target && camera.frame.yaw<target+1.f);
        cmd.reset=1;cmd.yaw=cmd.vx=0;
        camera.tick(cmd,.06,true,false,0,0);
        assert(camera.frame.yaw==0 && !camera.frame.fine);
        assert(!camera.tick(cmd,.21,false,false,0,0) && camera.frame.fine);
        mango_scene::Drag flick,slow;
        for(auto* d:{&flick,&slow})d->move(true,0,0,1080);
        flick.move(true,48,0,1080,.015f);slow.move(true,48,0,1080,.09f);
        assert(flick.vx>slow.vx && slow.vx>0);
        for(int i=0;i<60;++i)slow.move(true,48,0,1080);
        slow.move(false,48,0,1080);assert(!slow.vx);
        puts("PASS independent orbit sampling, wrap, velocity, hold-to-stop, reset and idle");
    }
    {
        mango_scene::FinishMap m{2,2,1,0,{
            90,90,90,80,128,128, 170,170,170,120,128,128,
            90,90,90,80,128,128, 170,170,170,120,128,128}};
        uint8_t sample[6]{};
        m.lookup(-.25f,1.25f,false,sample);assert(sample[0]==170);
        m.lookup(.5f,.5f,true,sample);assert(sample[0]==130);
        mango_scene::FinishFace tri{{0,0},{1,0},{0,1},1,127,0,0,0,127,0};
        mango_scene::Sample s{0,0,0,0,0,127,128,128,128,80};
        tri.shade(m,.75f,.25f,s,true);
        assert(s.r==170 && s.g==170 && s.gloss==110 && s.nz==127);
        m.texels[10]=192;tri.shade(m,.75f,.25f,s,true);
        assert(s.nx>20 && s.nz<127);
        MaterialBook missing(fs::path{});assert(!missing.find(1));
        puts("PASS UV wrap, bilinear filtering, finish, bump and missing material fallback");
    }
    Bytes vb(132),ib(38);
    put(vb,0,0x3063u);
    put(vb,96,Vec{0,0,0});put(vb,108,Vec{1,0,0});put(vb,120,Vec{0,.5f,.5f});
    put(ib,0,1u);put(ib,4,1u);put(ib,8,3u);put(ib,28,(2u<<14)|(1u<<7));
    put(ib,34,uint16_t(1));put(ib,36,uint16_t(2));
    Mesh mesh;
    assert(surface(mesh,Page(vb),Page(ib),Basis{},0x71624a,64));
    assert(mesh.faces.size()==1);
    mango_scene::Model model;
    assert(sample(mesh,false,model) && model.h.room==2);
    assert(model.data.size()==model.h.count*mango_scene::stride);
    {
        // A single colour patch has no tangent basis. The archived
        // texel still colours the vehicle. Do not lose the entire page.
        auto vehicle=mesh;
        vehicle.faces.front().map=1;
        vehicle.maps.push_back({1,1,2,0,{92,128,128,0,192,192}});
        mango_scene::Model m;
        assert(sample(vehicle,true,m,true) && m.coat.faces.size()==1);
        const auto& face=m.coat.faces.front();
        assert(face.map==1 && !face.tx && !face.ty && !face.tz && !face.bx && !face.by && !face.bz);
        mango_scene::Sample s{0,0,0,0,0,127,128,128,128,202};
        face.shade(m.coat.maps.front(),0,0,s,true);
        assert(s.r<128 && !s.nx && !s.ny && s.nz==127);
        using namespace mango_views;
        Frame f{};f.w=16;f.h=8;f.offset=sizeof(Index);
        assert(valid(f,sizeof(Index)+512) && !valid(f,sizeof(Index)+511));
        f.x=W-15;
        assert(!valid(f,sizeof(Index)+512));
        f.x=0;f.wide=2;
        assert(!valid(f,sizeof(Index)+512));
        assert(nameKey(L"cars/emerus")!=nameKey(L"cars/bison"));
        puts("PASS constant vehicle UVs, bounded frame cache and distinct models");
    }
    auto before=mesh.faces.size();
    put(ib,36,uint16_t(999));
    surface(mesh,Page(vb),Page(ib),Basis{},0,0);
    assert(mesh.faces.size()==before);
    ib.pop_back();
    assert(!surface(mesh,Page(vb),Page(ib),Basis{},0,0));
    assert(!surface(mesh,Page(),Page(),Basis{},0,0));
    Piece stock,receiver,base;
    Basis at;at.origin={-.1f,.01f,0};
    base.bones["wap_receiver"]=at.inverse();
    receiver.bones["aap_receiver"]={};
    receiver.bones["wap_stock"]=at.inverse();
    stock.bones["aap_stock"]={};
    std::vector<Piece> chain{base,stock,receiver};
    assemble(chain);
    assert(chain[1].mounted && (chain[1].world.origin-at.origin*2).length()<.0001f);
}
int wmain(int argc,wchar_t** argv) {
    fixture();
    wheelFixture();
    // Allow launcher arguments after --installed so auto-detection is exercised
    // with an executable path and with no inherited game directory.
    bool installed=argc>=2 && !wcscmp(argv[1],L"--installed");
    if(installed && root().empty()){puts("No supported archive pair");return 2;}
    if(installed)if(auto path=_wgetenv(L"MANGO_TEST_PREVIEW_DIR")){
        usePreviewDir(path);
        assert(mango_native::MaterialBook(fs::path(path)/L"finishes.mmt").index.size()==5321);
        assert(mango_views::Store(root(),fs::path(path)/mango_views::filename).complete());
    }
    assert(!find(L"cars/../bad") && !find(L"cars/no_such_model"));
    const std::wstring prefix=L"C:\\mods\\MangoMenu\\gallery\\3d\\@game\\";
    assert(!request(prefix+L"cars\\..\\x.m3d"));
    auto stock=*find(L"items/63701876"),modified=stock;
    assert(!customize(modified,L"00000000") && !customize(modified,L"../bad"));
    assert(customize(modified,L"02ABC062"));
    assert(modified.count==stock.count && modified.pieces[0]==stock.pieces[0]);
    assert(memcmp(modified.pieces,stock.pieces,stock.count*sizeof(stock.pieces[0])));
    assert(customize(modified,L"B4E5A4D7"));
    assert(!memcmp(modified.pieces,stock.pieces,stock.count*sizeof(stock.pieces[0])));
    int focused=-1;
    auto bare=stock;
    assert(customize(bare,L"-") && bare.count<stock.count);
    assert(customize(bare,L"-!02ABC062",&focused) && focused>0 && bare.pieces[focused]==1039);
    if(installed){
        for(auto id:{L"cars/bmx",L"cars/sanchez",L"cars/dump",L"cars/rhino"}){
            auto item=find(id);assert(item);
            checkTyres(*item);
        }
        puts("PASS fitted BMX, Sanchez and Dump tyre meshes, no road tyres on Rhino tracks");
        mango_scene::Model a,b;
        auto weapon=prefix+L"items\\63701876\\";
        assert(mango_models::load(a,weapon+L"11_4C5B68_818285_00_0.m3d"));
        assert(mango_models::load(b,weapon+L"kit_02ABC062\\11_4C5B68_818285_00_0.m3d"));
        assert(a.data!=b.data);
        std::vector<mango_scene::Pixel> pa,pb;
        assert(a.project(0,pa) && b.project(0,pb) && pa.size()==pb.size());
        assert(memcmp(pa.data(),pb.data(),pa.size()*sizeof(pa[0])));
        assert(mango_models::load(b,weapon+L"kit_-!02ABC0627DDBD62F5C42CB37\\11_4C5B68_818285_00_0.m3d"));
        std::vector<mango_inspect::Point> anchors;
        assert(b.project(3,pb,nullptr,&anchors));
        auto pin=[&](uint32_t slot){
            auto it=std::find_if(anchors.begin(),anchors.end(),[&](auto q){return q.slot==slot;});
            assert(it!=anchors.end());
            return *it;
        };
        auto optic=pin(0x1301CC6F);
        size_t transparent=0;
        for(auto px:pb){
            if(!px.a)++transparent;
            assert(px.b<=px.a && px.g<=px.a && px.r<=px.a);
        }
        assert(transparent>pb.size()*2/3);
        assert(b.triangles && b.project(34,pb,nullptr,&anchors));
        assert(std::abs(pin(0x1301CC6F).x-optic.x)>.1f);
        for(auto& q:anchors){
            assert(q.x>=0 && q.y>=0 && q.x<1 && q.y<1);
            assert(pb[int(q.y*mango_scene::H)*mango_scene::W+int(q.x*mango_scene::W)].a>0);
        }
        mango_scene::Drag drag;
        drag.move(true,100,100,1080);
        assert(drag.pose(0)==0);
        drag.move(true,400,225,1080);
        int rotated=drag.pose(0);
        assert(rotated>=1000 && rotated<mango_scene::Turn::end);
        auto previous=pb;
        assert(b.project(rotated,pb,nullptr,&anchors));
        assert(memcmp(previous.data(),pb.data(),pb.size()*sizeof(pb[0])));
        assert(std::abs(pin(0x1301CC6F).x-optic.x)>.015f);
        const auto draggedOptic=pin(0x1301CC6F);
        assert(b.project(rotated+mango_scene::Turn::fine,pb,nullptr,&anchors));
        assert(pb.size()==4*mango_scene::N);
        assert(std::abs(pin(0x1301CC6F).x-draggedOptic.x)<.004f);
        assert(std::abs(pin(0x1301CC6F).y-draggedOptic.y)<.004f);
        assert(!a.project(mango_scene::Turn::fine,pb));
        auto coast=drag;
        auto at30=drag,at120=drag;
        for(int i=0;i<30;i++)at30.move(false,0,0,1080,1.f/30);
        for(int i=0;i<120;i++)at120.move(false,0,0,1080,1.f/120);
        assert(std::abs(at30.horizontal-at120.horizontal)<.1f && at30.vx==0);
        coast.move(false,300,200,1080);
        assert(coast.pose(0)!=rotated);
        drag.stop();
        drag.move(false,300,200,1080);
        drag.move(true,30,30,1080);
        assert(drag.pose(0)==rotated);
        drag.move(true,-10000,5000,1080);
        assert(drag.pose(0)<mango_scene::Turn::end && drag.vertical==mango_scene::Turn::limit);
        assert(!b.project(mango_scene::Turn::end,pb));
        puts("PASS two-axis drag, limits, release and projected anchors");
        puts("PASS transparent armory pixels and rotated projected anchors");
        size_t inFocus=0;
        for(size_t off=0;off<b.data.size();off+=mango_scene::stride){
            // The overlay should actually include the focused mesh.
            if(b.data[off+12]==103 && b.data[off+9]>b.data[off+11])++inFocus;
        }
        assert(inFocus>100);
        puts("PASS real weapon mesh swap and projection");
        const mango_scene::Turn inspection(17.375f,4.125f);
        assert(b.project(0,pb,nullptr,&anchors,&inspection));
        auto moving=pin(0x1301CC6F);
        assert(b.project(mango_scene::Turn::fine,pb,nullptr,&anchors,&inspection));
        auto still=pin(0x1301CC6F);
        assert(std::abs(moving.x-still.x)<.004f && std::abs(moving.y-still.y)<.004f);
        assert(pb[int(still.y*2*mango_scene::H)*2*mango_scene::W+int(still.x*2*mango_scene::W)].a);
        constexpr int poses=24;
        const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<poses;++i){
            const mango_scene::Turn orbit(90.f+(i-12)*.35f,4.125f);
            assert(b.project(0,pb,nullptr,&anchors,&orbit));
        }
        const auto elapsed=std::chrono::steady_clock::now()-start;
        printf("TIMING %d native weapon projections in %.2f ms\n",poses,
               std::chrono::duration<double,std::milli>(elapsed).count());
    }
    // Check every slot and every unique accessory against the local archive.
    static constexpr struct { uint32_t weapon,mod,model; } components[]={
#include "../src/mango_components.inc"
    };
    uint64_t previous=0;
    std::set<uint32_t> mods,drawables,specs;
    std::set<uint64_t> weaponMods;
    for(const auto& part:components){
        uint64_t key=uint64_t(part.weapon)<<32 | part.mod;
        assert(key>previous && part.mod && part.model);
        weaponMods.insert(key);
        previous=key;
        wchar_t lookup[32]{};
        swprintf_s(lookup,L"items/%08X",part.weapon);
        auto gun=mango_native::find(lookup);
        assert(gun && !gun->similar && mountFor(gun,part.model));
        mods.insert(part.mod);drawables.insert(part.model);specs.insert(part.weapon);
    }
    for(auto id:drawables)assert(!mods.count(id));
    printf("PASS %zu inventory component IDs mapped to exact models for %zu weapon specs\n",
           std::size(components),specs.size());
    static constexpr struct {
        uint32_t weapon,mod,baseSlot,basePart,slot;
        uint16_t needs,gives;
        bool isDefault;
    } inventorySlots[]={
#include "../src/mango_weapon_slots.inc"
    };
    previous=0;
    std::set<uint32_t> weaponsWithSlots;
    for(const auto& item:inventorySlots){
        uint64_t key=uint64_t(item.weapon)<<32 | item.mod;
        assert(key>previous && weaponMods.count(key));
        assert(item.baseSlot && item.basePart && item.slot && item.slot!=item.baseSlot);
        weaponsWithSlots.insert(item.weapon);
        previous=key;
    }
    assert(weaponsWithSlots==specs);
    printf("PASS %zu inventory slots matched to accessory IDs across %zu weapon specs\n",
           std::size(inventorySlots),weaponsWithSlots.size());
    std::set<uint16_t> bases,meshes;
    Archive data(installed?root():fs::path{},true),levels(installed?root():fs::path{},false);
    for(const auto& part:mounts){
        auto it=std::find_if(std::begin(catalog),std::end(catalog),[&](const auto& model){
            return !model.similar && model.pieces[0]==part.base && std::wstring_view(model.id).substr(0,6)==L"items/";
        });
        assert(it!=std::end(catalog) && part.mesh<std::size(parts));
        auto gun=*it;
        wchar_t code[16]{};
        swprintf_s(code,L"-!%08X",part.id);
        int selected=-1;
        assert(customize(gun,code,&selected) && selected>0 && gun.pieces[selected]==part.mesh);
        bases.insert(part.base);
        if(!meshes.insert(part.mesh).second || !installed)continue;
        Piece unit;
        const auto& file=parts[part.mesh];
        assert(unit.read(file.data?data:levels,file));
        Mesh detail;
        unit.draw(detail,0x52555A,false);
        if(detail.faces.empty()){printf("No faces for attachment %u %08X\n",part.mesh,part.id);return 1;}
    }
    printf("PASS %zu attachment mappings across %zu families, %zu unique parts\n",std::size(mounts),bases.size(),meshes.size());
    int cars=0,inventory=0,groups=0,similar=0,variants=0,verified=0,detailed=0,benchItems=0;
    int painted=0,finished=0;
    const bool requireMaps=installed && _wgetenv(L"MANGO_TEST_MATERIALS");
    for(const auto& item:catalog) {
        std::wstring id=item.id;
        bool car=id.rfind(L"cars/",0)==0;
        if(car)++cars;
        else if(id.rfind(L"groups/",0)==0)++groups;
        else if(id.rfind(L"variants/",0)==0)++variants;
        else ++inventory;
        if(item.similar)++similar;
        assert(find(id)==&item && item.count>0 && item.count<=std::size(item.pieces));
        for(unsigned j=0;j<item.count;++j) {
            assert(item.pieces[j]<std::size(parts));
            auto part=parts[item.pieces[j]];
            assert(part.system && part.system<part.total && part.first+part.total<=std::size(blocks));
            for(unsigned k=0;k<part.total;++k) {
                auto b=blocks[part.first+k];
                assert(b.offset+b.packed<=(part.data?dataSize:levelsSize));
            }
        }
        if(!car && id.rfind(L"groups/",0)==0)
            for(auto& row:catalog)if(row.pieces[0]==item.pieces[0] &&
                    std::wstring_view(row.id).substr(0,5)==L"cars/")car=true;
        std::replace(id.begin(),id.end(),L'/',L'\\');
        auto key=prefix+id+(car?L"\\01_1D7698_A1B2C3_00_0.m3d":L"\\11_4C5B68_818285_00_0.m3d");
        assert(mango_models::gameView(key) && request(key)==&item);
        if(!installed)continue;
        mango_scene::Model model;
        if(!mango_native::load(model,key,car,0x445C6C,0xCDD0D4)) {
            printf("Cannot render %ls\n",item.id);return 3;
        }
        assert(model.h.count && model.triangles && model.h.count%3==0 && model.h.count<=1560000 && model.h.room==(car?1u:2u));
        bool textured=false;
        for(auto& face:model.coat.faces){
            assert(face.map<=model.coat.maps.size());
            if(face.map)textured=true;
        }
        if(textured && id.rfind(L"groups\\",0)!=0)(car?painted:finished)++;
        if(requireMaps && (id==L"cars\\emerus" || id==L"items\\63701876" || id==L"items\\298D4E30")){
            assert(textured);
            std::vector<mango_scene::Pixel> detail,plain;
            assert(model.project(0,detail));
            auto maps=std::move(model.coat);model.coat={};
            assert(model.project(0,plain));
            model.coat=std::move(maps);
            assert(detail.size()==plain.size() && memcmp(detail.data(),plain.data(),plain.size()*sizeof(plain[0])));
        }
        if(id.rfind(L"cars\\",0)==0){
            if(model.highDetail)++detailed;
            else printf("LOW %ls\n",id.c_str());
        }
        if(id.rfind(L"items\\",0)==0 || id.rfind(L"variants\\",0)==0){
            const auto leaf=key.substr(key.find_last_of(L'\\')+1);
            assert(mango_models::load(model,prefix+id+L"\\kit_-\\"+leaf));
            assert(model.triangles && model.h.count && !model.highDetail);
            ++benchItems;
        }
        if(id==L"cars\\bmx" || id==L"cars\\hauler" || id==L"cars\\rhino" || id==L"cars\\dump" ||
           id==L"cars\\emerus" || id==L"cars\\lazer" || id==L"items\\298D4E30" || id==L"groups\\melee") {
            // Start the full overlay dispatcher with an empty model, avoiding
            // the previous false positive from returning a cached request.
            mango_scene::Model fresh;
            const auto leaf=key.substr(key.find_last_of(L'\\')+1);
            unsigned kind,body,trim;
            assert(swscanf_s(leaf.c_str(),L"%2u_%6x_%6x",&kind,&body,&trim)==3);
            assert(mango_native::load(model,key,car,body,trim));
            assert(mango_models::load(fresh,key));
            assert(fresh.key==key && fresh.h.count==model.h.count && fresh.data==model.data);
            std::vector<mango_scene::Pixel> a,b;
            assert(fresh.project(0,a) && fresh.project(4,b) && a.size()==mango_scene::N);
            assert(memcmp(a.data(),b.data(),a.size()*sizeof(a[0])));
            ++verified;
        }
    }
    assert(cars==327 && inventory==125 && groups==29 && similar==19);
    if(installed){
        printf("FINISH %d vehicles, %d workshop imports with UV materials\n",painted,finished);
        if(requireMaps){assert(painted>250 && finished>60);}
        printf("DETAIL %d high-detail vehicles and %d workshop imports (incl. 8 variants)\n",detailed,benchItems);
        assert(detailed==cars && variants==8 && benchItems==inventory+variants);
    }
    if(installed){assert(verified==8);puts("PASS fresh overlay models and rotation for car, jet, item and melee");}
    printf("PASS %s, %d vehicles, %d inventory (%d related), %d categories\n",
        installed?"installed previews":"preview index and fixtures",cars,inventory,similar,groups);
}
