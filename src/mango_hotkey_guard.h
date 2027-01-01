#pragma once
#include "kerosene.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

// Darner's host shortcuts cannot be shared. A key mapped to a game action
// is only a warning: intentional bindings with modifiers must stay usable.
namespace mango_keys {
inline bool extended() {
    static const bool enabled=[] {
        wchar_t value[4]{};
        return GetEnvironmentVariableW(L"DARNER_MANGO_KEYS",value,4)==1 && value[0]==L'1';
    }();
    return ui::underDarner() && enabled;
}

inline const char* darnerAction(int vk) {
    if (vk==VK_F9) return "Darner FPS";
    if (vk==VK_F1) return "darner's settings menu";
    if (extended()) {
        switch(vk) {
        case VK_F5: return "Darner (Force On-Foot)";
        case VK_F6: return "Darner (Cursor)";
        case VK_F7: return "Darner (View)";
        case VK_F8: return "Darner (Vehicle Auto-Center)";
        case VK_F10: return "darner's settings menu";
        case VK_F12: return "Darner (Screenshot)";
        case VK_OEM_4: case VK_OEM_6: return "Darner (Aim Sensitivity)";
        }
    } else {
        switch(vk) {
        case VK_F2: return "darner's what-limits-fps line";
        case VK_F3: return "darner's stats panel";
        case VK_F7: return "darner's hard GPU flush";
        case VK_F8: return "darner's soft GPU flush";
        }
    }
    return nullptr;
}

using GameKeys=std::array<std::string,256>;
inline GameKeys commands{};
inline const std::string& gameAction(int vk) {
    return commands[vk>0 && vk<256 ? vk : 0];
}

inline GameKeys parse(std::istream& in) {
    static const char* const names[]={
        "Headlights","QuickThrow","SwitchShoulder","Dive","VehicleAim","Horn","Handbrake",
        "AircraftYawLeft","AircraftYawRight","AircraftPitchForward","AircraftPitchBack",
        "AircraftGear","Focus","RightStickMouse","MoveUp","MoveDown","MoveLeft","MoveRight",
        "Sprint","RT","LT","A","B","X","Y","LB","RB","LS","RS","Menu","View","DpadUp",
        "DpadDown","DpadLeft","DpadRight","LookUp","LookDown","LookLeft","LookRight"
    };
    // Only actual inputs. Numbers like NativeAim=1 must never claim a key.
    std::map<std::string,std::string> assignments;
    std::string line;
    while (std::getline(in,line)) {
        if (line.compare(0,3,"\xEF\xBB\xBF")==0) line.erase(0,3);
        auto comment=line.find('#');
        if (comment!=std::string::npos) line.resize(comment);
        auto eq=line.find('=');
        if (eq==std::string::npos) continue;
        assignments[util::lower(util::trim(line.substr(0,eq)))]=line.substr(eq+1);
    }
    GameKeys result{};
    for (auto action:names) {
        const auto it=assignments.find(util::lower(action));
        if (it==assignments.end()) continue;
        std::istringstream values(it->second);
        std::string key;
        while (std::getline(values,key,',')) {
            const int vk=ui::bindKeyFromName(key);
            if (!vk || !result[vk].empty()) continue;
            result[vk]=action;
        }
    }
    return result;
}

// Never poll the file from hotkeyPressed. Read a bounded local file on settings
// load and when visiting Hotkeys, including the path selected by the launcher.
inline void refresh(bool force=false) {
    if (!ui::underDarner()) return;
    static ULONGLONG next=0;
    const auto now=GetTickCount64();
    if (!force && now<next) return;
    next=now+1500;
    namespace fs=std::filesystem;
    wchar_t file[4096]{};
    DWORD n=GetEnvironmentVariableW(L"DARNER_MNK_BINDINGS",file,DWORD(std::size(file)));
    if (n>=std::size(file)) return;
    fs::path p=n ? fs::path(file) : (fs::path(util::dataDir())/L"../../bindings.ini").lexically_normal();
    if (!p.is_absolute() || p.native().rfind(L"\\\\",0)==0 || GetDriveTypeW(p.root_path().c_str())!=DRIVE_FIXED) return;
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&a)) {
        if (GetLastError()==ERROR_FILE_NOT_FOUND || GetLastError()==ERROR_PATH_NOT_FOUND) commands={};
        return;
    }
    if ((a.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)) ||
        a.nFileSizeHigh || a.nFileSizeLow>65536) return;
    std::ifstream input(p,std::ios::binary);
    if (!input) return;
    std::string data(a.nFileSizeLow,'\0');
    if (!input.read(data.data(),data.size()) || data.find('\0')!=std::string::npos) return;
    std::istringstream lines(data);
    commands=parse(lines);
}

inline std::string warning(int vk) {
    const auto& action=gameAction(vk);
    if (action.empty()) return {};
    return util::fmt(i18n::tr("%s is also used by Darner (%s).").c_str(),ui::bindKeyName(vk).c_str(),action.c_str());
}
} // namespace mango_keys
