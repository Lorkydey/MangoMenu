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
    auto available = [&](int vk) { return !taken[vk] && !ui::reservedKey(vk, nullptr); };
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
