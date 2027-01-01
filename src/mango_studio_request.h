#pragma once
#include "mango_character.h"
#include "mango_manager_store.h"
#include "mango_actor.h"
#include <charconv>

// Private, one-shot reply from the process we launched. No watcher or
// startup replay. Only numeric arguments and named appearance sliders.
namespace wardrobe { bool studioModel(int who,const std::string& model,int variation); }
namespace mango_studio {
constexpr DWORD result=0x4D103u, view=0x4D104u;
inline bool open(DWORD code){
    const int who=int(code-view)%2;
    const int page=code-view<2?wardrobe::studioTattoos(who):wardrobe::studioHair(who);
    if(page<=0||page>=ui::menuCount())return false;
    ui::open();
    ui::push(page);
    return true;
}
struct Request {
    int who=-1;
    enum Action { Actor, Shape, Salon, Model } kind=Actor;
    std::string model;
    int variant=0;
    int idle=0, mood=0, seconds=0;
    char part='A';
    uint32_t item=0;
    std::map<std::string,int> edits;
};
inline bool parse(const std::string& data, Request& out) {
    if(data.size()<3 || data.size()>4096 || data[1]!=' ' || (data[0]!='0' && data[0]!='1'))return false;
    Request q;
    q.who=data[0]-'0';
    const char* p=data.data()+2;
    const auto end=data.data()+data.size();
    auto number=[&](int& n) {
        auto res=std::from_chars(p,end,n);
        p=res.ptr;
        return res.ec==std::errc{};
    };
    if(*p=='R'){
        q.kind=Request::Model;
        if(++p!=end)return false;
    }else if(*p=='M'){
        q.kind=Request::Model;
        if(++p==end||*p++!=' ')return false;
        const char* start=p;
        while(p<end && ((*p>='a'&&*p<='z')||(*p>='0'&&*p<='9')||*p=='_'))++p;
        if(start==p||p-start>96||p==end||*p!=' ')return false;
        q.model.assign(start,p++);
        if(!number(q.variant)||p!=end||q.variant<0||q.variant>127)return false;
    }else if(*p=='A'||*p=='I'||*p=='E'){
        q.part=*p++;
        auto field=[&](int& n){ return p!=end && *p++==' ' && number(n); };
        // Older combined requests carry a retired first field. Consume it
        // without applying it or changing the meaning of the remaining fields.
        int legacy=0;
        if(q.part=='A' && (!field(legacy)||unsigned(legacy)>4))return false;
        if(q.part!='E' && !field(q.idle))return false;
        if(q.part!='I' && (!field(q.mood)||!field(q.seconds)))return false;
        if(p!=end||!mango_actor::detail::valid(q.idle,q.mood,q.seconds))return false;
    }else if(*p=='W'){
        q.kind=Request::Salon;
        if(end-p!=10 || p[1]!=' ')return false;
        auto res=std::from_chars(p+2,end,q.item,16);
        if(res.ptr!=end || res.ec!=std::errc{} || !q.item)return false;
    }else if(*p=='F'||*p=='B'){
        q.kind=Request::Shape;
        const bool face=*p++=='F';
        while(p<end){
            if(*p++!=' '||q.edits.size()>=36)return false;
            const auto start=p;
            while(p<end && ((*p>='a'&&*p<='z')||*p=='_'))++p;
            if(p==end||p==start||p-start>32||*p!='=')return false;
            auto key=(face?"face.":"body.")+std::string(start,p);
            ++p;int value=0;
            if(!number(value)||value< -100||value>(face?100:150)||!q.edits.emplace(key,value).second)return false;
        }
        if(q.edits.empty())return false;
    }else return false;
    out=std::move(q);
    return true;
}
inline bool consume(DWORD pid){
    auto folder=util::dataDir();
    if(!pid||folder.empty())return false;
    folder+=L"Workshop";
    auto attr=GetFileAttributesW(folder.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY)||(attr&FILE_ATTRIBUTE_REPARSE_POINT))return false;
    const auto path=folder+L"\\studio_"+std::to_wstring(pid)+L".request";
    std::string data;
    {
        mango_manager_store::storage::File file{CreateFileW(path.c_str(),GENERIC_READ|DELETE,0,nullptr,OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
        BY_HANDLE_FILE_INFORMATION info{};
        if(file.h==INVALID_HANDLE_VALUE||!GetFileInformationByHandle(file.h,&info)||
           (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))||info.nNumberOfLinks!=1)return false;
        FILE_DISPOSITION_INFO remove{TRUE};
        if(!SetFileInformationByHandle(file.h,FileDispositionInfo,&remove,sizeof(remove)))return false;
        if(info.nFileSizeHigh || info.nFileSizeLow>4096 || !info.nFileSizeLow)return false;
        data.resize(info.nFileSizeLow);
        DWORD len=0;
        if(!ReadFile(file.h,data.data(),info.nFileSizeLow,&len,nullptr)||len!=data.size())return false;
    }
    Request q;
    if(!parse(data,q) || game::originalCharacter()!=(q.who?0xD058819Fu:0x072B3FF4u))return false;
    if(q.kind==Request::Model)return wardrobe::studioModel(q.who,q.model,q.variant);
    if(q.kind==Request::Shape)return bodyshape::studioEdit(q.who,q.edits);
    if(q.kind==Request::Salon)return wardrobe::studioWear(q.who,q.item);
    return mango_actor::apply(q.idle,q.mood,q.seconds,q.part);
}
}
