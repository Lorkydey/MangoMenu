#pragma once
#include <windows.h>
#include <filesystem>
#include <string>

// Both the preview worker and the menu can be first to read the settings.
// Only the menu creates files. An existing user file always wins.
namespace mango_settings {
namespace fs = std::filesystem;
inline bool missing(const fs::path& file) {
    return GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND;
}
inline bool regular(const fs::path& file) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    return GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &data) &&
           !(data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
           (data.nFileSizeHigh || data.nFileSizeLow);
}
inline fs::path recovery(const fs::path& file) {
    return file.parent_path().parent_path() / (L"MangoMenu." + file.stem().wstring() + L".bak");
}
inline fs::path source(const fs::path& assets) {
    auto active = assets / L"settings.ini";
    if (!missing(active)) return active;
    auto saved = recovery(active);
    return regular(saved) ? saved : assets / L"settings.default.ini";
}
inline bool copyAtomic(const fs::path& from, const fs::path& to, bool replace) {
    const auto temp = to.wstring() + L"." + std::to_wstring(GetCurrentProcessId()) + L"." +
                      std::to_wstring(GetCurrentThreadId()) + L"." + std::to_wstring(GetTickCount64()) + L".tmp";
    if (!CopyFileW(from.c_str(), temp.c_str(), TRUE)) return false;
    SetFileAttributesW(temp.c_str(), FILE_ATTRIBUTE_NORMAL);
    if (MoveFileExW(temp.c_str(), to.c_str(), replace ? MOVEFILE_REPLACE_EXISTING : 0)) return true;
    DeleteFileW(temp.c_str());
    return false;
}
inline void backup(const fs::path& file) {
    if ((file.filename() != L"settings.ini" && file.filename() != L"hair.ini") ||
        file.parent_path().filename() != L"MangoMenu" || !regular(file)) return;
    const auto saved = recovery(file);
    if (missing(saved) || regular(saved)) copyAtomic(file, saved, true);
}
inline void prepare(const fs::path& assets) {
    for (const auto* name : {L"settings.ini", L"hair.ini"}) {
        const auto active = assets / name;
        if (missing(active)) {
            const auto prior = active.filename() == L"hair.ini" ? recovery(active) : source(assets);
            if (regular(prior)) copyAtomic(prior, active, false);
        }
        backup(active);
    }
}
} // namespace mango_settings
