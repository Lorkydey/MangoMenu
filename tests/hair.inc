{
    using namespace wardrobe::salon;
    Selection q;
    for(int i=1;i<=5;++i){
        q.index=i;
        q.change(1+i*.05);
        assert(!q.ready(1+i*.05+.04));
    }
    assert(q.index==5 && q.ready(1.42));
    q.confirm(); assert(q.ready(0) && q.apply);
    q.cancel(); assert(q.ready(0) && !q.apply && q.index==0);
    assert(parseStyle("FBE074E4")==0xFBE074E4u && parseStyle("b54c9127")==0xB54C9127u);
    for(auto raw:{"","1234567","123456789","-0000001","00AABB.1","0x123456"})assert(!parseStyle(raw));
    assert(fitsLead(2,0) && !fitsLead(2,1) && fitsLead(1,1) && !fitsLead(1,0));
    assert(!fitsLead(0,-1) && !fitsLead(0,2) && fitsLead(0,1) && fitsLead(0,0));
    assert(hairSlot(0x864B03AEu) && hairSlot(0x38B84C7Du) && !hairSlot(0x83BC550Au) && !hairSlot(0xCDD4AEB5u));
    Watch w;
    assert(!w.observe(2,100,11,true) && !w.observe(4,100,11,true));
    assert(!w.observe(5,100,15,false) && !w.observe(9,100,15,false)); // barber
    assert(!w.observe(10,101,15,false) && !w.observe(11,102,18,false));
    assert(w.observe(13,102,18,false) && !w.observe(16,102,18,false)); // one restore only
    w.interrupt();
    assert(!w.observe(20,102,18,false) && w.observe(22,102,18,false));
    assert(!w.observe(24,103,18,false) && !w.observe(26,103,18,false)); // no fight
    assert(!w.observe(70,104,18,false) && w.observe(72,104,18,false));
    puts("PASS hairstyle scroll debounce, cancel, character isolation, hair slots and settled outfit restores");
}
