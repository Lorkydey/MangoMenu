// An immediate first-view hit needs no geometry. Prepare one model only if
// the selection settles. No game calls, WIC, D2D or menu locks on this thread.
class VehicleStandby {
    std::mutex guard;
    std::wstring selected;
    std::unique_ptr<mango_scene::Model> ready;
    HANDLE changed=nullptr,worker=nullptr;
    bool stop=false;

    static DWORD WINAPI run(void* context){
        auto& self=*static_cast<VehicleStandby*>(context);
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
        for(;;){
            if(WaitForSingleObject(self.changed,INFINITE)!=WAIT_OBJECT_0)return 0;
            std::wstring key;
            for(;;){
                {
                    std::lock_guard<std::mutex> hold(self.guard);
                    if(self.stop)return 0;
                    key=self.selected;
                }
                if(key.empty() || WaitForSingleObject(self.changed,180)!=WAIT_OBJECT_0)break;
            }
            if(key.empty())continue;
            auto next=std::make_unique<mango_scene::Model>();
            if(!mango_models::load(*next,key) || !next->highDetail)continue;
            std::lock_guard<std::mutex> hold(self.guard);
            if(self.selected==key)self.ready.swap(next);
        }
    }
public:
    // Called only on the overlay thread. Coalesce scrolling into the final
    // choice, never queue a separate job for every row or keep old models.
    void select(std::wstring key){
        if(key.empty() && !worker)return;
        if(!worker){
            changed=CreateEventW(nullptr,FALSE,FALSE,nullptr);
            if(!changed)return;
            worker=CreateThread(nullptr,0,run,this,0,nullptr);
            if(!worker){CloseHandle(changed);changed=nullptr;return;}
        }
        std::unique_ptr<mango_scene::Model> old;
        std::lock_guard<std::mutex> hold(guard);
        if(selected==key)return;
        selected=std::move(key);
        old.swap(ready);
        SetEvent(changed);
    }
    bool take(const std::wstring& key,mango_scene::Model& model){
        std::unique_ptr<mango_scene::Model> loaded;
        {
            std::lock_guard<std::mutex> hold(guard);
            if(!ready || ready->key!=key)return false;
            loaded.swap(ready);
        }
        model=std::move(*loaded);
        return true;
    }
    ~VehicleStandby(){
        if(!worker)return;
        {
            std::lock_guard<std::mutex> hold(guard);
            stop=true;
        }
        SetEvent(changed);
        WaitForSingleObject(worker,INFINITE);
        CloseHandle(worker);CloseHandle(changed);
    }
};

// The hook's window thread owns the worker, never a DLL static destructor.
thread_local VehicleStandby* vehicleStandby=nullptr;
void selectVehicleView(const std::vector<Item>& items){
    if(!vehicleStandby)return;
    std::wstring key;
    {
        std::lock_guard<std::mutex> lock(g_texLock);
        for(auto& item:items)if(item.kind==IMAGE_ && item.align>=0 && size_t(item.align)<g_textures.size()){
            const auto& t=g_textures[item.align];
            if(t.firstView){key=t.path.substr(2);break;}
            // Keep a prepared model through a zoom or rotation until decode
            // can consume it. take() checks the full path including paint.
            if((t.path.find(L"\\cars\\")!=t.path.npos || t.path.find(L"\\groups\\")!=t.path.npos)
                && mango_models::gameView(t.path))return;
        }
    }
    vehicleStandby->select(std::move(key));
}
