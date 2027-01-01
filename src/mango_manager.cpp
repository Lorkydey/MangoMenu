#include "kerosene.h"
#include "mango_manager.h"
#include "mango_health.h"
#include "mango_share.h"
#include "mango_manager_store.h"
#include "mango_studio_request.h"
#include "mango_nextbots.h"
#include "mango_next_chase.h"
#include "mango_physgun.h"
#include <algorithm>
#include <array>

namespace mango_manager {
namespace {
using mango_manager_store::State;
constexpr const char* names[]={
    "Nextbots","Physgun & Toolgun","Chaos Roulette","Playground","Colossus Powers","EA Mod & Mobile Ads","CJ","Favorites Wheel","Super Speed","Don't Stop Driving"
};
static_assert(std::size(names)==Count);
// Language codes match i18n::language().
struct Copy {
    const char* code;
    const char* summary;
    const char* open;
    const char* off;
    const char* failed;
    const char* missing;
    const char* unavailable;
};
constexpr Copy copy[]={
    {"en-US","Manage modules and packs.","Open","Enable this module in Mango Manager.","Could not save. Please try again.","Install the Mango Manager folder next to mods.","Could not open Mango Manager. Focus the game and retry."},
    {"fr-FR","Gère tes modules et tes packs.","Ouvrir","Active ce module dans Mango Manager.","Échec de sauvegarde. Réessaie.","Installe le dossier Mango Manager à côté de mods.","Ouverture impossible. Reviens dans le jeu et réessaie."},
    {"zh-CN","管理模块和内容包。","打开","请在 Mango Manager 中启用此模块。","保存失败，请重试。","请将 Mango Manager 文件夹放在 mods 旁边。","无法打开 Mango Manager。请切回游戏后重试。"},
    {"de-DE","Module und Pakete verwalten.","Öffnen","Aktiviere das Modul in Mango Manager.","Speichern fehlgeschlagen. Versuche es erneut.","Installiere den Ordner Mango Manager neben mods.","Öffnen fehlgeschlagen. Wechsle ins Spiel und versuche es erneut."},
    {"es-MX","Gestiona módulos y paquetes.","Abrir","Activa el módulo en Mango Manager.","No se pudo guardar. Inténtalo de nuevo.","Instala la carpeta Mango Manager junto a mods.","No se pudo abrir Mango Manager. Vuelve al juego e inténtalo de nuevo."},
    {"pt-BR","Gerencie módulos e pacotes.","Abrir","Ative este módulo no Mango Manager.","Erro ao salvar. Tente de novo.","Instale a pasta Mango Manager ao lado de mods.","Não foi possível abrir o Mango Manager. Volte ao jogo e tente novamente."},
    {"ru-RU","Управление модулями и наборами.","Открыть","Включи модуль в Mango Manager.","Ошибка сохранения. Попробуй ещё раз.","Поместите папку Mango Manager рядом с mods.","Не удалось открыть Mango Manager. Вернитесь в игру и повторите попытку."},
    {"tr-TR","Modülleri ve paketleri yönet.","Aç","Bu modülü Mango Manager üzerinden aç.","Kaydedilemedi. Tekrar dene.","Mango Manager klasörünü mods ile aynı dizine kur.","Mango Manager açılamadı. Oyuna dön ve tekrar dene."}
};
const Copy& text(){
    auto code=i18n::language();
    for(auto& language:copy)if(language.code==code)return language;
    return copy[0];
}

int funId=-1,quickId=-1,workshopId=-1;
void openOverlay();
void managerAction(ui::Menu& page,const std::string& label,const char* help){
    page.action(label,help,openOverlay).val([]{return std::string(text().open);}).noSave();
}
std::array<int,Count> details{};
double pollAt=-1;
State current{};
// Current holds the last desktop request. A failed preflight keeps its
// gate closed without discarding other working settings in that profile.
bool chosen[Count]{};
const char* blocked[Count]{};
bool overlayAvailable(){
    wchar_t ready[4]{};
    if(GetEnvironmentVariableW(L"MANGO_CJ_SCENE",ready,4)==1 && ready[0]==L'1')return true;
    const auto hook=GetModuleHandleW(L"ViceHook.dll");
    return hook && GetProcAddress(hook,"mangoSkinOverlayV1");
}
const char* issue(Module module){
    if(module==FavoritesWheel)return nullptr; // Uses the same inputs and UI as the base menu.
    // Probe functions, file headers and embedded resource metadata only.
    // In particular, do not request models, decode images or start audio.
    constexpr auto missing="This build lacks required game functions. Check your game and ViceHook versions.";
    if(!game::nativeOk(0x18AFB44582A4E077ull) || !game::nativeOk(0xB7CB1BED799F158Eull))return missing;
    if((module==Tools || module==CJ) && !overlayAvailable())
        return "Install the matching ViceHook.dll to use the 3D overlay.";
    if(module==SuperSpeed || module==DontStopDriving){
        if(!game::nativeOk(0x20D007B80AB8D37Full) || !game::nativeOk(0xAD6886E212DF34E0ull) ||
           !game::nativeOk(0x184772FFFD0C6410ull) || !game::nativeOk(0x005D10DBF313339Cull))return missing;
    }
    switch(module){
    case CJ: return fun::skinIssue();
    case Tools: return physgun::supported()?nullptr:"Check ViceHook.dll and reinstall MangoMenu.asi with both tool models.";
    case Nextbots:
        if(!nextbots::chase::nativesAvailable() || !game::nativeOk(0xC22B06F181160A27ull))return missing;
        return nextbots::hasImage()?nullptr:"Add a PNG or JPG to Nextbots, or restore mangologo.png.";
    case Chaos: // The round scheduler waits for both camera fades.
        if(!game::nativeOk(0x184772FFFD0C6410ull))return missing;
        [[fallthrough]];
    case Playground:
    case Parody: // Avoid applying effects during character changes or loading.
        if(!game::nativeOk(0x20D007B80AB8D37Full) || !game::nativeOk(0xAD6886E212DF34E0ull))return missing;
        break;
    case SuperSpeed:
        for(auto id:{0xD3F03E97A81BA832ull,0x4C80A64DFE011982ull,0xB68DFF497791C813ull,
                     0x5AF5C62EF7A407F0ull,0x95BE623A0D24F67Eull,0xA44F6468DBED263Full,
                     0xCCC0F63B0EA170A2ull,0x91692E90E3664484ull,0x5ACC207E04945AEFull})
            if(!game::nativeOk(id))return missing;
        break;
    case DontStopDriving:
        for(auto id:{0x582C0998B0981713ull,0x5ACC207E04945AEFull,0xE2DA35F466854298ull,
                     0xE5D157829F6B52FEull,0x8F49AC9944BF22DDull,0x6DEF2C9A2589560Cull})
            if(!game::nativeOk(id))return missing;
        break;
    case Powers: // On-foot movement, melee and throw direction.
        if(!game::nativeOk(0x4C80A64DFE011982ull) || !game::nativeOk(0x72CA8A3B6BECD283ull) ||
           !game::nativeOk(0xA7D6A859FDAD2D4Aull))return missing;
        break;
    default: break;
    }
    return nullptr;
}
void warn(int i){
    util::notify("%s | %s",i18n::tr(names[i]).c_str(),i18n::tr(blocked[i]).c_str());
}
std::vector<ui::Item> allFun,allQuick;

Module group(const std::string& key){
    if(key=="Super Speed")return SuperSpeed;
    if(key=="Don't Stop Driving")return DontStopDriving;
    if(key=="Become CJ")return CJ;
    if(key=="Nextbots")return Nextbots;
    if(key=="Physgun"||key=="Toolgun")return Tools;
    if(key=="Chaos Roulette"||key=="Chaos Mode"||key=="Challenges")return Chaos;
    if(key=="Playground")return Playground;
    if(key=="Become Atlas"||key=="Become Ember"||key=="Colossus Powers")return Powers;
    if(key=="EA Mod"||key=="Mobile Ads")return Parody;
    return Count;
}
Module pageGroup(const std::string& id){
    if(id=="mx_super_speed")return SuperSpeed;
    if(id=="mx_dont_stop_driving")return DontStopDriving;
    if(id=="mx_nextbots")return Nextbots;
    if(id=="mx_toolgun"||id=="mx_tool_props"||id=="mx_tool_models")return Tools;
    if(id=="mx_chaos"||id=="mx_challenges"||id=="mx_trial_builder")return Chaos;
    if(id=="mx_playground"||id=="mx_ocean"||id=="mx_cast"||id=="mx_patrol"||
       id=="mx_forms"||id=="mx_patrol_cars")return Playground;
    if(id=="local_colossus")return Powers;
    return Count;
}
// Remove disabled pages from lookup as well as navigation. Key bindings,
// favorites, search and profile imports all resolve live menu rows by key.
// Keep their definitions so re-enabling does not rebuild or reset options.
struct ManagedPage {
    int id;
    Module group;
    bool parked=false;
    std::vector<ui::Item> rows;
    std::function<void(ui::Menu&)> rebuild;
    void sync(){
        auto& m=ui::get(id);
        if(!enabled(group) && !parked){
            if(m.rebuild)m.items.clear(); // drop decoded names and stale callbacks
            else rows.swap(m.items);
            rebuild.swap(m.rebuild);
            // Dynamic placeholders are excluded from search and pin lookup.
            m.rebuild=[](ui::Menu& page){managerAction(page,"Mango Manager",text().off);};
            parked=true;
        }else if(enabled(group) && parked){
            m.items.clear();
            m.rebuild={};
            rows.swap(m.items);
            rebuild.swap(m.rebuild);
            parked=false;
        }
    }
};
std::vector<ManagedPage> pages;
void filter(int id,const std::vector<ui::Item>& original){
    std::vector<ui::Item> rows;
    rows.reserve(original.size());
    for(auto& row:original){
        const auto module=group(row.key);
        if(module==Count||enabled(module))rows.push_back(row);
    }
    ui::replaceModuleRows(id,std::move(rows));
}
void apply(const State& next,bool initial,int retry=-1){
    const int profile=next.profile;
    bool dirty[Count]{};
    bool changed=initial || current.profile!=profile;
    for(int i=0;i<Count;++i){
        const auto module=Module(i);
        const bool was=enabled(module);
        const bool requested=next.enabled[profile][i];
        const bool check=initial || current.profile!=profile || i==retry ||
                         current.enabled[current.profile][i]!=requested;
        if(check){
            blocked[i]=requested?issue(module):nullptr;
            if(blocked[i] && !initial)warn(i);
        }
        chosen[i]=requested && !blocked[i];
        if(!initial && was==chosen[i] && !check)continue;
        dirty[i]=changed=true;
        // A trial and its one-run penalty belong to the profile that armed them.
        const bool changedOwner=current.profile!=profile && (module==SuperSpeed||module==DontStopDriving);
        if(!initial && was && (!chosen[i] || changedOwner))fun::disableModule(module);
    }
    current=next;
    // The existing switches are views of the selected profile, never a
    // second gate. Restore both even after a lock or stale-profile failure.
    ui::settings.favoritesWheel=chosen[FavoritesWheel];
    if(initial || dirty[FavoritesWheel])mx::cancelWheel();
    if(!changed)return;
    for(auto& page:pages)page.sync();
    if(initial || dirty[SuperSpeed] || dirty[DontStopDriving] ||
       std::any_of(dirty,dirty+FavoritesWheel,[](bool b){return b;}))filter(funId,allFun);
    if(initial||dirty[Chaos])filter(quickId,allQuick);
    if(initial)return;
    const int view=ui::currentMenu();
    if(view<0)return;
    // Rebuild any visible shortcut copies as well. A hidden page will be
    // rebuilt by ui::open or ui::pop before it can process another input.
    const auto module=pageGroup(ui::get(view).image);
    if(module!=Count&&dirty[module])return ui::refresh();
    for(int i=0;i<Count;++i)if(view==details[i]&&dirty[i])return ui::refresh();
    mx::refreshModuleShortcuts();
}
void commit(bool ok,int retry=-1){
    apply(mango_manager_store::load(),false,ok?retry:-1);
    if(!ok)util::notify("%s",text().failed);
}
// Companion and ASI agree on a closed set of destinations. The companion
// cannot supply a path or a command to execute in the game.
constexpr DWORD returnLocal=0x4D100u,returnKit=0x4D101u,returnModule=0x4D110u;
// Manager can remove individual creations. Check the cached libraries only
// at the two process boundaries, including an ordinary close or a crash.
struct CreationFile {
    const wchar_t* name;
    WIN32_FILE_ATTRIBUTE_DATA before{};
    WIN32_FILE_ATTRIBUTE_DATA read()const{
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if(!GetFileAttributesExW((util::dataDir()+name).c_str(),GetFileExInfoStandard,&data))return {};
        return data;
    }
    bool changed()const{
        const auto after=read();
        return after.dwFileAttributes!=before.dwFileAttributes ||
               after.nFileSizeHigh!=before.nFileSizeHigh || after.nFileSizeLow!=before.nFileSizeLow ||
               CompareFileTime(&after.ftLastWriteTime,&before.ftLastWriteTime)!=0;
    }
};
struct Session {
    HANDLE process=nullptr;
    HWND owner=nullptr;
    ULONGLONG pendingUntil=0;
    CreationFile guns{L"loadouts.txt"},slots{L"vehicles_saved.ini"},favorites{L"vehicle_favorites.ini"},themes{L"themes"};
    void snapshot(){
        for(auto file:{&guns,&slots,&favorites,&themes})file->before=file->read();
    }
    void refresh(){
        if(guns.changed())weapons::reloadSavedLoadouts();
        vsaved::afterManager(slots.changed(),favorites.changed());
        if(themes.changed())ui::reloadThemes();
    }
    ~Session(){if(process)CloseHandle(process);}
} session;
bool regular(const std::wstring& path,bool folder){
    DWORD f=GetFileAttributesW(path.c_str());
    return f!=INVALID_FILE_ATTRIBUTES && !(f & (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))
        && ((f & FILE_ATTRIBUTE_DIRECTORY)!=0)==folder;
}
bool companion(std::wstring& folder,std::wstring& exe){
    auto mods=util::moduleDir();
    // Loaders can return a drive-qualified extended path or mixed separators.
    // Accept only the sibling of this ASI's own mods directory.
    std::replace(mods.begin(),mods.end(),L'/',L'\\');
    if(mods.rfind(L"\\\\?\\",0)==0 && mods.size()>6 && mods[5]==L':')mods.erase(0,4);
    if(mods.size()<9 || mods[1]!=L':' || mods[2]!=L'\\' || _wcsicmp(mods.c_str()+mods.size()-6,L"\\mods\\"))return false;
    const auto drive=GetDriveTypeW(mods.substr(0,3).c_str());
    if(drive!=DRIVE_FIXED && drive!=DRIVE_REMOVABLE)return false;
    for(size_t n=3;(n=mods.find(L'\\',n))!=mods.npos;++n)
        if(!regular(mods.substr(0,n),true))return false;
    folder=mods.substr(0,mods.size()-5)+L"Mango Manager";
    exe=folder+L"\\MangoManager.exe";
    return regular(folder,true)&&regular(exe,false);
}
} // namespace
static bool hasOwnPage(int id){
    return id==Nextbots||id==Playground||id==SuperSpeed||id==DontStopDriving;
}
void inGameControls(int id){
    if(id<0 || id>=Count || !require(Module(id)))return;
    if(hasOwnPage(id)){
        for(const auto& row:ui::get(funId).items){
            if(group(row.key)==id && row.target>=0){ui::push(row.target);return;}
        }
        return;
    }
    ui::push(details[id]);
}
namespace {
void finishOverlay(DWORD code){
    if(code!=returnLocal && (code<returnModule||code>=returnModule+Count)){
        util::log("Manager overlay exited with code %lu",code);
        const auto issue=mango_health::overlayExit(code);
        util::notify("%s",issue==mango_health::Issue::None ? text().unavailable :
                     mango_health::message(issue,i18n::language()));
        return;
    }
    ui::open();
    if(code==returnLocal){
        ui::push(workshopId);
        for(const auto& item:ui::get(workshopId).items)
            if(item.key=="Local Packs"&&item.target>=0){ui::push(item.target);return;}
        return;
    }
    inGameControls(int(code-returnModule));
}
void tryOverlay(){
    std::wstring folder,exe;
    if(!companion(folder,exe)){
        session.pendingUntil=0;
        util::log("Manager overlay: expected Mango Manager beside mods (%s)",util::toUtf8(util::moduleDir()).c_str());
        util::notify("%s",text().missing);
        return;
    }
    const HWND owner=GetForegroundWindow();
    DWORD pid=0;
    RECT rect{};
    if(!owner || !GetWindowThreadProcessId(owner,&pid) || pid!=GetCurrentProcessId() ||
       !IsWindowVisible(owner) || IsIconic(owner) || !GetClientRect(owner,&rect) ||
       rect.right<320 || rect.bottom<240){
        // A transient focus handover should not change the destination.
        // Never start the companion on top of a different application's window.
        if(GetTickCount64()<session.pendingUntil)return;
        session.pendingUntil=0;
        util::log("Manager overlay: game window is not active");
        util::notify("%s",text().unavailable);
        return;
    }
    session.pendingUntil=0;
    std::wstring command=L"\""+exe+L"\" --overlay "+std::to_wstring(pid)+L" "+
                         std::to_wstring(reinterpret_cast<uintptr_t>(owner));
    if(game::originalCharacter()==0xD058819Fu)command+=L" Lucia";
    STARTUPINFOW start{};
    start.cb=sizeof(start);
    PROCESS_INFORMATION proc{};
    session.snapshot();
    if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,folder.c_str(),&start,&proc)){
        const DWORD error=GetLastError();
        util::log("Manager overlay could not start (%lu)",error);
        const bool damaged=error==ERROR_BAD_EXE_FORMAT || error==ERROR_MOD_NOT_FOUND ||
                           error==ERROR_FILE_NOT_FOUND || error==ERROR_DLL_NOT_FOUND;
        util::notify("%s",damaged ? mango_health::message(mango_health::Issue::ManagerFiles,i18n::language())
                                 : text().unavailable);
        return;
    }
    CloseHandle(proc.hThread);
    session.process=proc.hProcess;
    session.owner=owner;
    AllowSetForegroundWindow(proc.dwProcessId);
    mx::cancelWheel();
    ui::close();
    util::log("Manager overlay: started pid=%lu",proc.dwProcessId);
}
void openOverlay(){
    if(overlayOpen())return;
    session.pendingUntil=GetTickCount64()+900;
    tryOverlay();
}
} // namespace
// The title still advances by a fraction of a millisecond on every frame
// at time scale zero. On VODKA the game window and the companion both have
// their own message pumps. Idle only between completed gameplay frames, and
// wake immediately on companion exit (including crashes). Never wait on the
// window thread or stop the native script scheduler with SET_GAME_PAUSED.
void idleBehindOverlay(){
    if(!session.process || !session.owner || ui::layer()!=ui::Layer::Vodka || jobs::busy())return;
    DWORD pid=0;
    const DWORD thread=GetWindowThreadProcessId(session.owner,&pid);
    if(!thread || thread==GetCurrentThreadId() || pid!=GetCurrentProcessId())return;
    DWORD active=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&active);
    if(active!=pid && active!=GetProcessId(session.process))return;
    // Bounded even if the Manager stops responding. Give the engine a
    // regular chance to service streaming, shutdown and plugin reloads.
    WaitForSingleObject(session.process,1200);
}
bool overlayRunning(){return session.process!=nullptr;}
bool overlayOpen(){return overlayRunning() || session.pendingUntil!=0;}
bool hasWheelProfile(){return funId>=0 && current.hasWheel;}
bool wheelSetting(bool legacy){
    // Keyboard and controller assignments have already passed validation.
    // Never let an old preference override a choice made in Mango Manager.
    if(hasWheelProfile())return enabled(FavoritesWheel);
    mango_manager_store::storage::legacyWheel=legacy;
    return legacy;
}
void setWheelEnabled(bool active){
    if(funId<0){ui::settings.favoritesWheel=active;return;}
    if(enabled(FavoritesWheel)==active){
        ui::settings.favoritesWheel=active;
        return;
    }
    commit(mango_manager_store::setModule(current.profile,FavoritesWheel,active),FavoritesWheel);
}
bool enabled(Module module){
    return module>=Nextbots && module<Count && current.enabled[current.profile][module] && !blocked[module];
}
bool addDisabledShortcut(ui::Menu& menu,const std::string& page,const std::string& key){
    if(funId<0)return false;
    const auto module=group(key);
    const bool disabled=module!=Count&&!enabled(module)&&page==ui::pageName(funId);
    if(!disabled && std::none_of(pages.begin(),pages.end(),[&](const ManagedPage& p){
        return p.parked && page==ui::pageName(p.id);
    }))return false;
    managerAction(menu,key,text().off);
    return true;
}
bool require(Module module){
    if(enabled(module))return true;
    if(module>=Nextbots && module<Count && blocked[module])warn(module);
    else util::notify("%s",text().off);
    return false;
}
void build(int funPage,int quickPage,int workshopPage){
    funId=funPage;quickId=quickPage;workshopId=workshopPage;
    allFun=ui::get(funId).items;
    allQuick=ui::get(quickId).items;
    pages.clear();
    for(int id=0;id<ui::menuCount();++id){
        const auto module=pageGroup(ui::get(id).image);
        if(module!=Count)pages.push_back({id,module,false,{},{}});
    }
    for(int i=0;i<Count;++i){
        if(hasOwnPage(i)){details[i]=-1;continue;}
        details[i]=ui::create(names[i]);
        auto& page=ui::get(details[i]);
        page.remember=false;
        page.rebuild=[i](ui::Menu& m){
            if(!enabled(Module(i))){managerAction(m,"Mango Manager",text().off);return;}
            if(i==FavoritesWheel){
                for(auto& row:ui::get(quickId).items){
                    if(row.key!="Favorites" && row.key!="Quick Equip" && row.key!="Pin an Option")continue;
                    m.items.push_back(row);
                    m.items.back().quickOrigin=quickId;
                }
                m.action("Hotkeys","Ctrl+P pins a row. Hold Alt+X and use arrows. Set a controller shortcut in Hotkeys.",
                         []{settingsm::rebindHotkey(ui::Hotkey::FavoritesWheel);})
                 .val([]{return settingsm::hotkeyValue(ui::Hotkey::FavoritesWheel);})
                 .right([]{settingsm::clearHotkey(ui::Hotkey::FavoritesWheel);},"Clear Hotkey").noSave();
                return;
            }
            for(auto& row:ui::get(funId).items){
                if(group(row.key)!=i)continue;
                m.items.push_back(row);
                m.items.back().quickOrigin=funId;
            }
        };
    }
    auto initial=mango_manager_store::load();
    // Persist a previously opted-in wheel once, so older hotkey-only
    // installations agree with the desktop even on the first profile change.
    if(!initial.hasWheel && initial.enabled[initial.profile][FavoritesWheel] &&
       mango_manager_store::setModule(initial.profile,FavoritesWheel,true))
        initial=mango_manager_store::load();
    apply(initial,true);
    pollAt=-1;
}
void addHomeLink(ui::Menu& home){
    managerAction(home,"Mango Manager",text().summary);
}
void tick(double now){
    if(session.pendingUntil)tryOverlay();
    DWORD code=0,pid=0;
    if(session.process && WaitForSingleObject(session.process,0)!=WAIT_TIMEOUT){
        pid=GetProcessId(session.process);
        if(!GetExitCodeProcess(session.process,&code))code=DWORD(-1);
        CloseHandle(session.process);
        session.process=nullptr;
        session.owner=nullptr;
        session.refresh();
        pollAt=-1;
    }
    if(funId<0||now<pollAt)return;
    pollAt=now+1.;
    // Keep hot reload without parsing the same file every second. Never
    // skip a Manager reply. Also refresh periodically for timestamp-preserving
    // edits and on read failure so the previous state remains recoverable.
    // Both clients replace manager.ini atomically. Two toggles can have the
    // same size and timestamps, especially on a VM. Compare file IDs too.
    static BY_HANDLE_FILE_INFORMATION prev{};
    static double forceRead=0;
    BY_HANDLE_FILE_INFORMATION meta{};
    auto dir=util::dataDir();
    bool known=false;
    if(!dir.empty()){
        mango_manager_store::storage::File file{CreateFileW((dir+L"manager.ini").c_str(),
            FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
        known=file.h!=INVALID_HANDLE_VALUE && GetFileInformationByHandle(file.h,&meta)
            && !(meta.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))
            && (meta.nFileIndexLow || meta.nFileIndexHigh);
    }
    if(!pid && !code && known && now<forceRead && mango_manager_store::storage::valid &&
       meta.dwVolumeSerialNumber==prev.dwVolumeSerialNumber &&
       meta.nFileIndexHigh==prev.nFileIndexHigh && meta.nFileIndexLow==prev.nFileIndexLow &&
       meta.nFileSizeLow==prev.nFileSizeLow && meta.nFileSizeHigh==prev.nFileSizeHigh &&
       CompareFileTime(&meta.ftLastWriteTime,&prev.ftLastWriteTime)==0 &&
       CompareFileTime(&meta.ftCreationTime,&prev.ftCreationTime)==0)return;
    prev=meta;
    forceRead=now+12.;
    apply(mango_manager_store::load(),false);
    if(code==returnKit && pid)mx::playOverlayKit(pid);
    else if(pid && (code==mango_studio::result || (code>=mango_studio::view && code<mango_studio::view+4))){
        bool accepted=code==mango_studio::result?mango_studio::consume(pid):mango_studio::open(code);
        if(!accepted)util::notify("Studio unavailable. Check your character and game version.");
    }else if(code)finishOverlay(code);
}
}
