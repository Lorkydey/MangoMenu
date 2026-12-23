#pragma once
#include <string>
#include <string_view>

namespace releases {
enum class Status { Current, Newer, NoRelease, Invalid, Offline, RateLimited };
struct Result {
    Status status;
    std::string tag;
};
// Read-only. Only the validated tag and the check status reach the game thread.
Result select(std::string_view json, std::string_view installed);
Result check(std::string_view installed) noexcept;
std::wstring pageUrl(std::string_view tag);
bool openPage(std::string_view tag);
bool openContact(std::wstring_view url);
bool openCommunity();
}
