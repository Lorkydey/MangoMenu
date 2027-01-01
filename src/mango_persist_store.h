// Separate from inventory, settings, garage slots and the game's own saves.
// Only durable data belongs here. Ped/vehicle handles die with the session.
#pragma once
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>

namespace mango_persist {
constexpr int onFoot = -2;
constexpr int maxSeat = 30;
constexpr size_t maxBytes = 84 * 1024;
constexpr uint64_t storyBody(int lead) {
    return lead==1 ? 0xFBF1DAE41545B75Dull : lead==0 ? 0x6B13B6B43F959856ull : 0;
}
struct Pose {
    float x=0, y=0, z=0, heading=0;
    bool valid() const {
        return std::fabs(x)<20000 && std::fabs(y)<20000 && z>=-200 && z<=2500 &&
            std::fabs(heading)<=6.4f && (x!=0 || y!=0 || z!=0);
    }
};
struct Snapshot {
    int lead=-1, seat=onFoot;
    int64_t stamp=0;
    std::string session;
    Pose player, parked;
    uint64_t donor=0;
    int look=0;
    std::string outfit, car;

    bool valid() const {
        const auto clean=[](const std::string& field,size_t max){
            if(field.size()>max)return false;
            for(unsigned char c:field)if(c<32 || c==127)return false;
            return true;
        };
        if(!storyBody(lead) || stamp<=0 || stamp>32503680000ll || !player.valid() ||
           seat<onFoot || seat>maxSeat || !clean(session,40) || session.empty() ||
           session.find_first_not_of("0123456789ABCDEF-")!=std::string::npos ||
           !clean(outfit,16384) || !clean(car,65536) || look<0 || look>127 ||
           (donor ? !outfit.empty() : look!=0))return false;
        if(car.empty())return seat==onFoot && !parked.x && !parked.y && !parked.z && !parked.heading;
        if(!parked.valid())return false;
        return seat==onFoot || (std::hypot(parked.x-player.x,parked.y-player.y)<40 &&
                               std::fabs(parked.z-player.z)<12);
    }
};

// A torn write or an edited line invalidates the whole record. Still check
// models, kit parts and clothing in game before using any of the data.
inline uint32_t checksum(const std::string& data) {
    uint32_t n=2166136261u;
    for(unsigned char c:data)n=(n^c)*16777619u;
    return n;
}
inline std::string serialize(const Snapshot& s) {
    if(!s.valid())return {};
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << "MangoResume/1\n" << s.lead << ' ' << s.seat << ' ' << s.stamp << ' '
           << s.session << ' ' << s.donor << ' ' << s.look << '\n' << std::setprecision(9);
    for(const auto& p:{s.player,s.parked})
        stream << p.x << ' ' << p.y << ' ' << p.z << ' ' << p.heading << '\n';
    stream << s.outfit << '\n' << s.car << '\n';
    auto data=stream.str();
    return data+std::to_string(checksum(data))+'\n';
}
inline bool parse(const std::string& data,int lead,Snapshot& result) {
    if(data.empty() || data.size()>maxBytes || data.back()!='\n')return false;
    std::istringstream input(data);
    input.imbue(std::locale::classic());
    Snapshot s;
    std::string header;
    if(!std::getline(input,header) || header!="MangoResume/1" ||
       !(input>>s.lead>>s.seat>>s.stamp>>s.session>>s.donor>>s.look) || s.lead!=lead)return false;
    for(auto p:{&s.player,&s.parked})if(!(input>>p->x>>p->y>>p->z>>p->heading))return false;
    if(input.get()!='\n' || !std::getline(input,s.outfit) || !std::getline(input,s.car) ||
       serialize(s)!=data)return false;
    result=std::move(s);
    return true;
}

// The first write in a new game keeps a separate copy of the previous
// session. Never roll that backup on every tick or on a plugin hot reload.
inline bool rollPrevious(const Snapshot& before,const Snapshot& next) {
    return before.valid() && next.valid() && before.lead==next.lead && before.session!=next.session;
}
struct AutoClock {
    double since=-1, next=0, last=-1;
    void reset(){since=last=-1;}
    bool due(double now,bool ready) {
        if(!ready){reset();return false;}
        if(last<0 || now<last || now-last>2.)since=now;
        last=now;
        if(now-since<8. || now<next)return false;
        next=now+15.;
        return true;
    }
};
} // namespace mango_persist
