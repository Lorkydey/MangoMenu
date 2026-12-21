// Isolated checks with no game APIs or in-game windows.
#define wmain unused_overlaytest
#include "../third_party/vicehook/tests/overlaytest.cpp"
#undef wmain
#include <cassert>
#include <chrono>
#include <thread>
namespace fs=std::filesystem;
bool verifyExe(const fs::path& path){
    preview_cache::Handle f(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                                       FILE_ATTRIBUTE_NORMAL,nullptr));
    return f.value!=INVALID_HANDLE_VALUE && preview_cache::verified(f.value);
}
int wmain(int argc,wchar_t**argv){
    if(argc==1){
        const auto root=fs::path("out/test")/("upgrade-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
        const auto assets=root/"MangoMenu";
        assert(fs::create_directories(assets));
        const auto settings=assets/"settings.ini", hair=assets/"hair.ini", defaults=assets/"settings.default.ini";
        std::ofstream(defaults)<<"mango_previews=1\n";
        assert(mango_settings::source(assets)==defaults);
        mango_settings::prepare(assets);
        assert(mango_settings::source(assets)==settings && preview_cache::enabled(settings));
        std::ofstream(settings)<<"mango_previews=0\nmenu_x=0.25\nremember.player.God Mode=1\n";
        std::ofstream(hair)<<"style=3\n";
        mango_settings::prepare(assets);
        assert(!preview_cache::enabled(settings));
        assert(fs::remove(settings) && fs::remove(hair));
        assert(!preview_cache::enabled(mango_settings::source(assets)));
        mango_settings::prepare(assets);
        std::string value;
        assert(std::getline(std::ifstream(hair),value) && value=="style=3");
        assert(!preview_cache::enabled(settings));
        std::ofstream(settings)<<"mango_previews=1\n";
        assert(mango_settings::source(assets)==settings && preview_cache::enabled(settings));
        assert(fs::remove(settings));
        assert(fs::remove(hair));
        assert(fs::remove(defaults));
        assert(fs::remove(root/"MangoMenu.settings.bak") && fs::remove(root/"MangoMenu.hair.bak"));
        assert(fs::remove(assets) && fs::remove(root));
        puts("PASS fresh settings, existing user preferences, preview opt-out and recovery after a folder replacement");
        const auto ini=fs::path("out/test/preview-example.ini");
        std::ofstream(ini)<<"mango_previews=1\n";
        assert(preview_cache::enabled(ini));
        std::ofstream(ini)<<"mango_previews=1\nmango_preview_cache = 0\n";
        assert(!preview_cache::enabled(ini));
        std::ofstream(ini)<<"mango_previews=0\nmango_preview_cache=1\n";
        assert(!preview_cache::enabled(ini));
        assert(!preview_cache::enabled("out/test/absent.ini"));
        assert(verifyExe("out/bin/MangoPreviewCache.exe"));
        assert(!verifyExe("out/bin/MangoMenu.asi"));
        assert(!verifyExe(ini));
        puts("PASS verified cache helper, foreign executable rejection and configuration opt-out");
        return 0;
    }
    // Explicit, local-only test with a separately extracted ZIP, never the active mods directory.
    if(argc!=5 || wcscmp(argv[1],L"--fresh") || wcscmp(argv[3],L"--game-dir"))return 2;
    const auto mods=fs::absolute(argv[2]);
    assert(!mango_native::root().empty());
    assert(!mango_views::local().complete());
    assert(verifyExe(mods/L"MangoMenu"/L"MangoPreviewCache.exe"));
    const std::string car="C:\\mods\\MangoMenu\\gallery\\3d\\@game\\cars\\emerus\\00_7C69B4_88939F_00_0.m3d";
    auto first=createTexture((car+"#0").c_str());
    auto rotated=createTexture((car+"#4").c_str());
    auto other=createTexture("C:\\mods\\MangoMenu\\gallery\\3d\\@studio\\cars\\emerus\\00_7C69B4_88939F_00_0.m3d#0");
    assert(first>=0 && rotated>=0 && other>=0 && !mangoViewReady(first));
    const auto key=wide(car.c_str());
    const std::wstring weapon=L"C:\\mods\\MangoMenu\\gallery\\3d\\@game\\items\\63701876\\11_4C5B68_818285_00_0.m3d";
    mango_scene::Model model;
    assert(mango_models::load(model,weapon) && model.coat.maps.empty());
    g_textures[first].failed=true;
    g_textures[other].failed=true;
    preview_cache::Job job;
    auto t=std::chrono::steady_clock::now();
    std::thread worker([&]{job.prepare(mods);});
    assert(mango_models::load(model,key) && model.coat.maps.empty());
    worker.join();
    assert(job.install() && !job.install());
    assert(mangoViewReady(first) && !mangoViewReady(rotated));
    assert(!g_textures[first].failed && g_textures[other].failed);
    assert(mango_models::load(model,key) && !model.coat.maps.empty());
    assert(mango_models::load(model,weapon) && !model.coat.maps.empty());
    assert(mango_views::local().complete());
    printf("PASS cache activation during preview, existing IDs, custom artwork, vehicle and weapon materials in %.2fs\n",
           std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count());
    return 0;
}
