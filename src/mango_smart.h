#pragma once
#include <algorithm>
#include <vector>

namespace mango_smart {
// A bounded, local ranking. Half-life ~48 deliberate actions. No wall
// clock or individual timestamps on disk. List order breaks ties by recency.
template<class Key> struct Ranking {
    struct Entry { Key ref; int score; double last; };
    static constexpr int limit=64;
    static constexpr int unit=1024;
    std::vector<Entry> rows;
    bool enabled=true;
    bool restore(Key ref,int score) {
        if(!enabled || score<1 || score>unit*12 || rows.size()>=limit ||
            std::any_of(rows.begin(),rows.end(),[&](const Entry& e){return e.ref==ref;}))return false;
        rows.push_back({std::move(ref),score,-100.});
        return true;
    }
    bool use(const Key& ref,double now) {
        if(!enabled)return false;
        int score=0;
        for(auto it=rows.begin();it!=rows.end();++it)if(it->ref==ref){
            const auto dt=now-it->last;
            it->last=now;
            if(dt>=0 && dt<2.)return false; // holding a slider is one action
            score=it->score;
            rows.erase(it);
            break;
        }
        for(auto& row:rows)row.score=row.score*69/70;
        rows.erase(std::remove_if(rows.begin(),rows.end(),[](auto& e){return e.score<64;}),rows.end());
        rows.insert(rows.begin(),{ref,(std::min)(unit*12,unit+score*69/70),now});
        if(rows.size()>limit){
            auto tail=std::min_element(rows.rbegin(),rows.rend(),[](auto& a,auto& b){return a.score<b.score;});
            rows.erase(std::prev(tail.base()));
        }
        return true;
    }
    template<class Predicate> std::vector<Key> top(Predicate canShow)const {
        std::vector<Key> out;
        if(!enabled)return out;
        auto order=rows;
        std::stable_sort(order.begin(),order.end(),[](auto& a,auto& b){return a.score>b.score;});
        for(auto& e:order)if(e.score>unit && canShow(e.ref)){
            out.push_back(e.ref);
            if(out.size()==8)break;
        }
        return out;
    }
};
}
