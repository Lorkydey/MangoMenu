// Script-fiber coordinator. No media or native handles go into persistent settings.
#include "kerosene.h"
#include "mango_nextbots.h"
#include "mango_next_profiles.h"
#include "mango_next_draw.h"
#include "mango_next_chase.h"
#include "mango_next_audio.h"
#include <shellapi.h>
#pragma comment(lib,"shell32.lib")

namespace nextbots {
namespace {
struct Options {
    bool on=false, lethal=true;
    int index=0, count=1, speed=13, volume=90, style=0, interval=6;
    float height=2.4f;
} cfg;

std::vector<Profile> catalog;
std::wstring loadedClip,lastImage;
std::minstd_rand rng;
Voice voice;
double emptySince=-1;
Ped player{}, talking{};
double panAt=0;
double lastHit=-100;
bool testing=false, warned=false;
bool suspended=false, warnedSpawn=false;

std::wstring folder(){ return util::dataDir()+L"Nextbots"; }
void scan(){
    std::wstring name=std::move(lastImage);
    if (size_t(cfg.index)<catalog.size()) name=catalog[cfg.index].image;
    catalog.clear();
    const auto path=folder();
    CreateDirectoryW(path.c_str(),nullptr);
    profiles::scan(path,catalog);
    // Always include a playable example, even with no personal media installed.
    catalog.push_back({L"Mango",util::dataDir()+L"mangologo.png",util::dataDir()+L"nextbot-intro.wav"});
    cfg.index=0;
    for (size_t i=0;i<catalog.size();++i)
        if (profiles::same(catalog[i].image,name)) cfg.index=int(i);
}

bool readVoice(bool notify){
    const auto& file=catalog[cfg.index].clip;
    if (!file.empty() && file==loadedClip && audio::ready()) return true;
    loadedClip.clear();
    audio::reset();
    if (file.empty()) {
        util::log("Nextbots: no matching audio for profile %d",cfg.index);
        if (notify) util::notify("No matching voice clip");
        return false;
    }
    if (!audio::load(file)){
        util::log("Nextbots: voice decode failed at %s (0x%08lX)",audio::status(),audio::result());
        util::notify("Could not read the voice clip");
        return false;
    }
    loadedClip=file;
    return true;
}

bool say(float gain,float pan,bool intro=false){
    if (gain<=0 || !audio::ready()) return false;
    // Let the first line be intelligible. Respect a manually chosen pitch.
    const int pitch=intro && !cfg.style ? 0 : voice.variant(cfg.style,rng());
    if (audio::play(gain,pan,pitch)){
        if (intro || warned) util::log("Nextbots: voice started, volume %.0f%%",gain*100.f);
        warned=false;
        return true;
    }
    if (!warned){
        util::log("Nextbots: voice failed at %s (0x%08lX)",audio::status(),audio::result());
        warned=true;
        util::notify("Nextbots audio output unavailable");
    }
    return false;
}
void preview(){
    if (catalog.empty()) scan();
    if (!cfg.volume){util::notify("Voice volume is zero");return;}
    if (!readVoice(true)) return;
    talking={};
    testing=say(cfg.volume*.01f,0);
}

bool gameplayView(){
    return CAM::IS_GAMEPLAY_CAM_RENDERING() ||
        (game::nativeOk(0x46F61F889670BA90ull) && CAM::IS_AIM_CAM_ACTIVE()) ||
        (game::nativeOk(0xB4913DED09CECB3Aull) && CAM::IS_FIRST_PERSON_AIM_CAM_ACTIVE());
}
void start(){
    if (catalog.empty()) scan();
    const auto me=game::me();
    if (!game::exists(me)||ENTITY::IS_ENTITY_DEAD(me)||teleport::busy()||
        !gameplayView()||freecam::active()||noclip::active()){
        stop();util::notify("Return to gameplay");return;
    }
    if (!chase::supported()||!game::nativeOk(0xC22B06F181160A27ull)){
        stop();util::notify("Nextbots unavailable on this build");return;
    }
    if (!visual::load(catalog[cfg.index].image)){
        stop();util::notify("Cannot load this Nextbot image");return;
    }
    audio::stop();
    testing=false;
    readVoice(true);
    player=me;
    talking={};
    lastHit=-100;
    voice=Voice{};
    emptySince=util::now();
    suspended=warnedSpawn=false;
    cfg.on=true;
    ui::close();
    // Don't wait for the ped streaming job or the first clear line of sight.
    // Finish this cue even if the player turns away from the first spawn.
    testing=say(cfg.volume*.01f,0,true);
    if (testing) voice.cue(emptySince,0,false,cfg.interval);
    util::log("Nextbots: chase requested, profile %d, voice %s, volume %d",cfg.index,
              audio::ready() ? "ready" : "missing",cfg.volume);
}
void reload(){
    stop();
    scan();
    ui::refresh();
    util::notify("Nextbots reloaded");
}
void openFolder(){
    const auto path=folder();
    CreateDirectoryW(path.c_str(),nullptr);
    if (!profiles::realFolder(path) ||
        reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
        util::notify("Cannot open the Nextbots folder");
}

void buildRows(ui::Menu& m){
    if (catalog.empty()) scan();
    std::vector<std::string> names;
    for (const auto& bot:catalog) names.push_back(util::toUtf8(bot.name));
    m.toggle("Start Chase",&cfg.on,"Run or drive away. Turn this off to remove the pack.",[]{
        if (cfg.on) start(); else stop();
    }).noSave()
     .list("Nextbot",&cfg.index,std::move(names),"Switching bots stops the chase. Press Enter to start.",stop)
        .onEnter(start).noSave()
     .integer("Pack Size",&cfg.count,1,5,1,"%d","How many bots hunt you at once.")
     .integer("Chase Speed",&cfg.speed,5,28,1,"%d m/s","Base speed on foot. Automatically matches your vehicle and speeds up to catch you.");
    if (!chase::objectMode())
        m.real("Sprite Height",&cfg.height,1.0f,5.f,.1f,"%.1f m","Size of the image in the world.");
    m.toggle("Deadly Touch",&cfg.lethal,"Off for knockback only, even in a car.")
     .list("Voice Style",&cfg.style,{"Shuffle","Original","Rising","Falling","Squeaky","Deep","Wobble"},
           "Shuffle cycles through five different pitch curves.").onEnter(preview)
     .integer("Voice Volume",&cfg.volume,0,100,5,"%d%%","The closest bot is louder.",[]{if (!cfg.volume) audio::stop();})
     .integer("Voice Interval",&cfg.interval,3,20,1,"%d s","Shorter gaps up close. Hits can trigger a new line.")
     .action("Test Voice","Play a sample without starting the chase.",preview)
        .val([]{return catalog[cfg.index].clip.empty()?i18n::tr("Silent"):std::string{};})
     .action("Open Nextbots Folder","Add a PNG or JPG and a matching audio file, then reload.",openFolder)
     .action("Reload Nextbots","Stop the chase and rescan your files.",reload)
     .info("Custom Nextbots","Use the same name, like Bob.png and Bob.mp3. WAV, M4A and FLAC work too.");
}
} // namespace

int build(){
    const int page=ui::create("Nextbots","mx_nextbots");
    auto& m=ui::get(page);
    m.remember=false;
    m.rebuild=buildRows;
    rng.seed(unsigned(GetTickCount64()));
    return page;
}
bool active(){return cfg.on;}
static void endChase(bool letLineFinish){
    cfg.on=false;
    suspended=warnedSpawn=false;
    testing=letLineFinish && audio::playing();
    warned=false;
    emptySince=-1;
    player={};
    talking={};
    chase::clear();
    visual::reset();
    if (!testing) audio::reset();
    loadedClip.clear();
}
void stop(){endChase(false);}
void unload(){
    stop();
    if(size_t(cfg.index)<catalog.size())lastImage=catalog[cfg.index].image;
    std::vector<Profile>().swap(catalog);
    cfg.index=0;
}
bool hasImage(){
    const auto logo=util::dataDir()+L"mangologo.png";
    WIN32_FILE_ATTRIBUTE_DATA attrs{};
    if(GetFileAttributesExW(logo.c_str(),GetFileExInfoStandard,&attrs) &&
       !(attrs.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
       !attrs.nFileSizeHigh && attrs.nFileSizeLow>8)return true;
    std::vector<Profile> custom;
    profiles::scan(folder(),custom);
    return !custom.empty();
}

void tick(double now){
    if (testing && !audio::playing()){
        testing=false;
        if (!cfg.on) audio::reset();
    }
    if (!cfg.on) return;
    if (player==game::me() && game::exists(player) && ENTITY::IS_ENTITY_DEAD(player)){
        // A final taunt must survive the frame after a lethal tag.
        endChase(now-lastHit<.75);
        return;
    }
    if (player!=game::me() || !game::exists(player) || freecam::active() || noclip::active()){
        stop();
        return;
    }
    // Let scripted cameras and fast travel finish without attacks. Keep
    // the profile loaded and reacquire from the new scene on return.
    if (teleport::busy() || !gameplayView()){
        if (!suspended){
            suspended=true;
            chase::clear();
            visual::draw(nullptr,0,cfg.height,now);
            audio::stop();
            testing=false;
            talking={};
            emptySince=-1;
        }
        return;
    }
    if (suspended){
        suspended=false;
        voice.due=now+1;
        lastHit=-100;
    }
    const int hits=chase::impacts();
    chase::tick(now,cfg.count,float(cfg.speed),cfg.lethal);
    if (hits!=chase::impacts()) lastHit=now;
    const int n=chase::size();
    if (!n){
        if (talking.valid()){audio::stop();talking={};}
        if (emptySince<0){
            visual::draw(nullptr,0,cfg.height,now);
            emptySince=now;
        }
        if (!warnedSpawn && now-emptySince>18.){
            warnedSpawn=true;
            util::notify("No safe spawn found. Try an open street.");
        }
        return;
    }
    if (emptySince>=0) util::log("Nextbots: %d pursuer(s) in world after %.2f s",n,now-emptySince);
    warnedSpawn=false;
    emptySince=-1;
    Ped pack[5]{};
    for (int i=0;i<n;++i) pack[i]=chase::bot(i);
    visual::draw(pack,n,cfg.height,now);
    if (!cfg.volume || !audio::ready() || testing) return;
    const bool impact=hits!=chase::impacts();
    if (talking.valid() && now>=panAt){
        panAt=now+.04;
        if (!audio::playing()) talking={};
        else if (std::find(pack,pack+n,talking)==pack+n || !game::exists(talking)){
            audio::stop();talking={};
        }else{
            const float distance=game::dist(game::coords(player),game::coords(talking));
            audio::position(Voice::gain(cfg.volume,distance),.70f*visual::pan(talking));
        }
    }
    if (!impact && (now<voice.due || audio::playing())) return;
    const auto center=game::coords(player);
    float nearest=10000;
    Ped speaker{};
    for (int i=0;i<n;++i){
        if (!game::exists(pack[i])) continue;
        const float d=game::dist(game::coords(pack[i]),center);
        if (d<nearest){nearest=d;speaker=pack[i];}
    }
    if (speaker.valid() && voice.cue(now,nearest,impact,cfg.interval)){
        talking=speaker;
        panAt=now+.04;
        say(Voice::gain(cfg.volume,nearest),.70f*visual::pan(speaker));
    }
}
} // namespace nextbots
