// Kerosene - runtime internationalization.
// Written by xuanwoa (github.com/xuanwoa, pull request #15), 0.10.0. English from the data files and the format check
// at load added on merge.
//
// Locale files deliberately use stable hashes for source strings. This keeps the C++ call sites
// readable, lets English remain the fallback, and avoids putting translated text in game-facing
// identifiers such as model names, hashes and location IDs.
//
// English comes from the code and the data files themselves (vehicles.txt, locations.txt, weapons.txt...), never
// from en-US.ini: that file is the translators' list of keys and English texts, so a name changed in a data file
// shows at once instead of being hidden by an old copy. When another language loads, en-US.ini is read only to
// check its format strings: a translation whose %d / %s don't match the English (it would crash a printf) is
// dropped, and English shows in its place.
//
// More languages (0.11.0): one table of the languages Kerosene ships (kLanguages below), headings upper-cased the
// way the selected language does it (Turkish i -> I with a dot, accents and Cyrillic kept), after the language list
// of pull requests #80 (French, urattems), #73 (Brazilian Portuguese, Guilherme) and #51 (Turkish, akarakalp).
#include "kerosene.h"

#include <cctype>
#include <cstring>
#include <iterator>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <sstream>

#ifdef _WIN32
extern HMODULE g_module;
#endif

namespace i18n {
namespace {
// The languages in the Language list, in its order: settings.ini code, and the name in the language itself (so
// anyone can find theirs whatever language the menu is in). A locale file is data/locales/<code>.ini.
struct Language {
    const char* code;
    const char* name;
    int resource;  // RCDATA in art/menu_locales.rc
};
constexpr Language kLanguages[] = {
    {"en-US", "English (US)", 202},
    {"zh-CN", "\xE7\xAE\x80\xE4\xBD\x93\xE4\xB8\xAD\xE6\x96\x87", 210},  // 简体中文
    {"fr-FR", "Fran\xC3\xA7" "ais", 201},                                          // Français
    {"de-DE", "Deutsch", 205},
    {"es-MX", "Espa\xC3\xB1ol (Latinoam\xC3\xA9rica)", 206},                     // Español (Latinoamérica)
    {"pt-BR", "Portugu\xC3\xAAs (Brasil)", 207},                                   // Português (Brasil)
    {"ru-RU", "\xD0\xA0\xD1\x83\xD1\x81\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB9", 208},  // Русский
    {"tr-TR", "T\xC3\xBCrk\xC3\xA7" "e", 209},                                   // Türkçe
};
std::shared_mutex g_lock;
std::string g_language = "en-US";
std::map<std::string, std::string> g_active;  // the selected language's entries; empty for English

uint64_t fnv1a(std::string_view s) {
    uint64_t h = 14695981039346656037ull;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ull;
    }
    return h;
}

std::string textKey(std::string_view source) {
    char b[32];
    snprintf(b, sizeof(b), "text.%016llX", static_cast<unsigned long long>(fnv1a(source)));
    return b;
}

using Entries = std::map<std::string, std::string>;
void readLine(Entries& out, std::string line) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const auto trimmed = util::trim(line);
    if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';' || trimmed[0] == '[') return;
    const auto eq = line.find('=');
    if (eq == std::string::npos) return;
    const auto key = util::trim(line.substr(0, eq));
    if (key.empty() || line.size() == eq + 1) return;
    out[key] = line.substr(eq + 1);
}

// A partial update may have kept an older locale folder, or copied just the ASI.
// Retain custom language packs. Fill their missing keys from this build.
Entries readLocale(const std::string& file) {
    Entries out;
#ifdef _WIN32
    int id = 0;
    for (const auto& loc : kLanguages) {
        if (file == std::string(loc.code) + ".ini") {
            id = loc.resource;
            break;
        }
    }
    if (id && g_module) {
        HRSRC res = FindResourceW(g_module, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
        if (res) {
            HGLOBAL loaded = LoadResource(g_module, res);
            const auto* data = loaded ? static_cast<const char*>(LockResource(loaded)) : nullptr;
            if (data) {
                std::istringstream input(std::string(data, SizeofResource(g_module, res)));
                for (std::string line; std::getline(input, line);) readLine(out, std::move(line));
            }
        }
    }
#endif
    for (auto& line : util::readLines(util::dataDir() + L"locales\\" + util::toWide(file)))
        readLine(out, std::move(line));
    return out;
}

std::string lookup(const std::string& key, std::string_view fallback) {
    std::shared_lock guard(g_lock);
    auto it = g_active.find(key);
    return it == g_active.end() ? std::string(fallback) : it->second;
}

// The printf conversions in a string, found the way tools/validate_locales.py finds them (so "100% is" is prose,
// not "% i"): %%, then flags -+#0, width, .precision, ll / l / z, and one of diuoxXfFeEgGcs.
std::vector<std::string> formatSpecs(const std::string& s) {
    auto conv = [](char c) { return c != 0 && std::strchr("diuoxXfFeEgGcs", c) != nullptr; };
    auto digit = [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; };
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '%') continue;
        if (i + 1 < s.size() && s[i + 1] == '%') {
            out.push_back("%%");
            ++i;
            continue;
        }
        size_t j = i + 1;
        while (j < s.size() && s[j] != 0 && std::strchr("-+#0", s[j])) ++j;
        while (j < s.size() && digit(s[j])) ++j;
        if (j + 1 < s.size() && s[j] == '.' && digit(s[j + 1])) {
            j += 2;
            while (j < s.size() && digit(s[j])) ++j;
        }
        size_t k = j;
        if (s.compare(k, 2, "ll") == 0 && k + 2 < s.size() && conv(s[k + 2])) k += 2;
        else if (k + 1 < s.size() && (s[k] == 'l' || s[k] == 'z') && conv(s[k + 1])) ++k;
        if (k < s.size() && conv(s[k])) {
            out.push_back(s.substr(i, k + 1 - i));
            i = k;
        }
    }
    return out;
}

// A %n anywhere (printf would write through it): never accepted from a locale file.
bool hasPercentN(const std::string& s) {
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '%') continue;
        if (i + 1 < s.size() && s[i + 1] == '%') { ++i; continue; }
        size_t j = i + 1;
        while (j < s.size() && s[j] != 0 && std::strchr("-+ #0123456789.*hlLzjtI", s[j])) ++j;
        if (j < s.size() && s[j] == 'n') return true;
    }
    return false;
}
}  // namespace

bool setLanguage(const std::string& requested) {
    const std::string selected = languageCode(languageIndex(requested));
    if (!requested.empty() && selected != requested) return false;
    Entries next;
    if (selected != "en-US") {
        const std::map<std::string, std::string> english = readLocale("en-US.ini");
        int dropped = 0;
        for (const auto& p : readLocale(selected + ".ini")) {
            // Any text can reach a printf (util::fmt / notify translate their format): check every one with a %.
            if (p.second.find('%') != std::string::npos) {
                const auto en = english.find(p.first);
                const bool ok = !hasPercentN(p.second) &&
                                (en == english.end() ? formatSpecs(p.second).empty() : formatSpecs(en->second) == formatSpecs(p.second));
                if (!ok) {
                    if (++dropped <= 5) util::log("i18n: %s %s: its format doesn't match the English; English is shown", selected.c_str(), p.first.c_str());
                    continue;
                }
            }
            next[p.first] = p.second;
        }
        if (next.empty()) {
            util::log("i18n: %s unavailable, keeping current language", selected.c_str());
            return false;
        }
        util::log("i18n: %s loaded, %zu entries (%d dropped for a format mismatch)", selected.c_str(), next.size(), dropped);
    }
    std::unique_lock guard(g_lock);
    g_language = selected;
    g_active.swap(next);
    return true;
}

bool load() {
    util::Ini settings;
    settings.load(util::dataDir() + L"settings.ini");
    return setLanguage(settings.get("language", "en-US"));
}

std::string language() { std::shared_lock guard(g_lock); return g_language; }

std::vector<std::string> languages() {
    std::vector<std::string> names;
    for (const Language& l : kLanguages) names.emplace_back(l.name);
    return names;
}

int languageIndex(std::string_view code) {
    for (int i = 0; i < int(std::size(kLanguages)); ++i)
        if (code == kLanguages[i].code) return i;
    return 0;
}

const char* languageCode(int index) {
    return index >= 0 && index < int(std::size(kLanguages)) ? kLanguages[index].code : kLanguages[0].code;
}

// The "s" of an English plural ("%d piece%s"): other languages get "", and write the word in a form that suits any
// count ("pièce(s)", "Teil(e)"), since their plurals aren't an added "s".
const char* plural(long long n) { std::shared_lock guard(g_lock); return g_language == "en-US" && n != 1 ? "s" : ""; }

// A page title in capitals, the way the selected language writes them: Windows' linguistic casing for that locale
// (French and German accents, Cyrillic, Turkish i -> \xC4\xB0), ASCII only for English and Chinese.
std::string heading(std::string_view source) {
    std::string title = tr(source);
#ifdef _WIN32
    const auto code = language();
    if (code != "en-US" && code != "zh-CN" && !title.empty()) {
        const std::wstring wide = util::toWide(title);
        const std::wstring locale = util::toWide(code);
        const DWORD how = LCMAP_UPPERCASE | LCMAP_LINGUISTIC_CASING;
        const int n = LCMapStringEx(locale.c_str(), how, wide.data(), int(wide.size()), nullptr, 0, nullptr, nullptr, 0);
        if (n > 0) {
            std::wstring up(size_t(n), L'\0');
            if (LCMapStringEx(locale.c_str(), how, wide.data(), int(wide.size()), up.data(), n, nullptr, nullptr, 0) > 0)
                return util::toUtf8(up);
        }
    }
#endif
    return util::upper(title);
}

std::string tr(std::string_view source) {
    if (source.empty()) return {};
    return lookup(textKey(source), source);
}

std::string name(const char* domain, std::string_view id, std::string_view fallback) {
    std::string key = "name.";
    key += domain ? domain : "text";
    key += ".";
    key.append(id.data(), id.size());
    return lookup(key, fallback);
}

std::string nameHash(const char* domain, uint32_t id, std::string_view fallback) {
    char b[16];
    snprintf(b, sizeof(b), "0X%08X", id);
    return name(domain, b, fallback);
}
}  // namespace i18n
