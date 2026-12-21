    // Both handguns have parts. A blocked draw must never append a
    // half-record or replace a working loadout with a partial one.
    {
        testStore(3,3);testStore(12,1);
        const auto before=util::readLines(file);
        byName("Save What I Carry...").fn();tap(VK_RETURN);drain();
        assert(byName("Last result").value().find("Not saved")==0);
        enter("Build a Loadout");
        byName("Save As Loadout...").fn();tap(VK_RETURN);drain();ui::pop();
        enter("Loadout 3");byName("Overwrite With What I Carry").fn();drain();ui::pop();
        assert(util::readLines(file)==before && !testStore(11,0) && !testStore(22,0));
        assert(testStore(6,0)==0x63701876 && testStore(4,0)==3 && testStore(4,1)==16);
        // Start on the other gun. Let two requests expire before the
        // first pistol can be drawn. Verify both after a real disk reload.
        testStore(12,0);testStore(5,1);testStore(17,2);
        const auto original=testStore(6,0);
        byName("Save What I Carry...").fn();tap(VK_RETURN);drain();
        auto savedLines=util::readLines(file);
        assert(savedLines.size()==before.size()+1 && testStore(6,0)==original);
        assert(!testStore(11,0) && !testStore(22,0));
        auto name=util::split(savedLines.back(),'|').front();
        enter("Legacy");reloadFromDisk();
        testStore(9,0);testStore(5,0);testStore(9,0);
        byName(name).onRight();drain();
        assert(testStore(6,0)==original && testStore(4,0)==3 && testStore(4,1)==16);
        assert(byName("Last result").value()=="2/2 carried");
        // Old partial records must keep the unrecorded gun unchanged.
        {
            std::ofstream fixture(file,std::ios::binary|std::ios::app);
            fixture<<"Half kit|63701876,29EB8AE0|63701876|63701876:-\n";
            assert(fixture.good());
        }
        enter("Legacy");reloadFromDisk();
        byName("Half kit").onRight();drain();
        assert(!testStore(4,0) && testStore(4,1)==16);
        assert(byName("Last result").value().find("No parts saved")!=std::string::npos);
        puts("PASS secondary gun blocked, transient draw, reversed hand and partial legacy loadouts");
    }
