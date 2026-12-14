// Network and file replacement live in a separate, unprivileged helper.
// The game thread only polls a short result. Nothing waits on the game fiber.
#include "kerosene.h"
#include <fstream>
namespace updates {
namespace {
State phase=State::Unknown;
bool startup=false, automatic=false, attempted=false;
double nextPoll=0, nextRequest=0;
std::string latest;
HANDLE child=nullptr;
std::wstring result;
bool installing=false;
void finish(State s) {
    if(child) CloseHandle(child);
    child=nullptr;
    phase=s;
}
void start(bool install) {
    if(child || phase==State::Ready) return;
    if(util::now()<nextRequest){ util::notify("Wait a moment");return; }
    nextRequest=util::now()+5;
    std::wstring dir=util::dataDir();
    std::wstring exe=dir+L"MangoUpdate.exe";
    std::wstring cmd=L"\""+exe+L"\" "+(install?L"install ":L"check ")+
        util::toWide("v" MANGO_VERSION)+L" "+std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW si{}; si.cb=sizeof(si);
    PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                       nullptr,dir.c_str(),&si,&pi)){
        phase=State::Error;util::notify("Updater unavailable");return;
    }
    CloseHandle(pi.hThread);
    child=pi.hProcess;
    result=dir+L"updates\\result-"+std::to_wstring(pi.dwProcessId)+L".txt";
    installing=install;
    phase=State::Checking;
    attempted=true;
}
} // namespace
bool& enabled(){return startup;}
bool& autoInstall(){return automatic;}
State state(){return phase;}
std::string latestText(){return latest;}
void checkNow(){start(false);}
void install(){
    if (phase!=State::Outdated){util::notify("Check for updates first");return;}
    start(true);
}
void tick(double now) {
    if(!attempted && startup && now>5) {attempted=true;start(automatic);}
    if(!child || now<nextPoll) return;
    nextPoll=now+.4;
    const bool done=WaitForSingleObject(child,0)==WAIT_OBJECT_0;
    if(!done && !installing) return;
    std::string action,tag;
    {
        std::ifstream in(result);
        if(!in && !done) return;
        in.width(12);in>>action;in.width(42);in>>tag;
    }
    DeleteFileW(result.c_str());
    if(tag.empty() || tag[0]!='v' || tag.find_first_not_of("v0123456789.-alphabetrc")!=tag.npos){
        finish(State::Error);return;
    }
    latest=tag;
    if(action=="ready" && installing) {
        finish(State::Ready);util::notify("Mango %s installs on exit",latest.c_str());
    } else if(action=="current") finish(State::UpToDate);
    else if(action=="new") {
        nextRequest=0;
        finish(State::Outdated);util::notify("Mango %s available",latest.c_str());
    } else finish(State::Error);
}
std::string status() {
    switch(phase) {
    case State::Ready: return "On exit";
    case State::Checking: return installing?"Preparing...":"Checking...";
    case State::Outdated: return "Available";
    case State::UpToDate: return "Up to date";
    case State::Error: return "Check failed";
    default: return "Not checked";
    }
}
} // namespace updates
