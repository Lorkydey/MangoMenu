// Runs on a separate thread. A cold installation keeps drawing the regular
// models while the standalone tool builds the two files from the local game.
namespace preview_cache {
namespace fs=std::filesystem;
struct Handle {
    HANDLE value;
    explicit Handle(HANDLE h):value(h){}
    Handle(const Handle&)=delete;
    ~Handle(){if(value && value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
};

bool enabled(const fs::path& ini){
    std::ifstream input(ini);
    if(!input)return false;
    bool previews=true,cache=true;
    std::string line;
    while(std::getline(input,line)){
        line.erase(std::remove_if(line.begin(),line.end(),[](char c){return c==' ' || c=='\t' || c=='\r';}),line.end());
        if(line.rfind("mango_previews=",0)==0)previews=line!="mango_previews=0";
        if(line.rfind("mango_preview_cache=",0)==0)cache=line!="mango_preview_cache=0";
    }
    return previews && cache;
}

// Use only the companion built alongside this particular DLL. Keep its file
// locked against replacement until CreateProcess has opened it.
bool verified(HANDLE exe){
    auto module=reinterpret_cast<HMODULE>(&__ImageBase);
    auto r=FindResourceW(module,MAKEINTRESOURCEW(104),MAKEINTRESOURCEW(10));
    if(!r || SizeofResource(module,r)!=32)return false;
    auto digest=LockResource(LoadResource(module,r));
    LARGE_INTEGER size{};
    if(!digest || !GetFileSizeEx(exe,&size) || size.QuadPart<=0 || size.QuadPart>64*1024*1024)return false;
    BCRYPT_HASH_HANDLE hash=nullptr;
    if(BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&hash,nullptr,0,nullptr,0,0)<0)return false;
    BYTE data[32768],actual[32];
    bool good=true;
    DWORD got=0;
    for(LONGLONG n=0;n<size.QuadPart;n+=got){
        if(!ReadFile(exe,data,sizeof(data),&got,nullptr) || !got ||
           BCryptHashData(hash,data,got,0)<0){good=false;break;}
    }
    good=good && BCryptFinishHash(hash,actual,sizeof(actual),0)>=0 && !std::memcmp(actual,digest,32);
    BCryptDestroyHash(hash);
    return good;
}

struct Job {
    fs::path dir;
    std::unique_ptr<mango_views::Store> result;
    HANDLE worker=nullptr;

    bool load(const fs::path& game){
        auto store=std::make_unique<mango_views::Store>(game,dir/mango_views::filename,dir);
        if(!store->complete() || mango_native::MaterialBook(dir/L"finishes.mmt").index.empty())return false;
        result=std::move(store);
        return true;
    }
    void prepare(const fs::path& mods){
        const auto assets=mods/L"MangoMenu";
        if(!mods.is_absolute() || !enabled(mango_settings::source(assets)) ||
           !fs::is_regular_file(mods/L"MangoMenu.asi"))return;
        const auto& game=mango_native::root();
        if(game.empty())return;
        if(mango_views::local().complete() &&
           !mango_native::MaterialBook(mango_native::legacyDir(game)/L"finishes.mmt").index.empty())return;
        dir=assets/L"cache"/L"previews-v2";
        if(load(game))return;
        const auto tool=assets/L"MangoPreviewCache.exe";
        PROCESS_INFORMATION pi{};
        {
            Handle file(CreateFileW(tool.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
            if(file.value==INVALID_HANDLE_VALUE || !verified(file.value)){
                vhLog("Mango: missing or mismatched preview helper, using regular 3D");return;
            }
            auto cmd=L"\""+tool.wstring()+L"\" --prepare --game-dir \""+game.wstring()+L"\" --cache-dir \""+dir.wstring()+L"\"";
            STARTUPINFOW si{sizeof(si)};
            if(!CreateProcessW(tool.c_str(),cmd.data(),nullptr,nullptr,FALSE,
                               CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS,nullptr,assets.c_str(),&si,&pi)){
                vhLog("Mango: cannot start preview preparation (%lu)",GetLastError());return;
            }
        }
        Handle process(pi.hProcess);
        CloseHandle(pi.hThread);
        vhLog("Mango: preparing local textures and vehicle views in the background");
        DWORD code=~0u;
        if(WaitForSingleObject(process.value,INFINITE)==WAIT_OBJECT_0)GetExitCodeProcess(process.value,&code);
        if(code==9){ // A manual preparation was already in progress.
            for(int i=0;i<600;i++){
                if(load(game))return;
                if(GetFileAttributesW((dir/L".mango-builder.lock").c_str())==INVALID_FILE_ATTRIBUTES)break;
                Sleep(1000);
            }
        }
        if(!load(game))vhLog("Mango: preview preparation unavailable (%lu), using regular 3D",code);
    }
    static DWORD WINAPI run(void* context){
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
        try {static_cast<Job*>(context)->prepare(vhDir());}
        catch(...){vhLog("Mango: could not read preview cache, using regular 3D");}
        return 0;
    }
    void start(){worker=CreateThread(nullptr,0,run,this,0,nullptr);}
    // All D2D state changes happen here on the overlay thread. Existing menu
    // IDs stay valid, including rows visited before preparation finished.
    bool install(){
        if(!result || mango_native::previewGeneration.load())return false;
        std::lock_guard<std::mutex> guard(g_texLock);
        mango_views::prepared=std::move(result);
        mango_native::usePreviewDir(dir);
        for(auto& t:g_textures){
            if(!mango_models::gameView(t.path))continue;
            if(t.bitmap)t.bitmap->Release();
            t.bitmap=nullptr;t.failed=false;t.galleryUse=0;t.pins.clear();
            t.firstView=t.path.compare(0,2,L"0#")==0 && mango_views::local().match(t.path.substr(2),0);
        }
        vhLog("Mango: detailed materials and fast vehicle previews ready");
        return true;
    }
    bool poll(){
        if(!worker || WaitForSingleObject(worker,0)!=WAIT_OBJECT_0)return false;
        CloseHandle(worker);worker=nullptr;
        return install();
    }
};
} // namespace preview_cache
