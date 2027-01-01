'use strict';
// Only catalog-backed choices are offered. The current vehicle belongs to the
// editor until Add to pack, so changing a part cannot mutate a saved preset.
let garageModel='',garagePage='paint',garageCoat='paintColor',garageOpen='';
const garageChoice=(act,label,on,chip='')=>'<button data-act="'+esc(act)+'" aria-pressed="'+on+'">'+
 (chip?'<i aria-hidden="true" class="garageChip '+chip+'">'+(on?icon('check'):'')+'</i>':'')+esc(label)+'</button>';
const garagePalette=['0B0D12','414852','989EA5','E2E4DE','FF434A','A11036','FB742B','FFD04C','AECE3E','158867','4FDECA','389FC0','377BEB','172862','783BA4','EF83BB'];
function paintHex(raw){
 const code=raw.trim().replace(/^#/,'').toUpperCase();
 if(/^[A-F0-9]{6}$/.test(code))return code;
 if(/^[A-F0-9]{3}$/.test(code))return [...code].map(x=>x+x).join('');
 return '';
}
function garagePaint(){
 const hex=draft[garageCoat]||(garageCoat==='paintColor'&&draft.black?'0B0D12':'');
 const custom=hex||'FF9C37';
 return '<div class="garageGroup"><div class="garageOptions garageLayers">'+
  garageChoice('garageCoat:paintColor',t('Primary paint'),garageCoat==='paintColor')+
  garageChoice('garageCoat:trimColor',t('Secondary paint'),garageCoat==='trimColor')+
  '</div><div class="garagePalette">'+garagePalette.map(h=>
   '<button data-act="garageColor:'+h+'" style="--chip:#'+h+'" title="#'+h+'" aria-label="#'+h+'" aria-pressed="'+(hex===h)+'">'+(hex===h?icon('check'):'')+'</button>').join('')+
  '</div><div class="garageTools"><label class="garagePicker"><input type="color" aria-label="'+esc(t('Custom color'))+'" id="garagePicker" value="#'+esc(custom)+'">'+
  '<span>'+esc(t('Custom color'))+'</span></label>'+
  '<div class="garageCode"><input id="garageHex" autocomplete="off" spellcheck="false" maxlength="24" aria-label="'+esc(t('Custom color'))+' · HEX" title="#RGB / #RRGGBB" value="#'+esc(custom)+'">'+
  '<button class="icon" type="button" disabled title="'+esc(t('Confirm'))+'" aria-label="'+esc(t('Confirm'))+'">'+icon('check')+'</button></div>'+
  button('garageDefault',t('Reset paint'),'icon','refresh')+'</div>'+
  '<small class="garageNote">'+esc(t('The game matches the closest paint.'))+'</small></div>';
}
const garageGroups=()=>({
 paint:{wrap:t('Livery')},
 body:{spoiler:t('Spoiler'),hood:t('Hood'),front:t('Front bumper'),rear:t('Rear bumper'),splitter:t('Splitter'),diffuser:t('Diffuser'),skirts:t('Side skirts'),fender:t('Fenders'),canards:t('Canards'),exhaust:t('Exhaust'),roof:t('Roof')},
 wheels:{wheel:t('Rims'),factory:t('Factory rims'),rimPaint:t('Rim finish'),caliper:t('Calipers'),disc:t('Brake discs'),lettering:t('Tire lettering')},
 performance:{tune:t('Engine tune'),brakes:t('Brakes'),suspension:t('Suspension'),nitrous:t('Nitrous')},
 details:{lights:t('Lights'),plate:t('Plate'),seat:t('Seats'),interior:t('Interior'),roll:t('Roll cage')}
});
function garageMods(car,groups){
 const options=Object.entries(groups).map(([key,title])=>{
  const parts=(car.mods||[]).filter(p=>p[1]===key);
  if(!parts.length)return '';
  const pick=parts.find(([id])=>draft.carParts?.includes(id));
  const open=garageOpen===key;
  const name=pick?mangoLabel(pick[2]):t('Stock');
  return '<div class="garageMod"><div class="garageModHead">'+
   '<button data-act="garageOpen:'+key+'" aria-expanded="'+open+'"><b>'+esc(title)+'</b><small>'+esc(name)+'</small></button>'+
   button('garagePrev:'+key,t('Previous'),'icon','prev')+
   button('garageNext:'+key,t('Next'),'icon','next')+'</div>'+
   '<div class="garageList" '+(open?'':'hidden')+'>'+garageChoice('garageMod:stock-'+key,t('Stock'),!pick)+
   parts.map(p=>garageChoice('garageMod:'+p[0],mangoLabel(p[2]),pick===p)).join('')+'</div></div>';
 }).join('');
 const preview=garagePage==='body'||(garagePage==='wheels'&&!['rimPaint','factory'].includes(garageOpen))||(garagePage==='paint'&&car.mods?.some(p=>p[1]==='wrap'&&draft.carParts?.includes(p[0])&&/stripe/i.test(p[2])));
 return options?'<small class="garageNote">'+esc(preview?t('3D fit preview. Exact parts appear in game.'):t('Parts are fitted when you spawn the vehicle.'))+'</small>'+options:'';
}
function garageExterior(car){
 const variants=car.variants||[],levels=car.tintLevels||[];
 let html='';
 if(car.black||variants.length){
  html+='<div class="garageGroup">';
  if(car.black){
   html+='<div class="garageOptions garagePaint">'+
    garageChoice('garageStock',t('Stock'),!draft.black&&!draft.variant&&!draft.paintColor,'stock')+
    garageChoice('carOption:black',t('Factory black'),!!draft.black,'ebony')+'</div>';
  }
  if(variants.length){
   const choices=[['',draft.black?t('Factory black'):t('Stock')],...variants.map(v=>[v.key,itemName(v)])];
   html+='<label for="variant">'+esc(t('Variant'))+'</label>'+optionWheel('variant',t('Variant'),choices,draft.variant||'');
   if(draft.variant)html+='<small class="garageNote">'+esc(t('The preview shows the base model. The variant is saved in the pack.'))+'</small>';
  }
  html+='</div>';
 }
 if(car.tint){
  html+='<div class="garageGroup"><div class="garageGlass"><button data-act="inspectCar:tint">'+icon('search')+
   esc(t('Window tint'))+'</button>'+sw('carOption:tint',t('Window tint'),draft.tint)+'</div>';
  if(draft.tint&&levels.length){
   html+=optionWheel('tintLevel',t('Window tint'),[['0',t('Auto')],...levels.map(n=>[String(n),t('Window tint')+' '+n])],String(draft.tintLevel||0));
  }
  html+='</div>';
 }
 return html;
}
function garageCondition(){
 const condition=[[-1,t('Default')],[0,t('Clean')],[5,t('Dusty')],[15,t('Muddy')]];
 return '<div class="garageGroup"><b>'+esc(t('Cleanliness'))+'</b><div class="garageOptions garageDust">'+
  condition.map(([d,label])=>garageChoice('garageDirt:'+d,label,(draft.dirt??-1)===d)).join('')+'</div></div>';
}
function garagePerformance(car){
 const groups=[['Engine',t('Engine')],['Transmission',t('Transmission')],['Induction',t('Induction')],
  ['Air Intakes',t('Air intake')],['Air Filter',t('Air filter')]];
 return groups.map(([group,name])=>{
  const parts=car.upgrades.filter(p=>p.group===group);
  if(!parts.length)return '';
  const pick=parts.find(p=>draft.carParts?.includes(p.key));
  const options=parts.map(p=>{
   const label=group==='Induction'?(p.level===1?t('Turbo'):t('Supercharger')):
    group==='Engine'||group==='Transmission'?String(p.level):t('Upgraded');
   return garageChoice('garagePart:'+p.key,label,p===pick);
  }).join('');
  return '<div class="garageGroup"><b>'+esc(name)+'</b><div class="garageOptions">'+
   garageChoice('garagePart:stock-'+parts[0].key,t('Stock'),!pick)+options+'</div></div>';
 }).join('');
}
function garagePanel(){
 const car=byId(desk.cars.items,draft.car);
 if(!car)return '<div class="pickHint">'+icon('car')+'<p>'+esc(t('Select a vehicle to customize it.'))+'</p></div>';
 if(garageModel!==car.id){garagePage='paint';garageCoat='paintColor';garageOpen='';}
 garageModel=car.id;
 const groups=garageGroups();
 const pages=[['paint',t('Paint'),'theme'],['body',t('Body'),'car'],['wheels',t('Wheels'),'garageWheel'],['performance',t('Performance'),'powers'],['details',t('Details'),'filter']]
  .filter(([id])=>id==='paint'||id==='details'||(id==='performance'&&car.upgrades?.length)||car.mods?.some(p=>groups[id][p[1]]));
 if(!pages.some(([id])=>id===garagePage))garagePage='paint';
 const tabs='<div class="garageTabs">'+pages.map(([id,label,ico])=>'<button data-act="garageTab:'+id+'" aria-pressed="'+(garagePage===id)+'">'+icon(ico)+esc(label)+'</button>').join('')+'</div>';
 const body=garagePage==='paint'?garagePaint()+garageExterior(car):garagePage==='performance'?garagePerformance(car):garagePage==='details'?garageCondition():'';
 return '<div class="garagePanel"><div class="garageHeading">'+gallery('cars',car.id,'car',draft.black)+
  '<div><strong>'+esc(itemName(car))+'</strong><small>'+esc(groupLabel(car.group))+'</small></div>'+
  button('garageReset',t('Restore factory settings'),'icon','refresh')+removeButton('dropCar',itemName(car))+'</div>'+tabs+
  body+garageMods(car,groups[garagePage])+'</div>';
}
icons.garageWheel='M22 12a10 10 0 1 1-20 0 10 10 0 0 1 20 0 M18 12a6 6 0 1 1-12 0 6 6 0 0 1 12 0 M12 6v6l-5 3 M12 12l5 3';
function garageMounted(){
 const stage=$('#stage');
 if(!stage)return;
 const picker=$('#garagePicker');
 if(picker){
  const hex=$('#garageHex'),confirm=hex.nextElementSibling;
  const initial=picker.value;
  // The text field can contain a partial paste. Only a confirmed value should
  // change the preview or create an undo step.
  hex.onfocus=()=>hex.select();
  hex.oninput=()=>{
   const code=paintHex(hex.value);
   confirm.disabled=!code;
   hex.setAttribute('aria-invalid',String(!code));
   picker.value=code?'#'+code:initial;
  };
  confirm.onclick=()=>{
   const code=paintHex(hex.value);
   if(!code)return;
   garageClick('garageColor',code);
   $('#garageHex')?.focus({preventScroll:true});
  };
  hex.onkeydown=e=>{
   if(e.isComposing||e.altKey||e.ctrlKey||e.metaKey||!['Escape','Enter'].includes(e.key))return;
   e.preventDefault();
   if(e.key==='Escape'){
    picker.value=initial;hex.value=initial.toUpperCase();hex.removeAttribute('aria-invalid');confirm.disabled=true;hex.select();
   }else if(!e.repeat&&!confirm.disabled)confirm.click();
  };
  picker.oninput=()=>{
   draft[garageCoat]=picker.value.slice(1).toUpperCase();
   if(garageCoat==='paintColor')draft.black=false;
   hex.value=picker.value.toUpperCase();hex.removeAttribute('aria-invalid');confirm.disabled=true;stagePaint();
  };
  picker.onchange=()=>garageClick('garageColor',picker.value.slice(1).toUpperCase());
 }
 const existing=stage.querySelector('.garageAngles');
 if(deskSection!=='car'||!draft?.car||stage.hidden){existing?.remove();return;}
 if(existing)return;
 const angles=[['front',t('Front view')],['side',t('Side view')],['rear',t('Rear view')]];
 stage.insertAdjacentHTML('beforeend','<div class="garageAngles">'+angles.map(([key,title])=>
  button('inspectCar:'+key,title,'','',title)).join('')+'</div>');
}
function garageClick(action,id){
 if(!action.startsWith('garage')||deskSection!=='car'||!draft)return false;
 const car=byId(desk.cars.items,draft.car);
 if(!car)return false;
 const primary=garageCoat==='paintColor';
 const from=primary?rig.paint:rig.trimPaint;
 let camera=null;
 switch(action){
  case 'garageTab':
   if(!Object.hasOwn(garageGroups(),id))return true;
   garagePage=id;garageOpen='';camera=id==='wheels'?'wheel':id==='body'?'side':'';break;
  case 'garageCoat':
   garageCoat=id==='trimColor'?'trimColor':'paintColor';break;
  case 'garageColor':
   if(!/^[A-F0-9]{6}$/.test(id))return true;
   draft[garageCoat]=id;
   if(garageCoat==='paintColor')draft.black=false;
   break;
  case 'garageDefault':
   draft[garageCoat]='';
   if(garageCoat==='paintColor')draft.black=false;
   break;
  case 'garageOpen':case 'garageMod':case 'garagePrev':case 'garageNext':{
   const group=action!=='garageMod'?id:id.startsWith('stock-')?id.slice(6):car.mods?.find(p=>p[0]===id)?.[1];
   const mods=(car.mods||[]).filter(p=>p[1]===group);
   if(!mods.length)return true;
   if(action==='garageOpen')garageOpen=garageOpen===group?'':group;
   else{
    const selected=new Set(draft.carParts||[]);
    const current=mods.findIndex(p=>selected.has(p[0]));
    let next=mods.findIndex(p=>p[0]===id);
    if(action==='garagePrev')next=current<0?mods.length-1:current-1;
    if(action==='garageNext')next=current===mods.length-1?-1:current+1;
    for(const [key,kind] of car.mods)
     if(kind===group||(next>=0&&['wheel','factory'].includes(group)&&['wheel','factory'].includes(kind)))selected.delete(key);
    if(next>=0)selected.add(mods[next][0]);
    draft.carParts=Array.from(selected).sort();
   }
   camera=['spoiler','rear','diffuser','exhaust','plate'].includes(group)?'rear':
    ['front','canards','hood','splitter','lights'].includes(group)?'front':
    garagePage==='wheels'?'wheel':group==='roof'?'roof':'side';
   break;
  }
  case 'garageReset':
   Object.assign(draft,{variant:'',black:false,tint:false,tintLevel:0,dirt:-1,carParts:[]});
   garagePage='paint';garageCoat='paintColor';garageOpen='';draft.paintColor=draft.trimColor='';camera='';break;
  case 'garageStock':
   draft.variant='';draft.black=false;draft.paintColor='';camera='';break;
  case 'garageDirt':
   if(![-1,0,5,15].includes(Number(id)))return true;
   draft.dirt=Number(id);break;
  case 'garagePart':{
   const stock=id.startsWith('stock-');
   const part=car.upgrades?.find(p=>p.key===(stock?id.slice(6):id));
   if(!part)return true;
   const selected=new Set(draft.carParts||[]);
   for(const p of car.upgrades)if(part.group===p.group)selected.delete(p.key);
   if(!stock)selected.add(part.key);
   draft.carParts=Array.from(selected).sort();
   break;
  }
  default:return false;
 }
 refreshDesk(false,false);
 if((action==='garageColor'||action==='garageDefault')&&rig.mesh&&rig.car&&!reduced.matches&&from){
  const to=primary?rig.paint:rig.trimPaint;
  if(from.some((v,i)=>v!==to[i])){
   rig.paintSweep={zone:primary?1:6,from,start:performance.now()};
   wakeStage();
  }
 }
 if(camera!==null)stageInspect(camera);
 const act=action+(id?':'+id:'');
 const el=$('#manifest');
 if(el){
  if(action==='garageTab'||action==='garageReset')el.scrollTop=0;
  [...el.querySelectorAll('button[data-act]')].find(b=>b.dataset.act===act)?.focus({preventScroll:true});
 }
 return true;
}

// The catalog gives slot and item IDs, but not the downloadable shop meshes.
// Build a dimensioned fitting guide in the car's own coordinate system. Never
// save these proxies or guess slots from them. The .mango retains real IDs.
const garageCapacity=24*36000;
function garageProfile(raw,tyres,bounds){
 const axles=tyres.map(([a,b,l,h,d,u])=>({x:b/60000,y:(d+u)/120000,z:(l+h)/120000,r:(u-d)/120000,round:Math.abs(h-l-u+d)<(u-d)*.09}));
 if(!axles.every(w=>w.round&&w.r>.025&&w.r<.19&&w.x>.06&&Math.abs(w.z)>.1))return null;
 const bins=Array.from({length:50},()=>({width:0,top:-1,bottom:1}));
 const v=new DataView(raw.buffer,raw.byteOffset,raw.byteLength);
 for(let i=0;i<raw.length;i+=24){
  if(raw[i+13]!==1)continue;
  const x=Math.abs(v.getInt16(i,true))/60000,y=v.getInt16(i+2,true)/60000;
  const bin=bins[Math.min(49,Math.max(0,Math.floor(25+v.getInt16(i+4,true)/1200)))];
  bin.width=Math.max(bin.width,x);bin.top=Math.max(bin.top,y);bin.bottom=Math.min(bin.bottom,y);
 }
 return {bytes:raw.length,axles,bins,bounds};
}
function garageMesh(profile,parts){
 const options=Object.fromEntries(parts.map(([,kind,name])=>[kind,name.toLowerCase()]));
 if(!parts.length)return new Uint8Array();
 const bytes=new Uint8Array(garageCapacity),dv=new DataView(bytes.buffer);
 const dark=[24,27,34,136],steel=[139,146,153,181],alloy=[202,206,214,220],carbon=[40,43,51,150],red=[212,51,36,149],black=[10,10,14,63];
 let index=0;
 function tri(a,b,c,material){
  const u=b.map((v,k)=>v-a[k]),v=c.map((v,k)=>v-a[k]);
  const n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]];
  const len=Math.hypot(...n);
  if(!len||index+72>bytes.length)return;
  for(const p of [a,b,c]){
   for(let j=0;j<3;j++){
    dv.setInt16(index+j*2,Math.round(Math.max(-.545,Math.min(.545,p[j]))*60000),true);
    dv.setInt8(index+6+j,Math.round(n[j]*127/len));
   }
   bytes.set(material,index+9);index+=24;
  }
 }
 function quad(a,b,c,d,material){tri(a,b,c,material);tri(a,c,d,material);}
 function box(x,y,z,w,h,d,m,tilt=0){
  const p=Array.from({length:8},(_,i)=>[x+(i&1?w:-w)/2,y+(i&2?h:-h)/2+(i&4?tilt:-tilt),z+(i&4?d:-d)/2]);
  for(const [a,b,c,d] of [[0,2,3,1],[4,5,7,6],[1,3,7,5],[0,4,6,2],[0,1,5,4],[2,6,7,3]])quad(p[a],p[b],p[c],p[d],m);
 }
 // Chamfer the leading edge and the top lip of aerodynamic surfaces.
 function fairing(x,y,z,w,h,d,m,tilt=0,front=.75,back=.68){
  const outline=[[-front,-1],[front,-1],[1,-.38],[.98,.52],[back,1],[-back,1],[-.98,.52],[-1,-.38]];
  const band=(k,up)=>outline.map(([a,b])=>[x+a*w*k/2,y+tilt*b+h*up,z+b*d*k/2]);
  const foot=band(.985,-.5),mid=band(1,.17),cap=band(.87,.5);
  for(let i=0;i<8;i++){
   const j=(i+1)%8;
   quad(foot[i],mid[i],mid[j],foot[j],m);
   quad(mid[i],cap[i],cap[j],mid[j],m);
   tri([x,y+h*.54,z],cap[j],cap[i],m);
   tri([x,y-h*.5,z],foot[i],foot[j],dark);
  }
 }
 const {axles,bins}=profile;
 // Numbered factory layouts and colorways are opaque IDs. Do not invent
 // colours or replace the stock wheel for a colorway alone.
 const rim=options.wheel;
 if(rim||options.caliper||options.disc||options.lettering){
  for(const {x,y,z,r} of axles)for(const s of [-1,1]){
   const pt=(depth,a,k)=>[s*(x+r*depth),y+r*k*Math.cos(a),z+s*r*k*Math.sin(a)];
   function arc(inner,outer,depth,m,start=0,end=Math.PI*2,n=48){
    for(let i=0;i<n;i++){
     const a=start+(end-start)*i/n,b=start+(end-start)*(i+1)/n;
     quad(pt(depth,a,inner),pt(depth,a,outer),pt(depth,b,outer),pt(depth,b,inner),m);
    }
   }
   if(options.lettering)for(let i=0;i<2;i++)arc(.81,.856,.013,alloy,i*Math.PI-.62,i*Math.PI+.62,12);
   if(!rim&&!options.caliper&&!options.disc)continue;
   const chrome=/black|dark|carbon/.test(rim)?dark:/skinny|oval/.test(rim)?steel:alloy;
   const spokes=/multi|10s/.test(rim)?10:/five|5s/.test(rim)?5:/split|twin/.test(rim)?6:rim?7:5;
   arc(0,.71,.009,black);
   arc(.12,.52,.014,options.disc?[92,96,102,120]:carbon);
   arc(.48,.49,.015,dark);
   arc(.12,.25,.016,dark);
   if(options.disc)for(let k=0;k<28;k++){
    const a=2*Math.PI*k/28;
    arc(.421,.447,.016,black,a,a+.06,1);
    arc(.355,.38,.016,black,a+.04,a+.10,1);
   }
   if(options.caliper)arc(.34,.565,.02,red,1.12,2.1,14);
   arc(.64,.71,.023,chrome);arc(.692,.708,.025,steel);
   for(let i=0;i<spokes;i++){
    const a=2*Math.PI*i/spokes,w=/skinny/.test(rim)?.042:.078,offset=/sport|race/.test(rim)?.15:0;
    for(const k of /split|twin/.test(rim)?[-.125,.125]:[0]){
     const b=a+offset+k;
     quad(pt(.073,a-.24,.10),pt(.026,b-w,.66),pt(.039,b+.66*w,.66),pt(.08,a+.17,.10),chrome);
     quad(pt(.08,a+.17,.10),pt(.039,b+.66*w,.66),pt(.026,b+w,.66),pt(.073,a+.24,.10),steel);
     quad(pt(.073,a+.24,.10),pt(.026,b+w,.66),pt(.01,b+w,.66),pt(.016,a+.24,.10),steel);
    }
   }
   arc(0,.173,.077,chrome,0,Math.PI*2,24);arc(0,.085,.081,dark,0,Math.PI*2,20);
   for(let i=0;i<5;i++)arc(.11,.145,.082,black,i*1.257-.125,i*1.257+.125,3);
  }
 }
 // Use measured body contours for attachment points and ground clearance.
 const leftRight=[-1,1],w=(axles[0].x+axles[1].x)*.5;
 const low=Math.min(...axles.map(a=>a.y-a.r*.68));
 if(options.spoiler&&bins[45].width>.06){
  const race=/race|gt wing|competition|high/.test(options.spoiler),lip=/lip|duck/.test(options.spoiler);
  const height=race?.085:lip?.022:.052,span=w*(race?1.97:lip?1.52:1.75);
  const y=Math.max(bins[45].top,bins[46].top),depth=race?.064:.044;
  for(const s of leftRight){
   box(s*span*.245,y+height/2-.014,.429,.008,height+.025,.024,carbon);
   if(!lip)fairing(s*span*.475,y+height,.434,.006,race?.034:.024,depth+.018,dark,.008);
  }
  fairing(0,y+height,.433,span,.008,depth,carbon,.009,.87,.94);
  if(race)box(0,y+height+.015,.464,span,.004,.014,steel,.003);
 }
 if(options.skirts){
  const z1=axles[0].z+axles[0].r*1.1,z2=axles[1].z-axles[1].r*1.1;
  const wide=/large|wing|bolted/.test(options.skirts);
  for(const s of leftRight){
   const x=s*(Math.max(w,bins[25].width)-.008);
   fairing(x,low,(z1+z2)/2,.035,wide?.014:.009,z2-z1,carbon,.002,.82,.97);
   if(wide)box(x+s*.014,low+.011,z2-.036,.008,.022,.07,dark,.015);
   if(/dual|bolted/.test(options.skirts))box(x+s*.013,low+.008,z1+.03,.008,.016,.06,dark,-.01);
  }
 }
 if(options.fender)for(const {x,y,z,r} of axles)for(const s of leftRight){
  const p=(a,k,depth)=>[s*(x+depth),y+r*k*Math.cos(a),z+s*r*k*Math.sin(a)];
  for(let i=0;i<24;i++){
   const a=(i-12)*.135,b=a+.135;
   quad(p(a,1.065,.016),p(a,1.21,.008),p(b,1.21,.008),p(b,1.065,.016),carbon);
   quad(p(a,1.21,.008),p(a,1.21,-.032),p(b,1.21,-.032),p(b,1.21,.008),dark);
  }
 }
 if(options.splitter||options.front){
  const race=/competition|race|wing/.test(options.splitter);
  fairing(0,low,-.462,w*(race?1.96:1.87),.009,race?.124:.108,carbon,-.003,.62,.94);
  for(const s of leftRight){
   if(race)fairing(s*w*.96,low+.009,-.446,.005,.019,.066,dark,.009);
   if(options.front)fairing(s*w*.68,low+.009,-.454,.086,.013,.081,dark,.008,.28,.96);
  }
 }
 if(options.canards)for(const s of leftRight){
  const high=/high|angled/.test(options.canards);
  for(let i=0;i<(/double/.test(options.canards)?2:1);i++)
   fairing(s*(w-.005),low+.024+i*.016,-.419,.037,.004,.073,carbon,high?.019:.012,.14,.83);
 }
 if(options.diffuser||options.rear){
  const race=/performance|race|gt/.test(options.diffuser);
  fairing(0,low+.017,.421,w*1.78,.036,.106,dark,.009,.94,.73);
  const n=race?4:2;
  for(let i=-n;i<=n;i++)fairing(w*.68*i/n,low+.008,.443,.004,.024,.077,carbon,.012);
 }
 if(options.exhaust){
  const twin=/dual|twin|quad/.test(options.exhaust),square=/square/.test(options.exhaust),radius=twin?.012:.015;
  for(const s of leftRight)for(const spread of twin?[-.015,.015]:[0]){
   const x=s*w*.519+spread,y=low+.045;
   const end=bins[47].bottom>y?.464:.486;
   const p=(angle,k,z)=>[x+radius*k*Math.cos(angle),y+radius*k*Math.sin(angle),z];
   const count=square?4:20;
   for(let i=0;i<count;i++){
    const a=2*Math.PI*(i+.5)/count,b=a+2*Math.PI/count;
    quad(p(a,1,.407),p(b,1,.407),p(b,1,end),p(a,1,end),carbon);
    quad(p(a,.88,end),p(a,1,end),p(b,1,end),p(b,.88,end),steel);
    quad(p(a,.88,end-.008),p(a,.88,end),p(b,.88,end),p(b,.88,end-.008),dark);
    tri([x,y,end-.008],p(a,.89,end-.008),p(b,.89,end-.008),black);
   }
  }
 }
 if(options.hood&&bins[8].width>.09){
  const vents=/vent|grill/.test(options.hood);
  for(const s of leftRight){
   const y=bins[8].top,x=s*w*.35;
   if(vents)for(let i=-2;i<=2;i++)fairing(x,y-.004+i*.004,-.33+i*.016,.056,.009,.013,carbon,.002);
   else fairing(x,y-.009,-.33,.06,.021,.096,carbon,.003,.68,.39);
  }
 }
 if(options.roof){
  const y=Math.max(...bins.slice(17,34).map(b=>b.top));
  if(y>0){
   if(/scoop/.test(options.roof)){
    const deep=/extended|race/.test(options.roof);
    fairing(0,y-.004,.031,.104,.035,deep?.192:.127,carbon,-.013,.84,.25);
    box(0,y+.014,deep?-.066:-.034,.068,.01,.004,black);
   }else{
    for(const s of leftRight){
     box(s*w*.381,y,.01,.012,.029,.197,carbon);
     if(!/rails/.test(options.roof))box(0,y+.016,s*.064,.204,.009,.014,steel);
    }
    if(/rack/.test(options.roof))for(let i=-2;i<=2;i++)box(i*.042,y+.024,0,.011,.011,.22,dark);
    if(/box/.test(options.roof))fairing(0,y+.043,0,.143,.05,.255,carbon,.008);
   }
  }
 }
 return bytes.subarray(0,index);
}
