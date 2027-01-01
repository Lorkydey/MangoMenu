#include "../src/mango_hotkey_guard.h"

// Compare the single-pass resolver with the former recursive ordering.
namespace hotkeyResolutionTest {
static int reference(int index) {
    using Key = ui::Hotkey;
    const int* keys = ui::settings.keys;
    const int reload = int(Key::ReloadPlugins);
    if (index == reload) return ui::vhKey(1);
    if (keys[index] < 0) return 0;
    auto explicitKey = [](int vk) {
        return vk && !ui::keyName(vk).empty() && !ui::reservedKey(vk, nullptr);
    };
    if (explicitKey(keys[index])) return keys[index];
    bool taken[256] = {};
    for (int j = 0; j < int(Key::Count); ++j)
        if (j != index && j != reload && explicitKey(keys[j])) taken[keys[j]] = true;
    for (int j = 0; j < index; ++j)
        if (!explicitKey(keys[j])) taken[reference(j)] = true;
    auto available = [&](int vk) { return !taken[vk] && !ui::reservedKey(vk, nullptr)
        && mango_keys::gameAction(vk).empty(); };
    const int key = ui::autoHotkey(Key(index));
    if (!key || available(key)) return key;
    for (int candidate : {VK_F5, VK_F4, VK_F12, VK_F11, VK_F8, VK_F3, VK_F6, VK_F9,
                          VK_F7, VK_F10, VK_F1, VK_F2, VK_HOME, VK_END, VK_PRIOR,
                          VK_NEXT, VK_DELETE, VK_PAUSE, VK_SCROLL})
        if (available(candidate)) return candidate;
    return key;
}
}

static void checkHotkeyResolution() {
    using Key = ui::Hotkey;
    int saved[int(Key::Count)] = {};
    auto& keys = ui::settings.keys;
    auto check = [&]() {
        for (int j = int(Key::Count) - 1; j >= 0; --j)
            assert(ui::hotkey(Key(j)) == hotkeyResolutionTest::reference(j));
    };
    for (int i = 0; i < int(Key::Count); ++i) {
        saved[i] = keys[i];
        keys[i] = 0;
    }
    check();
    if (ui::underDarner()) {
        std::string who;
        assert(ui::reservedKey(VK_F9,&who) && who.find("FPS")!=std::string::npos);
        assert(!ui::hotkey(Key::Ghost) && !ui::autoHotkey(Key::Ghost));
        assert(ui::hotkey(Key::Menu)==VK_F11 && ui::hotkey(Key::Noclip)==VK_F4);
        for (auto action:{Key::Ghost,Key::FavoritesWheel,Key::Menu,Key::CleanMode}) {
            keys[int(action)]=VK_F9;
            assert(ui::hotkey(action)!=VK_F9);
            keys[int(action)]=0;
        }
        if (mango_keys::extended()) {
            if (std::getenv("MANGO_EXPECT_PORT")) {
                assert(mango_keys::gameAction('V')=="View" && mango_keys::gameAction(VK_TAB)=="LB");
            }
            assert(!ui::reservedKey(VK_F2,nullptr) && ui::hotkey(Key::CleanMode)==VK_F3);
            for (int vk:{VK_F1,VK_F5,VK_F6,VK_F7,VK_F8,VK_F9,VK_F10,VK_F12,VK_OEM_4,VK_OEM_6})
                assert(ui::reservedKey(vk,nullptr));
        } else assert(ui::hotkey(Key::CleanMode)==VK_F10);
        keys[int(Key::Ghost)]=VK_HOME;
        assert(ui::hotkey(Key::Ghost)==VK_HOME);
        keys[int(Key::Ghost)]=0;
        auto previous=mango_keys::commands;
        std::istringstream bindings("NativeAim=1\nInvertY = 0\nView = V\nRB=Q, Mouse5\nLB = Tab\n"
            "Horn = N\nHorn = none\nHeadlights = H, F3 # shared\nSprint=F10\nMoveDown=S\n");
        mango_keys::commands=mango_keys::parse(bindings);
        assert(mango_keys::gameAction('N').empty() && mango_keys::gameAction('1').empty());
        assert(mango_keys::gameAction('V')=="View" && mango_keys::gameAction(VK_TAB)=="LB");
        assert(mango_keys::gameAction('Q')=="RB" && mango_keys::gameAction('S')=="MoveDown");
        const int clean=ui::hotkey(Key::CleanMode);
        assert(clean && clean!=VK_F3 && clean!=VK_F10 && clean!=VK_F9);
        keys[int(Key::Ghost)]='V';
        assert(ui::hotkey(Key::Ghost)=='V' && settingsm::hotkeyValue(Key::Ghost).find('!')!=std::string::npos);
        keys[int(Key::Ghost)]=0;
        mango_keys::commands=previous;
        puts("PASS Darner FPS exclusivity, manual override and game binding collision warnings");
    }
    assert(!ui::hotkey(Key::RestoreCharacter));
    for (int vk : {VK_F11, VK_F4, VK_F3, VK_F2, VK_F12, VK_INSERT, VK_LEFT, 4096, -1, 0}) {
        keys[int(Key::RestoreCharacter)] = vk;
        check();
    }
    keys[int(Key::Waypoint)] = VK_F11;
    keys[int(Key::UndoTeleport)] = VK_F4;
    keys[int(Key::AutoDrive)] = VK_F12;
    keys[int(Key::VehicleJump)] = VK_F3;
    check();
    keys[int(Key::Menu)] = -1;
    keys[int(Key::CleanMode)] = -1;
    check();
    assert(!ui::hotkey(Key::Menu));
    keys[int(Key::Menu)] = VK_F11; // duplicate in a hand-edited file
    check();
    for (int i = 0; i < int(Key::Count); ++i) keys[i] = saved[i];
    check();
    puts("PASS hotkey priority, conflicts, live changes, cleared and reserved keys");
}
