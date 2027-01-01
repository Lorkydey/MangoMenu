// Keyboard / pad own the selection. Only the Apply button consumes a left click.
// A compatible variant can be inspected without rebuilding the catalog.
struct BenchUI {
    enum Page {Parts,Options,Tools} page=Parts;
    int slot=0,tool=0,apply=-1,index=0,first=0,lastPose=-1;
    static constexpr int visible=9;
    double frame=-1,lastDraw=-1,entry=0,motion=0,nextKey=0;
    float zoom=1,target=1,panX=0,panY=0,destX=0,destY=0;
    int prevX=0,prevY=0;
    float yaw=0,pitch=0;
    int pose()const{
        if(!benchPointer.drag.turned)return 0;
        mango_scene::Drag cameraPose;
        cameraPose.spin(yaw,pitch);
        return cameraPose.pose(0);
    }
    bool panning=false,resetting=false;
    bool wasDown=false,buttonHeld=false,applyClick=false;
    static constexpr float buttonRight=.977f,buttonTop=.033f,buttonH=.051f;
    static float buttonW(){return std::clamp(.24f/winAspect(),.12f,.18f);}
    bool overApply()const{
        const auto& p=benchPointer;
        if(apply<0 || !p.primed || p.raw.width<=0 || p.raw.height<=0)return false;
        float x=float(p.raw.x)/p.raw.width,y=float(p.raw.y)/p.raw.height;
        return x>=buttonRight-buttonW() && x<=buttonRight && y>=buttonTop && y<=buttonTop+buttonH;
    }
    float selector=-1;
    std::string model,lastKit;
    int size(const std::vector<Item>& rows)const{
        if(page==Tools)return int(rows.size())-tool;
        if(page==Options)return int(rows[slot].socket->options.size());
        return tool+(apply>=0)+1;
    }
    void align(Frame& f,const std::vector<Item>& rows){
        int n=size(rows);
        index=std::clamp(index,0,n-1);
        first=std::clamp(first,std::max(0,index-visible+1),std::min(index,std::max(0,n-visible)));
        if(page==Parts && index<tool)slot=index;
        f.sel=page==Tools?tool+index:page==Options?slot:index<tool?index:
              index==tool && apply>=0?apply:tool;
        clampScroll(f,int(rows.size()));
    }
    void show(Page next,int pos,Frame& f,const std::vector<Item>& rows){
        page=next;index=pos;first=std::max(0,index-visible/2);selector=-1;
        align(f,rows);
    }
    bool sync(Frame& f,const std::vector<Item>& rows,double now){
        if(rows.empty() || rows.front().mangoImage.empty())return false;
        int split=0;
        while(split<int(rows.size()) && rows[split].socket)++split;
        if(split==int(rows.size()))return false;
        bool fresh=model!=rows.front().mangoImage || frame<0 || now<frame;
        if(fresh){
            *this={};model=rows.front().mangoImage;entry=motion=now;
            frame=now;benchPointer.drag={};
        }
        apply=-1;
        for(int i=split;i<int(rows.size());++i)if(rows[i].applyPending){apply=i;break;}
        if(fresh || split!=tool){
            tool=split;slot=0;
            show(tool?Parts:Tools,0,f,rows);
        }else align(f,rows);
        return true;
    }
    void camera(double now){
        auto& p=benchPointer;
        float dt=float(std::clamp(now-frame,.001,.1));
        if(now-frame>.25){p.drag.stop();panning=false;}
        frame=now;p.poll();
        // A drag crossing Apply must never equip an item. Release over the
        // button after a press on that same button, with focus throughout.
        const bool inside=overApply() && !p.pan;
        if(!inside)buttonHeld=false;
        if(p.down && !wasDown && inside)buttonHeld=true;
        applyClick=buttonHeld && wasDown && !p.down && inside;
        if(!p.down)buttonHeld=false;
        wasDown=p.down;
        const bool recenter=keyPressed(VK_TAB) || keyPressed('R') || padTap(0x0080);
        if(recenter){
            p.drag={};yaw=pitch=0;resetting=true;panning=false;
            zoom=target=1;panX=panY=destX=destY=0;motion=now;
        }
        if(!p.pan && !p.down)resetting=false;
        const bool analog=g_padFront && !g_capturing && !recenter && !p.pan && !p.down;
        if(analog){
            const auto travel=[](int v){return std::max(0,v-40)/215.f;};
            const float scale=travel(g_menuPad.rightTrigger)-travel(g_menuPad.leftTrigger);
            if(scale)target=std::clamp(target*std::exp(dt*1.35f*scale),.68f,2.1f);
        }
        if(p.wheel)target=std::clamp(target*std::exp(p.wheel*.115f),.68f,2.1f);
        if(p.pan && !resetting){
            p.drag.stop();
            if(panning){
                destX=std::clamp(destX+float(p.raw.x-prevX)/p.raw.width,-.28f,.28f);
                destY=std::clamp(destY+float(p.raw.y-prevY)/p.raw.height,-.36f,.36f);
            }
            prevX=p.raw.x;prevY=p.raw.y;panning=true;
        }else panning=false;
        auto follow=[dt](float& a,float b,float speed){
            a+=(b-a)*(1-std::exp(-speed*dt));
            if(std::abs(a-b)<.00015f)a=b;
        };
        follow(zoom,target,20);follow(panX,destX,39);follow(panY,destY,39);
        p.drag.move(p.down && !buttonHeld && !resetting,p.raw.x,p.raw.y,p.raw.height,dt);
        if(analog){
            const float x=padAxis(g_menuPad.rx),y=padAxis(g_menuPad.ry);
            if(x || y){
                p.drag.stop();
                if(padHeld(0x0100)){
                    destX=std::clamp(destX+x*dt*.42f,-.28f,.28f);
                    destY=std::clamp(destY-y*dt*.55f,-.36f,.36f);
                }else p.drag.spin(x*155.f*dt,-y*105.f*dt);
                motion=now;
            }
        }
        const bool left=keyPressed(VK_PRIOR),right=keyPressed(VK_NEXT);
        if(left || right || (now>=nextKey && (keyDown(VK_PRIOR)||keyDown(VK_NEXT)))){
            p.drag.stop();p.drag.spin((left || keyDown(VK_PRIOR))?-5.f:5.f,0);
            nextKey=now+((left||right)?.21:.043);
        }
        // Filter tiny input jitter. Always take the short way around ±180°.
        const float gap=std::remainder(p.drag.horizontal-yaw,360.f);
        follow(yaw,yaw+gap,44.f);
        yaw=std::remainder(yaw,360.f);
        follow(pitch,p.drag.vertical,44.f);
    }
} bench;

bool armoryInput(Frame& f,double now){
    auto& rows=get(f.menu).items;
    auto& b=bench;
    if(!b.sync(f,rows,now))return false;
    b.camera(now);
    if(g_btn[B_BACK].pressed || keyPressed(VK_ESCAPE)){
        if(b.page!=BenchUI::Parts && b.tool)b.show(BenchUI::Parts,b.slot,f,rows);
        else pop();
        return true;
    }
    if((b.applyClick || padTap(0x8000)) && b.apply>=0){
        if(*rows[b.apply].applyPending)return true;
        // Staging may rebuild every row. Keep the action and socket alive
        // across refresh and never fall back to the old draft on failure.
        auto action=rows[b.apply];
        if(b.page==BenchUI::Options){
            auto socket=rows[b.slot].socket;
            const int choice=b.index;
            if(choice!=socket->staged && !socket->choose(choice,true))return true;
            b.show(BenchUI::Parts,b.slot,f,rows);
        }
        activate(action);
        return true;
    }
    if((keyPressed(VK_SPACE) || padTap(0x4000)) && b.tool){
        if(b.page==BenchUI::Tools)b.show(BenchUI::Parts,b.slot,f,rows);
        else b.show(BenchUI::Tools,0,f,rows);
        return true;
    }
    auto steps=[](int btn,int key){
        return g_btn[btn].fired?std::max(1,g_arrowCount[key-VK_LEFT]):0;
    };
    int vertical=steps(B_DOWN,VK_DOWN)-steps(B_UP,VK_UP);
    int horizontal=steps(B_RIGHT,VK_RIGHT)-steps(B_LEFT,VK_LEFT);
    const auto turn=[&](int dir){
        int count=b.size(rows);
        b.index=((b.index+dir)%count+count)%count;
        b.align(f,rows);
    };
    if(vertical)turn(vertical);
    if(horizontal && !vertical){
        if(b.page==BenchUI::Parts && b.index<b.tool)
            b.show(BenchUI::Options,rows[b.slot].socket->staged,f,rows);
        if(b.page==BenchUI::Options)turn(horizontal);
    }
    if(b.page==BenchUI::Parts && b.index<b.tool && (keyPressed('N') || padTap(0x0040))){
        auto rename=rows[b.slot].onRight;
        if(rename)rename();
        return true;
    }
    if(!g_btn[B_SELECT].pressed)return true;
    if(b.page==BenchUI::Options){
        auto socket=rows[b.slot].socket;
        int selected=b.index;
        b.show(BenchUI::Parts,b.slot,f,rows);
        if(selected!=socket->staged)socket->choose(selected,false);
    }else if(b.page==BenchUI::Tools){
        activate(rows[b.tool+b.index]);
    }else if(b.index<b.tool){
        b.show(BenchUI::Options,rows[b.slot].socket->staged,f,rows);
    }else if(b.index==b.tool && b.apply>=0){
        activate(rows[b.apply]);
    }else b.show(BenchUI::Tools,0,f,rows);
    return true;
}

bool drawArmory(Frame& f,double now){
    auto& rows=get(f.menu).items;
    auto& b=bench;
    if(!b.sync(f,rows,now))return false;
    menuScale=1.f;
    const bool parts=b.page==BenchUI::Parts,options=b.page==BenchUI::Options;
    const bool partFocus=options || (parts && b.index<b.tool);
    auto& row=rows[b.slot];
    const int count=b.size(rows);
    const int fixed=parts?count-b.tool:0;
    int total=std::min(count-fixed,BenchUI::visible)+fixed;
    int first=parts?std::clamp(b.index-BenchUI::visible+1,0,std::max(0,b.tool-BenchUI::visible)):b.first;
    const int scrolling=total-fixed;
    int selected=parts && b.index>=b.tool?scrolling+b.index-b.tool:b.index-first;
    const float s=std::min(1.f,winAspect()/1.6f);
    const float x=.023f,w=std::clamp(.373f/winAspect(),.181f,.295f);
    const float y=.137f,h=.0435f,head=.102f,pad=.017f/winAspect();
    const float body=y+head;
    auto ease=[](double t){
        float v=float(std::clamp(t,0.,1.));return 1.f-(1-v)*(1-v)*(1-v);
    };
    float appear=ease((now-b.entry+.025)/.17);
    g_alpha*=appear;
    float dt=float(std::clamp(now-b.lastDraw,0.,.1));
    b.lastDraw=now;
    if(b.selector<0 || std::abs(selected-b.selector)>2.01f)b.selector=float(selected);
    else b.selector+=(selected-b.selector)*(1-std::exp(-36.f*dt));
    if(std::abs(b.selector-selected)<.005f)b.selector=float(selected);

    const auto& base=rows[b.tool];
    const auto& partsKey=options?row.socket->options[b.index].kit:base.kit;
    // Do not copy the full row (actions, preset strings and closures) each frame.
    auto* entry=mango_native::find(util::toWide(base.mangoImage));
    Item build;
    build.mangoImage=base.mangoImage;build.mangoFamily=base.mangoFamily;
    build.studioTitle=base.studioTitle;build.studioFlags=base.studioFlags;
    build.kit=entry && !entry->similar?"-"+partsKey:"-";
    const auto& drag=benchPointer.drag;
    // Current ViceHook keeps one texture handle per build. Orbit angles and
    // release velocity are separate from the key, even for sub-degree moves.
    using Live=BOOL(*)(int,const mango_inspect::Motion*,unsigned);
    static auto live=reinterpret_cast<Live>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"),"mangoInspectLive"));
    const int pose=live?0:b.pose();
    if(pose!=b.lastPose || build.kit!=b.lastKit){
        b.lastPose=pose;b.lastKit=build.kit;b.motion=now;
    }
    const bool settled=!live && now-b.motion>.17 && !drag.held;
    int id=entry?viewTexture(illustration(build,false,entry),pose+(settled?mango_scene::Turn::fine:0)):-1;
    const bool direct=id>=0 && !entry->similar;
    if(id<0)id=viewTexture(illustration(build,false),pose);
    mango_inspect::Sheet spec{};
    spec.fade=g_alpha;
    spec.edge=x+w;
    spec.row=body+(b.selector+.5f)*h;
    spec.panX=b.panX;spec.panY=b.panY;
    spec.socket=partFocus && direct?row.focusSlot:0;
    spec.scale=b.zoom*(.965f+.035f*appear);
    spec.focus=drag.held || b.panning?.35f:1.f;
    using Inspect=BOOL(*)(int,const mango_inspect::Sheet*,unsigned);
    static auto inspect=reinterpret_cast<Inspect>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"),"mangoInspect"));
    mango_inspect::Motion cmd{};
    cmd.view=spec;cmd.yaw=drag.horizontal;cmd.pitch=drag.vertical;
    cmd.reset=!drag.turned;cmd.dragging=drag.held;
    if(drag.held){
        cmd.x=drag.x;cmd.y=drag.y;cmd.height=benchPointer.raw.height;
    }else{
        cmd.vx=drag.vx;cmd.vy=drag.vy;
    }
    const bool overlay=id>=0 && (live?live(id,&cmd,sizeof cmd):inspect && inspect(id,&spec,sizeof spec));
    constexpr uint32_t white=0xF5F7F9FF,amber=0xFFC36AFF,muted=0xA7B5C4FF;
    const float center=(1+spec.edge)*.5f;
    if(!overlay){
        const float width=std::min(.715f,1.46f/winAspect())*spec.scale,height=width*winAspect()*.55f;
        if(id>=0)menuImage(id,center-width/2+b.panX,.5f-height/2+b.panY,width,height,g_alpha);
        else text(i18n::tr("Preview unavailable"),center,.5f,.019f*s,muted,1);
    }
    if(b.apply>=0){
        const float width=b.buttonW(),left=b.buttonRight-width;
        auto& action=rows[b.apply];
        const bool busy=*action.applyPending;
        const auto bg=busy?0x253343F5u:b.buttonHeld?0xE19932FFu:b.overApply()?0xFFDA98FFu:amber;
        rect(left,b.buttonTop,width,b.buttonH,bg);
        const auto actionName=busy?i18n::tr("Applying..."):(g_usingPad?padButtonName(0x8000)+"  ":"")+i18n::tr("Apply");
        text(fit(actionName,width*.9f,.019f*s),left+.5f*width,b.buttonTop+.5f*b.buttonH,.019f*s,
             busy?white:0x101722FF,1);
    }
    // A compact rail stays fixed while the model moves.
    const float end=body+total*h;
    auto line=[&](float at){rect(x+pad,at,w-2*pad,PY(1),0x92A7BC40);};
    auto label=[&](const std::string& str,float at,float size,uint32_t color){
        text(fit(str,w-2*pad,size*s),x+pad,at,size*s,color,0);
    };
    auto value=[&](const std::string& str,float at,float size,uint32_t color){
        text(str,x+w-pad,at,size*s,color,2);
    };
    rect(x,y,w,head,0x0F1620F5);
    rect(x,y,w,PY(3),amber);
    label(i18n::tr(get(f.menu).title),y+.037f,.022f,white);
    std::string heading=parts?"PARTS":options?row.socket->name:"TOOLS";
    label(fit(i18n::tr(heading),w-2*pad-.055f,.015f*s),y+.078f,.015f,amber);
    value(util::fmt("%02d / %02d",b.index+1,count),y+.078f,.014f,muted);
    rect(x,body,w,scrolling*h,0x0B111AE0);
    if(fixed)rect(x,body+scrolling*h,w,fixed*h,0x18202BEF);
    rect(x,body+b.selector*h,w,h,0x394251EA);
    rect(x,body+b.selector*h,PX(3),h,amber);
    for(int j=0;j<total;++j){
        int i=j<scrolling?j+first:b.tool+j-scrolling;
        bool applyRow=parts && i==b.tool && b.apply>=0;
        float cy=body+(j+.5f)*h;
        bool active=i==b.index;
        std::string title,detail;
        if(parts && i<b.tool){
            const auto& socket=*rows[i].socket;
            title=socket.name;
            detail=socket.staged?socket.options[socket.staged].label:"None";
            if(detail==title)detail="Fitted";
        }else if(parts){
            if(i==b.tool)line(cy-.5f*h);
            if(applyRow){
                title="Apply";
                auto& action=rows[b.apply];
                detail=action.value?action.value():"";
            }
            else{title="Tools";detail=g_usingPad?padButtonName(0x4000):"Space";}
        }else if(options){
            const auto& socket=*row.socket;
            title=socket.options[i].label;
            detail=i==socket.staged?"✓":active?"Preview":"";
        }else{
            const auto& tool=rows[b.tool+i];
            title=tool.label;
            if(tool.type==Type::Toggle && tool.b)detail=*tool.b?"On":"Off";
            if(tool.type==Type::Link)detail="›";
        }
        const float valueSize=.0154f*s;
        auto shown=fit(i18n::tr(detail),.44f*w,valueSize);
        float reserve=detail.empty()?0.f:estW(shown,valueSize)+pad;
        label(fit(i18n::tr(title),w-2*pad-reserve,.0173f*s),cy,.0173f,
              active || applyRow?amber:white);
        value(shown,cy,.0154f,active || (options && i==row.socket->staged)?amber:muted);
    }
    if(count>total){
        const float track=(total-fixed)*h/(count-fixed);
        rect(x+w-PX(2),body+track*first,PX(2),track*(total-fixed),0xCFDBE5AC);
    }
    rect(x,end,w,.088f,0x101722EC);line(end);
    std::string hint=options?"Enter   Select     /     Back   Cancel":
        partFocus?"← →   Preview     /     Enter   Open":"Enter   Select     /     Back   Return";
    if(g_usingPad)hint=padButtonName(0x1000)+"  "+i18n::tr("Select")+"    /    "+padButtonName(0x2000)+"  "+i18n::tr("Back")+"    /    "+padButtonName(0x4000)+"  "+i18n::tr("Tools");
    label(i18n::tr(hint),end+.024f,.0146f,white);
    if(options && !spec.socket)label(i18n::tr("No 3D preview for this part"),end+.061f,.0143f,amber);
    else if(g_usingPad)label(i18n::tr("R-stick  Rotate")+"    "+padButtonName(kPadLT)+"/"+padButtonName(kPadRT)+"  "+i18n::tr("Zoom")+"    "+padButtonName(0x0080)+"  "+i18n::tr("Reset"),end+.061f,.013f,muted);
    else label(i18n::tr("LMB Rotate    RMB Pan    Wheel Zoom    Tab Reset"),end+.061f,.013f,muted);
    return true;
}
