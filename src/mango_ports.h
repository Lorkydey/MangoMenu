#pragma once
// Shared by the Windows menu and its preview reader. A profile describes launcher
// conventions only. It never grants compatibility with a different game build.
#include <windows.h>
#include <string>
#include <string_view>

namespace mango_ports {
enum class Family { Generic, Victory, Larp, Darner, Vodka };
struct Profile {
    const char* id;
    const char* label;
    Family family;
    const wchar_t* gameDir = nullptr;
};
// Specific forks precede their parent. IDs are also valid MANGO_PORT values.
inline constexpr Profile profiles[] = {
    {"vodka-rdna", "VODKA RDNA", Family::Vodka},
    {"vodka", "VODKA", Family::Vodka},
    {"nerr", "Nerr", Family::Larp},
    {"larp-more-better", "larp-more-better", Family::Larp},
    {"larp-amd", "larp AMD", Family::Larp},
    {"larpcity", "LarpCity", Family::Larp},
    {"larp", "larp (CNF)", Family::Larp},
    {"minixs", "MiniXS", Family::Larp},
    {"bandaid", "bandaid", Family::Larp},
    {"gimzzy", "GIMZZY", Family::Larp},
    {"shadder", "SHADDER", Family::Larp},
    {"clancy", "Clancy", Family::Larp, L"CLANCY_GAME_DIR"},
    {"larpslop", "LARPSLOP", Family::Larp},
    {"dilih", "DILIH", Family::Larp, L"DILIH_GAME_DIR"},
    {"jaxe", "Jaxe", Family::Larp, L"JAXE_GAME_DIR"},
    {"sousa", "Sousa", Family::Larp, L"SOUSA_GAME_DIR"},
    {"revictory", "ReVIctory", Family::Victory, L"REVICTORY_GAME_DIR"},
    // Unknown key maps use conservative generic bindings until customized.
    {"vesper", "Vesper", Family::Generic, L"VESPER_GAME_DIR"},
    {"aura", "Aura", Family::Generic, L"AURA_GAME_DIR"},
    {"darner", "darner", Family::Darner},
    {"victory-nvidia", "VIctory NVIDIA", Family::Victory},
    {"victory", "VIctory", Family::Victory},
    {"ocean-drive", "Ocean Drive", Family::Victory},
    {"foxhound", "foxhound", Family::Victory},
    {"generic", "Generic (Windows)", Family::Generic}
};
inline const Profile* byId(std::string_view id) {
    for (const auto& profile : profiles) if (id == profile.id) return &profile;
    return nullptr;
}
inline std::string normalized(std::wstring_view s) {
    std::string result;
    result.reserve(s.size());
    for (wchar_t c : s) {
        if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
        if (c == L' ' || c == L'_' || c == L'.') c = L'-';
        result += c < 128 ? char(c) : '?';
    }
    return result;
}
// A few forks ship an unmodified executable name. Only inspect the start of
// their adjacent release notes, once per module. Never interpret the text.
inline bool heading(const std::wstring& file, std::string_view id) {
    const auto attrs = GetFileAttributesW(file.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES ||
        (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE))) return false;
    HANDLE f = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    char buffer[96];
    const bool ok = ReadFile(f,buffer,sizeof buffer,&n,nullptr) != FALSE;
    CloseHandle(f);
    if (!ok) return false;
    std::string_view line(buffer,n);
    if (line.substr(0,3) == "\xEF\xBB\xBF") line.remove_prefix(3);
    if (line.substr(0,2) == "# ") line.remove_prefix(2);
    return line.substr(0,line.find_first_of(" \t\r\n")) == id;
}
inline const Profile& detect(std::wstring_view path, std::wstring_view requested) {
    if (const auto* p = byId(normalized(requested))) return *p;
    const auto offset = path.find_last_of(L"\\/");
    auto name = path.substr(offset == path.npos ? 0 : offset + 1);
    name = name.substr(0, name.find_last_of(L'.'));
    const auto stem = normalized(name);
    auto matches = [&](std::string_view key) {
        return stem.compare(0,key.size(),key) == 0 &&
            (stem.size() == key.size() || stem[key.size()] == '-');
    };
    if (matches("oceandrive")) return *byId("ocean-drive");
    if (matches("dropitlikeitshot") || matches("larp-dilih")) return *byId("dilih");
    if (matches("larp-clancy")) return *byId("clancy");
    if (matches("larp-city")) return *byId("larpcity");
    if (matches("larp-sousa")) return *byId("sousa");
    if (matches("larp-jaxe")) return *byId("jaxe");
    if (matches("larp-gimzzy")) return *byId("gimzzy");
    if (matches("larp-znver5")) return *byId("larp-amd");
    if (matches("cnf")) return *byId("larp");
    // Some releases use the exact same larp.exe. Check only known companions,
    // never run the launcher or enumerate the user's folders.
    if ((matches("larp") || matches("vodka")) && offset != path.npos &&
        path.size() > 2 && path[1] == L':' && path[2] == L'\\' &&
        GetDriveTypeW(std::wstring(path.substr(0,3)).c_str()) != DRIVE_REMOTE) {
        const std::wstring folder(path.substr(0, offset + 1));
        auto exists = [&](const wchar_t* relative) {
            DWORD a = GetFileAttributesW((folder + relative).c_str());
            return a != INVALID_FILE_ATTRIBUTES && !(a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
        };
        if (matches("larp") && exists(L"..\\..\\Nerr Launcher.exe")) return *byId("nerr");
        if (matches("vodka") || exists(L"vodka-launcher.exe")) {
            if (matches("vodka-rdna") || heading(folder + L"README.md","vodka-rdna"))
                return *byId("vodka-rdna");
            return *byId("vodka");
        }
        if (heading(folder + L"..\\BUILD.txt","larp-more-better") ||
            heading(folder + L"..\\README.md","larp-more-better")) return *byId("larp-more-better");
    }
    for (const auto& p : profiles) if (matches(p.id)) return p;
    return *byId("generic");
}
inline const Profile& current() {
    static const Profile& active = []() -> const Profile& {
        wchar_t value[64]{};
        const DWORD count = GetEnvironmentVariableW(L"MANGO_PORT",value,64);
        std::wstring path(32768,L'\0');
        const DWORD length = GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
        path.resize(length < path.size() ? length : 0);
        return detect(path, std::wstring_view(value,count < 64 ? count : 0));
    }();
    return active;
}
inline bool is(std::string_view id) { return current().id == id; }
} // namespace mango_ports
