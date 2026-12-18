#pragma once
#include <algorithm>
#include <cstdint>
#include <set>
#include <vector>

// The worker never owns the UI's list. Yield between short batches, retry
// only after a new explicit request, and only credit a wardrobe readback.
namespace wardrobe::closet {
struct Queue {
    enum class Result { Next, Complete, Cancelled, Changed, Unavailable };
    std::vector<uint32_t> pending;
    std::set<uint32_t> owned;
    size_t cursor=0,confirmed=0;
    bool running=false,cancel=false;

    void start(const std::vector<uint32_t>& candidates,const std::set<uint32_t>& have){
        *this={};
        owned=have;
        std::set<uint32_t> unique;
        for(auto id:candidates)
            if(id && !owned.count(id) && unique.insert(id).second)pending.push_back(id);
        running=!pending.empty();
    }
    void verify(const std::set<uint32_t>& actual){
        owned=actual;
        confirmed=0;
        for(size_t i=0;i<cursor;++i)confirmed+=owned.count(pending[i]);
    }
    template<class Check,class Send>
    Result step(Check current,Send send){
        const auto end=std::min(cursor+16,pending.size());
        while(cursor<end){
            if(cancel)return Result::Cancelled;
            if(!current())return Result::Changed;
            auto id=pending[cursor];
            if(!owned.count(id) && !send(id))return Result::Unavailable;
            ++cursor;
        }
        if(!current())return Result::Changed;
        return cancel?Result::Cancelled:cursor==pending.size()?Result::Complete:Result::Next;
    }
};
}
