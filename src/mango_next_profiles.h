#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include <random>
#include <windows.h>

namespace nextbots {
struct Profile {
    std::wstring name, image, clip;
};
namespace profiles {
inline bool same(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_EQUAL;
}
inline bool realFolder(const std::wstring& dir) {
    auto attr=GetFileAttributesW(dir.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES && (attr&FILE_ATTRIBUTE_DIRECTORY) &&
           !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
}
struct File {
    std::wstring base, path;
    int type;
};
// Only regular local media. No playlists, shortcuts, symlinks or arbitrary paths from settings.
inline void scan(const std::wstring& dir, std::vector<Profile>& out, std::wstring group={}) {
    if (!realFolder(dir) || out.size()>=64) return;
    WIN32_FIND_DATAW f{};
    HANDLE h=FindFirstFileW((dir+L"\\*").c_str(), &f);
    if (h==INVALID_HANDLE_VALUE) return;
    std::vector<File> images, clips;
    std::vector<std::wstring> folders;
    static constexpr const wchar_t* formats[]={L".png",L".jpg",L".jpeg",L".wav",L".mp3",L".m4a",L".flac"};
    do {
        if (f.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM)) continue;
        std::wstring name=f.cFileName;
        if (name.empty() || name.front()==L'.') continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (group.empty() && folders.size()<64) folders.push_back(name);
            continue;
        }
        const auto dot=name.rfind(L'.');
        if (dot==std::wstring::npos || !dot) continue;
        const auto suffix=name.substr(dot);
        for (int i=0;i<7;++i) if (same(suffix,formats[i])) {
            auto& files=i<3?images:clips;
            if (files.size()<256) files.push_back({name.substr(0,dot),dir+L"\\"+name,i});
            break;
        }
    } while (FindNextFileW(h,&f));
    FindClose(h);
    auto byName=[](const File& a,const File& b){
        return same(a.base,b.base)?a.type<b.type:
               CompareStringOrdinal(a.base.c_str(),-1,b.base.c_str(),-1,TRUE)==CSTR_LESS_THAN;
    };
    std::sort(images.begin(),images.end(),byName);
    std::sort(clips.begin(),clips.end(),byName);
    std::wstring last;
    for (const auto& pic:images) {
        if (same(last,pic.base)) continue;
        last=pic.base;
        const auto match=std::find_if(clips.begin(),clips.end(),[&](const auto& c){return same(c.base,pic.base);});
        const bool single=same(images.front().base,images.back().base);
        const auto label=group.empty()?pic.base:(single?group:group+L" / "+pic.base);
        out.push_back({label,pic.path,match!=clips.end()?match->path:single&&clips.size()==1?clips[0].path:L""});
        if (out.size()>=64) return;
    }
    std::sort(folders.begin(),folders.end());
    for (const auto& folder:folders) {
        if(out.size()>=64) break;
        scan(dir+L"\\"+folder,out,folder);
    }
}
} // namespace profiles

// One shared voice, even in a crowd. The closest pursuer owns the spatial cue.
struct Voice {
    double due=0, last=-100;
    int previous=0;
    int variant(int setting, unsigned dice) {
        if (setting>0) return std::clamp(setting-1,0,5);
        // All five contours before the next cycle, never the same one twice in a row.
        if (!remaining) remaining=31;
        int available=remaining;
        if (previous>0 && available==31) available&=~(1<<(previous-1));
        int ids[5]{}, n=0;
        for (int i=0;i<5;++i) if (available&(1<<i)) ids[n++]=i+1;
        previous=ids[dice%n];
        remaining&=~(1<<(previous-1));
        return previous;
    }
    bool cue(double now,float distance,bool impact,int interval) {
        if (!std::isfinite(distance) || distance>88 || now-last<1.6 || (!impact && now<due)) return false;
        last=now;
        due=now+std::clamp(interval,3,20)*(1.+std::clamp((distance-12.)/75.,0.,.75));
        return true;
    }
    static float gain(int volume,float distance) {
        const float k=std::clamp((88.f-distance)/74.f,0.f,1.f);
        return .01f*std::clamp(volume,0,100)*k;
    }
private:
    int remaining=0;
};
} // namespace nextbots
