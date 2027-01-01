#include "mango_chaos_deck.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
    using D=roulette::Deck<42>;
    D deck;
    D::Set all;
    std::mt19937 gen(8792);
    auto none=deck.ballot(all,gen);
    assert(deck.draw(all,gen,none,nullptr)==-1 && deck.last==-1);
    all.set();
    for(int cycle=0;cycle<1000;cycle++) {
        D::Set seen;
        for(int i=0;i<42;i++){
            int old=deck.last,older=deck.penultimate;
            auto proposals=deck.ballot(all,gen);
            assert(proposals[0]>=0 && proposals[1]>=0 && proposals[2]>=0);
            assert(proposals[0]!=proposals[1] && proposals[1]!=proposals[2] && proposals[0]!=proposals[2]);
            int card=deck.draw(all,gen,proposals,nullptr);
            assert(card>=0 && card!=old && card!=older && !seen[card]);
            seen.set(card);
        }
        assert(seen==all);
    }
    const int votes[]={100,8,2};
    auto p=deck.ballot(all,gen);
    auto changed=all;changed.reset(p[0]);
    assert(deck.draw(changed,gen,p,votes)==p[1]); // winning card is no longer playable
    for(int i=0;i<10000;i++){
        auto pool=D::Set((uint64_t(gen())<<32)|gen());
        auto offer=deck.ballot(all,gen);
        int last=deck.last;
        int next=deck.draw(pool,gen,offer,votes);
        assert(next>=0 && pool[next] && (pool.count()==1||next!=last));
    }
    D::Set single;single.set(9);
    assert(deck.draw(single,gen,none,nullptr)==9 && deck.draw(single,gen,none,nullptr)==9);
    unsigned flags=0;
    for(auto& card:roulette::standard){
        assert(card.flags && card.name[0]);
        for(auto& other:roulette::standard)
            if(&card!=&other)assert(card.flags!=other.flags && std::strcmp(card.name,other.name)!=0);
        flags|=card.flags;
    }
    assert((flags&roulette::sandboxMask)==roulette::sandboxMask);
    roulette::Clock t;
    uint32_t ms=UINT32_MAX-400;
    t.advance(0,ms,true);
    for(int i=1;i<=600;i++){
        ms+=50;
        t.advance(i*.05,ms,true);
        assert((t.elapsed+1e-8>=30.)==(i==600));
    }
    assert(!t.advance(45,ms,true)); // game on pause
    assert(!t.advance(45.1,1000,true)); // save reloaded
    t.pause();
    assert(!t.advance(89,50000,true));
    assert(std::abs(t.elapsed-30.)<1e-8);
    t={};
    t.advance(80,0,false);t.advance(110,0,false);
    assert(t.elapsed==30.);
    puts("PASS 42000 full-deck draws, 10000 context switches, votes, timing, pause and wrap");
}
