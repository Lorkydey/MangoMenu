// Run without game files in CI. --installed also checks the local archives,
// one selection at a time, without running a game or creating gallery files.
#define MANGO_ARCHIVE_VIEW
#include "../src/mango_models.h"
#include <cassert>
#include <cstdio>

using namespace mango_native;
template<class T> void put(Bytes& bytes,size_t off,T value) {
    assert(off+sizeof(T)<=bytes.size());
    memcpy(bytes.data()+off,&value,sizeof value);
}
static void fixture() {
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
    // Allow launcher arguments after --installed so auto-detection is exercised
    // with an executable path and with no inherited game directory.
    bool installed=argc>=2 && !wcscmp(argv[1],L"--installed");
    if(installed && root().empty()){puts("No supported archive pair");return 2;}
    assert(!find(L"cars/../bad") && !find(L"cars/no_such_model"));
    const std::wstring prefix=L"C:\\mods\\MangoMenu\\gallery\\3d\\@game\\";
    assert(!request(prefix+L"cars\\..\\x.m3d"));
    int cars=0,inventory=0,groups=0,similar=0,verified=0;
    for(const auto& item:catalog) {
        std::wstring id=item.id;
        bool car=id.rfind(L"cars/",0)==0;
        if(car)++cars;
        else if(id.rfind(L"groups/",0)==0)++groups;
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
        assert(model.h.count && model.h.count<=480000 && model.h.room==(car?1u:2u));
        if(id==L"cars\\emerus" || id==L"cars\\lazer" || id==L"items\\298D4E30" || id==L"groups\\melee") {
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
    if(installed){assert(verified==4);puts("PASS fresh overlay models and rotation for car, jet, item and melee");}
    printf("PASS %s, %d vehicles, %d inventory (%d related), %d categories\n",
        installed?"installed previews":"preview index and fixtures",cars,inventory,similar,groups);
}
