'use strict';
// One main context for the life of the window. Only a visible, fitted
// character gets motion. Other previews render on demand.
Object.assign(icons,{expand:'M4 10V4h6M14 4h6v6M20 14v6h-6M10 20H4v-6',collapse:'M10 4v6H4M14 4v6h6M20 14h-6v6M4 14h6v6',tags:'M5 5h14v14H5zM9 10h6m-6 4h4'});
icons.stageLamp='M16 12a4 4 0 1 1-8 0 4 4 0 1 1 8 0M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1.5 1.5m11 11L19 19M5 19l1.5-1.5m11-11L19 5';
Object.assign(icons,{
 scene0:'M4 5h16v11H4zM12 16v5m-4 0h8M8 9h8',
 scene1:'M3 11l9-8 9 8v10H3zM10 21v-7h4v7',
 scene2:icons.stageLamp,scene3:'M21 13A9 9 0 0 1 11 3a9 9 0 1 0 10 10z',
 splitLook:'M12 2v20M8 5H3v14h5m8-14h5v14h-5M8 9l-3 3 3 3m8-6 3 3-3 3',
 captureLook:'M4 8h3l2-3h6l2 3h3a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2v-8a2 2 0 0 1 2-2M16 13a4 4 0 1 1-8 0 4 4 0 1 1 8 0'
});
// All models use a 24-byte vertex. Byte 13 identifies a material region on
// vehicles, and a garment on characters. Weapon pins arrive separately.
// In the character frame (not the screen plane), with the same deformation
// on the depth pass. Bytes 14 and 15 are signed arm and leg weights.
const outfitMotion=`
uniform vec4 idle;
uniform vec3 clothResponse;
uniform vec3 eyes;
uniform bool cloth,skirt;
layout(location=5) in vec2 limbs;
// Fitted desktop meshes have no game skeleton. Keep these region deformations
// deliberately small, in model space, and use the same pass for shadows.
uniform vec4 build0,build1,build2,head0,head1,head2,head3,expression;
float bump(float d,float width){return 1.-smoothstep(0.,width,abs(d));}
// The local reader emits the eye mesh separately. Use its centre and span
// as landmarks, including when a hat or different shoes rescale the model.
// expression = lip corners, jaw opening, brow height, eyelid closure.
void facePose(inout vec3 p,float region){
 if(eyes.z<=0.||p.y<.28||(region!=0.&&region!=4.))return;
 vec2 pt=(p.xy-eyes.xy)/eyes.z;
 float x=abs(pt.x),y=pt.y;
 float w=smoothstep(.018,.048,p.z);
 if(w==0.||x>.055||y>.033||y<-.076)return;
 float smile=expression.x,open=expression.y;
 float corner=bump(x-.016,.019)*bump(y+.035,.021);
 float lips=bump(x,.028)*bump(y+.035,.014);
 float lower=bump(x,.045)*smoothstep(.032,.044,-y)*bump(y+.046,.034);
 float cheeks=bump(x-.024,.019)*bump(y+.019,.018);
 float brow=bump(x-.017,.022)*bump(y-.012,.010);
 float lid=bump(x-.017,.012)*bump(y,.009);
 float lift=.0051*corner*smile+.0023*cheeks*smile-.0065*lower*open;
 lift+=.005*brow*expression.z*(1.55-24.*x);
 // Keep lashes and lids together. A blink pulls the upper lid down
 // towards the resting line of the lower one.
 lift-=(y+.0018)*lid*expression.w;
 p.y+=eyes.z*w*lift;
 p.x+=eyes.z*w*sign(pt.x)*(.0029*corner*smile-.0022*brow*min(0.,-expression.z)-.0026*lips*open);
 p.z+=eyes.z*w*(.0028*lips*open+.0019*cheeks*smile-.0024*corner*smile-.002*lower*open);
}
void fitPreview(inout vec3 p,float region){
 facePose(p,region);
 float y=p.y,x=abs(p.x),s=sign(p.x);
 float core=1.-smoothstep(.085,.148,x);
 float arm=(1.-core)*smoothstep(-.125,.02,y)*(1.-smoothstep(.197,.317,y));
 float front=smoothstep(-.02,.04,p.z);
 if(y<.36){
  float chest=bump(y-.22,.127)*core,waist=bump(y-.092,.114)*core,hip=bump(y-.006,.088)*core;
  float shoulder=bump(y-.274,.068),nape=bump(y-.322,.065)*core;
  float leg=build1.x*bump(y+.118,.15)+build1.y*bump(y+.346,.12);
  float torso=chest*build0.x+waist*build0.y+hip*build0.z;
  p.x+=s*(.009*shoulder*build0.w+.006*nape*build1.w+.007*arm*build1.z)+p.x*.1*torso;
  p.x+=(p.x-s*.06)*leg*.123*(1.-arm);
  p.z+=(p.z+.006)*(.16*torso+.16*leg+arm*.14*(y>.14?build1.z:build2.x));
  p.z+=.012*front*(waist*build0.y+chest*build2.y)-.012*(1.-front)*(hip*build2.z+chest*build2.w);
 }else{
  float jaw=bump(y-.38,.038)*front,cheek=bump(y-.406,.028)*front;
  float eye=bump(y-.432,.017)*bump(x-.02,.02)*front,ear=bump(x-.047,.018)*bump(y-.42,.05);
  float skull=smoothstep(.36,.395,y);
  p.x+=p.x*(skull*head0.x*.115+head1.x*.18*jaw+head2.x*cheek*.13)+s*.004*(head3.x*eye+head3.w*ear);
  p.y+=(y-.415)*head0.y*.12*skull+.006*(jaw*head1.y+cheek*head2.y+eye*head3.y+ear*head0.w);
  p.z+=skull*p.z*head0.z*.14+.008*(jaw*head1.z+cheek*head2.z+eye*head3.z);
  p.x+=(p.x-s*.02)*head2.w*.14*eye;
 }
}
// A strand stores its tangent and signed radius instead of two crossed
// planes. Face the ribbon to each pass so rotating the head never turns
// whole locks edge-on. Zero radius denotes the scalp or an older model.
vec3 strandFrame(inout vec3 p,vec3 axis,float radius){
 float len2=dot(axis.xy,axis.xy);
 vec2 across=len2<1.e-6?vec2(1.,0.):vec2(-axis.y,axis.x)*inversesqrt(len2);
 p.xy+=radius*across;
 vec3 n=vec3(-axis.xy*axis.z,max(.001,len2));
 return normalize(normalize(n)+vec3(across*(.32*sign(radius)),0.));
}
void dressPose(inout vec3 p,inout vec3 n,float region,vec2 guide){
 if(!cloth)return;
 fitPreview(p,region);
 if(idle.w==0.)return;
 // A free edge trails the motion of the body. Keep the waistband,
 // shoulder seam, cuffs at the wrist and the centre of the collar pinned.
 if(region==1.||region==5.||region==14.||region==2.||region==15.){
  float hem=1.-smoothstep(.025,.143,p.y);
  float lower=region==2.||region==15.?1.:0.;
  float loose=mix(hem*(1.-abs(limbs.x)*.82),
    skirt?smoothstep(.008,.11,-p.y):.24*bump(p.y+.259,.173),lower);
  float fold=sin(p.x*107.+p.y*41.+clothResponse.z);
  float side=sign(p.x);
  float wave=clothResponse.y*fold*loose;
  float ease=loose*(region==5.||skirt?1.:.65);
  p.z+=ease*(.011*clothResponse.x*side+.005*wave);
  p.x+=ease*(.008*clothResponse.x+.003*wave);
  p.y+=ease*.003*wave;
  // Following the fold with the normal keeps moving highlights on
  // fabric, and the depth shader uses the same displaced silhouette.
  n.x+=n.z*ease*clothResponse.y*.23*cos(p.x*107.+p.y*41.+clothResponse.z);
 }
 float chest=smoothstep(-.075,.26,p.y);
 float head=smoothstep(.26,.337,p.y);
 float angle=idle.z*head + idle.x*.48*chest;
 float c=cos(angle),s=sin(angle);
 mat2 rot=mat2(c,s,-s,c);
 if(region==4.&&guide.x>0.){
  // Free ends lag the turn. UV.x is zero at the roots and on the scalp.
  float lag=(idle.w-1.)*guide.x;
  p.xz+=lag*vec2(.006-p.z*.053,p.x*.053);
 }
 p.xz=rot*p.xz;
 n.xz=rot*n.xz;
 // Let the shoulders lead a small weight shift. The wrists settle a
 // little later. Keep the legs still and apply the same motion to cuffs.
 float arm=smoothstep(.082,.138,abs(p.x))*(1.-smoothstep(.07,.20,p.y))*smoothstep(-.18,-.035,p.y);
 p.z+=arm*(idle.y*1.25-idle.x*.44)*sign(p.x);
 p.x+=idle.x*smoothstep(-.42,.17,p.y);
 p.y+=idle.y*chest;
 p.z+=idle.y*(2.5-head)*chest*smoothstep(-.025,.06,p.z);
}`;
const stageVS=`#version 300 es
${outfitMotion}
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 base;
layout(location=3) in vec2 uv;
layout(location=4) in float region;
uniform mat3 spin;
uniform vec2 scale,offset;
uniform float lens;
out vec3 N,P,localPoint;
out vec4 material;
out vec2 tex;
flat out int zone;
void main(){
 localPoint=position/60000.;
 vec3 oriented=normal;
 dressPose(localPoint,oriented,region,uv);
 P=spin*localPoint;
 N=spin*oriented;
 if(cloth&&region==4.&&uv.y!=0.)N=strandFrame(P,N,uv.y);
 material=base;
 tex=uv;
 zone=int(region);
 float w=1.-lens*P.z;
 gl_Position=vec4(P.xy*scale+offset*w,-.72*P.z,w);
}`;
const stageFS=`#version 300 es
precision highp float;
in vec3 N,P,localPoint;
in vec4 material;
in vec2 tex;
flat in int zone;
uniform sampler2D albedo,relief;
uniform highp sampler2DShadow depthMap;
uniform mat3 light;
uniform int kind,scene;
uniform vec3 dye,body,secondaryPaint;
uniform vec3 previousPaint;
uniform vec2 paintSweep;
uniform vec4 focus;
uniform float lens;
uniform bool cloth,car,studio;
uniform float tinted,roadDust;
uniform int stripeStyle;
out vec4 frag;
// In model space so the fine road spray stays attached while orbiting.
float garageGrain(vec3 p){
 vec3 q=fract(p*vec3(.1031,.1030,.0973));
 q+=dot(q,q.yzx+33.33);
 return fract((q.x+q.y)*q.z);
}
// A shadow test in the key light's orthographic projection. Each lookup
// linearly filters four depth comparisons. A normal offset avoids acne.
float visibility(vec3 n){
 vec3 q=light*(P+n*.00155)*.56+.5;
 q.z-=.00058;
 const vec3 gap=vec3(.00049,.00024,0.),perp=vec3(-.00024,.00049,0.);
 return .25*(texture(depthMap,q+gap)+texture(depthMap,q-gap)+texture(depthMap,q+perp)+texture(depthMap,q-perp));
}
void main(){
 vec3 n=normalize(N), paint=material.rgb;
 float gloss=material.a;
 bool coat=car&&zone==1, glass=car&&(zone==2||zone==4), cover=car&&zone==5;
 float tint=zone==2?tinted:0.;
 bool skin=cloth&&zone==0, hair=cloth&&zone==4;
 bool eye=skin&&material.a>.70;
 bool fabric=cloth&&(zone==1||zone==2||zone==5||zone==6||zone==8||zone==14||zone==15);
 if(coat&&body.r>=0.)paint=body;
 if(car&&zone==6&&secondaryPaint.r>=0.)paint=secondaryPaint;
 // A soft edge travels along the model, including while orbiting the car.
 float glimmer=0.;
 if(car&&paintSweep.x>0.&&float(zone)==paintSweep.x){
  float band=paintSweep.y-localPoint.z+.22*localPoint.y;
  float blend=smoothstep(-.105,.105,band);
  paint=mix(previousPaint.r<0.?material.rgb:previousPaint,paint,blend);
  glimmer=.095*(1.-smoothstep(.0,.065,abs(band)));
 }
 if(dye.r>=0.)paint=dye*clamp(.65+dot(paint,vec3(.18,.50,.1)),.6,1.3);
 if(kind!=0){
  vec4 raw=texture(albedo,tex);
  vec2 slope=(texture(relief,tex).rg-vec2(128./255.))*2.;
  vec3 dx=dFdx(P),dy=dFdy(P);
  vec2 du=dFdx(tex),dv=dFdy(tex);
  if(kind==1){
   paint*=raw.r*2.;
   gloss=mix(gloss,raw.a,.75);
  }else if(cloth){
   if(kind==3){
    if(raw.a<.4)discard;
    paint=raw.rgb;
   }else{
    // Baked prints use neutral vertices. Plain fabric and trim retain
    // independent vertex tints on top of a shared detail page.
    paint*=raw.rgb;
    gloss=raw.a;
    if(skin&&gloss>.70)eye=true;
   }
  }else if(kind==2){
   // Bodywork pages are detail masks. The selected swatch supplies RGB.
   paint*=1.+(raw.r-.5)*(coat?.765:1.275);
  }else if(raw.a>0.)paint=mix(paint,raw.rgb,.77);
  slope*=eye?0.:kind==1?.72:coat?.26:.45;
  vec3 a=cross(dy,n),b=cross(n,dx);
  vec3 t=a*du.x+b*dv.x, v=a*du.y+b*dv.y;
  float inv=inversesqrt(max(1.e-24,max(dot(t,t),dot(v,v))));
  n=normalize(n+(slope.x*t+slope.y*v)*inv);
 }
 // Keep the windscreen, lights, wheels, glass and paint independent.
 if(glass){paint=mix(vec3(.21,.285,.335),vec3(.027,.04,.055),tint);gloss=.96;}
 if(cover){paint=vec3(.39,.48,.56);gloss=1.;}
 if(coat)gloss=.87;
 if(coat&&stripeStyle>0){
  float x=abs(localPoint.x);
  float d=stripeStyle==1?abs(x-.03)-.021:stripeStyle==2?x-.06:
   stripeStyle==3?max(abs(localPoint.y+.026)-.013,.105-x):x-.023;
  float aa=max(.0006,fwidth(d));
  float mask=1.-smoothstep(-aa,aa,d);
  vec3 stripe=dot(paint,vec3(.21,.72,.07))>.46?vec3(.06,.069,.083):vec3(.88,.9,.93);
  paint=mix(paint,stripe,mask*.955);
 }
 if(car&&zone==3)gloss=.09;
 if(car&&roadDust>0.&&(coat||zone==3)){
  vec3 p=localPoint*vec3(57.,84.,57.);
  float dirt=garageGrain(floor(p));
  float flecks=garageGrain(floor(p*4.));
  float low=1.-smoothstep(-.17,.094,localPoint.y-.034*dirt);
  float dust=roadDust*clamp(.05+low*(.25+.32*dirt+.42*flecks),0.,.94);
  paint=mix(paint,vec3(.49,.413,.317),dust);
  gloss*=1.-dust;
 }
 vec3 view=normalize(vec3(-P.xy*lens,1.-P.z*lens));
 if((hair||glass||cover)&&dot(n,view)<0.)n=-n;
 vec3 key=-vec3(light[0].z,light[1].z,light[2].z);
 vec3 rim=normalize(vec3(.44,.8,-.52));
 float shadow=mix(.62,visibility(normalize(N)),smoothstep(.0,.28,dot(n,key)));
 float sky=clamp(n.y*.5+.5,0.,1.);
 vec3 fill=mix(vec3(.17,.15,.17),vec3(.51,.61,.77),sky);
 vec3 diffuse=fill*(.65+.35*shadow);
 float lambert=dot(n,key);
 if(skin)lambert=(lambert+.28)/1.28;
 vec3 keyTint=vec3(1.,.928,.84);
 if(scene==1){ // amber window with soft reflected wall light
  diffuse=mix(vec3(.29,.187,.134),vec3(.44,.353,.294),sky)*(.68+.32*shadow);
  keyTint=vec3(1.34,.885,.52);
  rim=normalize(vec3(-.84,.38,-.46));
 }else if(scene==2){ // high sun, cool sky and sand bounce
  diffuse=mix(vec3(.42,.34,.26),vec3(.57,.76,.98),sky)*(.56+.44*shadow);
  keyTint=vec3(1.44,1.32,1.16);
 }else if(scene==3){ // moonlight, magenta bounce from street signage
  diffuse=mix(vec3(.048,.038,.085),vec3(.13,.185,.40),sky);
  diffuse+=vec3(.84,.095,.34)*pow(max(0.,dot(n,normalize(vec3(-.97,.2,.08)))),2.);
  keyTint=vec3(.22,.62,1.04);
  rim=normalize(vec3(.56,.28,-.85));
 }
 diffuse+=keyTint*max(0.,lambert)*(shadow*.93+.17);
 diffuse+=vec3(.23,.36,.52)*max(0.,dot(n,rim));
 vec3 r=reflect(-view,n);
 float edge=pow(1.-clamp(abs(dot(n,view)),0.,1.),3.);
 float hot=pow(max(0.,dot(r,key)),mix(8.,86.,gloss))*shadow;
 float soft=pow(max(0.,dot(r,rim)),18.);
 // Long studio softboxes give curved panels continuous, moving highlights.
 float band=exp(-abs(r.y-.56)*mix(12.,38.,gloss))*.55;
 float strip=exp(-abs(r.x+.66)*27.)*smoothstep(.0,.55,r.y);
 float bounce=exp(-abs(r.y+.22)*20.)*smoothstep(-.4,.4,r.x);
 vec3 boxes=vec3(.99,.88,.79)*(hot+strip*.48)+vec3(.62,.79,1.)*(soft+band+bounce*.24);
 if(scene==3)boxes*=vec3(.33,.68,1.);
 if(scene==1)boxes*=vec3(1.15,.84,.64);
 vec3 spec=boxes*(.035+gloss*.43);
 vec3 fresnel=edge*vec3(.15,.19,.28);
 if(glass||coat||cover){
  float horizon=smoothstep(-.09,.035,r.y);
  vec3 env=mix(vec3(.047,.036,.03),vec3(.24,.31,.41),horizon);
  env*=1.-.6*max(0.,r.y);
  spec+=env*(glass?mix(.26,.085,tint):.095);
  spec*=1.-.48*tint;
  if(coat)spec*=.64;
  if(glass)spec*=.88;
 }
 if(hair){
  float silk=pow(max(.0,1.-abs(n.y-.27)),9.);
  spec=spec*.44+silk*vec3(.025,.018,.012)*shadow;
  fresnel*=.38;
 }
 float shine=cloth?(skin?.235:hair?.31:fabric?.20:mix(.21,.83,gloss)):1.;
 if(coat)diffuse=diffuse*.74+vec3(.065);
 vec3 lit=paint*paint*diffuse+(spec+fresnel)*shine;
 if(!studio)lit=paint*paint*(.60+.49*max(0.,n.z))*(.8+.2*shadow)+spec*.20;
 lit+=vec3(1.,.92,.76)*glimmer;
 if(eye){
  // The cornea reflects the softbox independently of the iris texture.
  float glint=pow(max(0.,dot(r,normalize(vec3(-.25,.32,1.)))),92.);
  lit+=vec3(.86,.91,1.)*glint*.56;
 }
 if(focus.w>0.){
  vec3 delta=P-focus.xyz;
  float lift=exp(-dot(delta,delta)*focus.w);
  lit+=lift*(.017+edge*.11+gloss*.045)*vec3(1.,.56,.19);
 }
 float opacity=glass?mix(.42,.93,tint):cover?.2:1.;
 vec3 mapped=fabric?lit*1.17/(1.+.61*lit):lit*1.23/(1.+.33*lit);
 frag=vec4(sqrt(clamp(mapped,0.,1.)),mix(opacity,1.,edge));
}`;
const stageDepthVS=`#version 300 es
${outfitMotion}
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=3) in vec2 uv;
layout(location=4) in float region;
uniform mat3 spin,light;
out vec2 tex;
void main(){
 tex=uv;
 vec3 p=position/60000.;
 vec3 axis=normal;
 dressPose(p,axis,region,uv);
 p=light*spin*p;
 if(cloth&&region==4.&&uv.y!=0.){
  strandFrame(p,light*spin*axis,uv.y);
 }
 gl_Position=vec4(p*1.12,1.);
}`;
const stageDepthFS=`#version 300 es
precision highp float;
in vec2 tex;
uniform bool cutout;
uniform sampler2D albedo;
void main(){if(cutout&&texture(albedo,tex).a<.4)discard;}`;
// The floor follows the same projection as the body. Estimate the four
// contact patches from the extents of the tyre faces on each axle.
const stageFloorVS=`#version 300 es
uniform mat3 spin;
uniform vec2 scale,offset;
uniform float lens;
uniform vec3 bounds;
out vec2 foot;
void main(){
 vec2 corners=vec2(gl_VertexID%2,gl_VertexID/2)*2.-1.;
 foot=corners*bounds.xz*.87;
 vec3 p=spin*vec3(foot.x,-bounds.y*.5,foot.y);
 float w=1.-lens*p.z;
 gl_Position=vec4(p.xy*scale+offset*w,0.,w);
}`;
const stageFloorFS=`#version 300 es
precision highp float;
uniform vec3 bounds;
uniform vec4 wheels;
in vec2 foot;
out vec4 frag;
void main(){
 vec2 p=abs(foot)*2./bounds.xz;
 vec2 q=p*p;
 float fade=exp(-dot(q,q)*1.1);
 vec2 hub=foot.y<0.?wheels.xy:wheels.zw;
 vec2 d=(vec2(abs(foot.x),foot.y)-hub)/bounds.xz;
 float contact=hub.x>0.?exp(-dot(d,d)*68.):0.;
 frag=vec4(vec3(.013,.012,.02)*fade,min(.87,.64*fade+.49*contact));
}`;
function bytes64(value){
 if(Uint8Array.fromBase64)return Uint8Array.fromBase64(value);
 const s=atob(value),dst=new Uint8Array(s.length);
 for(let i=0;i<s.length;i++)dst[i]=s.charCodeAt(i);
 return dst;
}
function stageGL(canvas,small=false){
 const gl=canvas.getContext('webgl2',{alpha:true,antialias:true,premultipliedAlpha:true,powerPreference:'low-power'});
 if(!gl)return null;
 const lamp=[.8,.36,.48, 0,.8,-.6, .6,-.48,-.64];
 // The shadow camera looks down its negative Z axis. Point the key
 // towards the subject from above, with the rim behind the shoulders.
 const fromAbove=(azimuth,elevation)=>stageRotation(Math.PI-azimuth,-elevation);
 const lamps=[lamp,fromAbove(-.91,.34),fromAbove(.64,1.03),fromAbove(.68,.27)];
 let scene=0,eyes=[0,0,0];
 function program(vs,fs,names){
  const handle=gl.createProgram();
  for(const [type,src] of [[gl.VERTEX_SHADER,vs],[gl.FRAGMENT_SHADER,fs]]){
   const shader=gl.createShader(type);
   gl.shaderSource(shader,src);gl.compileShader(shader);
   if(!gl.getShaderParameter(shader,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(shader));
   gl.attachShader(handle,shader);gl.deleteShader(shader);
  }
  gl.linkProgram(handle);
  if(!gl.getProgramParameter(handle,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(handle));
  gl.useProgram(handle);
  const u={handle};
  for(const k of ['spin','light','albedo',...names])u[k]=gl.getUniformLocation(handle,k);
  gl.uniformMatrix3fv(u.light,false,lamp);gl.uniform1i(u.albedo,0);
  return u;
 }
 const motion=['eyes','clothResponse','build0','build1','build2','head0','head1','head2','head3','expression','skirt','idle','cloth'];
 const d=program(stageDepthVS,stageDepthFS,['cutout',...motion]);
 const floor=program(stageFloorVS,stageFloorFS,['scale','offset','lens','bounds','wheels']);
 const u=program(stageVS,stageFS,[...motion,'scale','offset','lens','kind','dye','relief','depthMap',
  'car','body','secondaryPaint','previousPaint','paintSweep','tinted','roadDust','stripeStyle','studio','focus','scene']);
 gl.uniform1i(u.relief,1);gl.uniform1i(u.depthMap,2);
 gl.enable(gl.DEPTH_TEST);gl.disable(gl.CULL_FACE);gl.pixelStorei(gl.UNPACK_ALIGNMENT,1);
 const vbo=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,vbo);
 for(const [i,n,type,norm,offset] of [[0,3,gl.SHORT,false,0],[1,3,gl.BYTE,true,6],[2,4,gl.UNSIGNED_BYTE,true,9],
   [3,2,gl.FLOAT,false,16],[4,1,gl.UNSIGNED_BYTE,false,13],[5,2,gl.BYTE,true,14]]){
  gl.enableVertexAttribArray(i);gl.vertexAttribPointer(i,n,type,norm,24,offset);
 }
 const depthSize=small?384:1024,depth=gl.createTexture(),shadow=gl.createFramebuffer();
 gl.activeTexture(gl.TEXTURE2);gl.bindTexture(gl.TEXTURE_2D,depth);
 gl.texStorage2D(gl.TEXTURE_2D,1,gl.DEPTH_COMPONENT24,depthSize,depthSize);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_COMPARE_MODE,gl.COMPARE_REF_TO_TEXTURE);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
 gl.bindFramebuffer(gl.FRAMEBUFFER,shadow);
 gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.TEXTURE_2D,depth,0);
 gl.drawBuffers([gl.NONE]);gl.readBuffer(gl.NONE);
 if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE)throw Error('Shadow buffer unavailable');
 gl.bindFramebuffer(gl.FRAMEBUFFER,null);
 function texture(w,h,bytes,color){
  if(!w||!h||w>1024||h>512||bytes.length!==w*h*(color?4:2))throw Error('Invalid texture');
  const t=gl.createTexture();
  gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,t);
  gl.texImage2D(gl.TEXTURE_2D,0,color?gl.RGBA8:gl.RG8,w,h,0,color?gl.RGBA:gl.RG,gl.UNSIGNED_BYTE,bytes);
  gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);gl.generateMipmap(gl.TEXTURE_2D);
  return t;
 }
 const blank=texture(1,1,new Uint8Array([128,128,128,255]),true);
 let batches=[],shadowPose=null,wheels=[],frontWheel=null,garageFrame=null,garageKey='',garageBatch=null;
 function clear(){
  garageFrame=garageBatch=null;garageKey='';
  batches.forEach(b=>b.textures?.forEach(t=>gl.deleteTexture(t)));batches=[];shadowPose=null;
  gl.bufferData(gl.ARRAY_BUFFER,0,gl.STATIC_DRAW);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
 }
 function load(model,look,vehicle=rig.car){
  clear();
  const raw=bytes64(model.vertices);
  if(!model.count||raw.length!==24*model.count)throw Error('Invalid mesh');
  const ranges=look?model.zones:model.maps;
  const triangle=new Uint8Array(72);
  for(const a of ranges.length?ranges:[{start:0,count:model.count}]){
   const b={start:a.start,count:a.count,zone:a.zone,kind:a.kind||0,textures:[],glass:0};
   batches.push(b);
   if(vehicle){
    // Partition a batch once, in place. Glass is drawn after all opaque
    // trim and interior surfaces without a per-frame triangle sort.
    for(let i=0;i<b.count;){
     const from=(b.start+i)*24,region=raw[from+13];
     if(region!==2&&region!==4&&region!==5){i+=3;continue;}
     b.count-=3;b.glass+=3;
     const end=(b.start+b.count)*24;
     triangle.set(raw.subarray(from,from+72));
     raw.copyWithin(from,end,end+72);raw.set(triangle,end);
    }
   }
   if(b.kind){
    b.textures.push(texture(a.width,a.height,bytes64(a.color),true));
    b.textures.push(texture(a.width,a.height,bytes64(a.normal),false));
   }
  }
  if(vehicle&&!small){
   gl.bufferData(gl.ARRAY_BUFFER,raw.length+garageCapacity,gl.DYNAMIC_DRAW);
   gl.bufferSubData(gl.ARRAY_BUFFER,0,raw);
  }else gl.bufferData(gl.ARRAY_BUFFER,raw,gl.STATIC_DRAW);
  const dv=new DataView(raw.buffer),bounds=[.001,.001,.001];
  const tyres=[[],[]];
  eyes=[0,0,0];
  if(look&&model.fitted){
   // Older readers don't tag eye gloss. Limit the fallback to a small
   // central face batch, so sleeves and the main head can never match.
   const pair=batches.find(b=>b.zone===0&&b.count===2448);
   if(pair){
    let x0=32768,x1=-32768,y0=32768,y1=-32768;
    for(let i=pair.start*24;i<(pair.start+pair.count)*24;i+=24){
     const x=dv.getInt16(i,true),y=dv.getInt16(i+2,true);
     x0=Math.min(x,x0);x1=Math.max(x,x1);y0=Math.min(y,y0);y1=Math.max(y,y1);
    }
    const span=(x1-x0)/3000;
    if(span>.72&&span<1.25)eyes=[(x0+x1)/120000,(y0+y1)/120000,span];
   }
  }
  for(let i=0;i<raw.length;i+=24){
   for(let k=0;k<3;k++)bounds[k]=Math.max(bounds[k],Math.abs(dv.getInt16(i+2*k,true))/30000);
   if(vehicle&&raw[i+13]===3){
    const x=Math.abs(dv.getInt16(i,true)),z=dv.getInt16(i+4,true);
    const t=tyres[z<0?0:1];
    t[0]=Math.min(t[0]??x,x);t[1]=Math.max(t[1]??x,x);
    t[2]=Math.min(t[2]??z,z);t[3]=Math.max(t[3]??z,z);
    const y=dv.getInt16(i+2,true);
    t[4]=Math.min(t[4]??y,y);t[5]=Math.max(t[5]??y,y);
   }
  }
  wheels=tyres.flatMap(t=>t.length?[(t[0]+t[1])/120000,(t[2]+t[3])/120000]:[0,0]);
  // Frame the visible front tyre using the same coordinates as the contact shadow.
  const axle=tyres[0],diameter=(axle[5]-axle[4])/60000;
  frontWheel=diameter>.045&&diameter<.39&&wheels[1]<-.1?
   {x:-wheels[0],y:(axle[4]+axle[5])/120000,z:wheels[1],diameter}:null;
  if(vehicle&&!small)garageFrame=garageProfile(raw,tyres,bounds);
  return bounds;
 }
 const still=[0,0,0,0],stillCloth=[0,0,0];
 function poseUniforms(pass,r){
  gl.uniform1i(pass.cloth,r.look);
  if(r.look){
   const z=r.fitting||{};
   gl.uniform3fv(pass.eyes,eyes);
   gl.uniform3fv(pass.clothResponse,r.clothResponse||stillCloth);
   for(const key of ['build0','build1','build2','head0','head1','head2','head3','expression'])gl.uniform4fv(pass[key],z[key]||still);
  }
  gl.uniform1i(pass.skirt,!!r.mesh?.skirt);
  gl.uniform4fv(pass.idle,r.look&&r.idle||still);
 }
 function draw(spin,sx,sy,r,focus){
  if(r.car&&garageFrame){
   const parts=r.garageParts||[],key=parts.map(p=>p[0]).join();
   if(key!==garageKey){
    if(garageBatch)batches.pop();
    garageKey=key;garageBatch=null;shadowPose=null;
    const data=garageMesh(garageFrame,parts);
    if(data.length){
     gl.bufferSubData(gl.ARRAY_BUFFER,garageFrame.bytes,data);
     garageBatch={start:garageFrame.bytes/24,count:data.length/24,textures:[],kind:0,glass:0};
     batches.push(garageBatch);
    }
   }
  }
  const nextScene=r.look&&lamps[r.scene]?r.scene:0;
  if(scene!==nextScene){
   scene=nextScene;shadowPose=null;
   for(const pass of [d,u]){
    gl.useProgram(pass.handle);gl.uniformMatrix3fv(pass.light,false,lamps[scene]);
   }
   gl.uniform1i(u.scene,scene);
  }
  const visible=r.look?batches.filter(b=>r.outfit.has(b.zone)):batches;
  const idle=r.look&&r.idle;
  // Pan, zoom, swatch changes and pin highlights reuse the existing shadow.
  if(idle||r.fitDirty||!shadowPose||spin.some((x,i)=>shadowPose[i]!==x)){
   r.fitDirty=false;
   gl.bindFramebuffer(gl.FRAMEBUFFER,shadow);gl.viewport(0,0,depthSize,depthSize);
   gl.clear(gl.DEPTH_BUFFER_BIT);gl.useProgram(d.handle);
   poseUniforms(d,r);
   gl.uniformMatrix3fv(d.spin,false,spin);gl.activeTexture(gl.TEXTURE0);
   gl.enable(gl.POLYGON_OFFSET_FILL);gl.polygonOffset(1.3,1);
   for(const b of visible){
    const mask=r.look&&b.kind===3;
    gl.uniform1i(d.cutout,mask);gl.bindTexture(gl.TEXTURE_2D,mask?b.textures[0]:blank);
    gl.drawArrays(gl.TRIANGLES,b.start,b.count);
   }
   gl.disable(gl.POLYGON_OFFSET_FILL);gl.bindFramebuffer(gl.FRAMEBUFFER,null);shadowPose=idle?null:spin;
  }
  gl.viewport(0,0,canvas.width,canvas.height);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
  if(r.car&&r.pitch>0){
   gl.useProgram(floor.handle);gl.depthMask(false);
   gl.uniformMatrix3fv(floor.spin,false,spin);gl.uniform2f(floor.scale,sx,sy);
   gl.uniform2f(floor.offset,r.shiftX*2,-r.shiftY*2);gl.uniform1f(floor.lens,r.lens);
   gl.uniform3fv(floor.bounds,r.bounds);gl.uniform4fv(floor.wheels,wheels);
   gl.drawArrays(gl.TRIANGLE_STRIP,0,4);gl.depthMask(true);
  }
  gl.useProgram(u.handle);
  gl.uniformMatrix3fv(u.spin,false,spin);gl.uniform2f(u.scale,sx,sy);
  poseUniforms(u,r);
  gl.uniform2f(u.offset,r.shiftX*2,-r.shiftY*2);gl.uniform1f(u.lens,r.lens);
  gl.uniform1i(u.car,r.car);
  gl.uniform3fv(u.body,r.paint);gl.uniform1f(u.tinted,r.tinted);gl.uniform1i(u.studio,r.look||r.studio);
  gl.uniform1f(u.roadDust,r.car?r.dirt||0:0);
  gl.uniform1i(u.stripeStyle,r.car?r.stripeStyle||0:0);
  gl.uniform3fv(u.secondaryPaint,r.trimPaint||[-1,0,0]);
  const sweep=r.car&&r.paintSweep;
  if(sweep){
   gl.uniform3fv(u.previousPaint,sweep.from);
   gl.uniform2f(u.paintSweep,sweep.zone,sweep.edge);
  }else gl.uniform2f(u.paintSweep,0,0);
  gl.uniform4fv(u.focus,focus);
  for(const b of visible){
   gl.uniform3fv(u.dye,r.outfit?.get(b.zone)||[-1,0,0]);gl.uniform1i(u.kind,b.kind);
   for(let i=0;i<2;i++){gl.activeTexture(gl.TEXTURE0+i);gl.bindTexture(gl.TEXTURE_2D,b.textures[i]||blank);}
   gl.drawArrays(gl.TRIANGLES,b.start,b.count);
  }
  if(r.car){
   gl.enable(gl.BLEND);gl.blendFuncSeparate(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA,gl.ONE,gl.ONE_MINUS_SRC_ALPHA);
   gl.uniform1i(u.kind,0);
   for(const b of visible)if(b.glass)gl.drawArrays(gl.TRIANGLES,b.start+b.count,b.glass);
   gl.disable(gl.BLEND);
  }
 }
 function dispose(){
  clear();gl.getExtension('WEBGL_lose_context')?.loseContext();
 }
 return {load,draw,clear,dispose,frontWheel:()=>frontWheel};
}
function stageLook(){
 const byGroup=new Map(draft.clothes.map(findClothes).filter(Boolean).map(item=>[item.group,item]));
 const zones=new Map([[0,null],[4,null]]);
 function add(zone,item){
  const hex=garmentTone(item);
  zones.set(zone,!hex?null:hex.match(/../g).map(s=>Math.max(30,parseInt(s,16))/255));
 }
 const top=byGroup.get('Jackets')||byGroup.get('Tops'),pants=byGroup.get('Bottoms'),shoes=byGroup.get('Shoes');
 add(/hood/i.test(top?.name)?14:byGroup.has('Jackets')?5:1,top);
 add(/cargo|utility/i.test(pants?.name)?15:2,pants);
 add(/boot/i.test(shoes?.name)?16:3,shoes);
 for(const [i,g] of ['Hats','Glasses','Masks','Headphones','Necklaces','Watches','Bracelets','Rings'].entries()){
  if(!byGroup.has(g))continue;
  if(g==='Hats')zones.delete(4);
  add(6+i,byGroup.get(g));
 }
 return zones;
}
const rig={canvas:document.createElement('canvas'),request:0,key:'',mesh:null,frame:0,
 scene:0,expanded:false,labels:true,studio:true,nodes:[],active:'',hover:'',paint:[-1,0,0]};
const reduced=globalThis.mangoMotion??matchMedia('(prefers-reduced-motion: reduce)');
const stageLimit=(v,lo,hi)=>Math.min(hi,Math.max(lo,v));
function stagePaint(){
 rig.paintSweep=null;
 rig.paint=draft?.black?[.062,.067,.078]:/^[a-f0-9]{6}$/i.test(draft?.paintColor||'')?
  draft.paintColor.match(/../g).map(s=>parseInt(s,16)/255):[-1,0,0];
 const levels=rig.car&&desk.cars.items.find(c=>c.id===draft.car)?.tintLevels;
 const darkest=levels?.length?Math.max(...levels):3;
 rig.tinted=draft?.tint?stageLimit(Number(draft.tintLevel)||darkest,1,3)/3:0;
 rig.dirt=rig.car?stageLimit(Number(draft?.dirt)||0,0,15)/15:0;
 rig.trimPaint=rig.car&&/^[a-f0-9]{6}$/i.test(draft?.trimColor||'')?
  draft.trimColor.match(/../g).map(s=>parseInt(s,16)/255):[-1,0,0];
 if(rig.car){
  const car=desk.cars.items.find(c=>c.id===draft.car);
  rig.garageParts=car?.mods?.filter(p=>draft.carParts?.includes(p[0]))||[];
  const stripe=rig.garageParts.find(p=>p[1]==='wrap'&&/stripe/i.test(p[2]))?.[2];
  rig.stripeStyle=!stripe?0:/twin|viper/i.test(stripe)?1:/wide/i.test(stripe)?2:/side/i.test(stripe)?3:4;
  wakeStage();
 }
}
function homePose(){
 return {yaw:rig.car?2.23:rig.look?-.13:-.16,pitch:rig.car?.19:rig.look?.012:.068,zoom:1,shiftX:0,shiftY:rig.car?-.035:rig.look?-.038:0};
}
function stageStop(){
 rig.move=null;rig.tracking='';rig.speed=rig.tilt=0;
}
function stageMove(to,animate){
 const r=rig;
 r.speed=r.tilt=0;
 if(animate&&r.mesh&&!reduced.matches){
  const from={};
  for(const k in to)from[k]=r[k];
  const arc=from.yaw-to.yaw;
  from.yaw=to.yaw+Math.atan2(Math.sin(arc),Math.cos(arc));
  // Give larger changes of viewpoint more travel time. Tiny corrections
  // after a part swap should settle almost immediately.
  const travel=Math.abs(from.yaw-to.yaw)+Math.abs(from.pitch-to.pitch)+
   Math.abs(Math.log(to.zoom/from.zoom))+Math.hypot(to.shiftX-from.shiftX,to.shiftY-from.shiftY);
  r.move={from,to,start:performance.now(),duration:195+170*Math.min(travel,1)};
 }else{r.move=null;Object.assign(r,to);}
 wakeStage();
}
function resetPose(animate=false){
 stageStop();rig.mouse=null;rig.last=0;rig.hover='';
 stageFocus('');stageMove(homePose(),animate);
}
function stageRotation(yaw,pitch){
 const c=Math.cos(yaw),s=Math.sin(yaw),u=Math.cos(pitch),v=Math.sin(pitch);
 return [c,v*s,-s*u,0,u,v,s,-v*c,u*c];
}
function stagePoint(a,m){
 const {x,y,z}=a;
 return [x*m[0]+z*m[6],x*m[1]+y*m[4]+z*m[7],x*m[2]+y*m[5]+z*m[8]];
}
function stageScale(w,h){
 const r=rig,[x,y,z]=r.bounds;
 if(r.car){
  const side=Math.hypot(x,z);
  return Math.min(w*.955/side,h*.81/(y+.095*side));
 }
 // Reserve room below both feet for the camera controls at any window size.
 if(r.look)return Math.min(w*.76/x,Math.min(.84*h,Math.max(h*.58,1.076*h-143))/y);
 const labels=r.labels&&r.nodes.length;
 return Math.min(w*.84/x,(labels?Math.max(h*.55,h-92):h*.82)/y);
}
function stageFocus(group=''){
 if(group&&rig.tracking&&group!==rig.tracking&&!rig.look&&!rig.car){
  stageInspect(group);return;
 }
 rig.active=group;
 if(rig.look&&typeof cameraSelection==='function')cameraSelection();
 stageHighlight();wakeStage();
}
function stageHighlight(){
 for(const n of rig.nodes){
  const on=n.a.group===(rig.hover||rig.active);
  n.label.classList.toggle('is-active',on);n.line.classList.toggle('lit',on);
  n.dot.setAttribute('r',on?'5':'3');
 }
}
// Follow the physical socket again after fitting a different part. Some
// replacement barrels and stocks change both the centre and the span.
function stageInspect(group,animate=true){
 if(!group){resetPose(animate);return;}
 const r=rig;
 r.tracking=group;stageFocus(group);
 if(!r.mesh||!r.canvas.clientWidth||!r.canvas.clientHeight)return;
 const pose=homePose(),w=r.canvas.clientWidth,h=r.canvas.clientHeight;
 if(r.car){
  if(group==='tint')Object.assign(pose,{yaw:1.75,pitch:.115,zoom:1.04,shiftY:.035});
  else if(group==='side')Object.assign(pose,{yaw:Math.PI/2,pitch:.078});
  else if(group==='wheel'){
   Object.assign(pose,{yaw:1.78,pitch:.045,zoom:1.7,shiftX:.37,shiftY:-.22});
   const anchor=r.gpu.frontWheel();
   if(anchor){
    const [x,y,z]=stagePoint(anchor,stageRotation(pose.yaw,pose.pitch));
    const scale=stageScale(w,h)/(1-r.lens*z);
    pose.zoom=stageLimit(.54*h/(anchor.diameter*scale),1.45,3.8);
    pose.shiftX=-x*scale*pose.zoom/w;
    pose.shiftY=y*scale*pose.zoom/h-.025;
   }
  }
  else if(group==='roof')Object.assign(pose,{yaw:1.85,pitch:.94,zoom:1.07,shiftY:-.04});
  else if(group==='front'||group==='rear'){
   const [x,y,z]=r.bounds;
   const zoom=stageLimit(Math.min(w*.82/x,h*.78/(y+.10*z))/stageScale(w,h),.9,1.55);
   Object.assign(pose,{yaw:group==='front'?Math.PI-.29:.36,pitch:.183,zoom:zoom*.91});
  }else Object.assign(pose,{yaw:2.37,pitch:.26});
 }else if(r.look){
  const [zoom,mid]=['Hats','Glasses','Masks','Headphones','Facial Hair','Hair Color','Facial Hair Color','Eyebrows','Hairstyles','Grills','Makeup','Piercings'].includes(group)?[3.95,.401]:
   group==='Shoes'?[3.5,-.415]:group==='Bottoms'?[1.86,-.18]:
   ['Bracelets','Rings','Watches','Nails'].includes(group)?[2.15,.015]:[2.08,.216];
  // Hold the garment at the centre of the frame throughout rotation.
  const height=r.bounds[1]*stageScale(w,h);
  Object.assign(pose,{yaw:-.12,pitch:.006,zoom,shiftY:height*mid*zoom/h});
 }else{
  const a=r.mesh.anchors.find(x=>x.group===group);
  if(!a){stageMove(pose,animate);return;}
  pose.zoom=1.53;
  pose.yaw=a.x>0?-.25:.25;
  pose.pitch=a.y<-.08?-.10:.12;
  const [x,y,z]=stagePoint(a,stageRotation(pose.yaw,pose.pitch));
  const size=stageScale(w,h)*pose.zoom/(1-r.lens*z);
  const sx=stageLimit((size*r.bounds[0]/w-.85)*.85,.055,.34);
  const sy=stageLimit((size*r.bounds[1]/h-.84)*.7,.04,.34);
  pose.shiftX=stageLimit(-x*size/w*.59,-sx,sx);
  pose.shiftY=stageLimit(y*size/h*.59,-sy,sy);
 }
 stageMove(pose,animate);
}
function wakeStage(){
 // An interaction supersedes any idle redraw queued by the previous frame.
 clearTimeout(rig.idleTimer);rig.idleTimer=null;
 if(!rig.frame)rig.frame=requestAnimationFrame(paintStage);
}
// A damped spring follows rotation in model space. Integrate in bounded
// substeps to keep the same response during a drag and the slower idle tick.
function hairLag(r,now,turn){
 const prev=r.sway;
 if(!prev||now<=prev.time||now-prev.time>220||prev.mesh!==r.mesh){
  r.sway={time:now,turn,mesh:r.mesh,x:0,v:0};
  return 0;
 }
 const dt=(now-prev.time)*.001,delta=turn-prev.turn;
 const target=stageLimit(-Math.atan2(Math.sin(delta),Math.cos(delta))*.122/dt,-.82,.82);
 const steps=Math.ceil(dt*120),h=dt/steps;
 for(let i=0;i<steps;i++){
  prev.v+=((target-prev.x)*188-prev.v*17)*h;
  prev.x+=prev.v*h;
 }
 prev.time=now;prev.turn=turn;
 return stageLimit(prev.x,-.94,.94);
}
function fitData(d){
 const b=d.B,f=d.F;
 const val=(o,list)=>stageLimit(list.split(' ').reduce((n,k)=>n+(o[k]||0),0)*.01,-1.3,1.5);
 const B=keys=>val(b,keys),F=keys=>val(f,keys);
 return {
  build0:[B('chest_fat chest_muscle chest_height'),B('belly_fat belly_muscle belly_round love_handles love_handles_muscle'),B('hip_fat hip_muscle hip_width hip_height'),B('shoulder_fat shoulder_muscle')],
  build1:[B('thigh_fat thigh_muscle'),B('calf_fat calf_muscle'),B('upper_arm_fat upper_arm_muscle biceps triceps'),B('neck_fat neck_muscle')+F('neck_w throat')*.4],
  build2:[B('forearm_fat forearm_muscle'),B('breast_size breast_height breast_spacing breast_round cleavage'),B('butt_fat butt_muscle butt_size'),B('back_fat back_muscle')],
  head0:[F('head_w'),F('head_h'),F('head_d occ'),F('ear_u ear_top_u')],
  head1:[F('jaw_s jaw_w chin_w'),F('jaw_u chin_u'),F('jaw_f chin_f chin_s'),0],
  head2:[F('cheek_o'),F('cheek_u'),F('cheek_s'),F('eye_s')],
  head3:[F('eye_o'),F('eye_u'),F('eye_f'),F('ear_s ear_o ear_top_o ear_lobe')],
  expression:expressionAt(d.mood,0,false)
 };
}
// Ease from the displayed pose so quick expression changes stay continuous.
function expressionAt(mood,t,animate){
 const poses=[[0,0,0,0],[1,.17,.44,.28],[-.64,0,-.85,.29],[.04,1,1,-.28],[-.42,.25,-.48,.46]];
 const [smile,jaw,brow,lid]=poses[mood]||poses[0];
 if(!animate)return [smile,jaw,brow,lid];
 const pulse=.90+.10*Math.sin(t*2.7),breath=Math.sin(t*1.76);
 const blink=1-stageLimit(Math.abs((t%3.78)-2.87)/(mood===4?.25:.14),0,1);
 return [smile*pulse,jaw*(.87+.13*breath),brow*(.89+.11*Math.cos(t*2.1)),lid+.04*breath+(1-lid-.04*breath)*blink*blink*(3-2*blink)];
}
function moveFace(r,now){
 const mood=r.fitRef?.mood||0;
 if(r.mood!==mood||!r.face){
  r.fromFace=r.face||[0,0,0,0];r.mood=mood;r.faceStart=now;
 }
 const age=Math.max(0,now-r.faceStart);
 const target=expressionAt(mood,age*.001,!reduced.matches);
 let blend=reduced.matches?1:stageLimit(age/420,0,1);
 blend*=blend*(3-2*blend);
 r.face=blend===1?target:target.map((v,i)=>r.fromFace[i]+(v-r.fromFace[i])*blend);
 if(r.fitting)r.fitting.expression=r.face;
 else if(!reduced.matches)r.fitting={expression:r.face};
 if(blend<1)wakeStage();
}
function fabricMotion(r,now,turn){
 const t=now*.001;
 r.clothResponse=[turn,Math.abs(turn)*.7+.052*Math.sin(1.54*t),1.8*t];
}
function dressIdle(r,now){
 clearTimeout(r.idleTimer);
 r.idle=r.clothResponse=null;
 if(!r.look||!r.mesh?.fitted||document.hidden){r.sway=null;return;}
 const fit=typeof fitting!=='undefined'&&fitting.current()?fitting.state(r.id):null;
 if(fit!==r.fitRef||r.fitDirty){
  r.fitRef=fit;r.fitting=fit?fitData(fit):null;r.fitDirty=true;
 }
 moveFace(r,now);
 if(reduced.matches){r.sway=null;return;}
 // Asynchronous breathing and a slight glance. Attenuate at face zoom so
 // tiny jewelry can be inspected without the camera chasing the subject.
 const t=now*.001,k=Math.min(1,1.12/r.zoom);
 const glance=(.087*Math.sin(t*.59)+.033*Math.cos(t*1.13))*k;
 const drift=hairLag(r,now,r.yaw+glance);
 fabricMotion(r,now,drift);
 r.idle=[(.0064*Math.sin(t*.76)+.0016*Math.cos(t*1.32))*k,.0023*Math.sin(t*1.54)*k,glance,1+drift];
 if(!r.frame&&!r.move){
  if(Math.abs(drift)>.025)wakeStage();
  else if(!r.mouse)r.idleTimer=setTimeout(wakeStage,48);
 }
}
document.addEventListener('visibilitychange',()=>{
 if(document.hidden){clearTimeout(rig.idleTimer);rig.idleTimer=null;}
 else if(rig.look&&rig.canvas.isConnected)wakeStage();
});
function paintStage(now){
 const r=rig;r.frame=0;
 if(!r.mesh||!r.canvas.isConnected||!r.gpu)return;
 const elapsed=Math.max(0,Math.min(45,now-(r.last||now)));r.last=now;
 if(r.move){
  const {start,from,to}=r.move;
  const f=reduced.matches?1:stageLimit((now-start)/r.move.duration,0,1);
  const t=1-(1-f)**4*(1+4*f);
  for(const k in to)r[k]=from[k]+(to[k]-from[k])*t;
  if(f<1)wakeStage();else r.move=null;
 }else if(!r.mouse&&Math.abs(r.speed)+Math.abs(r.tilt)>.00003){
  const decay=Math.exp(-elapsed/140);
  r.yaw+=r.speed*140*(1-decay);r.pitch+=r.tilt*140*(1-decay);
  r.speed*=decay;r.tilt*=decay;wakeStage();
 }
 r.pitch=stageLimit(r.pitch,-1.47,1.47);
 const w=r.canvas.clientWidth,h=r.canvas.clientHeight;if(!w||!h)return;
 const dpi=Math.min(2,Math.max(1.25,devicePixelRatio),Math.sqrt(4e6/(w*h)));
 if(r.canvas.width!==Math.round(w*dpi))r.canvas.width=Math.round(w*dpi);
 if(r.canvas.height!==Math.round(h*dpi))r.canvas.height=Math.round(h*dpi);
 const matrix=stageRotation(r.yaw,r.pitch),size=r.zoom*stageScale(w,h);
 // Anchor the floor to the projected foot plane, even after zoom or pan.
 if(r.look&&r.floor){
  const half=r.bounds[1]*.5,depth=1+half*matrix[5]*r.lens;
  const foot=half*size/depth;
  const x=w*(.5+r.shiftX),y=h*(.5+r.shiftY)+foot*matrix[4];
  const visible=stageLimit((.38-Math.abs(r.pitch))*5,0,1);
  const transform='translate('+x.toFixed(1)+'px,'+y.toFixed(1)+'px) scale('+(foot/300).toFixed(3)+') translate(-50%,-50%)';
  const stance=(Math.abs(matrix[0])*18).toFixed(1)+'%';
  if(r.floorTransform!==transform){r.floor.style.transform=transform;r.floorTransform=transform;}
  if(r.floorStance!==stance){r.floor.style.setProperty('--stance',stance);r.floorStance=stance;}
  if(r.floorOpacity!==visible){r.floor.style.opacity=String(visible);r.floorOpacity=visible;}
 }
 const focus=r.mesh.anchors.find(a=>a.group===(r.hover||r.active));
 const glow=focus?[...stagePoint(focus,matrix),95]:[0,0,0,0];
 if(r.paintSweep){
  const t=stageLimit((now-r.paintSweep.start)/330,0,1);
  if(t===1||reduced.matches)r.paintSweep=null;
  else{
   r.paintSweep.edge=(t*t*(3-2*t)-.5)*(r.bounds[2]+.22*r.bounds[1]+.22);
   wakeStage();
  }
 }
 dressIdle(r,now);
 r.gpu.draw(matrix,size*2/w,size*2/h,r,glow);
 if(r.compare?.enabled)paintComparison(r,matrix,size*2/w,size*2/h);
 if(!r.nodes.length)return;
 const cx=w*(.5+r.shiftX),cy=h*(.5+r.shiftY);
 for(const n of r.nodes){
  const [x,y,z]=stagePoint(n.a,matrix),scale=size/(1-z*r.lens);
  n.px=cx+x*scale;n.py=cy-y*scale;
 }
 // Reorder labels on a reverse view so their lines never cross the model.
 for(const top of [true,false]){
  const row=r.nodes.filter(n=>n.top===top).sort((a,b)=>a.px-b.px);
  row.forEach(({line,dot,label,px,py},i)=>{
   const x=(i+.5)/row.length,tx=x*w,ty=top?35:h-35,bend=top?ty+10:ty-10;
   label.style.left=(x*100)+'%';
   const hidden=px<0||px>w||py<0||py>h;
   line.style.visibility=dot.style.visibility=hidden?'hidden':'';
   line.setAttribute('d','M'+px.toFixed(1)+' '+py.toFixed(1)+' L'+tx.toFixed(1)+' '+bend+' V'+ty);
   dot.setAttribute('cx',px);dot.setAttribute('cy',py);
  });
 }
}
function zoomStage(delta,x,y){
 stageStop();
 const z=rig.zoom;rig.zoom=stageLimit(z*Math.exp(delta),.56,5.5);
 const bound=Math.max(0,(rig.zoom-1)*.76);
 const follow=(v,p)=>stageLimit(p+(v-p)*rig.zoom/z,-bound,bound);
 rig.shiftX=follow(rig.shiftX,x);rig.shiftY=follow(rig.shiftY,y);wakeStage();
}
rig.canvas.onwheel=e=>{
 e.preventDefault();
 zoomStage(-stageLimit(e.deltaY,-180,180)*.0014,e.offsetX/rig.canvas.clientWidth-.5,e.offsetY/rig.canvas.clientHeight-.5);
};
rig.canvas.tabIndex=0;
rig.canvas.ondblclick=()=>resetPose(true);
rig.canvas.onkeydown=e=>{
 switch(e.key){
  case 'ArrowLeft':case 'ArrowRight':stageStop();rig.yaw+=e.key==='ArrowLeft'?-.13:.13;break;
  case 'ArrowUp':case 'ArrowDown':stageStop();rig.pitch+=e.key==='ArrowUp'?-.10:.10;break;
  case '+':case '=':zoomStage(.17,0,0);break;
  case '-':zoomStage(-.17,0,0);break;
  case 'Home':case '0':resetPose(true);break;
  default:return;
 }
 e.preventDefault();wakeStage();
};
rig.canvas.oncontextmenu=e=>e.preventDefault();
rig.canvas.onpointerdown=e=>{
 if(!e.isPrimary||(e.button!==0&&e.button!==2))return;
 stageStop();rig.canvas.setPointerCapture(e.pointerId);
 rig.mouse=e;rig.pan=e.shiftKey||e.button===2;
};
rig.canvas.onpointermove=e=>{
 const m=rig.mouse;if(!m||m.pointerId!==e.pointerId)return;
 const dt=Math.max(4,e.timeStamp-m.timeStamp);
 const dx=e.clientX-m.clientX,dy=e.clientY-m.clientY;
 if(rig.pan){
  const bound=.25+Math.max(0,(rig.zoom-1)*.7);
  rig.shiftX=stageLimit(rig.shiftX+dx/rig.canvas.clientWidth,-bound,bound);
  rig.shiftY=stageLimit(rig.shiftY+dy/rig.canvas.clientHeight,-bound,bound);
 }else{
  rig.yaw+=dx*.009;rig.pitch+=dy*.008;
  rig.speed=.45*rig.speed+.55*stageLimit(dx*.009/dt,-.014,.014);
  rig.tilt=.45*rig.tilt+.55*stageLimit(dy*.008/dt,-.014,.014);
 }
 rig.mouse=e;wakeStage();
};
rig.canvas.onlostpointercapture=e=>{
 if(!rig.mouse||e.timeStamp-rig.mouse.timeStamp>60||reduced.matches)rig.speed=rig.tilt=0;
 rig.mouse=null;rig.last=performance.now();wakeStage();
};
rig.canvas.addEventListener('webglcontextlost',e=>{
 e.preventDefault();rig.gpu=null;rig.request++;rig.failed=rig.key;stageFallback();
});
rig.canvas.addEventListener('webglcontextrestored',()=>{
 if(rig.key&&$('#stage')){rig.key='';stageMount();}
});
const stageSize=new ResizeObserver(()=>{
 if(rig.tracking&&rig.mesh)stageInspect(rig.tracking,false);else wakeStage();
});
function detachStage(){
 if(rig.compare)releaseComparison();
 clearTimeout(rig.idleTimer);rig.idle=null;rig.sway=null;
 if(!rig.key)return;
 rig.request++;rig.key='';rig.mesh=null;rig.gpu?.clear();rig.nodes=[];rig.expanded=false;
 stageStop();stageSize.disconnect();rig.canvas.remove();
}
function stageFallback(){
 const node=$('#stage');if(!node||!rig.key)return;
 releaseComparison();node.dataset.state='reference';rig.mesh=null;rig.nodes=[];rig.gpu?.clear();
 const slot=$('.modelSurface');if(!slot)return;
 $('.modelWires').replaceChildren();stageSize.disconnect();
 slot.innerHTML=rig.look?'<img class="referenceShot" alt="" src="'+(rig.id==='Jason'?'jason.png':'lucia.jpg')+'">':
  rig.car?gallery('cars',rig.id,'car',draft.black):gallery('items',rig.id,'gear');
 $('.stageCaption').textContent=t('Reference image');
}
function stageWires(){
 const holder=$('.modelWires');if(!holder)return;
 holder.replaceChildren();rig.nodes=[];rig.hover='';
 if(!rig.labels||rig.look||rig.car||!rig.mesh)return;
 const anchors=rig.mesh.anchors.slice().sort((a,b)=>a.x-b.x);
 if(!anchors.length)return;
 const svg=document.createElementNS('http://www.w3.org/2000/svg','svg');
 holder.appendChild(svg);
 const top=[],bottom=[];
 for(const a of anchors){
  const side=/scope|sight|optic|rail|muzzle|barrel|slide/i.test(a.group)?top:/mag|grip|drum|trigger|frame/i.test(a.group)?bottom:a.y>=0?top:bottom;
  side.push(a);
 }
 const limit=Math.ceil(anchors.length/2);
 for(const [one,two] of [[top,bottom],[bottom,top]])while(one.length>limit){
  const k=one.findIndex(a=>!/sight|optic|grip|mag|trigger|stock|muzzle/i.test(a.group));
  two.push(...one.splice(k<0?one.length-1:k,1));
 }
 const gun=findGun(rig.id);
 for(const side of [top,bottom]){
  side.sort((a,b)=>a.x-b.x);
  side.forEach((a,i)=>{
   const line=document.createElementNS(svg.namespaceURI,'path'),dot=document.createElementNS(svg.namespaceURI,'circle');
   svg.append(line,dot);
   const name=groupLabel(a.group),choice=a.id&&gun?.parts.find(p=>p.id===a.id);
   const label=document.createElement('button');label.className='callout '+(side===top?'upper':'lower')+(a.id?' fitted':'');
   label.textContent=name;label.title=name+' · '+(choice?mangoItem(choice):t('Stock'));
   label.setAttribute('aria-label',label.title);label.dataset.slot=a.group;
   label.style.left=((i+.5)*100/side.length)+'%';label.style.maxWidth=(94/side.length)+'%';
   label.onclick=()=>{
    if(focusGun!==rig.id){focusGun=rig.id;manifest();}
    inspectAttachment(a.group);
   };
   label.onmouseenter=label.onfocus=()=>{rig.hover=a.group;stageHighlight();wakeStage();};
   label.onmouseleave=label.onblur=()=>{rig.hover='';stageHighlight();wakeStage();};
   holder.append(label);rig.nodes.push({a,line,dot,label,top:side===top});
  });
 }
 stageHighlight();
}
function stageControls(){
 const box=$('#stage');if(!box)return;
 box.classList.toggle('expanded',rig.expanded);
 if(rig.look)studioControls(box);
 const buttons=$('.stageButtons');
 const html=(!rig.look&&!rig.car&&rig.mesh?.anchors.length?
  button('wires',t('Show labels'),'icon '+(rig.labels?'gold':''),'tags'):'')+
  (!rig.look?button('stageLight',t('Studio lighting'),'icon '+(rig.studio?'gold':''),'stageLamp'):'')+
  button('pose',t('Reset view'),'icon','refresh')+button('sizeStage',rig.expanded?t('Collapse preview'):t('Expand preview'),'icon',rig.expanded?'collapse':'expand');
 if(buttons._content!==html){
  const focused=buttons.contains(document.activeElement)?document.activeElement.dataset.act:'';
  buttons.innerHTML=html;buttons._content=html;
  if(focused)buttons.querySelector('[data-act="'+CSS.escape(focused)+'"]')?.focus({preventScroll:true});
 }
 $('.stageButtons [data-act="wires"]')?.setAttribute('aria-pressed',String(rig.labels));
 $('.stageButtons [data-act="stageLight"]')?.setAttribute('aria-pressed',String(rig.studio));
}
document.addEventListener('keydown',e=>{
 if(e.key==='Escape'&&!modal.open&&rig.key&&!e.defaultPrevented&&!e.isComposing&&!e.target.closest?.('input,textarea,select,[contenteditable=true]')){
  if(rig.tracking||rig.zoom!==1){resetPose(true);e.preventDefault();}
  else if(rig.expanded){rig.expanded=false;stageControls();e.preventDefault();}
 }
});
function stageClick(action){
 switch(action){
  case 'pose':resetPose(true);break;
  case 'wires':rig.labels=!rig.labels;stageWires();stageControls();if(rig.tracking)stageInspect(rig.tracking);else wakeStage();break;
  case 'stageLight':rig.studio=!rig.studio;stageControls();wakeStage();break;
  case 'sizeStage':rig.expanded=!rig.expanded;stageControls();break;
  default:return false;
 }
 return true;
}
function stageCaption(){
 $('#stage').classList.toggle('substitute',!!rig.mesh?.similar);
 const garageFit=rig.car&&(draft.variant||rig.garageParts?.some(p=>!['brakes','tune','suspension','nitrous'].includes(p[1])));
 $('.stageCaption').textContent=rig.look||rig.mesh?.similar||garageFit?t('Approximate model'):t('3D preview');
}
function stageMount(){
 const container=$('#stage');if(!container)return;
 cancelPortraits();
 const look=deskSection==='look',car=deskSection==='car';
 if(!look&&!car&&deskSection!=='guns'){container.hidden=true;detachStage();return;}
 const w=heldGun||draft.weapons[0],id=look?draft.who:car?draft.car:w?.id;
 if(!id){container.hidden=true;detachStage();return;}
 const parts=look?draft.clothes:car?[]:w.parts,key=[meta.generation,deskSection,id,...parts].join(':');
 const change=rig.key!==key,reset=rig.id!==id||!rig.key||rig.section!==deskSection||rig.session!==meta.generation;
 if(change){rig.fitRef=null;rig.fitting=null;rig.fitDirty=true;}
 rig.look=look;rig.car=car;rig.section=deskSection;rig.lens=car?.36:look?.18:.14;
 if(!look)rig.outfit=null;
 else if(change||!rig.mesh?.fitted)rig.outfit=stageLook();
 stagePaint();
 container.hidden=false;container.classList.toggle('portraitMode',look);container.classList.toggle('vehicleMode',car);
 const fresh=!container.firstChild;
 if(fresh){
  container.innerHTML='<div class="modelSurface"></div><div class="modelWires"></div>'+
   '<div class="stageTitle"><small class="stageCaption"></small><b></b></div><div class="stageButtons"></div>'+
   '<div class="stageHelp">'+t('Drag to rotate')+' &nbsp; / &nbsp; '+t('Scroll to zoom')+'</div><i class="spinner"></i>';
 }
 if(fresh||change){
  const name=look?draft.who:itemName(car?desk.cars.items.find(c=>c.id===id):findGun(id));
  $('.stageTitle b').textContent=name;
  rig.canvas.setAttribute('aria-label',name+' · '+t('Drag to rotate')+' · '+t('Scroll to zoom'));
  if(!container.contains(rig.canvas)){
   stageSize.disconnect();$('.modelSurface').replaceChildren(rig.canvas);stageSize.observe(rig.canvas);
  }
 }
 if(reset||(rig.compare&&rig.compare.draftKey!==draft.key)){releaseComparison();rig.face=null;}
 if(reset){
  rig.mesh=null;rig.nodes=[];rig.gpu?.clear();$('.modelWires').replaceChildren();
  container.classList.remove('substitute');resetPose();
 }
 if(change){
  rig.key=key;rig.id=id;rig.session=meta.generation;rig.failed='';rig.enter=reset;
  stageControls();
  // Leave the previous assembly visible during a swap, without showing
  // a stale preview when switching to another item or another character.
  container.dataset.state=rig.mesh?'updating':'loading';
  loadSelection(deskSection,id,parts,key,++rig.request);return;
 }
 if(fresh)stageControls();
 if(rig.failed===key){stageFallback();return;}
 if(rig.mesh){
  if(look&&rig.mesh.fitted&&!rig.compare&&models.get(key)){studioLoaded(models.get(key).model);stageControls();}
  container.dataset.state=rig.loaded===key?'ready':'updating';
  stageCaption();if(fresh)stageWires();wakeStage();
 }else container.dataset.state='loading';
}
// Use the original catalogue group and English item title regardless of
// the selected language. Keep the hem response for short skirts only.
function shortSkirt(item){
 return item?.subgroup==='Skirts & sarongs'&&/\b(?:mini|sports) skirt\b/i.test(item.name);
}
function stageResponse(d){
 if(d.request<0){finishPortrait(d);return;}
 if(!rig.key||d.request!==rig.request||d.session!==meta?.generation||!$('#stage'))return;
 try{
  if(d.stage)rig.gpu??=stageGL(rig.canvas);
  if(!rig.gpu||!d.stage){rig.failed=rig.key;stageFallback();return;}
  rig.bounds=rig.gpu.load(d.stage,rig.look);
  rememberSelection(rig.key,d.stage);
  rig.mesh={anchors:d.stage.anchors||[],similar:d.stage.similar,count:d.stage.count,fitted:!!d.stage.fitted};
  if(!rig.mesh.fitted&&rig.compare)releaseComparison();
  if(rig.look&&rig.mesh.fitted){
   rig.outfit=new Map(d.stage.zones.map(b=>[b.zone,null]));
   rig.mesh.skirt=draft.clothes.some(id=>shortSkirt(findClothes(id)));
   studioLoaded(d.stage);
  }
  rig.failed='';rig.loaded=rig.key;$('#stage').dataset.state='ready';
  stageCaption();stageControls();stageWires();
  if(rig.enter)globalThis.workshopMotion?.revealModel(rig.nodes);
  if(rig.tracking)stageInspect(rig.tracking);
  else if(rig.enter&&!reduced.matches){
   const pose=homePose();
   rig.yaw=pose.yaw+(rig.car ? -.32 : rig.look ? .14 : .24);
   rig.zoom=rig.look ? .984 : .945;stageMove(pose,true);
  }
  wakeStage();
 }catch(err){
  console.warn(err.message);rig.failed=rig.key;stageFallback();
 }
}

// The catalogue owns its small offscreen context, separate from the editor.
