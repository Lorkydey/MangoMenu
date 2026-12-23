#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <winhttp.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <array>
#include <charconv>
#include <memory>
#include <optional>
#include "release_feed.h"
#include "mango_credit.h"
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "windowsapp.lib")

namespace releases {
namespace {
// Numeric ordering, including beta.10 > beta.9 and rc.1 < the final build.
using Version = std::array<unsigned, 5>;
std::optional<Version> parse(std::string_view text) {
    if (text.empty() || text.front() != 'v' || text.size() > 40) return {};
    text.remove_prefix(1);
    auto consume = [&](std::string_view prefix) {
        if (text.substr(0, prefix.size()) != prefix) return false;
        text.remove_prefix(prefix.size());
        return true;
    };
    auto number = [&](unsigned& value) {
        if (text.empty()) return false;
        const auto result = std::from_chars(text.data(), text.data()+text.size(), value);
        const auto digits = result.ptr - text.data();
        if (result.ec != std::errc{} || digits > 6 || (digits > 1 && text.front() == '0')) return false;
        text.remove_prefix(digits);
        return true;
    };
    Version v{0, 0, 0, 3, 0};
    if (!number(v[0]) || !consume(".") || !number(v[1]) || !consume(".") || !number(v[2])) return {};
    if (text.empty()) return v;
    if (consume("-alpha.")) v[3] = 0;
    else if (consume("-beta.")) v[3] = 1;
    else if (consume("-rc.")) v[3] = 2;
    else return {};
    if (!number(v[4]) || !v[4] || !text.empty()) return {};
    return v;
}

using Internet = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
constexpr size_t limit = 4 * 1024 * 1024;
} // namespace

std::wstring pageUrl(std::string_view tag) {
    // Never open a URL supplied by release text, assets or local settings.
    if (!parse(tag)) return {};
    return L"https://github.com/Lorkydey/MangoMenu/releases/tag/" + std::wstring(tag.begin(), tag.end());
}

static bool openBrowser(const wchar_t* url) {
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}

bool openPage(std::string_view tag) {
    const auto url = pageUrl(tag);
    return !url.empty() && openBrowser(url.c_str());
}

bool openCommunity(){
    return openBrowser(L"https://github.com/Lorkydey/MangoMenu/issues/new?title=%5BCommunity%5D%20");
}

bool openContact(std::wstring_view url) {
    // Only the two compiled destinations may reach the shell.
    static ULONGLONG nextOpen[std::size(mango::contacts)]{};
    for (size_t i = 0; i < std::size(mango::contacts); ++i) {
        const auto target = mango::contacts[i].url;
        if (!target || url != target) continue;
        const auto now = GetTickCount64();
        if (now < nextOpen[i]) return true;
        if (!openBrowser(target)) return false;
        nextOpen[i] = now + 2000;
        return true;
    }
    return false;
}

Result select(std::string_view json, std::string_view installed) {
    const auto current = parse(installed);
    if (!current || json.empty() || json.size() > limit) return {Status::Invalid, {}};
    using namespace winrt::Windows::Data::Json;
    // Checks run on short-lived worker apartments. Keep the factory local so
    // a later check never reuses a pointer from a torn-down WinRT apartment.
    const auto parser = winrt::try_get_activation_factory<JsonArray, IJsonArrayStatics>();
    JsonArray rows{nullptr};
    if (!parser || !parser.TryParse(winrt::to_hstring(json), rows)) return {Status::Invalid, {}};
    std::optional<Version> best;
    std::string tag;
    for (const auto& item : rows) {
        if (item.ValueType() != JsonValueType::Object) continue;
        auto row = item.GetObject();
        if (row.GetNamedBoolean(L"draft", true)) continue;
        auto name = winrt::to_string(row.GetNamedString(L"tag_name", L""));
        const auto candidate = parse(name);
        if (!candidate || (best && *candidate <= *best)) continue;
        if ((*current)[3] == 3 && ((*candidate)[3] < 3 || row.GetNamedBoolean(L"prerelease", true))) continue;
        best = candidate;
        tag = std::move(name);
    }
    if (!best) return {Status::NoRelease, {}};
    return {*best > *current ? Status::Newer : Status::Current, tag};
}

Result check(std::string_view installed) noexcept {
    const Result offline{Status::Offline, {}};
    try {
        // One anonymous, fixed HTTPS endpoint. Never follow links or read release assets.
        Internet session(WinHttpOpen(L"MangoMenu-ReleaseNotifications/1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0), WinHttpCloseHandle);
        if (!session || !WinHttpSetTimeouts(session.get(), 4500, 5000, 5000, 10000)) return offline;
        Internet host(WinHttpConnect(session.get(), L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0), WinHttpCloseHandle);
        if (!host) return offline;
        Internet request(WinHttpOpenRequest(host.get(), L"GET", L"/repos/Lorkydey/MangoMenu/releases?per_page=100",
            nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE), WinHttpCloseHandle);
        DWORD disabled = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
        if (!request || !WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled))
            || !WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0)
            || !WinHttpReceiveResponse(request.get(), nullptr)) return offline;
        DWORD code = 0, size = sizeof(code);
        if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX)) return offline;
        if (code == 429 || code == 403) return {Status::RateLimited, {}};
        if (code != 200) return offline;
        std::string json;
        char buf[8192];
        DWORD read = 0;
        const auto start = GetTickCount64();
        for (;;) {
            if (GetTickCount64() - start > 15000 || !WinHttpReadData(request.get(), buf, sizeof(buf), &read))
                return offline;
            if (!read) break;
            if (json.size()+read > limit) return {Status::Invalid, {}};
            json.append(buf, read);
        }
        winrt::init_apartment();
        struct Apartment { ~Apartment() { winrt::uninit_apartment(); } } apartment;
        return select(json, installed);
    } catch (...) {
        return {Status::Invalid, {}};
    }
}
} // namespace releases
