#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <set>
#include <vector>

// One queue per physical container. A committed transaction is not evidence
// of ownership. Only items read back from that container count.
namespace wardrobe::closet {
struct Queue {
    static constexpr size_t batch=16;
    std::vector<uint32_t> pending;
    std::set<uint32_t> owned;
    size_t cursor=0,confirmed=0;
    uint32_t children=0;

    void start(const std::vector<uint32_t>& candidates,const std::set<uint32_t>& have,uint32_t count){
        *this={};
        children=count;
        owned=have;
        std::set<uint32_t> unique;
        for(auto id:candidates)
            if(id && !owned.count(id) && unique.insert(id).second)pending.push_back(id);
    }
    void verify(const std::set<uint32_t>& actual,uint32_t count){
        children=count;
        owned=actual;
        confirmed=0;
        for(size_t i=0;i<cursor;++i)confirmed+=owned.count(pending[i]);
    }
    bool done()const{return cursor==pending.size();}
    std::vector<uint32_t> next()const{
        std::vector<uint32_t> ids;
        for(size_t i=cursor;i<std::min(cursor+batch,pending.size());++i)
            if(!owned.count(pending[i]))ids.push_back(pending[i]);
        return ids;
    }
    void advance(size_t count=batch){cursor=std::min(cursor+count,pending.size());}
};
}

// A slot offer may encode the four GUID words in record order, or with
// the two words of each 64-bit half swapped. Never compare only the low
// half. Refuse genuine ambiguity, including offers in both encodings.
namespace wallet::purchases {
constexpr size_t entrySize=0x38;
inline const uint8_t* destination(const uint64_t parent[2],const uint8_t* entries,
                                  uint32_t count,uint32_t capacity,uint32_t& slot){
    slot=0;
    if(!parent || !(parent[0]|parent[1]) || !entries || count>capacity || count>256)return nullptr;
    auto reverse=[](uint64_t half){return (half<<32)|(half>>32);};
    const uint64_t swapped[]={reverse(parent[0]),reverse(parent[1])};
    const uint8_t* best=nullptr;
    for(uint32_t i=0;i<count;++i){
        const uint8_t* row=entries+i*entrySize;
        if(std::memcmp(row,swapped,16) && std::memcmp(row,parent,16))continue;
        int64_t fits;
        uint32_t id;
        std::memcpy(&fits,row+0x20,8);
        std::memcpy(&id,row+0x30,4);
        if(!id || fits<=0)continue;
        if(best && (id!=slot || std::memcmp(row,best,16))){
            slot=0;
            return nullptr;
        }
        best=row;
        slot=id;
    }
    return best;
}
}
