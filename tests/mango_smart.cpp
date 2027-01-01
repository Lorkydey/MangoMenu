#include <cassert>
#include "mango_smart.h"
#include <iostream>
int main(){
    using Rank=mango_smart::Ranking<int>;
    Rank list;
    auto all=[](int){return true;};
    assert(list.use(1,0) && !list.use(1,.1) && list.top(all).empty());
    assert(!list.use(1,1.9) && !list.use(1,3));
    assert(list.use(1,5.1) && list.top(all)==std::vector<int>{1});
    list.use(2,8);list.use(2,11);
    assert(list.top(all)==(std::vector<int>{2,1}));
    list.use(1,14);
    assert(list.top(all)==(std::vector<int>{1,2}));
    assert(list.top([](int a){return a!=1;})==std::vector<int>{2});
    Rank next;
    for(const auto& row:list.rows)assert(next.restore(row.ref,row.score));
    assert(!next.restore(1,2500)&&!next.restore(3,-1)&&!next.restore(4,1234567));
    assert(next.top(all)==list.top(all));
    for(int i=0;i<200;++i){next.use(i,20+i*10);next.use(i,23+i*10);}
    assert(next.rows.size()<=64 && next.top(all).size()==8);
    assert(next.top(all).front()==199);
    next.enabled=false;assert(!next.use(1,8888)&&next.top(all).empty());
    std::cout<<"favorites OK\n";
}
