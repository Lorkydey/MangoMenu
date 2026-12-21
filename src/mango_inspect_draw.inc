// The workbench animates between game ticks. Keep input ownership in
// the menu; the overlay merely reads the position of an already accepted drag.
struct WorkshopClock {
    mango_scene::OrbitFilter filter;
    double next=0;
    DWORD delay()const{
        return next?DWORD(std::clamp(std::ceil(next-perfMs()),0.,15.)):250;
    }
    bool advance(std::vector<Item>& items,HWND target,bool fresh){
        if(!fresh && !next)return false;
        next=0;
        for(auto& it:items)if(it.motion){
            const auto& cmd=*it.motion;
            POINT p{};RECT rc{};
            const bool pointer=cmd.dragging && target==GetForegroundWindow() &&
                GetCursorPos(&p) && ScreenToClient(target,&p) && GetClientRect(target,&rc) &&
                PtInRect(&rc,p) && rc.bottom==cmd.height;
            const double now=perfMs();
            if(filter.tick(cmd,now*.001,fresh,pointer,p.x,p.y))next=now+1000./90.;
            const bool changed=!(it.orbit==filter.frame);
            it.orbit=filter.frame;
            return changed;
        }
        filter={};return false;
    }
};

struct WorkshopSurface {
    Microsoft::WRL::ComPtr<ID2D1Bitmap> bitmap;
    mango_scene::Model mesh;
    mango_scene::OrbitFrame pose;
    std::vector<mango_inspect::Point> pins;
    std::vector<mango_scene::Pixel> pixels;
    int textureId=-1;
    ID2D1Bitmap* render(ID2D1RenderTarget* rt,const Item& it){
        if(mesh.finishGeneration!=mango_native::previewGeneration.load(std::memory_order_acquire))textureId=-1;
        if(it.align==textureId && bitmap && pose==it.orbit)return bitmap.Get();
        if(it.align!=textureId){
            std::wstring path;
            {
                std::lock_guard<std::mutex> guard(g_texLock);
                if(it.align<0 || size_t(it.align)>=g_textures.size())return nullptr;
                path=g_textures[it.align].path;
            }
            textureId=-1;
            if(path.compare(0,2,L"0#")!=0 || path.find(L"\\kit_-")==path.npos ||
               !mango_models::load(mesh,path.substr(2)))return nullptr;
        }
        const mango_scene::Turn turn(it.orbit.yaw,it.orbit.pitch);
        if(!mesh.project(it.orbit.fine?mango_scene::Turn::fine:0,pixels,nullptr,&pins,&turn))return nullptr;
        const UINT scale=pixels.size()==4*mango_scene::N?2:1;
        const auto size=D2D1::SizeU(mango_scene::W*scale,mango_scene::H*scale);
        if(!bitmap || bitmap->GetPixelSize().width!=size.width){
            const auto props=D2D1::BitmapProperties(D2D1::PixelFormat(
                DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
            if(FAILED(rt->CreateBitmap(size,pixels.data(),size.width*4,props,bitmap.ReleaseAndGetAddressOf())))return nullptr;
        }else if(FAILED(bitmap->CopyFromMemory(nullptr,pixels.data(),size.width*4))){
            bitmap.Reset();return nullptr;
        }
        pose=it.orbit;textureId=it.align;
        return bitmap.Get();
    }
};

// The menu has its own strip. Pan and zoom are pure bitmap transforms.
// One guide joins the active menu row to its projected socket, if visible.
void paintWorkshop(ID2D1RenderTarget* rt,IDWriteFactory*,ID2D1SolidColorBrush* brush,
                   ID2D1Bitmap* bitmap,const mango_inspect::Sheet& view,
                   const std::vector<mango_inspect::Point>& points,int w,int h){
    using D2D1::Point2F;
    const float unit=std::min(w/1580.f,h/1080.f);
    const float edge=view.edge*w;
    const float width=std::min((w-edge)*1.01f,1.51f*h)*view.scale;
    const float height=width*mango_scene::H/mango_scene::W;
    const float left=(w+edge-width)*.5f+w*view.panX,top=(h-height)*.5f+view.panY*h;
    rt->PushAxisAlignedClip(D2D1::RectF(edge,h*.07f,float(w),h*.92f),D2D1_ANTIALIAS_MODE_ALIASED);
    rt->DrawBitmap(bitmap,D2D1::RectF(left,top,left+width,top+height),view.fade,
                   D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    if(view.socket && view.focus>0){
        auto anchor=std::find_if(points.begin(),points.end(),[&](const auto& a){return a.slot==view.socket;});
        if(anchor!=points.end()){
            float x=left+anchor->x*width,y=top+anchor->y*height;
            if(x>edge+18*unit && x<w-12*unit && y>h*.085f && y<h*.90f){
                auto start=Point2F(edge,view.row*h);
                auto elbow=Point2F(edge+std::min(36*unit,(x-edge)*.5f),start.y);
                auto end=Point2F(x,y);
                auto paint=[&](uint32_t color){
                    auto c=colour(color);c.a*=view.fade*view.focus;brush->SetColor(c);
                };
                for(int pass=0;pass<2;++pass){
                    paint(pass?0xFFCA7EDB:0x05070AA6);
                    float stroke=std::max(.9f,(pass?1.18f:2.9f)*unit);
                    rt->DrawLine(start,elbow,brush,stroke);
                    rt->DrawLine(elbow,end,brush,stroke);
                }
                auto ring=D2D1::Ellipse(end,8*unit,8*unit);
                paint(0x0F1622DE);rt->FillEllipse(ring,brush);
                paint(0xFFC368FF);rt->DrawEllipse(ring,brush,std::max(1.f,1.6f*unit));
                rt->FillEllipse(D2D1::Ellipse(end,3*unit,3*unit),brush);
            }
        }
    }
    rt->PopAxisAlignedClip();
}
