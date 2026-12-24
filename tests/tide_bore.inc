    static_assert(sizeof(Window)<4096); // no full grid snapshots on the game thread's stack
    auto surface=[&](int x,int y){
        const auto& tile=table.grid[((x-west)/span)*rows+(y-south)/span];
        assert(tile.size>0 && tile.first>=capacity-slots && tile.first+tile.size<=capacity);
        for(int i=tile.first;i<tile.first+tile.size;i++){
            const auto& a=sea[i];
            if(x>=a.left&&x<a.right&&y>=a.bottom&&y<a.top)return a.z;
        }
        assert(false);return -1.f;
    };
    auto verifyCoverage=[&](float rise){
        assert(table.count==capacity && area.owns(&table));
        for(int col=0;col<columns;col++)for(int row=0;row<rows;row++){
            const int left=west+col*span,bottom=south+row*span;
            const auto& tile=table.grid[col*rows+row];
            assert(tile.size>0 && tile.first>=capacity-slots && tile.first+tile.size<=capacity);
            int covered=0;
            for(int i=tile.first;i<tile.first+tile.size;i++){
                const auto& a=sea[i];
                assert(a.flags==0x45 && a.sea==1 && std::isfinite(a.z));
                assert(a.z>=.25f && a.z+rise<=tile.high+.001f && a.z+rise>=tile.low-.001f);
                int w=std::min<int>(left+span,a.right)-std::max<int>(left,a.left);
                int h=std::min<int>(bottom+span,a.top)-std::max<int>(bottom,a.bottom);
                assert(w>0 && h>0);
                if(i!=tile.first){
                    const auto& prev=sea[i-1];
                    assert(prev.right==a.left || prev.top==a.bottom);
                }
                covered+=w*h;
            }
            assert(covered==span*span);
        }
    };
    for(bool smooth:{false,true})for(int dir:{-2,-1,1,2}){
        assert(area.cover(&table,256,256,3.f,{},70.f));verifyCoverage(3);
        const bool x=dir==1||dir==-1;
        const int sign=dir>0?1:-1;
        for(int i=-530;i<=530;++i){
            const int m=sign*i;
            Bore bore{float(m),float(m),43.f,dir,smooth};
            assert(area.cover(&table,256,256,4.f,bore,70.f));
            assert(area.shaped && area.ridge==43.f);
            if(i%64==0 || i==-1 || i==1)verifyCoverage(4);
            // The crest spans all lateral rows, even as the leading and
            // trailing shelves cross tile edges and the north/south split.
            for(int at:{x?south:west,-1,0,1,256,x?17407:11263}){
                const auto z=[&](int d){return x?surface(m+sign*d,at):surface(at,m+sign*d);};
                assert(z(-64)==.25f && z(112)==.25f);
                assert(z(smooth?21:6)>(smooth?35.f:43.f));
                assert(z(65)>14.f && z(65)<25.f);
            }
        }
        table.current=1;
        assert(area.cover(&table,11263,17407,9.f,{530.f*sign,530.f*sign,43.f,dir,smooth},70.f));
        assert(table.current==1);verifyCoverage(9);
        assert(area.cover(&table,256,256,9.f,{},70.f));
        assert(!area.shaped);verifyCoverage(9);
        table.current=1;
        assert(area.cover(&table,west,south,69.f,{},70.f));
        assert(table.current==1);verifyCoverage(69);
        area.release(&table);verifyGrid();
    }
    for(auto at:{std::pair<float,float>{1810.f,1305.f},{float(west),float(south)},{11263.f,17407.f}}){
        for(int dir:{-2,-1,1,2}){
            assert(area.cover(&table,at.first,at.second,4.f,{at.first,at.second,180.f,dir}));
            assert(area.shaped && area.ridge==176.f);verifyCoverage(4);
        }
        assert(area.cover(&table,at.first,at.second,4.f,{NAN,at.second,43.f,1})&&!area.shaped);
        assert(area.cover(&table,at.first,at.second,4.f,{at.first,at.second,43.f,0})&&!area.shaped);
        assert(area.cover(&table,at.first,at.second,4.f,{at.first,at.second,NAN,-1})&&!area.shaped);
        area.release(&table);verifyGrid();
    }
    assert(area.cover(&table,256.f,256.f,-2.f,{300.f,256.f,43.f,1})&&area.shaped);verifyCoverage(-2);
    assert(area.cover(&table,256.f,256.f,170.f,{300.f,256.f,43.f,1})&&area.shaped);
    auto& center=table.grid[38*rows+34];
    assert(center.high<=180.25f);
    center={0,6,2,1};
    assert(!area.cover(&table,256.f,256.f,40.f,{286.f,256.f,46.f,1}));
    assert(center.high==6.f&&center.size==2&&center.first==1);
    center={};verifyGrid();

    // A changed remote cell must survive the rolling check and restore.
    auto& remote=table.grid[columns*rows-1];
    remote={0,5,2,int16_t(capacity-slots-1)};
    assert(!area.cover(&table,0,0,3));
    remote={};verifyGrid();
    assert(area.cover(&table,0,0,3));
    remote={0,5,2,1};
    for(int i=0;i<columns/2 && area.table;i++)area.cover(&table,0,0,3);
    assert(!area.table && remote.high==5);
    remote={};verifyGrid();
    static Table before{},other{};
    before=table;
    Area tail[slots];
    std::memcpy(tail,sea+before.count,sizeof tail);
    auto reload=[&]{
        table=before;
        std::memcpy(sea+table.count,tail,sizeof tail);
        verifyGrid();
    };
    // If a foreign cell still references the shared regions, don't
    // invalidate its reference by shrinking the table on restore.
    assert(area.cover(&table,0,0,5));
    remote.high=9;
    area.release(&table);
    assert(remote.high==9 && remote.first>=before.count && table.count==capacity);
    reload();
    assert(area.cover(&table,0,0,5));
    sea[capacity-1].flags=0x77;
    assert(!area.cover(&table,0,0,6));
    assert(sea[capacity-1].flags==0x77 && table.count==capacity);
    assert(!std::memcmp(before.grid,table.grid,sizeof table.grid));
    reload();
    // No writes if the current world was replaced.
    assert(area.cover(&table,0,0,5));
    other=table;
    area.release(&other);
    assert(!area.table && other.count==capacity && table.count==capacity);
    assert(!std::memcmp(other.grid,table.grid,sizeof table.grid));
    reload();
    for(int dir:{-2,-1,1,2})for(bool smooth:{false,true}){
        Bore b{0,0,70,dir,smooth,true};
        assert(area.cover(&table,0,0,.35f,b,70.35f));
        const int ax=std::abs(dir)==1?8000*dir:0;
        const int ay=std::abs(dir)==2?4000*dir:0;
        assert(surface(ax,ay)>22 && surface(-ax,-ay)<1);
        area.release(&table);verifyGrid();
    }
    puts("PASS 4080-cell flood, 8488 native and continuous crest positions, map edges, player jumps and restoration");
