// Only the standalone helper links this function. The game never loads the
// decoder, and all generated textures stay on the player's own PC.
extern "C" int mango_build_materials(const wchar_t* gameDir,const wchar_t* outputFile);

namespace {
const char* reason(int code){
    switch(code){
    case 2:return "Check the command arguments.";
    case 3:return "Drag the supported game folder onto MangoPreviewCache.exe.";
    case 4:case 5:return "The showroom images could not be loaded.";
    case 8:return "Check the MangoMenu cache folder and its write permissions.";
    case 9:return "Another copy is already preparing the cache.";
    case 10:return "Keep at least 1 GiB free on the cache drive.";
    case 11:return "The local texture pages could not be prepared.";
    case 12:return "The vehicle previews did not pass verification.";
    case 13:return "Close any programs using the cache and try again.";
    default:return "The regular preview renderer remains available.";
    }
}

bool safeFolder(fs::path p){
    if(!p.is_absolute() || p.native().size()<3 || p.native()[1]!=L':')return false;
    const auto drive=GetDriveTypeW(p.root_path().c_str());
    if(drive!=DRIVE_FIXED && drive!=DRIVE_REMOVABLE)return false;
    for(;;p=p.parent_path()){
        DWORD a=GetFileAttributesW(p.c_str());
        if(a==INVALID_FILE_ATTRIBUTES || !(a&FILE_ATTRIBUTE_DIRECTORY) || (a&FILE_ATTRIBUTE_REPARSE_POINT))return false;
        if(p==p.root_path())return true;
    }
}
bool ensureFolder(const fs::path& dir){
    if(!safeFolder(dir.parent_path()))return false;
    if(!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    return safeFolder(dir);
}
bool regularOrMissing(const fs::path& p){
    DWORD a=GetFileAttributesW(p.c_str());
    if(a==INVALID_FILE_ATTRIBUTES)return GetLastError()==ERROR_FILE_NOT_FOUND;
    return !(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
struct BuildLock {
    HANDLE handle;
    DWORD error;
    explicit BuildLock(const fs::path& path)
        :handle(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
                            FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr)),
         error(handle==INVALID_HANDLE_VALUE?GetLastError():ERROR_SUCCESS){}
    ~BuildLock(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}
};

// Keep incomplete files out of the live location. The lock makes leftovers
// from an interrupted run safe to discard. Never walk or erase a directory.
struct Stage {
    fs::path dir;
    bool clear()const{
        if(!safeFolder(dir))return false;
        for(const auto* name:{L"finishes.mmt.part",L"finishes.mmt",filename}){
            auto path=dir/name;
            if(!regularOrMissing(path) || (!DeleteFileW(path.c_str()) && GetLastError()!=ERROR_FILE_NOT_FOUND))return false;
        }
        return true;
    }
    ~Stage(){
        try {if(clear())RemoveDirectoryW(dir.c_str());}catch(...){}
    }
};

int prepare(int argc,wchar_t**argv,const std::vector<Pixel>* plates[]){
    SetPriorityClass(GetCurrentProcess(),BELOW_NORMAL_PRIORITY_CLASS);
    const auto& game=mango_native::root();
    if(!safeFolder(game))return 3;
    if(argc>1){
        // locate() may have selected a fallback game. An explicit request
        // must never silently use another copy.
        fs::path requested(argc==2?argv[1]:argv[3]);
        std::error_code ec;
        if(!safeFolder(requested) || !fs::equivalent(requested,game,ec) || ec)return 3;
    }
    fs::path dir;
    if(argc<=2){
        wchar_t module[32768];
        DWORD n=GetModuleFileNameW(nullptr,module,DWORD(std::size(module)));
        if(!n || n>=std::size(module))return 8;
        const auto location=fs::path(module).parent_path();
        if(_wcsicmp(location.filename().c_str(),L"MangoMenu") ||
           _wcsicmp(location.parent_path().filename().c_str(),L"mods"))return 8;
        dir=location/L"cache"/L"previews-v2";
    }else{
        dir=fs::path(argv[5]).lexically_normal();
        if(dir.filename().empty())dir=dir.parent_path();
    }
    if(dir.filename()!=L"previews-v2" || !dir.is_absolute())return 8;
    const auto parent=dir.parent_path();
    if(!_wcsicmp(parent.filename().c_str(),L"cache") && !ensureFolder(parent))return 8;
    if(!ensureFolder(dir))return 8;
    BuildLock lock(dir/L".mango-builder.lock");
    if(lock.handle==INVALID_HANDLE_VALUE)
        return lock.error==ERROR_FILE_EXISTS || lock.error==ERROR_SHARING_VIOLATION ? 9 : 8;
    const auto finishes=dir/L"finishes.mmt",views=dir/filename;
    if(!regularOrMissing(finishes) || !regularOrMissing(views))return 8;
    mango_native::usePreviewDir(dir);
    if(!mango_native::MaterialBook(finishes).index.empty() && verify(views,plates))return 0;

    Stage stage{dir/L".mango-building"};
    if(!ensureFolder(stage.dir) || !stage.clear())return 8;
    ULARGE_INTEGER available{};
    if(!GetDiskFreeSpaceExW(dir.c_str(),&available,nullptr,nullptr) || available.QuadPart<(1ull<<30))return 10;

    const auto part=stage.dir/L"finishes.mmt.part";
    const auto materials=stage.dir/L"finishes.mmt",images=stage.dir/filename;
    puts("1/2  Reading local textures...");
    if(mango_build_materials(game.c_str(),part.c_str())!=0 ||
       !MoveFileExW(part.c_str(),materials.c_str(),MOVEFILE_WRITE_THROUGH) ||
       mango_native::MaterialBook(materials).index.empty())return 11;
    puts("2/2  Rendering vehicle previews...");
    mango_native::usePreviewDir(stage.dir);
    if(!generate(images,plates,true) || !verify(images,plates))return 12;

    // Both files live on the same volume. Renames preserve modification
    // timestamps, and the final index fingerprints the material file.
    constexpr DWORD flags=MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING;
    if(!MoveFileExW(materials.c_str(),finishes.c_str(),flags) ||
       !MoveFileExW(images.c_str(),views.c_str(),flags))return 13;
    return 0;
}
}
