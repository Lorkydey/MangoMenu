// Drives the production menu, worker, camera and two distinct body handles.
#include <map>
extern "C" __declspec(dllimport) unsigned testFitting(int,Vector3* = nullptr);
namespace wardrobe { bool testSalonItem(uint32_t); namespace fitting {void bind(ui::Menu&,uint32_t,bool);} }
namespace wardrobe::fitting { void bindOutfit(ui::Menu&,uint32_t,bool); }
namespace metaped {
    extern bool simOn;
    extern std::vector<uint32_t> simLook;
    extern std::vector<uint64_t> simDefs;
    extern std::set<uint32_t> simNoKey;
    extern std::function<bool(const Ped&,std::vector<Component>*)> simLookOf;
    extern std::function<void(const Ped&,const std::vector<uint32_t>&)> simDress;
    extern std::function<bool(const Ped&,uint32_t)> simRemoveItem;
}
static void checkFitting(){
    using namespace metaped;
    assert(wardrobe::testSalonItem(0x935C3E48u) && wardrobe::testSalonItem(0x322D7907u));
    assert(wardrobe::testSalonItem(0x6C4B9D76u) && !wardrobe::testSalonItem(0xFB36335Bu));
    assert(!wardrobe::testSalonItem(0u) && !wardrobe::testSalonItem(0xFFFFFFFFu));
    auto saved=ui::settings;
    ui::settings.previews=true;
    const auto writes=testCloset(-2);
    Vector3 eye{},aim{};
    auto startPage=ui::currentMenu();
    for(int male:{1,0}){
        testCloset(male);
        testFitting(1);
        simOn=true;
        const uint32_t shirt=male?0x1DEDADECu:0xF92F9309u;
        const uint32_t hoodie=male?0xAB96D66Cu:0x2165E156u;
        simLook={0x34596CE1u,0x1B3E549Cu};
        simDefs={0,shirt};
        std::map<uint64_t,std::vector<uint32_t>> helpers;
        bool incomplete=false;
        unsigned deliveries=0,layerFixes=0;
        simRemoveItem=[&](const Ped& target,uint32_t id){
            assert((target.a==560 || target.a==561) && target.a!=testFitting(14));
            auto& look=helpers[target.a];
            assert(id==shirt && std::find(look.begin(),look.end(),hoodie)!=look.end());
            look.erase(std::remove(look.begin(),look.end(),id),look.end());
            ++layerFixes;return true;
        };
        simDress=[&](const Ped& target,const std::vector<uint32_t>& ids){
            assert((target.a==560 || target.a==561) && target.a!=testFitting(14));
            helpers[target.a]=ids;++deliveries;
            if(ids.front()==hoodie)helpers[target.a].push_back(shirt);
        };
        simLookOf=[&](const Ped& ped,std::vector<Component>* out){
            if(ped.a==42)return false;
            assert(ped.a==560 || ped.a==561);
            out->push_back({0x34596CE1u,0x34596CE1u});
            for(auto id:helpers[ped.a]){
                out->push_back({0xD7C6BADDu,id});
                if(incomplete)break;
            }
            return true;
        };
        auto frame=[&](int n,bool worker=true){
            while(n--){
                step();wardrobe::tick(t);
                if(worker && jobs::queued())jobs::runNext();
                assert(testCloset(-2)==writes);
                assert(simDefs.size()==2 && !simDefs[0]);
            }
        };
        auto shows=[&](uint32_t id){
            const auto ped=testFitting(14);
            auto& look=helpers[ped];
            return ped && !testFitting(9) && std::find(look.begin(),look.end(),id)!=look.end();
        };
        auto original=[&](uint32_t id){
            assert(testFitting(9) && !testFitting(14) && !testFitting(15));
            assert(simDefs[1]==id && !jobs::busy());
        };
        frame(4);
        assert(ui::focused()->key=="Restore Outfit");
        assert(testFitting(2,&eye)==1 && testFitting(3,&aim) && eye.y>2.9f && aim.x>0);
        const float initial=eye.x;
        const auto stored=male?0xFB36335Bu:0x196F5A4Fu;
        tap(VK_DOWN);frame(1);
        assert(ui::focused()->key=="Robbery" && !testFitting(19));
        frame(9);
        assert(shows(hoodie) && !shows(shirt) && simDefs[1]==shirt && deliveries==1 && layerFixes==1);
        assert(ui::focused()->value()==i18n::tr("Preview") && testFitting(13)==stored);
        tap(VK_RIGHT);frame(10);
        assert(testFitting(2,&eye)==1 && eye.x>initial+.5f);
        // Going back to the same selection cancels the queued body without
        // spawning another or briefly revealing the player.
        const auto firstBody=testFitting(14), firstCount=testFitting(19);
        tap(VK_DOWN);frame(4,false);assert(jobs::queued()==1 && shows(hoodie));
        tap(VK_UP);frame(10);
        assert(shows(hoodie) && testFitting(14)==firstBody && testFitting(19)==firstCount);
        // Even a full streaming timeout and retry must not flash the old outfit.
        incomplete=true;tap(VK_DOWN);
        for(int i=0;i<48;++i){
            frame(1);assert(shows(hoodie) && testFitting(14)==firstBody);
            assert(ui::focused()->value()==i18n::tr("Loading"));
        }
        incomplete=false;frame(16);
        assert(shows(shirt) && !shows(hoodie) && simDefs[1]==shirt && testFitting(15)==1);
        tap(VK_UP);frame(10);
        assert(shows(hoodie) && simDefs[1]==shirt);
        // Whole outfits keep their preview until the asynchronous commit ends.
        ui::Menu commit;
        commit.action("Outfit","",[]{jobs::post("Dressing",[]{});});
        wardrobe::fitting::bindOutfit(commit,1,true);
        commit.items.front().fn();frame(6,false);
        assert(jobs::busy() && shows(hoodie));
        jobs::runNext();frame(1);original(shirt);
        tap(VK_UP);frame(2);tap(VK_DOWN);frame(10);assert(shows(hoodie));
        int commits=0;
        auto confirm=[&]{
            ui::Menu m;
            m.action("Confirm","",[&]{original(shirt);++commits;});
            wardrobe::fitting::bind(m,1,true);
            return m.items.front().fn;
        }();
        confirm();confirm();frame(9);assert(commits==1);original(shirt);
        tap(VK_UP);frame(2);
        // Cancel before the spawn job runs, then finish the stale job.
        unsigned before=testFitting(19);
        tap(VK_DOWN);frame(4,false);assert(jobs::queued()==1);
        tap(VK_UP);frame(2);original(shirt);assert(before==testFitting(19));
        incomplete=true;
        tap(VK_DOWN);frame(9);
        assert(testFitting(15)==1 && testFitting(9) && !testFitting(14));
        tap(VK_UP);frame(2);incomplete=false;frame(9);original(shirt);
        incomplete=true;
        tap(VK_DOWN);frame(50);original(shirt); // timeout must not leave the player hidden
        incomplete=false;tap(VK_UP);frame(2);
        tap(VK_DOWN);frame(4);confirm();assert(commits==2);frame(10);
        tap(VK_UP);frame(4);original(shirt);
        simNoKey.insert(hoodie);
        tap(VK_DOWN);frame(15);original(shirt);
        simNoKey.clear();
        tap(VK_UP);frame(2);
        testFitting(18);tap(VK_DOWN);frame(10);original(shirt);
        testFitting(18);tap(VK_UP);frame(3);
        testFitting(21);tap(VK_DOWN);frame(9);
        assert(!testFitting(9) && !testFitting(15)); // never unhide someone else's invisible ped
        testFitting(21);tap(VK_UP);frame(2);
        // A wall closer than the old minimum radius, a narrow room and
        // a fully enclosed corner. Never project the near plane through it.
        testFitting(10);frame(6);testFitting(2,&eye);
        assert(eye.y<.14f && std::hypot(eye.x,eye.y)>1.9f);
        testFitting(22);frame(6);testFitting(2,&eye);
        assert(std::hypot(eye.x,eye.y)<1.36f && std::hypot(eye.x,eye.y)>.9f);
        testFitting(10);testFitting(16);frame(12);
        assert(!testFitting(3,&aim) && !wardrobe::fittingCamera() && testFitting(4)==1);
        testFitting(17);frame(12);
        assert(wardrobe::fittingCamera() && testFitting(2,&eye)==2 && eye.y>2.9f);
        tap(VK_DOWN);frame(9);assert(shows(hoodie));
        testFitting(6);frame(3);original(shirt);
        assert(testFitting(4)==2 && testFitting(5)==2);
        testFitting(7);frame(9);
        assert(testFitting(2,&eye)==3 && testFitting(3,&aim) && shows(hoodie));
        testFitting(8);frame(4);original(shirt);
        assert(testFitting(4)==3 && testFitting(5)==2);
        tap(VK_UP);ui::settings.previews=false;frame(2);
        testFitting(1);frame(3);
        assert(!testFitting(2,&eye));
        ui::settings.previews=true;
        ui::pop();
        auto clothes=byName("Clothing");clothes.fn();ui::push(clothes.target);
        auto shoes=byName("Footwear");shoes.fn();ui::push(shoes.target);
        frame(6);
        assert(testFitting(2,&eye)==1 && testFitting(3,&aim) && aim.z<-.6f && eye.y<1.5f);
        tap(VK_DOWN);assert(ui::focused()->fittingId && ui::focused()->browse);
        frame(18);
        assert(shows(ui::focused()->fittingId) && shows(shirt) && wardrobe::fittingCamera());
        tap(VK_BACK);frame(1);original(shirt);
        ui::pop();frame(3);original(shirt);
        auto service=[&](const char* category,bool beauty){
            if(beauty){
                auto link=byName("Hair & Beauty");link.fn();ui::push(link.target);
            }
            auto link=byName(category);link.fn();ui::push(link.target);
            if(std::string(category)=="Hairstyles"){
                assert(byName("Follow game").fn);
                assert(ui::get(link.target).items[1].key=="Follow game");
            }
            int steps=0;
            while(!ui::focused()->fittingId && ++steps<6)tap(VK_DOWN);
            auto id=ui::focused()->fittingId;
            assert(id && ui::focused()->browse);
            frame(16);
            assert(shows(id) && shows(shirt) && ui::focused()->value()=="Preview");
            assert(simDefs[1]==shirt && wardrobe::fittingCamera());
            tap(VK_BACK);frame(3);original(shirt);
            if(beauty)ui::pop();
        };
        service("Hairstyles",true);
        service("Hair Color",true);
        if(!male)service("Nails",true);
        service("Tattoos",false);
        ui::push(startPage);frame(9);original(shirt);
        assert(ui::currentMenu()==startPage);
        ui::pop();auto studio=ui::currentMenu();ui::pop();frame(4);
        assert(testFitting(4)==1 && testFitting(5)==1 && !wardrobe::fittingCamera());
        ui::push(studio);ui::push(startPage);
        testFitting(1);testFitting(11);testFitting(12);
        tap(VK_DOWN);frame(12);
        assert(!wardrobe::fittingCamera() && shows(hoodie) && simDefs[1]==shirt);
        ui::close();frame(1);original(shirt);
        ui::open();frame(12);assert(shows(hoodie));
        testFitting(20);frame(4);original(shirt);
        ui::pop();frame(8);original(shirt);
        ui::push(startPage);testFitting(1);
        // Confirm the focused row, immediately back out, then cancel another
        // preview. The new baseline must be the explicitly chosen outfit.
        tap(VK_DOWN);frame(12);assert(shows(hoodie) && simDefs[1]==shirt);
        auto& current=ui::get(startPage).items[1];
        auto savedRow=current;
        current.fn=[&]{
            original(shirt);simLook[1]=0x70D4BE6Au;simDefs[1]=hoodie;++commits;
        };
        ui::Menu temp;temp.items.push_back(current);wardrobe::fitting::bind(temp,1,true);
        current.fn=temp.items.back().fn;
        tap(VK_RETURN);frame(1);ui::pop();frame(8);
        assert(commits==3);original(hoodie);
        ui::get(startPage).items[1]=savedRow;
        ui::push(startPage);tap(VK_DOWN);tap(VK_DOWN);frame(14);
        assert(ui::focused()->key=="Suit" && shows(shirt) && simDefs[1]==hoodie);
        ui::pop();ui::pop();frame(8);original(hoodie);
        ui::push(studio);ui::push(startPage);
        printf("PASS %s isolated preview, cancel, async races, validation, walls and camera takeover\n",male?"Jason":"Lucia");
        // Free roam can report an ordinary garment in the story outfit slot.
        // Run through the actual menu, including a stale queued request.
        ui::settings.previews=false;
        ui::pop();
        auto beauty=byName("Hair & Beauty");beauty.fn();ui::push(beauty.target);
        auto hair=byName("Hairstyles");hair.fn();ui::push(hair.target);
        for(int i=0;i<6 && !ui::focused()->fittingId;++i)tap(VK_DOWN);
        auto styleId=ui::focused()->fittingId;
        auto selectHair=ui::focused()->fn;
        assert(styleId && selectHair && testFitting(13)==stored);
        selectHair();assert(jobs::queued()==1);
        testFitting(11);jobs::runNext();assert(!testFitting(32));
        auto refocus=[&]{
            tap(VK_UP);frame(1);tap(VK_DOWN);
            assert(ui::focused()->fittingId==styleId);
        };
        refocus();testFitting(33);selectHair();
        assert(!jobs::queued() && !testFitting(32)); // no unknown story set
        refocus();testFitting(1);testFitting(31);
        simLookOf=[&](const Ped& ped,std::vector<Component>* out){
            if(ped.a!=42)return false;
            out->push_back({0x34596CE1u,0x34596CE1u});
            out->push_back({simLook[1],simDefs[1]});
            if(auto cut=testFitting(32))out->push_back({0x864B03AEu,cut});
            return true;
        };
        selectHair();assert(jobs::queued()==1);jobs::runNext();
        assert(testFitting(32)==styleId && testFitting(13)==styleId);
        assert(testCloset(-2)==writes && simDefs[1]==hoodie);
        util::Ini pins; pins.load(util::dataDir()+L"hair.ini");
        assert(pins.get(male?"jason":"lucia")==util::fmt("%08X",styleId));
        byName("Follow game").fn();ui::pop();ui::pop();ui::push(startPage);
        ui::settings.previews=true;
        printf("PASS %s hairstyle after clothing, interrupted apply and story guard\n",male?"Jason":"Lucia");
        simOn=false;simLook.clear();simDefs.clear();simDress={};simRemoveItem={};simLookOf={};
        testFitting(0);testCloset(-1);
    }
    ui::settings=saved;
}
