// Four samples for gallery thumbnails, one per output pixel while dragging
// or displaying the full-size inspection. The overlay executes this
// once per uncached pose. The game thread and frame loop only use bitmaps.
inline void inspectMesh(const std::vector<unsigned char>& vertices,const Coatings& coat,float cx,float cy,float k,
                        float c,float s,float ct,float st,std::vector<float>& z,
                        std::vector<Sample>& surface,std::vector<uint8_t>& coverage,const FlightCamera* camera,const Turn& turn,int quality){
    struct Vertex {float x,y,z;Sample v;float scale=1;};
    struct Hit {float depth=-4;int8_t nx,ny,nz;uint8_t r,g,b,gloss;};
    const int samples=quality==0?2:1;
    const int width=quality==1?W:2*W,height=quality==1?H:2*H;
    // The inspector resolves one sample per pixel. Write to the final depth
    // and material planes directly instead of copying a second full frame.
    std::vector<Hit> buffer;
    // Keep the front cover separate. A window can precede its interior in
    // the draw list and a lamp lens must never occlude its own reflector.
    struct Cover {float depth=-4;int8_t x,y,z;uint8_t kind;};
    std::vector<Cover> glass;
    if(camera && samples>1)glass.resize(size_t(width)*height);
    surface.resize(z.size());
    if(samples!=1)buffer.resize(size_t(width)*height);
    const auto vertex=[&](size_t offset){
        Sample v{};
        std::memcpy(&v,vertices.data()+offset,stride);
        float vx=v.x,vy=v.y,vz=v.z;turn.rotate(vx,vy,vz);
        float right=vx*c-vz*s,front=vx*s+vz*c;
        if(camera){
            const auto pt=camera->project(right/60000.f,v.y/60000.f,front/60000.f);
            return Vertex{pt.x*2-.5f,pt.y*2-.5f,pt.depth,v,pt.scale};
        }
        const float depth=(front*ct+vy*st)/60000.f;
        const float lens=turn.lens(depth);
        return Vertex{(cx+right*k*lens)*samples-.5f,(cy+(front*st-vy*ct)*k*lens)*samples-.5f,depth*lens,v,lens};
    };
    // Ignore degenerate or unreasonably expensive input, even in a modified archive.
    uint64_t remaining=90ull*width*height;
    for(size_t q=0;q+3*stride<=vertices.size();q+=3*stride){
        auto a=vertex(q),b=vertex(q+stride),d=vertex(q+2*stride);
        const float bx=b.x-a.x,by=b.y-a.y,dx=d.x-a.x,dy=d.y-a.y;
        const float det=bx*dy-by*dx;
        if(std::abs(det)<.0001f)continue;
        int x0=std::max(0,int(std::ceil(std::min({a.x,b.x,d.x}))));
        int y0=std::max(0,int(std::ceil(std::min({a.y,b.y,d.y}))));
        int x1=std::min(width-1,int(std::max({a.x,b.x,d.x})));
        int y1=std::min(height-1,int(std::max({a.y,b.y,d.y})));
        if(x1<x0 || y1<y0)continue;
        uint64_t area=uint64_t(x1-x0+1)*(y1-y0+1);
        if(remaining<area)break;
        remaining-=area;
        const float inv=1.f/det;
        const size_t index=q/(3*stride);
        const auto* face=index<coat.faces.size()?&coat.faces[index]:nullptr;
        const auto* map=face && face->map && face->map<=coat.maps.size()?&coat.maps[face->map-1]:nullptr;
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
            float u=((x-a.x)*dy-(y-a.y)*dx)*inv;
            float v=((y-a.y)*bx-(x-a.x)*by)*inv;
            float w=1-u-v;
            if(std::min({u,v,w})<-.00001f)continue;
            // Use one perspective-correct interpolation for the chassis,
            // glass, shading normals and UVs. Affine screen-space depth
            // can put the interior in front of slanted windscreens.
            if(camera){
                const float reciprocal=1.f/(w*a.scale+u*b.scale+v*d.scale);
                u*=b.scale*reciprocal;v*=d.scale*reciprocal;w=1-u-v;
            }
            const auto idx=y*width+x;
            const float depth=w*a.z+u*b.z+v*d.z;
            if(depth<=(samples==1?z[idx]:buffer[idx].depth))continue;
            if(!glass.empty() && (a.v.gloss==248 || a.v.gloss==249)){
                auto& lens=glass[idx];
                if(depth>lens.depth)lens={depth,int8_t(w*a.v.nx+u*b.v.nx+v*d.v.nx),
                    int8_t(w*a.v.ny+u*b.v.ny+v*d.v.ny),int8_t(w*a.v.nz+u*b.v.nz+v*d.v.nz),a.v.gloss};
                continue;
            }
            Sample p{0,0,0,int8_t(w*a.v.nx+u*b.v.nx+v*d.v.nx),int8_t(w*a.v.ny+u*b.v.ny+v*d.v.ny),
                     int8_t(w*a.v.nz+u*b.v.nz+v*d.v.nz),a.v.r,a.v.g,a.v.b,a.v.gloss};
            if(map){
                // The live inspector uses its own perspective lens.
                float du=u,dv=v;
                if(!camera && turn.live){
                    float reciprocal=1.f/(w*a.scale+u*b.scale+v*d.scale);
                    du*=b.scale*reciprocal;dv*=d.scale*reciprocal;
                }
                face->shade(*map,du,dv,p,camera || quality==2);
            }
            if(samples==1){
                z[idx]=depth;
                surface[idx]=p;
            }else buffer[idx]={depth,p.nx,p.ny,p.nz,p.r,p.g,p.b,p.gloss};
        }
    }
    if(samples==1)return;
    coverage.resize(z.size());
    for(int y=0;y<H;++y)for(int x=0;x<W;++x){
        const int i=y*W+x;
        const Hit* row=buffer.data()+y*2*width+x*2;
        int nx=0,ny=0,nz=0,r=0,g=0,b=0,gloss=0,n=0;
        int windows=0,lenses=0,paint=0;
        for(int off:{0,1,width,width+1}){
            const auto& hit=row[off];
            if(!glass.empty()){
                const auto& cover=glass[2*y*width+2*x+off];
                if(cover.depth>hit.depth){
                    z[i]=std::max(z[i],cover.depth);
                    nx+=cover.x;ny+=cover.y;nz+=cover.z;
                    gloss+=cover.kind;++n;
                    windows+=cover.kind==249;lenses+=cover.kind==248;
                    if(hit.depth>-3){
                        const float dot=(hit.nx*cover.x+hit.ny*cover.y+hit.nz*cover.z)*(1.f/16129.f);
                        const float k=.43f+.54f*std::abs(dot);
                        r+=int(hit.r*k);g+=int(hit.g*k);b+=int(hit.b*k);
                    }else{r+=14;g+=25;b+=37;}
                    continue;
                }
            }
            if(hit.depth<-3)continue;
            z[i]=std::max(z[i],hit.depth);
            nx+=hit.nx;ny+=hit.ny;nz+=hit.nz;
            paint+=hit.gloss==202;
            r+=hit.r;g+=hit.g;b+=hit.b;gloss+=hit.gloss;++n;
        }
        if(!n)continue;
        coverage[i]=uint8_t(n);
        // These three values identify shaders, not continuous roughness.
        // Averaging them used to turn thin paint edges into bare metal.
        int finish=gloss/n;
        if(camera){
            if(windows*2>=n)finish=249;
            else if(lenses*2>=n)finish=248;
            else if(paint*2>=n)finish=202;
            else if(finish==249 || finish==248 || finish==202)finish-=2;
        }
        surface[i]={0,0,0,int8_t(nx/n),int8_t(ny/n),int8_t(nz/n),
                    uint8_t(r/n),uint8_t(g/n),uint8_t(b/n),uint8_t(finish)};
    }
}
