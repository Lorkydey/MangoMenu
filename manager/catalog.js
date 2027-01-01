'use strict';
// Item groups come from the game catalogue. Use stable keys, including on translated builds.
let subtype='',types=[];
function garmentFilters(){
 const histogram=new Map();
 for(const x of wardrobe(draft.who).groups.get(lookPick)||[])histogram.set(x.subgroup,(histogram.get(x.subgroup)||0)+1);
 const shortcut=lookPick==='Tops'?['T-shirts','Hoodies','Sweatshirts','Tank tops']:lookPick==='Hairstyles'?['Buzz cuts','Short cuts','Long','Tied up']:[];
  const order=name=>shortcut.includes(name)?shortcut.indexOf(name):shortcut.length;
  types=[...histogram.keys()].filter(Boolean).sort((a,b)=>order(a)-order(b)||histogram.get(b)-histogram.get(a)||groupLabel(a).localeCompare(groupLabel(b)));
 if(!types.includes(subtype))subtype='';
 const idx=types.indexOf(subtype)+1;
 const all=t('All categories');
 const options=[all,...types.map(g=>groupLabel(g)+'  ·  '+histogram.get(g))];
 const chips=types.length>1?'<div class="typeRail">'+['',...types].map((g,n)=>
  '<button data-act="subtype:'+n+'" aria-pressed="'+(idx===n)+'">'+esc(g?groupLabel(g):all)+'</button>').join('')+'</div>':'';
 $('#catalogHead').innerHTML='<div class="controls">'+catalogSearch()+
  (types.length>1?choice('garmentType',t('Category'),options,idx,'filter'):'')+'</div>'+chips;
 const bar=$('.typeRail');
 if(bar){
  bar.addEventListener('wheel',e=>{
   if(!e.deltaY||e.ctrlKey||bar.scrollWidth<=bar.clientWidth)return;
   e.preventDefault();bar.scrollLeft+=e.deltaY;
  },{passive:false});
  if(idx)bar.scrollLeft=Math.max(0,bar.children[idx].offsetLeft-bar.offsetWidth/3);
 }
}
function pickSubtype(n){
 globalThis.workshopMotion?.begin();
 subtype=types[Number(n)-1]||'';pageSize=40;
 const focus=document.activeElement;
 const old=$('.typeRail')?.scrollLeft||0;
 garmentFilters();inventory(true);
 const rail=$('.typeRail');
 if(rail){
  const btn=rail.querySelector('[aria-pressed=true]');
  if(btn.offsetLeft>old&&btn.offsetLeft+btn.offsetWidth<old+rail.clientWidth)rail.scrollLeft=old;
  if(focus?.closest('.typeRail'))btn.focus({preventScroll:true});
  if(focus?.id==='garmentType')$('#garmentType').focus({preventScroll:true});
 }
}
document.addEventListener('change',e=>{if(e.target.id==='garmentType')pickSubtype(e.target.value);});
function garmentCard(item){
 const active=draft.clothes.includes(item.id);
 const label=itemName(item),match=label.match(/^(.+?)\s+\(([^()]+)\)$/);
 const shade=garmentTone(item);
 return '<button class="pick clothingCard" data-act="piece:'+esc(item.id)+'" aria-label="'+esc(label)+'" aria-pressed="'+active+'" title="'+esc(label)+'">'+
  '<span class="garment" data-key="'+esc(item.id)+'" data-actor="'+draft.who+'" aria-hidden="true">'+clothingIcon(item)+'</span>'+
  '<span class="pLabel"><small>'+esc(groupLabel(item.group))+'</small><b>'+esc(match?match[1]:label)+'</b>'+
  (match?'<span class="detail">'+(shade?'<em style="background:#'+shade+'"></em>':'')+esc(match[2])+'</span>':'')+'</span>'+
  (active?'<i>'+icon('check')+'</i>':'')+'</button>';
}

// Render only the visible page, plus one row ahead. A scroll or filter change
// replaces the queue, while the selected model has priority over background reads.
const portraitActor=index=>index%2?'Lucia':'Jason';
const portraits=new Map(),models=new Map(),reads=new Map(),missing=new Set();
let portraitJob=null,portraitTicket=0,portraitTimer,portraitSession=-1,meshCost=0;
const meshBudget=54*1024*1024;
const tileCanvas=document.createElement('canvas');
let tileGpu=null,tileStore=null,artBase='';
const artMetrics={hits:0,disk:0,tiles:0,selected:0,instant:0};
function loadSelection(kind,id,parts,key,request){
 artMetrics.selected++;
 const last=models.get(key);
 if(last){
  artMetrics.instant++;
  stageResponse({stage:last.model,session:meta.generation,request});
 }else send('stage',{kind,id,parts,request});
}
function rememberSelection(key,model){
 const old=models.get(key);
 if(old){models.delete(key);models.set(key,old);return;}
 const size=model.vertices.length+[...(model.maps||[]),...(model.zones||[])].reduce((n,b)=>n+(b.color?.length||0)+(b.normal?.length||0),0);
 if(size>meshBudget)return;
 while(meshCost+size>meshBudget&&models.size){
  const k=models.keys().next().value;
  meshCost-=models.get(k).size;models.delete(k);
 }
 meshCost+=size;models.set(key,{size,model});
}
function cancelPortraits(){
 clearTimeout(portraitTimer);
 if(portraitSession!==meta?.generation){
  portraits.clear();models.clear();missing.clear();reads.clear();
  if(portraitJob)clearTimeout(portraitJob.timeout);
  portraitJob=null;meshCost=0;portraitSession=meta?.generation;
  artBase='c11c|'+meta?.path+'|'+meta?.artStamp+'|';
 }
 if(page==='workshop')queueTiles(28);
}
function galleryDB(){
 if(!tileStore)tileStore=new Promise(resolve=>{
  try{
   const req=indexedDB.open('mango.art.1',1);
   req.onupgradeneeded=()=>req.result.createObjectStore('tiles').createIndex('age','time');
   req.onerror=req.onblocked=()=>resolve(null);
   req.onsuccess=()=>resolve(req.result);
  }catch{resolve(null);}
 });
 return tileStore;
}
async function persistTile(key,image){
 const globalKey=artBase+key;
 const db=await galleryDB();if(!db)return;
 image.toBlob(blob=>{
  if(!blob||blob.size>120000)return;
  try{
   const store=db.transaction('tiles','readwrite').objectStore('tiles');
   store.put({blob,time:Date.now()},globalKey);
   const count=store.count();
   count.onsuccess=()=>{
    let n=count.result-520;
    if(n<=0)return;
    const c=store.index('age').openCursor();
    c.onsuccess=()=>{if(n-->0&&c.result){c.result.delete();c.result.continue();}};
   };
  }catch{/* Memory previews remain available if local storage is full. */}
 },'image/webp',.94);
}
async function cachedTile(key){
 const globalKey=artBase+key,db=await galleryDB();if(!db)return;
 const blob=await new Promise(resolve=>{
  const get=db.transaction('tiles').objectStore('tiles').get(globalKey);
  get.onsuccess=()=>resolve(get.result?.blob);get.onerror=()=>resolve();
 });
 if(!blob)return;
 const image=await createImageBitmap(blob);
 try{
  if(image.width>600||image.height>640)return;
  const c=document.createElement('canvas');c.width=image.width;c.height=image.height;
  c.getContext('2d').drawImage(image,0,0);return c;
 }finally{image.close();}
}
function queueTiles(ms=0){
 clearTimeout(portraitTimer);
 if(document.hidden||page!=='workshop')return;
 portraitTimer=setTimeout(nextPortrait,ms);
}
function tileInfo(box){
 const b=box.dataset;
 let kind,id,parts=[],group='';
 if(b.look){
  const row=desk.looks.presets.find(x=>x.id===b.look)||localPresets().find(p=>p.kind==='look'&&p.key===b.look);
  if(!row)return;
  kind='portrait';id=b.actor||row.who;parts=row.clothes||row[id.toLowerCase()];
 }else if(box.classList.contains('garment')){
  kind='garment';id=b.actor;parts=[b.key];group=lookPick;
 }else{
  kind=b.model;id=b.key;
 }
 if(!kind||!id||!parts)return;
 const cacheKind=kind==='portrait'||kind==='garment'?kind+'-pose5':kind;
 return {kind,id,parts,group,key:[cacheKind,id,...parts].join(':')};
}
function drawTileTo(box,source){
 if(box.classList.contains('rendered'))return;
 const c=document.createElement('canvas');
 c.width=source.width;c.height=source.height;
 c.getContext('2d').drawImage(source,0,0);
 box.prepend(c);box.classList.add('rendered','loaded');
}
function storeTile(key,image){
 portraits.set(key,image);
 while(portraits.size>76)portraits.delete(portraits.keys().next().value);
}
const previewTargets=':is(.lookStrip[data-look],.garment[data-key],.fromGame[data-model]):not(.rendered,.unavailable)';
function showPortraits(){
 if(!desk||page!=='workshop')return;
 if(portraitSession!==meta.generation)cancelPortraits();
 // Gallery misses arrive in bursts. One pass handles the entire batch.
 queueTiles();
}
function nextPortrait(){
 if(!desk||document.hidden||page!=='workshop')return;
 const targets=document.querySelectorAll(previewTargets);
 if(!targets.length)return;
 const list=[],ready=[];
 const area=$('#inventory')?.getBoundingClientRect();
 for(const box of targets){
  const r=box.getBoundingClientRect(),scroll=area&&box.closest('#inventory');
  const top=scroll?area.top:0,bottom=scroll?area.bottom:innerHeight;
  if(!r.height||r.bottom<top||r.top>bottom+160)continue;
  const job=box._tile??=tileInfo(box);if(!job)continue;
  const hit=portraits.get(job.key);
  if(hit||missing.has(job.key)){ready.push([box,hit]);continue;}
  const rank=(r.top>=bottom?2:0)+(box.classList.contains('modelLucia')?.1:0);
  list.push({...job,rank});
 }
 // Measure the whole visible page before attaching any canvases. Cached tiles
 // stay responsive while a new full-size model is being fitted.
 for(const [box,image] of ready){
  if(image){drawTileTo(box,image);artMetrics.hits++;}
  else box.classList.add('unavailable');
 }
 if(!list.length)return;
 if($('#stage:not([hidden]):is([data-state="loading"],[data-state="updating"])')||rig.mouse){queueTiles(55);return;}
 list.sort((a,b)=>a.rank-b.rank);
 const pending=portraitJob?.key;
 for(const job of list.slice(0,20)){
  const key=job.key;
  if(key===pending||reads.has(key))continue;
  const session=portraitSession;
  reads.set(key,'checking');
  cachedTile(key).catch(()=>null).then(image=>{
   if(session!==portraitSession)return;
   if(image){storeTile(key,image);reads.delete(key);artMetrics.disk++;}
   else reads.set(key,'needed');
   queueTiles();
  });
 }
 if(portraitJob)return;
 const job=list.find(x=>reads.get(x.key)==='needed');if(!job)return;
 reads.delete(job.key);
 job.request=--portraitTicket;
 job.session=meta.generation;
 job.timeout=setTimeout(()=>{if(job===portraitJob){portraitJob=null;queueTiles();}},18000);
 portraitJob=job;
 send('stage',{kind:job.kind,id:job.id,parts:job.parts,request:job.request});
}
function tileRender(job,model){
 const portrait=job.kind==='portrait',single=job.kind==='garment',car=job.kind==='car',look=portrait||single;
 if(look&&!model.fitted)return;
 const canvas=tileCanvas;
 const width=portrait?354:single?232:360,height=portrait?490:single?190:186;
 if(canvas.width!==width)canvas.width=width;
 if(canvas.height!==height)canvas.height=height;
 tileGpu??=stageGL(canvas,true);
 if(!tileGpu)return;
 try{
  const bounds=tileGpu.load(model,look,car);
  const tilt=car?.17:single?.055:0;
  let yaw=car?2.23:portrait?(job.id==='Jason'?-.29:.28):single?-.23:-.09;
  if(single&&job.group==='Shoes')yaw=-.65;
  const preview={look,car,studio:true,lens:.045,paint:[-1,0,0],tinted:0,dirt:0,pitch:tilt,bounds,
    shiftX:0,shiftY:portrait?.35:car?-.035:0,outfit:new Map((model.zones||[]).map(b=>[b.zone,null]))};
  const [x,y,z]=bounds;
  const spanX=Math.abs(x*Math.cos(yaw))+Math.abs(z*Math.sin(yaw));
  const spanY=y*Math.cos(tilt)+(z*Math.abs(Math.cos(yaw))+x*Math.abs(Math.sin(yaw)))*Math.sin(tilt);
  const size=portrait?height*3.27/y:2*Math.min(width*(car?.90:.87)/spanX,height*(car?.92:.87)/spanY);
  tileGpu.draw(stageRotation(yaw,tilt),size/width,size/height,preview,[0,0,0,0]);
  const out=document.createElement('canvas');
  out.width=width;out.height=height;out.getContext('2d').drawImage(canvas,0,0);
  return out;
 }finally{tileGpu.clear();}
}
function finishPortrait(d){
 const job=portraitJob;
 if(!job||d.request!==job.request||d.session!==job.session)return;
 clearTimeout(job.timeout);portraitJob=null;
 if(meta.generation!==job.session||page!=='workshop'||document.hidden)return;
 try{
  const c=d.stage&&tileRender(job,d.stage);
  if(c){storeTile(job.key,c);artMetrics.tiles++;persistTile(job.key,c);}
  else missing.add(job.key);
 }catch(e){missing.add(job.key);console.warn(e.message);}
 queueTiles(2);
}
tileCanvas.addEventListener('webglcontextlost',e=>{e.preventDefault();tileGpu=null;});
tileCanvas.addEventListener('webglcontextrestored',()=>{missing.clear();showPortraits();});
document.addEventListener('visibilitychange',()=>queueTiles(20));
document.addEventListener('scroll',e=>{
 if(e.target.id==='content'||e.target.id==='inventory')queueTiles(55);
},true);
window.addEventListener('resize',()=>queueTiles(90));
