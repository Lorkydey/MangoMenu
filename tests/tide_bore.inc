    for(bool smooth:{false,true})for(int dir:{-2,-1,1,2}){
        assert(area.cover(&table,256,256,3.f));
        float last=0;
        for(int i=-1;i<=513;++i){
            const float m=float(dir>0?i:512-i);
            Bore bore{m,m,43.f,dir,smooth};
            assert(area.cover(&table,256,256,4.f,bore)&&area.owns(&table));
            const auto& tile=table.grid[38*rows+34];
            const bool x=dir==1||dir==-1;
            int edge=0;float level=0;
            assert(tile.size==(area.shaped?8:1));
            for(int j=0;j<tile.size;j++){
                const auto& box=sea[tile.first+j];
                assert(box.left>=0 && box.right<=512 && box.bottom>=0 && box.top<=512);
                assert(box.left<box.right && box.bottom<box.top && std::isfinite(box.z));
                assert(box.z>=.25f && box.z+4.f<=tile.high+.001f);
                assert(edge==(x?box.left:box.bottom));
                edge=x?box.right:box.top;
                if((x?box.left:box.bottom)<=256&&edge>256)level=box.z;
            }
            assert(edge==512);
            if(i==256)assert(level>(smooth?2.f:20.f));
            if(i==180)assert(level>21);
            if(i==330)assert(level==.25f);
            last=std::max(level,last);
        }
        assert(last>(smooth?34.f:42.f) && area.cover(&table,256,256,9.f));
        assert(!area.shaped&&area.owns(&table));
        area.release(&table);verifyGrid();
    }
    for(auto at:{std::pair<float,float>{1810.f,1305.f},{float(west),float(south)},{11263.f,17407.f}}){
        // At map boundaries there need not be room on every side of
        // the crest. In that case the normal 16-cell ocean stays in place.
        assert(area.cover(&table,at.first,at.second,4.f,{at.first,at.second,43.f,1}));
        assert(area.shaped==(at.first==1810.f));
        assert(area.cover(&table,at.first,at.second,4.f,{NAN,at.second,43.f,1})&&!area.shaped);
        assert(area.cover(&table,at.first,at.second,4.f,{at.first,at.second,43.f,0})&&!area.shaped);
        assert(area.cover(&table,at.first,at.second,4.f,{at.first,at.second,NAN,-1})&&!area.shaped);
        area.release(&table);verifyGrid();
    }
    assert(area.cover(&table,256.f,256.f,-2.f,{300.f,256.f,43.f,1})&&area.shaped);
    assert(area.cover(&table,256.f,256.f,170.f,{300.f,256.f,43.f,1})&&area.shaped);
    auto& center=table.grid[38*rows+34];
    assert(center.high<=180.25f);
    center={0,6,2,1};
    assert(!area.cover(&table,256.f,256.f,40.f,{286.f,256.f,46.f,1}));
    assert(center.high==6.f&&center.size==2&&center.first==1);
    center={};verifyGrid();
    puts("PASS moving crest: 4 directions, 4120 native and continuous wavefront positions, coverage and restoration");
