#pragma once
#include "core.h"
#include "mango_manager.h"
#include <cstring>

// One snapshot for the ASI and desktop companion. Only the module gates
// are persisted. Starting a chase, enabling cheats etc. is always explicit.
namespace mango_manager_store {
constexpr int moduleCount=mango_manager::Count;
struct State {
    int profile=0;
    bool hasWheel=true; // absent from historical six- and seven-module snapshots
    bool enabled[4][moduleCount]{
        {1,1,1,1,1,1,1,0}, {0,0,0,0,0,0,0,0}, {1,1,0,1,0,0,1,0}, {1,0,1,1,1,1,1,0}
    };
};
namespace storage {
constexpr const char* names[]={"Default","Story","Sandbox","Chaos"};
constexpr const char* keys[]={"nextbots","tools","chaos","playground","powers","parody","cj","favorites_wheel","super_speed","dont_stop_driving"};
static_assert(std::size(keys)==moduleCount);
inline State last{};
inline bool legacyWheel=false;
inline void inheritWheel(State& s){
    s.hasWheel=false;
    s.enabled[s.profile][mango_manager::FavoritesWheel]=legacyWheel;
}
inline bool valid=true;
struct File {
    HANDLE h;
    ~File(){if(h!=INVALID_HANDLE_VALUE) CloseHandle(h);}
};
inline std::string strip(const std::string& value){
    auto start=value.find_first_not_of(" \t\r");
    return start==std::string::npos ? std::string{} :
        value.substr(start,value.find_last_not_of(" \t\r")-start+1);
}
inline bool parse(const std::string& data,State& s){
    if(data.empty() || data.size()>16384 || data.find('\0')!=data.npos)return false;
    bool sections[5]{};
    unsigned fields[4]{};
    bool profile=false;
    int tab=-1;
    State next{};
    for(size_t a=data.compare(0,3,"\xEF\xBB\xBF")==0?3:0; a<data.size();){
        auto b=data.find('\n',a);
        const auto row=strip(data.substr(a,b-a));
        a=b==data.npos ? data.size() : b+1;
        if(row.empty()||row[0]==';'||row[0]=='#')continue;
        if(row[0]=='[' && row.back()==']'){
            auto key=strip(row.substr(1,row.size()-2));
            tab=_stricmp(key.c_str(),"Manager")==0 ? 4 : -1;
            for(int i=0;i<4;i++)if(!_stricmp(key.c_str(),names[i]))tab=i;
            if(tab<0 || sections[tab])return false;
            sections[tab]=true;
            continue;
        }
        const auto eq=row.find('=');
        if(tab<0 || eq==row.npos)return false;
        const auto key=strip(row.substr(0,eq)), value=strip(row.substr(eq+1));
        if(value.size()!=1 || value[0]<'0' || value[0]>(tab==4?'3':'1'))return false;
        if(tab==4){
            if(profile || _stricmp(key.c_str(),"Profile"))return false;
            profile=true; next.profile=value[0]-'0';
            continue;
        }
        int i=0;
        while(i<moduleCount && _stricmp(key.c_str(),keys[i]))++i;
        if(i==moduleCount || (fields[tab]&(1u<<i)))return false;
        fields[tab]|=1u<<i;
        next.enabled[tab][i]=value=="1";
    }
    // Older releases stored six, seven or eight complete fields in every profile.
    // Reject mixed layouts so a partial write never resets an existing module.
    constexpr auto six=(1u<<6)-1, seven=(1u<<7)-1, eight=(1u<<8)-1, complete=(1u<<moduleCount)-1;
    if(!profile || (fields[0]!=six && fields[0]!=seven && fields[0]!=eight && fields[0]!=complete))return false;
    for(auto mask:fields)if(mask!=fields[0])return false;
    if(fields[0]<eight)inheritWheel(next);
    s=next; return true;
}
inline std::string encode(const State& s){
    std::string text="[Manager]\r\nProfile="+std::to_string(s.profile)+"\r\n";
    for(int p=0;p<4;p++){
        text+="[";text+=names[p];text+="]\r\n";
        for(int i=0;i<moduleCount;i++){text+=keys[i];text+=s.enabled[p][i]?"=1\r\n":"=0\r\n";}
    }
    return text;
}
inline bool read(const std::wstring& path,State& state){
    File f{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                       OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    if(f.h==INVALID_HANDLE_VALUE){
        if(GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
        state=State{}; inheritWheel(state); return true;
    }
    BY_HANDLE_FILE_INFORMATION info{};
    if(!GetFileInformationByHandle(f.h,&info) || info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT ||
       info.nFileSizeHigh || info.nFileSizeLow>16384 || !info.nFileSizeLow)return false;
    DWORD len=0;
    std::string bytes(info.nFileSizeLow,0);
    return ReadFile(f.h,bytes.data(),DWORD(bytes.size()),&len,nullptr) && len==bytes.size() && parse(bytes,state);
}
inline bool write(const std::wstring& path,const State& s){
    const auto temp=path+L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64())+L".tmp";
    const auto text=encode(s);
    bool ok=false;
    {
        File f{CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
        if(f.h==INVALID_HANDLE_VALUE)return false;
        DWORD n=0;
        ok=WriteFile(f.h,text.data(),DWORD(text.size()),&n,nullptr)&&n==text.size()&&FlushFileBuffers(f.h);
    }
    if(ok && MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    DeleteFileW(temp.c_str());
    return false;
}
inline bool change(int profile,int module,bool enabled){
    if(profile<0||profile>3||module< -1||module>=moduleCount)return false;
    auto dir=util::dataDir();
    if(dir.empty())return false;
    File lock{CreateFileW((dir+L"manager.lock").c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
                          FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    if(lock.h==INVALID_HANDLE_VALUE)return false; // never wait on the script fiber
    State fresh{};
    if(!read(dir+L"manager.ini",fresh))return false;
    if(module<0)fresh.profile=profile;
    else if(fresh.profile!=profile)return false;
    else fresh.enabled[profile][module]=enabled;
    fresh.hasWheel=true;
    if(!write(dir+L"manager.ini",fresh))return false;
    last=fresh; valid=true;
    return true;
}
} // namespace storage
inline State load(){
    auto dir=util::dataDir();
    storage::valid=!dir.empty() && storage::read(dir+L"manager.ini",storage::last);
    return storage::last;
}
inline bool setProfile(int profile){ return storage::change(profile,-1,false); }
inline bool setModule(int expectedProfile,int module,bool enabled){
    return module>=0 && storage::change(expectedProfile,module,enabled);
}
}
