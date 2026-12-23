// Fake ViceHook only. checkLoadouts leaves an empty on-disk fixture.
static void checkGarageRecovery(){
    const auto file=util::dataDir()+L"loadouts.txt";
    util::Ini pack;
    pack.set("guns","63701876");
    auto blockedImport=[&]{
        // Deny replacement while allowing the real rollback to read the file.
        HANDLE lock=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        assert(lock!=INVALID_HANDLE_VALUE);
        pack.set("title","Blocked");
        const bool ok=weapons::importSet(pack);
        CloseHandle(lock);
        assert(!ok);
    };
    auto savedNames=[]{
        ui::Menu rows;
        weapons::exportRows(rows);
        std::vector<std::string> names;
        for(const auto& row:rows.items)names.push_back(row.key);
        return names;
    };
    blockedImport();
    assert(savedNames().empty());
    pack.set("title","Previous");
    assert(weapons::importSet(pack));
    const auto before=util::readLines(file);
    blockedImport();
    assert(util::readLines(file)==before && savedNames()==std::vector<std::string>{"Previous"});
    pack.set("title","Retry");
    assert(weapons::importSet(pack));
    const std::vector<std::string> expected={"Previous","Retry"};
    assert(savedNames()==expected);
    assert(util::writeFile(file,"# offline fixture\n"));
    puts("PASS weapon pack import rollback, empty or existing, and retry");

    assert(!jobs::busy());
    vsaved::favoriteModel(util::modelKey("emerus"),"Emerus",0);
    const int vehicles=mangoTarget(0,"Vehicles");
    const int personal=mangoTarget(vehicles,"Personal Garage");
    ui::rebuildMenu(personal);
    auto request=named(personal,"Emerus").fn;
    for(int i=0;i<32;++i)assert(jobs::post("Fixture",[]{}));
    request();
    assert(jobs::queued()==32);
    while(jobs::queued())jobs::runNext();
    request();
    assert(jobs::queued()==1);
    request();
    assert(jobs::queued()==1); // No duplicate while the retry is pending.
    vsaved::serviceReset();
    jobs::runNext();
    assert(!jobs::busy());
    const auto favorites=mangoTarget(vehicles,"Favorite Vehicles");
    ui::rebuildMenu(favorites);
    auto remove=named(favorites,"Emerus").onRight;
    assert(remove);
    remove();
    puts("PASS mechanic delivery after queue saturation, retry, duplicate guard and cancellation");
}
