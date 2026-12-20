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
    UnmapViewOfFile(ours);
    CloseHandle(mango);
    UnmapViewOfFile(other);
    CloseHandle(legacy);
    puts("PASS independent menu startup, duplicate Mango handoff and release");
}
