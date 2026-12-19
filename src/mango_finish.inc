// A side stream keeps the original MNG3 vertex format and the flat-material
// fallback independent from the local texture cache.
struct FinishMap {
    unsigned w=0,h=0,kind=0;
    uint64_t offset=0;
    std::vector<unsigned char> texels;
    const unsigned char* at(int x,int y)const{
        return texels.data()+6*((unsigned(y)&(h-1))*w+(unsigned(x)&(w-1)));
    }
    void lookup(float u,float v,bool linear,uint8_t* result)const{
        float x=u*w,y=v*h;
        if(!linear){
            std::memcpy(result,at(int(std::floor(x)),int(std::floor(y))),6);
            return;
        }
        x-=.5f;y-=.5f;
        int i=int(std::floor(x)),j=int(std::floor(y));x-=i;y-=j;
        auto a=at(i,j),b=at(i+1,j),c=at(i,j+1),d=at(i+1,j+1);
        for(int k=0;k<6;++k){
            const float top=a[k]+(b[k]-a[k])*x;
            result[k]=uint8_t(top+(c[k]+(d[k]-c[k])*x-top)*y+.5f);
        }
    }
};
struct FinishUV {float u=0,v=0;};
struct FinishFace {
    FinishUV a,b,c;
    uint16_t map=0;
    int8_t tx=0,ty=0,tz=0,bx=0,by=0,bz=0;
    // The tangent basis follows the part through attachment, mirroring and
    // orientation. Perturb before the camera rotation so highlights track it.
    void shade(const FinishMap& image,float u,float v,Sample& p,bool smooth)const{
        uint8_t t[6];
        image.lookup(a.u+(b.u-a.u)*u+(c.u-a.u)*v,a.v+(b.v-a.v)*u+(c.v-a.v)*v,smooth,t);
        float strength=.45f;
        if(image.kind==1){
            float light=t[0]*(1.f/128.f);
            p.r=channel(p.r*light);p.g=channel(p.g*light);p.b=channel(p.b*light);
            p.gloss=uint8_t((p.gloss+3*t[3])/4);
            strength=.72f;
        }else if(image.kind==2){
            // Body paint comes from the chosen swatch. Retain the game's
            // panel detail without copying mask channels as colour.
            const float light=1.f+(int(t[0])-128)*(p.gloss==202?.003f:.005f);
            p.r=channel(p.r*light);p.g=channel(p.g*light);p.b=channel(p.b*light);
            if(p.gloss==202)strength=.26f;
        }else if(t[3]){
            p.r=channel(p.r*.23f+t[0]*.77f);
            p.g=channel(p.g*.23f+t[1]*.77f);
            p.b=channel(p.b*.23f+t[2]*.77f);
        }
        const float du=(int(t[4])-128)*(strength/127.f),dv=(int(t[5])-128)*(strength/127.f);
        float x=p.nx+tx*du+bx*dv,y=p.ny+ty*du+by*dv,z=p.nz+tz*du+bz*dv;
        const float inv=127.f/std::sqrt(std::max(1.f,x*x+y*y+z*z));
        p.nx=int8_t(x*inv);p.ny=int8_t(y*inv);p.nz=int8_t(z*inv);
    }
};
struct Coatings {
    std::vector<FinishMap> maps;
    std::vector<FinishFace> faces;
};
