// Simulated Windows launch contexts. No disk, game or network access.
#include "../src/mango_game_paths.h"
#include <cassert>
#include <cstdio>
#include <map>

namespace gp = mango_game_paths;
using gp::Family;
using std::filesystem::path;

int main() {
    using mango_ports::detect;
    assert(detect(L"unknown.exe", L"SHADDER").id == std::string("shadder"));
    assert(detect(L"larp-znver5.exe", L"auto").id == std::string("larp-amd"));
    assert(detect(L"SHADDER-v10-engine.exe", L"???").id == std::string("shadder"));
    assert(detect(L"VodkaMusic.exe", L"").family == Family::Generic);
    assert(detect(L"larp.exe", L"generic").family == Family::Generic);
    assert(detect(L"Ocean Drive.exe", L"").family == Family::Victory);
    std::map<std::wstring,std::wstring> values{
        {L"VODKA_GAME_DIR", LR"(S:\Vodka)"},
        {L"LARP_GAME_DIR", LR"(S:\Larp)"},
        {L"DARNER_GAME_DIR", LR"(S:\Darner)"},
        {L"VICTORY_GAME_DIR", LR"(S:\Victory)"}
    };
    auto env = [&](const wchar_t* key) { return values[key]; };
    gp::Launch launch{{}, LR"(C:\Mods\Mango)", LR"(D:\Host\bin)", LR"(D:\Launch)"};
    std::set<path> games{LR"(D:\Host)", LR"(E:\Mon jeu)", LR"(F:\Édition spéciale)"};
    for (const auto& pair : values) games.insert(pair.second);
    auto locate = [&](Family family) {
        return gp::find(launch, family, env, [&](const path& dir) { return games.count(dir) != 0; });
    };
    assert(locate(Family::Generic) == LR"(D:\Host)");
    assert(locate(Family::Vodka) == LR"(S:\Vodka)");
    assert(locate(Family::Larp) == LR"(S:\Larp)");
    assert(locate(Family::Darner) == LR"(S:\Darner)");
    assert(locate(Family::Victory) == LR"(S:\Victory)");
    for (const auto& p : mango_ports::profiles) {
        if (!p.gameDir) continue;
        values[p.gameDir]=LR"(E:\Mon jeu)";
        assert(gp::find(launch,p.family,env,[&](const path& dir){return games.count(dir)>0;},p.gameDir)==LR"(E:\Mon jeu)");
        values.erase(p.gameDir);
    }
    launch.args = {L"--title=E:/Mon jeu/game_scarlett_master.exe"};
    assert(locate(Family::Larp) == LR"(E:\Mon jeu)");
    launch.args = {L"--game-path", LR"(E:\Mon jeu)", L"--fullscreen"};
    assert(locate(Family::Victory) == LR"(E:\Mon jeu)");
    launch.args = {L"--game", L"--game-dir", LR"(E:\Mon jeu)"};
    assert(locate(Family::Generic) == LR"(E:\Mon jeu)");
    launch.args.clear();
    values[L"MANGO_GAME_DIR"] = L"\"F:\\Édition spéciale\\\"";
    assert(locate(Family::Darner) == LR"(F:\Édition spéciale)");
    launch.args = {L"run", LR"(E:\Mon jeu\GAME_SCARLETT_MASTER.EXE)", L"--fullscreen"};
    assert(locate(Family::Vodka) == LR"(E:\Mon jeu)");
    launch.args = {L"--game-dir=E:/Mon jeu/"};
    assert(locate(Family::Victory) == LR"(E:\Mon jeu)");
    launch.args = {L"--game-dir", LR"(E:\Mon jeu)"};
    assert(locate(Family::Generic) == LR"(E:\Mon jeu)");
    launch.args = {LR"(E:\Mon jeu)"};
    assert(locate(Family::Larp) == LR"(E:\Mon jeu)");
    launch.args = {L"run", LR"(..\Host)"};
    assert(locate(Family::Vodka) == LR"(D:\Host)");
    launch.args = {LR"(E:\Missing\game_scarlett_master.exe)"};
    assert(locate(Family::Vodka) == LR"(F:\Édition spéciale)");
    values.clear();
    launch = {{}, LR"(D:\Host\a\b\c\d\e)", {}, LR"(D:\Host\a\b\c\d\e)"};
    int probes = 0;
    assert(gp::find(launch, Family::Generic, env, [&](const path& p) {
        ++probes;
        return games.count(p);
    }).empty());
    assert(probes == 5);
    launch.host = LR"(D:\Host\a\b\c\d)";
    assert(locate(Family::Generic) == LR"(D:\Host)");

    for (const auto* invalid : {LR"(\\host\share)", LR"(//host/share)", LR"(\\?\C:\games)",
                                LR"(\\.\disk)", LR"(S:games)", LR"(C:\games:stream)"})
        assert(gp::normalize(invalid, launch.cwd).empty());
    auto local = [](const path& root) { return root == LR"(S:\)"; };
    int queries = 0;
    bool hasData = false;
    auto plain = [&](const path& p, bool dir) {
        ++queries;
        if (dir) return p != LR"(S:\link)";
        return p.filename() == L"levels.rpf" || (hasData && p.filename() == L"data.rpf");
    };
    assert(!gp::localPair(LR"(Z:\mapped)", local, plain));
    assert(queries == 0);
    assert(!gp::localPair(LR"(S:\link\game)", local, plain));
    assert(queries == 1);
    assert(!gp::localPair(LR"(S:\game)", local, plain));
    hasData = true;
    assert(gp::localPair(LR"(S:\game)", local, plain));
    std::puts("Mango local game paths passed.");
}
