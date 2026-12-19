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
