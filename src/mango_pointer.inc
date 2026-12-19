// Restore only a cursor lock we released ourselves on this VODKA window.
struct BenchPointer {
    HWND owner=nullptr;
    bool manual=false,primed=false,down=false,pan=false;
    float wheel=0;
    mango_inspect::Pointer raw{};
    mango_scene::Drag drag;
    using Read=HWND(*)(mango_inspect::Pointer*,unsigned);
    static Read reader(){
        static auto read=reinterpret_cast<Read>(
            GetProcAddress(GetModuleHandleW(L"ViceHook.dll"),"mangoInspectPointer"));
        return read;
    }
    static bool ours(HWND hwnd){
        DWORD pid=0;
        return hwnd && GetWindowThreadProcessId(hwnd,&pid) && pid==GetCurrentProcessId();
    }
    static bool toggle(HWND hwnd){
        if(!ours(hwnd))return false;
        constexpr LPARAM key=1|(0x40<<16);
        if(!PostMessageW(hwnd,WM_KEYDOWN,VK_F6,key))return false;
        PostMessageW(hwnd,WM_KEYUP,VK_F6,key|LPARAM(0xC0000000u));
        return true;
    }
    void end(){
        if(raw.width && reader())reader()(nullptr,0);
        if(owner)toggle(owner);
        *this={};
    }
    void poll(){
        HWND hwnd=reader()?reader()(&raw,sizeof raw):nullptr;
        if(!hwnd || raw.width<=0 || raw.height<=0){
            drag.stop();primed=down=pan=false;
            wheel=0;return;
        }
        RECT limit{};POINT origin{};
        if(keyPressed(VK_F6)){owner=nullptr;manual=true;}
        if(!owner && !manual && layer()==Layer::Vodka && ours(hwnd) &&
           GetClipCursor(&limit) && ClientToScreen(hwnd,&origin)){
            RECT expected{origin.x+1,origin.y+1,origin.x+raw.width-1,origin.y+raw.height-1};
            if(EqualRect(&expected,&limit) && toggle(hwnd))owner=hwnd;
        }
        const bool inside=raw.x>=0 && raw.x<raw.width && raw.y>=0 && raw.y<raw.height;
        wheel=inside?raw.wheel/float(WHEEL_DELTA):0;
        if(!raw.held && !raw.pan)primed=true;
        if(!inside)primed=false;
        down=raw.held && primed && !raw.pan;
        pan=raw.pan && primed;
        if(down || pan){
            PAD::DISABLE_CONTROL_ACTION(0,util::joaat("INPUT_AIM"),TRUE);
            PLAYER::DISABLE_PLAYER_FIRING(game::player(),TRUE);
            PAD::DISABLE_CONTROL_ACTION(0,util::joaat("INPUT_ATTACK"),TRUE);
            PAD::DISABLE_CONTROL_ACTION(0,util::joaat("INPUT_VEH_ATTACK"),TRUE);
        }
    }
} benchPointer;
