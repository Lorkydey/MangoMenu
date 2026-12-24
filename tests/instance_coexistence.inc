// Simulate a live Kerosene owner and a second Mango DLL without loading either.
static void checkInstanceCoexistence() {
    wchar_t legacyName[64], mangoName[64];
    swprintf(legacyName, 64, L"Local\\Kerosene.Instance.%lu", GetCurrentProcessId());
    swprintf(mangoName, 64, L"Local\\MangoMenu.Instance.%lu", GetCurrentProcessId());
    HANDLE legacy = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, legacyName);
    assert(legacy && GetLastError() != ERROR_ALREADY_EXISTS);
    struct Counters { volatile int64_t owner, beat, claims; };
    auto other = static_cast<Counters*>(MapViewOfFile(legacy, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Counters)));
    assert(other);
    instance::checkMenuConflict();
    assert(!instance::menuConflict());  // idle mapping
    other->owner = int64_t(reinterpret_cast<uintptr_t>(g_module));
    instance::checkMenuConflict();
    assert(!instance::menuConflict());  // even a legacy name must not identify Mango itself
    other->owner = 1234;
    other->beat = 17;
    other->claims = 3;

    assert(instance::waitForTurn() && instance::owner() && !instance::otherCopyOwns());
    HANDLE mango = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, mangoName);
    assert(mango);
    auto ours = static_cast<Counters*>(MapViewOfFile(mango, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Counters)));
    assert(ours && ours->owner && ours->claims == 1);
    const int64_t self = ours->owner;
    const int64_t beat = ours->beat;
    assert(instance::heartbeat(-1.0));  // before the first scheduled addon scan
    assert(ours->beat == beat + 1);

    // A duplicate Mango copy took over. This copy must stop and leave the new owner intact.
    InterlockedExchange64(&ours->owner, 5678);
    assert(!instance::heartbeat(0) && !instance::owner() && instance::otherCopyOwns());
    instance::release();
    assert(ours->owner == 5678);

    InterlockedExchange64(&ours->owner, 0);
    assert(instance::waitForTurn() && instance::owner());
    assert(ours->owner == self && ours->claims == 2);
    instance::release();
    assert(ours->owner == 0);
    assert(other->owner == 1234 && other->beat == 17 && other->claims == 3);
    assert(instance::heartbeat(1.0) && instance::menuConflict());
    other->owner = 0;
    assert(instance::heartbeat(6.1) && !instance::menuConflict());
    other->owner = 1234;
    assert(instance::heartbeat(11.2) && instance::menuConflict());
    UnmapViewOfFile(ours);
    CloseHandle(mango);
    UnmapViewOfFile(other);
    CloseHandle(legacy);
    instance::checkMenuConflict();
    assert(!instance::menuConflict());
    assert(!OpenFileMappingW(FILE_MAP_READ,FALSE,legacyName));
    puts("PASS independent menu startup, duplicate Mango handoff and release");
}

// Isolated language-test directory. Use only a copy of the offline drawing
// bridge, never a real trainer. An unloaded file must not cause a warning.
static void checkConflictUi(int settingsPage, bool french) {
    const auto name = french ? L"Kerosene.asi" : L"Kerosene.dll";
    const auto label = french ? L"Kerosene détecté" : L"Kerosene detected";
    const auto hint = french ? L"Désactive un des menus" : L"Disable one menu";
    const auto key = ui::focused()->key;
    const auto count = ui::get(0).items.size();
    assert(ui::currentMenu()==0 && !instance::menuConflict());
    const auto bridge = GetModuleHandleW(L"ViceHook.dll");
    assert(bridge && GetProcAddress(bridge,"testBegin"));
    wchar_t file[MAX_PATH], copy[MAX_PATH];
    assert(GetModuleFileNameW(bridge,file,MAX_PATH)<MAX_PATH);
    assert(GetFullPathNameW(name,MAX_PATH,copy,nullptr)<MAX_PATH);
    assert(CopyFileW(file,copy,TRUE));
    instance::checkMenuConflict();
    assert(!instance::menuConflict());
    ui::close();
    step();
    step();  // let the old menu fade out before attaching the synthetic plugin
    assert(!testCopy(label) && !testCopy(hint));
    HMODULE other=LoadLibraryW(copy);
    assert(other);
    auto& host = *testSpoof();
    const auto previous = host;
    host = {};
    host.active = true;
    testStartupState(StartupPhase::Loading,100);
    testToasts();
    assert(instance::heartbeat(20.) && instance::menuConflict());
    step();  // first loading frame, without opening Mango or spawning a player
    assert(!ui::isOpen() && testCopy(label) && testCopy(hint) && testInBounds());
    assert(testSave(french ? L"Mango-FR-Notification-MaxSize.png" : L"Mango-EN-Notification-MaxSize.png",1920,1080));
    ui::settings.cleanMode=true;
    for (int i=0;i<125;++i) step();
    assert(!testCopy(label));
    ui::settings.cleanMode=false;
    testStartupState(StartupPhase::NoPed,150);
    step();
    assert(testCopy(label) && testCopy(hint));
    testStartupState(StartupPhase::Ready,200);
    for (int i=0;i<110;++i) step();
    assert(testCopy(label));
    for (int i=0;i<10;++i) step();
    assert(!testCopy(label) && !testCopy(hint) && !ui::isOpen());
    assert(instance::heartbeat(30.));
    step();
    assert(!testCopy(label) && testToasts()==0);
    testStartupState(StartupPhase::Off,0);
    host = previous;
    ui::open();
    assert(instance::menuConflict());
    capture(french ? L"Mango-FR-Conflict" : L"Mango-EN-Conflict");
    assert(testCopy(label) && testCopy(hint) && testInBounds());
    assert(ui::focused()->key==key && ui::get(0).items.size()==count);
    ui::push(settingsPage);
    capture(french ? L"Mango-FR-Conflict-Settings" : L"Mango-EN-Conflict-Settings");
    assert(testCopy(label) && testCopy(hint) && testInBounds());
    ui::pop();
    assert(FreeLibrary(other));
    instance::checkMenuConflict();
    assert(!instance::menuConflict());
    step();
    assert(!testCopy(label) && !testCopy(hint) && ui::focused()->key==key);
    assert(DeleteFileW(copy));
    puts("PASS first-frame warning with menu closed, clean mode, expiry, no duplicate, language, unload");
}
