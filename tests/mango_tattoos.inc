// Lucia, Mango-only tattoos. A stale selection must never touch Jason.
{
    const auto& inkRows=ui::get(ui::currentMenu()).items;
    auto row=std::find_if(inkRows.begin(),inkRows.end(),[](const ui::Item& item){
        return item.value && item.value()=="Mango";
    });
    assert(row!=inkRows.end() && row->fn);
    auto putOn=row->fn;
    testCloset(1);
    putOn();
    assert(!jobs::busy() && testCloset(-2)==0);
    testCloset(0);
    putOn();
    assert(jobs::queued()==1);
    testCloset(1);
    jobs::runNext();
    assert(!jobs::busy() && testCloset(-2)==0 && !flags("jason"));
    testCloset(0);
    ui::refresh();
    assert(ui::get(ui::currentMenu()).title=="Tattoos");
    puts("PASS active tattoo browser refuses stale character before and after queue");
}
