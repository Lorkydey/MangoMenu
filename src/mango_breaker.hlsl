// Mango Menu: world-space breaking face above native swim cells.
// Camera basis, tide height and local crest coordinates come from the same
// simulation as the surface physics. Only the HDR scene is touched, before UI.
float mn_hash(float2 p) {
    float3 q=frac(p.xyx*float3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return frac((q.x+q.y)*q.z);
}
float mn_noise(float2 p) {
    float2 i=floor(p),u=frac(p);
    u=u*u*(3.0-2.0*u);
    return lerp(lerp(mn_hash(i),mn_hash(i+float2(1,0)),u.x),
                lerp(mn_hash(i+float2(0,1)),mn_hash(i+1),u.x),u.y);
}
float mn_fbm(float2 p) {
    float r=0;
    [unroll] for(int k=0;k<4;k++){
        r+=mn_noise(p)*(0.535*exp2(-float(k)));
        p=float2(1.70*p.x+1.23*p.y,-1.23*p.x+1.70*p.y)+float2(5.1,7.3);
    }
    return r;
}
// Distances in crest heights. Ocean at x > 0, beach at x < 0.
float mn_sm(float a,float b,float w){
    float h=max(w-abs(a-b),0.);
    return min(a,b)-.25*h*h/w;
}
// The front is unbounded along the coast. Vary its local speed and height
// without an end cap, unbounded bend or tile-relative coordinate reset.
float4 mn_shape(float y,float time,float ph){
    float bank=sin(y*.00634+.123*time);
    float broad=sin(y*.02587-.32*time+1.87+.82*bank);
    float ledge=sin(y*.05313-.17*time-1.42);
    float ribs=sin(y*.14347+.7*ledge+.705*time);
    float shoal=sin(y*.01681+.64*bank+.32*broad-.30);
    float progress=(ph-.121-.089*shoal+.018*ledge+.004*ribs)*2.86;
    float fold=smoothstep(.07,1.09,progress);
    float heave=.967+.066*broad+.042*ledge+.013*ribs+.004*sin(y*.397+time*1.1);
    float height=heave*(1.-.08*smoothstep(.81,1.29,progress));
    float sweep=.049*broad+.028*ledge+.008*ribs+.063*bank-.037*fold;
    return float4(height,sweep,fold,progress);
}
float mn_water(float3 p,float H,float time,float ph,out float4 pos,out float4 state){
    float4 sh=mn_shape(p.y,time,ph);
    // Narrow waves still span the minimum width of the metre-grid shelves.
    float offshore=p.x/max(12.,H);
    float x=(offshore-sh.y)/sh.x;
    float z=p.z/(H*sh.x);
    float roll=sh.z;
    float tear=sin(p.y*.35+p.x*.18-.85*time)*sin(p.y*.13-p.z*.285-.99*time);
    z+=.012*roll*tear*smoothstep(.22,.62,z);
    float breakup=sin(p.y*.476-p.z*.44-time*1.59+.87*tear);
    float thick=.040+roll*(.053+.014*tear+.009*breakup);
    // Curved front, flat fetch behind it, narrowing towards the crest.
    float b=max(.72-z,0.);
    float face=(-x-.10-1.24*b*b-1.86*max(.14-z,0.))*(.91-.58*b);
    // At the rear, join the long return slope to the short overhang.
    // Measure the tail in nominal heights so the swim shelves stay inside.
    float wake=(.919+.28*(sh.x-.9))*(1.-smoothstep(.20,4.05,offshore));
    float back=z-lerp(.931-.114*x-.075*x*x,wake/sh.x,smoothstep(-.018,.33,offshore));
    float body=-mn_sm(-face,-back,.18);
    float angle=min(3.14159,.265+3.22*roll);
    float2 enddir=float2(cos(angle),sin(angle));
    float2 q=float2((x+.286)*1.36,z-.706);
    float cut=q.y*enddir.x-q.x*enddir.y;
    float ring=max(abs(length(q)-.25)-thick,max(cut,-q.y));
    float2 tip=.25*enddir;
    float fallTime=saturate((sh.w-.79)/.375);
    float fall=.734*fallTime*fallTime;
    float2 seek=q-tip;
    seek.y+=clamp(-seek.y,0.,fall);
    float drop=length(seek)-thick;
    float tube=mn_sm(ring,drop,.023);
    float sd=mn_sm(body,tube,.11);
    pos=float4(x,z,tube,face);
    state=float4(sh.x,roll,sh.w,.706+tip.y-fall);
    return sd*H*sh.x*.90;
}
float mn_dist(float3 p,float H,float time,float ph){
    float4 dummy,meta;
    return mn_water(p,H,time,ph,dummy,meta);
}
[numthreads(8,8,1)]
void mango_breaker(uint3 at:SV_DispatchThreadID) {
    uint w,h;
    scene.GetDimensions(w,h);
    if(at.x>=w || at.y>=h) return;
    float3 eye=mango[0].xyz;
    float H=mango[0].w;
    float time=mango[2].w;
    float phase=mango[3].w;
    float foam=mango[5].w;
    float2 uv=(at.xy+.5)/float2(w,h);
    float2 xy=float2(uv.x*2-1,1-uv.y*2)*float2((float)w/h,1);
    float vFov=mango[6].z;
    float th=(vFov>.12 && vFov<2.8)?tan(.5*vFov):mango[1].w;
    float3 ray=mango[1].xyz+(mango[2].xyz*xy.x+mango[3].xyz*xy.y)*th;
    // Slab culling: do not shade pixels looking away from the front.
    float rayLen=length(ray);
    float spanX=max(12.,H);
    float2 invRay=rcp(ray.xz+float2(abs(ray.xz)<.000001)*.000002);
    float2 m1=(float2(-1.57*spanX,-.03*H)-eye.xz)*invRay;
    float2 m2=(float2(4.06*spanX,1.45*H)-eye.xz)*invRay;
    float2 nearW=min(m1,m2),farW=max(m1,m2);
    float lo=max(.08,max(nearW.x,nearW.y));
    float hi=min(6000./rayLen,min(farW.x,farW.y));
    if(hi<lo || H<.5) return;
    float zn=min(abs(mango[6].x),abs(mango[6].y));
    float zf=max(abs(mango[6].x),abs(mango[6].y));
    if(zn<.001 || zn>2.0)zn=(zf>.001 && zf<2.)?zf:.1;
    float depthZ=depth.Load(int3(uint2(uv*float2(width,height)),0));
    float farRatio=zf>100?zn/zf:0;
    float distanceZ=zn/max(.0000001,depthZ*(1.-farRatio)+farRatio);
    if(distanceZ<=lo) return;
    hi=min(hi,distanceZ);
    // When the near plane enters the body all rays can hit it in the
    // same frame. Use a single eye distance for a gentle handoff to the
    // native water view, independent of resolution and camera pitch.
    float handoff=1.;
    if(eye.x>-1.55*spanX && eye.x<4.05*spanX && eye.z<1.38*H){
        float clearance=mn_dist(eye,H,time,phase);
        float soften=clamp(.104*H,1.30,11.);
        handoff=smoothstep(.15,soften,clearance);
        if(handoff<.001)return;
    }
    float t=lo;
    float best=1.e4, nearest_t=lo;
    float touch=1.e4;
    float4 pos=0,st=0;
    float hitTol=max(.022,.001*H);
    [loop] for(int idx=0;idx<42;idx++){
        hitTol=max(hitTol,min(.025*H,.00073*t*rayLen));
        float err=mn_water(eye+t*ray,H,time,phase,pos,st);
        if(pos.z<touch && pos.w>.03 && pos.x<-.23){
            touch=pos.z;
        }
        if(err<best){best=err;nearest_t=t;}
        if(err<hitTol||t>=hi)break;
        t=min(hi,t+max(.012,err*.78/rayLen));
    }
    // Rays under a curling lip and those looking along the shore can spend
    // the whole budget skimming one surface while another is still ahead.
    // Search farther in every direction, including exactly parallel rays.
    if(best>hitTol && t<hi){
        float anchor=(.45*spanX-eye.x)*invRay.x;
        float l=t,r=t;
        float stepSize=.048*H/rayLen;
        [loop] for(int k=0;k<12;k++){
            r=min(hi,l+stepSize);
            if(anchor>l)r=min(anchor,r);
            float d=mn_dist(eye+ray*r,H,time,phase);
            if(d<=0.){
                [loop] for(int j=0;j<10;j++){
                    float mid=(l+r)*.5;
                    if(mn_dist(eye+mid*ray,H,time,phase)>0.)l=mid;
                    else r=mid;
                }
                nearest_t=r;
                best=0.;
                break;
            }
            if(d<best){best=d;nearest_t=r;}
            if(r>=hi)break;
            l=r;
            stepSize*=1.83;
        }
    }
    bool mist=best>hitTol*1.04;
    if(best>H*.167||nearest_t>=distanceZ)return;
    t=nearest_t;
    float3 p=eye+t*ray;
    float sd=mn_water(p,H,time,phase,pos,st);
    float z=pos.y;
    float range=t*rayLen;
    float fade=smoothstep(0.,max(.32,hitTol),distanceZ-t)*mango[5].x;
    fade*=1.-smoothstep(3000.,6000.,range);
    float Hc=st.x*H;
    if(fade<.005||z<-.01||(mist&&z<.48&&st.z<.75))return;
    float3 dx=float3(.28,0,0);
    float3 N=normalize(float3(mn_dist(p+dx,H,time,phase),mn_dist(p+dx.zxy,H,time,phase),mn_dist(p+dx.yzx,H,time,phase))-sd+.00001);
    float age=time;
    float ht=Hc;
    float surf=saturate(z);
    float fall=st.y;
    float load=saturate(.53-.38*sin(p.y*.017-.21)+.16*sin(p.y*.053-age*.25));
    float back=smoothstep(.012,.49,p.x/spanX);
    float yy=p.y;
    float zz=p.z+.26*p.x*(1.-smoothstep(.42,.91,z))-.89*max(p.x,0.);
    // Material advection. The rising mass is sheared sideways by the lip.
    float2 q=float2(yy-.155*zz+3.1*age,zz-4.3*age);
    float big=mn_fbm(q*float2(.026,.028));
    q+=float2(7.6,4.2)*(big-.5);
    float curl=mn_fbm(q*float2(.082,.045));
    float flow=mn_fbm((q+curl*2.4)*float2(.24,.116));
    float rip=mn_fbm((q+.86*flow)*float2(.75,.95));
    float fine=mn_noise(q*float2(1.48,2.1));
    float3 V=normalize(-ray);
    float hot=saturate(dot(V,normalize(float3(-.84,.46,-.08))));
    float tilt=saturate(.6*(curl-.3)+.50*(flow-.35)+.5*(rip-.34));
    float water=pow(saturate(.17+.52*big+.36*tilt),2);
    // Through-light shines turquoise between the trough and the overhanging lip.
    float roll=smoothstep(.52,.96,surf);
    float under=1.-.66*fall*smoothstep(.34,.83,surf);
    float3 ocean=lerp(float3(.004,.016,.028),float3(.016,.094,.122),surf*.87+.34*water);
    ocean+=float3(.012,.24,.218)*roll*(.20+1.75*water);
    ocean*=under*(.49+.82*water+.36*flow);
    float glint=smoothstep(.57,.98,.46*flow+.39*rip+.20*fine+.42*(big-.5)+.2*(hot-.6));
    float path=smoothstep(.69,.999,hot)*smoothstep(.15,.55,surf);
    float day=saturate(mango[4].w);
    float3 sky=lerp(float3(.21,.32,.49),float3(.59,.77,.84),day);
    ocean+=sky*(.008+ .044*tilt*tilt +glint*(.071+.59*path)*under*mango[4].w);
    ocean=lerp(ocean,sky*(.084+.30*water+.17*tilt),.56*back);
    // Aerated plume tumbles down and across the wave, large billows first,
    // a softer spray tail carried aloft by the opposite wind above the lip.
    float3 steam=p;

    float plumeSize=1.-smoothstep(.0,.113,touch);
    float sprayMass=saturate(plumeSize*smoothstep(.31,.77,fall)*smoothstep(.04,.31,surf));
    // At the front, project hanging spindrift across the gap below the lip.
    // Use a unit view ray so the spray stays put when the camera rotates.
    float plane=(-.456*spanX-eye.x)/max(.18,-V.x);
    float curtain=smoothstep(.24,.68,surf)*smoothstep(.13,.74,fall)
                 *smoothstep(.25,.68,-V.x)*smoothstep(.0,.25,plane/H);
    steam=lerp(p,eye-V*clamp(plane,0.,6000.),curtain*.96);
    // Anchor foam in the moving body. Use the horizontal surface as well
    // as the face to avoid smearing at the top and as the camera turns.
    steam.z+=.22*(steam.x+.54*ht)*(1.-smoothstep(.11,.55,z));
    steam.y+=.21*(steam.x+.28*ht)*smoothstep(.46,.93,z);
    steam.z+=.46*(steam.x+.36*ht)*smoothstep(.62,.95,z);
    float wz=steam.z-ht;
    float2 pt=float2(steam.y-.22*wz+1.9*age,steam.z+7.1*age);
    float2 drift=float2(p.y+1.75*age,p.x+.26*p.y+5.2*age);
    float impacts=mn_fbm(drift*.092+big);
    float whorl=mn_fbm(drift*.31+impacts*2.);
    float surgeFoam=smoothstep(.09,.26,fall+.05)*(.68*impacts+.32*whorl);
    float fb=mn_fbm(pt*.075);
    float puff=mn_fbm((pt+5.4*fb)*.179);
    float lace=mn_fbm((pt+2.6*puff)*.472);
    float bubbles=mn_noise(pt*1.77+lace);
    float overhead=saturate(abs(N.z))*(1.-curtain);
    float density=lerp(.36*puff+.24*fb+.27*lace+.13*bubbles,
                       .49*impacts+.36*whorl+.15*rip,.61*overhead);
    float billow=1.95*(density-.49);
    float2 qt=float2(steam.y+.205*wz+age*2.1,steam.z-age*2.3);
    float shafts=mn_fbm((qt+3.2*fb)*float2(.129,.018));
    float streams=mn_fbm((qt+2.1*shafts+.98*lace)*float2(.47,.077));
    float sl=1.-surf;
    float runoff=saturate(.41+1.2*(shafts-.44)+1.2*(streams-.56));
    float waveTip=1.-smoothstep(-.012,.118,pos.z);
    float fallBase=.81*smoothstep(.13,1.22,st.z)*(.07+1.06*load);
    float plunge=fallBase*(.73+.61*runoff)+.46*runoff*runoff*runoff;
    float edge=.026+.29*fallBase+.56*plunge+.22*billow;
    float white=smoothstep(-.053,.045,edge-sl);
    float trail=smoothstep(.43,.88,runoff)*smoothstep(.02+sl*.78,.43+sl*.76,runoff)*smoothstep(.08,.72,surf);
    white=saturate(white+.44*trail+.42*waveTip*fall);
    float basefoam=1.-smoothstep(.0,.114+.136*fall, surf-.19*billow-.21*(impacts-.4)-.12*(flow-.4));
    float foamBed=smoothstep(.31,.77,surgeFoam+billow*.18)*(1.-smoothstep(.03,.24,surf));
    basefoam=saturate(basefoam*.78+foamBed);
    white=saturate(white+.82*basefoam);
    // Body of the foam is shadowed on its lower, thicker flank.
    float light=saturate(.38+.23*roll+.61*billow+.34*(lace-.5)+.21*surf-.14*fall-.16*(surf-.32)*smoothstep(.24,.56,sl));
    float3 foamColor=lerp(float3(.124,.231,.273),float3(.94,.99,1),light*light);
    float3 L=normalize(mango[4].xyz+float3(0,0,.0001));
    float3 R=reflect(-V,normalize(N+float3(.07*(big-.5),.71*(flow-.5),.31*(fine-.5))+float3(0,0,.36*(curl-.5))));
    float align=saturate(dot(L,R));
    float shine=(.17*pow(align,12.)+1.27*pow(align,112.))*day;
    float grazing=pow(1.-saturate(dot(N,V)),5.);
    ocean+=sky*(.008+(.066*tilt+.24*grazing)*saturate(R.z)+shine)*(.54+flow)*smoothstep(.02,.4,z);
    float hollow=1.-(1.-smoothstep(.06,.4,pos.z))*smoothstep(.44,.80,z);
    ocean*=.71+.29*hollow;
    float crash=smoothstep(.58,1.11,st.z);
    float into=saturate((.09-pos.z)*6.5+.2*billow);
    white=saturate(white+.65*crash*into);
    float surfcloud=smoothstep(.06,.98,sprayMass+.79*billow);
    white=lerp(white,1.,surfcloud*.93);
    foamColor*=.73+.24*max(0.,N.z)+.26*density;
    foamColor=lerp(foamColor,lerp(float3(.118,.22,.275),float3(.97,.994,1.),saturate(.32+.73*billow+.36*(lace-.5)+.28*(surf-.55))),surfcloud);
    // Falling sheets collect into streaks on the wake, leaving more open
    // water between whitecaps than on the turbulent face.
    foam*=1.-back*(1.-.47*smoothstep(.43,.79,whorl+.23*billow));
    foamColor*=.89+.19*N.z*(1.-curtain)+.14*whorl;
    float3 color=lerp(ocean,foamColor,foam*white*(.87+.13*lace));
    color=lerp(color,foamColor,foam*smoothstep(.72,.93,z+billow*.22)*.70);
    float fringe=smoothstep(.962,.999,surf);
    color=lerp(color,foamColor,foam*fringe);
    if(mist){
        float wind=mn_fbm(qt*float2(.087,.193)+3.6*puff);
        float puffH=sd/Hc-.134*billow-.085*(wind-.5);
        float aircover=1.-smoothstep(.0,.103+.035*load,puffH);
        fade*=foam*aircover*smoothstep(.25,.57,density+.10)*smoothstep(.44,.78,surf+.2*fall);
        color=lerp(foamColor,sky*1.22,.58*smoothstep(.90,1.14,z));
    }
    // White water thrown up where the falling tongue punches into the trough.
    float foot=smoothstep(.18,.64,fall)*(1.-smoothstep(.03,.4,surf));
    float plume=foot*smoothstep(.20,.80,impacts+.36*billow-.17*surf);
    color=lerp(color,lerp(float3(.105,.18,.20),float3(.68,.81,.81),saturate(.31+.49*whorl+.17*billow)),foam*plume);
    float4 meter=cells[METER];
    float Y=(meter.z>1e-6 && meter.z<64000)?meter.z:max(.0001,meter.x);
    float skyY=(meter.w>1e-6 && meter.w<64000)?meter.w:3*Y;
    float exposure=max(.00001,3.3*Y+.25*clamp(skyY,.5*Y,12*Y));
    color*=exposure*lerp(float3(.18,.24,.31),float3(1,1,1),day);
#ifdef SCENE4
    float4 old=scene[at.xy];
#else
    float4 old=float4(scene[at.xy],1.);
#endif
    float air=1.-exp2(-range*.00057);
    color=lerp(color,sky*exposure*lerp(.28,.92,day),air);
    // Do not paint the inside of the near plane as a wall of foam when
    // the player crosses the crest. Defer to the native underwater view.
    float opacity=fade*smoothstep(.0,.038,z)*(1.-smoothstep(2.84,3.97,p.x/spanX));
    opacity*=handoff*smoothstep(.10,1.20,range);
    float4 result=float4(lerp(old.rgb,color,saturate(opacity)),old.a);
#ifdef SCENE4
    scene[at.xy]=result;
#else
    scene[at.xy]=result.rgb;
#endif
}
