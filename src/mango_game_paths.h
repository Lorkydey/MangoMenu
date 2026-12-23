#pragma once
// Local launch paths for the preview hook and standalone cache builder.
// Only named candidates and their first four parents are considered.
#include "mango_ports.h"
#include <cwchar>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace mango_game_paths {
namespace fs = std::filesystem;
using Family = mango_ports::Family;

struct Launch {
    std::vector<std::wstring> args; // without argv[0]
    fs::path module, host, cwd;    // directories
};

inline bool title(const fs::path& path) {
    return _wcsicmp(path.filename().c_str(), L"game_scarlett_master.exe") == 0;
}

inline bool drivePath(const fs::path& path) {
    const auto& s = path.native();
    return s.size() >= 3 && s[1] == L':' && (s[2] == L'\\' || s[2] == L'/') &&
        ((s[0] >= L'A' && s[0] <= L'Z') || (s[0] >= L'a' && s[0] <= L'z')) &&
        s.find(L':',2) == std::wstring::npos;
}

inline fs::path normalize(fs::path p, const fs::path& cwd) {
    if (p.empty()) return {};
    if (!drivePath(p)) {
        // Never expand a UNC/device path or an ambient drive-relative path.
        const auto& s = p.native();
        if (p.has_root_name() || s.find(L':') != std::wstring::npos ||
            (s.size() >= 2 && s.find_first_not_of(L"/\\") >= 2) || !drivePath(cwd)) return {};
        p = cwd / p;
    }
    if (!drivePath(p)) return {};
    p = p.lexically_normal();
    if (p != p.root_path() && p.filename().empty()) p = p.parent_path();
    if (title(p)) p = p.parent_path();
    return p;
}

// Inspect parents first, so querying a later component cannot follow an
// earlier junction. The two archives themselves must be plain files.
template<class LocalDrive, class Plain>
bool localPair(const fs::path& folder, LocalDrive local, Plain plain) {
    if (!drivePath(folder) || !local(folder.root_path())) return false;
    auto dir = folder.root_path();
    for (const auto& part : folder.relative_path()) {
        dir /= part;
        if (!plain(dir,true)) return false;
    }
    return plain(dir/L"levels.rpf",false) && plain(dir/L"data.rpf",false);
}

template<class Environment, class Match>
fs::path find(const Launch& launch, Family family, Environment env, Match matches,
              const wchar_t* hostGameDir = nullptr) {
    std::vector<fs::path> roots;
    const auto& args = launch.args;
    for (size_t i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        auto equal = arg.find(L'=');
        auto option = arg.substr(0,equal);
        if (option == L"--game-dir" || option == L"--game-path" || option == L"--game" || option == L"--title") {
            if (equal != arg.npos) roots.emplace_back(arg.substr(equal+1));
            else if (i+1 < args.size() && args[i+1].rfind(L"--",0)!=0) roots.emplace_back(args[++i]);
        }
        else if (!arg.empty() && arg.front() != L'-' &&
                 (title(arg) || (i && args[i-1] == L"run") || args.size() == 1))
            roots.emplace_back(arg); // includes dragging a folder onto the cache tool
    }
    auto add = [&](const wchar_t* key) {
        auto value = env(key);
        if (value.size() >= 2 && value.front() == L'"' && value.back() == L'"')
            value = value.substr(1,value.size()-2);
        if (!value.empty()) roots.emplace_back(value);
    };
    add(L"MANGO_GAME_DIR");
    if (hostGameDir) add(hostGameDir);
    // Both names are used in the LARP family. Prefer the actual host's.
    switch (family) {
    case Family::Vodka: add(L"VODKA_GAME_DIR"); add(L"LARP_GAME_DIR"); break;
    case Family::Larp: add(L"LARP_GAME_DIR"); add(L"VODKA_GAME_DIR"); break;
    case Family::Darner: add(L"DARNER_GAME_DIR"); break;
    case Family::Victory: add(L"VICTORY_GAME_DIR"); break;
    default: break;
    }
    roots.push_back(launch.module);
    roots.push_back(launch.host);
    roots.push_back(launch.cwd);
    if (family == Family::Generic) {
        add(L"LARP_GAME_DIR"); add(L"VODKA_GAME_DIR");
        add(L"DARNER_GAME_DIR"); add(L"VICTORY_GAME_DIR");
    }
    std::set<fs::path> tried;
    for (const auto& raw : roots) {
        auto p = normalize(raw,launch.cwd);
        for (int i = 0; i < 5 && !p.empty(); ++i,p=p.parent_path()) {
            if (tried.insert(p).second && matches(p)) return p;
            if (p == p.root_path()) break;
        }
    }
    return {};
}
} // namespace mango_game_paths
