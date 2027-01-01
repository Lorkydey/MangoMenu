'use strict';
Object.assign(icons,{
 play:'M6 4.5q0-2 2-1l12 7.5q1.6 1 0 2L8 20.5q-2 1-2-1Z',
 list:'M9 5h12M9 12h12M9 19h12M3 5h1M3 12h1M3 19h1',
 globe:'M3 12a9 9 0 1 0 18 0 9 9 0 1 0-18 0M3 12h18M12 3c-5 5-5 13 0 18 5-5 5-13 0-18',
 pad:'M7 6h10c3 0 4 5 5 11 0 4-4 3-7-1H9c-3 4-7 5-7 1C3 11 4 6 7 6Zm0 3v4m-2-2h4m7 1h.2M18 10h.2',
 prev:'m14 5-7 7 7 7',next:'m10 5 7 7-7 7',plus:'M12 5v14M5 12h14',
 car:'M3 16v-5l3-6h12l3 6v5H3z M6 16v3H3v-3m18 0v3h-3v-3M4 10h16M6 13h2m8 0h2',
 pin:'M5 3h14v18l-7-5-7 5z',gear:'M3 9h15v3h-7l-2 3H7l-1 5H3l2-8H3ZM18 10h4M12 6v3m-6 0V7',
 layers:'M3 6l9-4 9 4-9 4-9-4zm0 6 9 4 9-4M3 18l9 4 9-4',
});
const posterNames=[['Next','bots'],['Physgun','& Toolgun'],['Chaos','Roulette'],['Play','ground'],['Colossus','Powers'],['EA Mod','& Mobile Ads']];
const wheelPoster='<svg class="wheelPoster" viewBox="-64 -64 128 128" fill="none">'+
 '<circle r="60" stroke="#fff4cc" stroke-opacity=".48"/>'+
 ['pin','car','gear','powers','challenge','cj','tools','playground'].map((key,i)=>
  '<g transform="rotate('+i*45+')"><path d="M-19-52A55 55 0 0 1 19-52L8-23A24 24 0 0 0-8-23Z" fill="'+(i===1?'currentColor':'#16142ae8')+'" stroke="#fff4cc70"/>'+
  '<path d="'+icons[key]+'" transform="translate(0 -40) rotate('+(-i*45)+') scale(.67) translate(-12 -12)" stroke="'+(i===1?'#21142b':'#fff4ec')+'" stroke-width="2.3" stroke-linecap="round" stroke-linejoin="round"/></g>').join('')+
 '<circle r="20" fill="#171225" stroke="currentColor"/><path d="'+icons.favorites_wheel+'" fill="currentColor" transform="scale(1.25) translate(-12 -12)"/></svg>';
const speedEmblem='<svg class="speedDial" viewBox="-62 -62 124 124" fill="none" stroke-linecap="round">'+
 '<circle r="58" fill="#121224bd" stroke="#fff4dd60"/>'+
 Array.from({length:31},(_,i)=>'<path d="M0 -50v'+(i%5===0?10:4)+'" transform="rotate('+(i*8-120)+')" stroke="'+(i>22?'#ff643f':'#fff6dc')+'" stroke-width="'+(i%5===0?3:1.6)+'"/>').join('')+
 '<path d="M-5 4 38-23 2 6Z" fill="#ff643f"/><circle r="5" fill="#fff"/><path d="M-14 30h28" stroke="#ff643f" stroke-width="4"/></svg>';
function moduleArt(i,name){
 const colors=['#ff7157','#56e2ff','#ffba41','#72f3e5','#bcb0ff','#ff88be','#f5c074','#ffda67','#7af4ff','#ff8457'];
 const wheel=slugs[i]==='favorites_wheel';
 const src=i===8?'jason.png':i===9?'ride.jpg':wheel?'city-night.png':slugs[i]+([0,1,5].includes(i)?'.png':'.jpg');
 const label=i>=8?esc(name).replace(/ (\S+)$/,'<em>$1</em>'):posterNames[i]?posterNames[i][0]+'<em>'+posterNames[i][1]+'</em>':esc(name);
 return '<span class="artbox mod'+i+'" style="--ink:'+colors[i]+'" aria-hidden="true"><img src="'+src+'" alt=""><i class="print"></i><strong>'+label+'</strong>'+(wheel?wheelPoster:i===9?speedEmblem:'')+'</span>';
}
// Only this edition ships with curated, localized notes. A newer GitHub
// release uses its own title and tag, never the older trailer.
const featuredBuild='1.1.0-beta.29';
function newsHeader(attention,status){
 const version=available||'v'+meta.version,curated=!available&&meta.version===featuredBuild;
 const teaser=curated?t('Meet Mango Manager for Windows.'):
  (localStorage.releaseTag===version&&localStorage.releaseHeadline)||t('What’s new');
 const trailer=curated&&meta.trailer;
 const target=curated?'releaseNotes':'release:'+version;
 const cover=trailer?'trailer':target;
 const actions=(trailer?btn('trailer',t('Watch trailer'),'play','primary'):'')+
  btn(target,curated?t('Changelog'):t('View release'),curated?'list':'arrow',trailer?'jetGlass':'primary');
 const art='<div class="featureShot" aria-hidden="true"><img src="sunset.jpg" alt="">'+
   '<img class="airfield" src="jason.png" alt=""></div>';
 return '<section class="feature">'+art+
  '<div class="featureBody"><div class="newsKicker">'+esc(available?t('Update available'):t('Latest update'))+'<i></i><b>'+esc(version)+'</b></div>'+
  '<h1>Mango <em>Menu</em></h1><p>'+esc(teaser)+'</p><div class="row">'+actions+'</div></div>'+
  '<button class="filmCover" tabindex="-1" aria-hidden="true" data-act="'+esc(cover)+'">'+(trailer?'<span class="filmTime">'+icon('play')+' 0:59</span>':'')+'</button></section>'+
  (attention||meta.audit?.parked?'<div class="releaseBar">'+icon('info')+'<b>'+esc(status)+'</b>'+btn('page:files',t('Installation'),'next','ghost')+'</div>':'');
}
function releaseNotes(){
 const notes=[
  ['layers','Mango Manager',t('Run MangoManager.exe on Windows or open Mango Manager from F11.')],
  ['library',t('Library'),t('Turn modules on or off. Your choices sync with F11.')],
  ['workshop',t('Workshop'),t('Save outfits, vehicles and weapon loadouts together in one .mango file.')],
  ['pad',t('Controller'),t('Change or disable the menu shortcut on your controller. The keyboard shortcut still works.')],
  ['files',t('Installation'),t('Close the game to restore missing files. Your settings stay intact.')],
 ];
 activeId=-1;
 show('<div class="dialogBody release"><div class="newsKicker">Mango Menu<i></i><b>v'+esc(meta.version)+'</b></div><h2>'+esc(t('What’s new'))+'</h2>'+
  notes.map(([glyph,title,body])=>'<div class="change">'+icon(glyph)+'<div><h3>'+esc(title)+'</h3><p>'+esc(body)+'</p></div></div>').join('')+
  '<div class="row foot">'+btn('release:v'+meta.version,'GitHub','arrow')+(meta.trailer?btn('trailer',t('Watch trailer'),'play','primary'):'')+'</div></div>');
 modal.scrollTop=0;
}
let playing=null;
function stopTrailer(){
 if(!playing)return;
 const {element,url,request}=playing;
 playing=null;
 request.abort();
 element.pause();element.removeAttribute('src');element.load();
 if(url)URL.revokeObjectURL(url);
}
modal.addEventListener('close',()=>{if(!modal.open)stopTrailer();});
async function openTrailer(){
 if(meta.version!==featuredBuild||!meta.trailer)return;
 activeId=-1;
 show('<div class="cinema"><h2>Mango Menu <span>v'+esc(meta.version)+'</span></h2>'+
  '<video controls playsinline disablepictureinpicture controlslist="nodownload" aria-label="'+esc(t('Trailer'))+'"></video>'+
  '<p role="alert" hidden>'+esc(t('The trailer could not be played.'))+'</p></div>');
 modal.scrollTop=0;
 const element=modal.querySelector('video');
 const current=playing={element,request:new AbortController()};
 const fail=()=>{
  if(playing!==current)return;
  element.hidden=true;
  element.nextElementSibling.hidden=false;
  stopTrailer();
 };
 element.addEventListener('error',fail,{once:true});
 try{
  // Resolve the embedded MP4 on first click only. Blob playback gives
  // WebView2 random access without a server or a temporary media file.
  let data;
  for(let n=0;n<2;n++){
   try{
    const response=await fetch('release-'+featuredBuild+'.mp4',{signal:current.request.signal});
    if(!response.ok)throw Error('Missing media');
    const bytes=await response.arrayBuffer();
    if(bytes.byteLength<8||new DataView(bytes).getUint32(4)!==0x66747970)throw Error('Incomplete video');
    data=new Blob([bytes],{type:'video/mp4'});
    break;
   }catch(error){
    if(playing!==current||!modal.open)return;
    if(n)throw error;
   }
  }
  if(playing!==current||!modal.open)return;
  element.src=current.url=URL.createObjectURL(data);
  await element.play();
 }catch(error){
  if(playing===current)element.parentElement.dataset.failure=String(error);
  if(error.name!=='NotAllowedError')fail(); // native play remains available
 }
}

let desk=null,draft=null,deskSection='guns',deskError='',deskQuery='',deskGroup='',deskStart='',deskLoading=false,deskPending=false,focusGun='',drafts=[],pageSize=40;
const groupLabel=mangoLabel;
const byId=(list,id)=>list.find(i=>i.id===id);
const itemName=item=>item?mangoItem(item):t('Unavailable','Indisponible');
const findGun=id=>byId(desk.guns.items,id);
// The catalogue is immutable for one target. Build each actor's index once,
// keeping the first matching ID just as the original item lookup did.
const wardrobes=new WeakMap();
function wardrobe(who){
 const source=desk.looks.items;
 let actors=wardrobes.get(source);
 if(!actors)wardrobes.set(source,actors=new Map());
 if(!actors.has(who)){
  const items=[],index=new Map(),groups=new Map();
  for(const item of source){
   if(item.who!==who&&item.who!=='Both')continue;
   items.push(item);
   if(!index.has(item.id))index.set(item.id,item);
   if(!groups.has(item.group))groups.set(item.group,[]);
   groups.get(item.group).push(item);
  }
  actors.set(who,{items,index,groups});
 }
 return actors.get(who);
}
const findClothes=id=>wardrobe(draft.who).index.get(id);
const draftStore=()=> 'mango.packs.1.'+meta.path.toLowerCase();
function resetDeskTarget(){
 resetStudioHistory();
 shelfPosition=null;
 basket=heldGun=savingPreset=null; undoKit=null;returnShelf='templates';desk=draft=null;drafts=[];deskError=deskStart=focusGun='';deskPending=deskLoading=false;
}
function rememberDeskFocus(){
 if(!$('#deskLayout'))return null;
 const x=document.activeElement;
 return {list:$('#inventory').scrollTop,summary:$('#manifest').scrollTop,id:x.id,a:x.selectionStart,b:x.selectionEnd};
}
function restoreDeskFocus(s){
 if(!s||!$('#deskLayout'))return;
 $('#inventory').scrollTop=s.list;$('#manifest').scrollTop=s.summary;
 const x=document.getElementById(s.id);
 if(x&&!modal.open){x.focus({preventScroll:true});if(s.a!=null&&x.setSelectionRange)x.setSelectionRange(s.a,s.b);}
}
let undoKit=null,returnShelf='templates';
let shelfPosition=null;
function rememberShelf(){
 if(studioTab==='desk')return;
 returnShelf=studioTab;
 shelfPosition=page==='workshop'?{tab:studioTab,q,filter,scroll:$('#content').scrollTop,act:document.activeElement?.dataset.act}:null;
}
function applyTemplate(row){
 if(row.kind==='look'){
  draft.clothes=[...row.x[draft.who.toLowerCase()]];
  delete draft.Jason;delete draft.Lucia;
 }else if(row.kind==='guns'){
  draft.weapons=structuredClone(row.x.weapons);
  focusGun=draft.weapons[0]?.id||'';
 }else if(row.kind==='car'){
  Object.assign(draft,carDefaults(),{car:row.car.id,variant:row.x.key});
 }
}
function findKit(kind){
 if(kind==='look')return desk.looks.presets.find(item=>{
  const ids=item[draft.who.toLowerCase()];
  return ids.length===draft.clothes.length&&ids.every(id=>draft.clothes.includes(id));
 });
 if(gunSet)return gunSet.x;
 if(heldGun&&!draft.weapons.some(w=>w.id===heldGun.id))return null;
 return desk.guns.presets.find(item=>item.weapons.length===draft.weapons.length&&item.weapons.every((w,i)=>w.id===draft.weapons[i].id&&!draft.weapons[i].parts.length));
}
function startPack(kind){
 const robbery=kind==='robbery',template=templateRows().find(x=>x.kind+'-'+x.id===kind);
 const lead=robbery&&window.mangoActor==='Lucia'?'Lucia':'Jason';
 undoKit=gunSet=null;
 draft={...blankKit(),key:crypto.randomUUID(),title:robbery?t('Robbery'):template?.title||'',variant:'',tintLevel:0,author:localStorage.creator||'',who:template?.who||lead,clothes:robbery?[...desk.looks[lead.toLowerCase()]]:[],
  weapons:robbery?structuredClone(desk.guns.robbery):[],car:robbery?desk.cars.robbery:'',black:robbery&&!!desk.cars.robbery,tint:robbery&&!!desk.cars.robbery,saved:[],installed:[]};
 if(robbery&&!draft.car)msg(t('Vehicle catalog unavailable. Choose a vehicle after repairing the installation.','Catalogue des véhicules indisponible. Vérifie l’installation.'),true);
 if(template)applyTemplate(template);
  selectSection(template?.kind||(kind.startsWith('browse-')?kind.slice(7):kind==='look'?'look':'guns'));
  focusGun=draft.weapons[0]?.id||'';recall(draft);
}
function selectSection(value){
 smartReset();
 deskSection=value;lookFold='wear';lookPick=deskQuery=deskGroup='';pageSize=40;undoKit=null;
 focusGun=heldGun?.id||draft.weapons[0]?.id||'';
}
function keepDraft(){
 readDrafts();
 const existing=drafts.find(x=>x.key===draft.key);
 // A second view may have changed this pack. Keep both versions.
 if(existing?.revision!==draft.revision&&(existing||draft.revision))draft.key=crypto.randomUUID();
 const revision=crypto.randomUUID();
 const entry={...clone(basket),title:draft.title,author:draft.author,key:draft.key,revision};
 const next=[entry,...drafts.filter(x=>x.key!==draft.key)];
 if(putLocal(draftStore(),next)){drafts=next;draft.revision=revision;}
}
function readDrafts(){
 try{
  const entries=JSON.parse(localStorage.getItem(draftStore())||'[]');
  drafts=entries.filter(x=>/^[a-f0-9-]{36}$/.test(x.key)&&['Jason','Lucia'].includes(x.who)&&Array.isArray(x.weapons)&&Array.isArray(x.clothes)&&Array.isArray(x.saved)&&Array.isArray(x.installed));
 }catch{drafts=[];}
}
function resumeDraft(d){
 draft=clone({...blankKit(),...d});focusGun=draft.weapons[0]?.id||'';recall(draft);
 selectSection(draft.weapons.length?'guns':draft.clothes.length?'look':draft.car?'car':draft.saved.length||draft.installed.length?'saved':'guns');
}
function initDraft(){
 readDrafts();
 if(deskStart)startPack(deskStart);
 else if(drafts.length)resumeDraft(drafts[0]);
 else startPack('new');
 deskStart='';
}
function openDesk(kind=''){
 if(modal.open)dismiss();
 rememberShelf();
 watchWorkshop('workshop');page='workshop';q='';filter=0;studioTab='desk';deskStart=kind;
 const row=desk&&kind&&templateRows().find(x=>x.kind+'-'+x.id===kind);
 if(row){
  // Opening a template is a preview, even while editing a different pack.
  if(!draft)startPack('new');
  selectSection(row.kind);deskStart='';
  if(row.kind==='guns')previewSet(row);
  else{
   if(row.kind==='look')draft.who=row.who;
   applyTemplate(row);
  }
 }else{
  if(kind||!draft)draft=null;
  if(desk&&!draft)initDraft();
 }
 if(!desk&&!deskLoading){deskError='';deskLoading=true;send('catalog');}
 render();$('#content').scrollTop=0;
}
function deskTabs(){
 return [['guns',t('Weapons','Armes'),'gear'],['look',studioWord('name'),'outfit'],['car',t('Vehicle','Véhicule'),'car'],['saved',t('Creations','Créations'),'layers']].map(([key,title,ico])=>'<button data-act="section:'+key+'" aria-pressed="'+(deskSection===key)+'">'+icon(ico)+title+(selectedKit(key)?'<small>'+selectedKit(key)+'</small>':'')+'</button>').join('');
}
function draftCount(){
 return basket?groupsOf(basket):0;
}
function deskPage(){
 const back=btn('tab:'+returnShelf,t('Workshop'),'prev','ghost');
 if(!desk||!draft)return '<div class="row">'+back+'<h2>'+t('Pack Studio')+'</h2></div><div class="empty">'+(deskError?esc(deskError)+btn('openDesk',t('Retry','Réessayer'),'refresh'):'<span class="spinner"></span>'+t('Reading the game catalogs…','Lecture des catalogues du jeu…'))+'</div>';
 return '<div class="atelier"><div class="deskHead"><div class="studioLeft">'+back+'<div id="deskHistory"></div></div><div class="shelfTabs">'+deskTabs()+'</div><div class="row"><div id="draftSlot"></div>'+
 button('openDesk:new',t('New pack'),'icon','plus')+'<button class="myPack" data-act="packOverview">'+icon('layers')+esc(t('My pack'))+'<b id="packCount"></b></button></div></div>'+
 '<div id="deskLayout"><section class="inventoryPane"><section id="stage" hidden></section><div id="catalog"><div id="catalogHead"></div><div id="inventory"></div></div></section>'+
 '<aside><div id="manifest"></div><div class="editFoot"></div></aside></div></div>';
}
function draftSelector(){
 return drafts.length?'<label class="choice">'+icon('pin')+'<strong>'+drafts.length+'</strong>'+icon('down')+'<select id="drafts" aria-label="'+t('Drafts','Brouillons')+'"><option hidden selected disabled>'+t('Open a draft','Ouvrir un brouillon')+'</option>'+drafts.map(x=>'<option value="'+x.key+'">'+esc(x.title||t('Untitled','Sans titre'))+'</option>').join('')+'</select></label>':'';
}
const gallery=(kind,id,ico,black=false)=>'<div aria-hidden="true" data-model="'+(kind==='cars'?'car':'guns')+'" data-key="'+esc(id)+'" class="cutout '+(black?'black':'')+'">'+icon(ico)+'<img alt="" loading="lazy" decoding="async" src="gallery/'+meta.generation+'/'+kind+'/'+encodeURIComponent(id)+'.png"></div>';
document.addEventListener('error',e=>{
 const pic=e.target;if(!pic.matches?.('.cutout img'))return;
 const box=pic.parentElement;box.classList.add('fromGame');pic.remove();showPortraits();
},true);
document.addEventListener('load',e=>{if(e.target.matches?.('.cutout img'))e.target.parentElement.classList.add('loaded');},true);
function sources(){
 return [...(saves||[]).map(x=>({...x,source:'saved'})),...state.packs.filter(p=>p.installed&&p.type!=='challenge'&&(p.local||p.type!=='chaos')).map(pack=>({key:pack.id,pack,source:'installed'}))];
}
function deskItems(){
 if(deskSection==='car')return desk.cars.items;
 if(deskSection==='guns')return desk.guns.items;
 if(deskSection==='look')return wardrobe(draft.who).items;
 return sources().map(x=>({...x,group:typeName(x.pack),name:x.pack.title}));
}
function deskControls(){
 if(deskSection==='look'){garmentFilters();return;}
 const groupList=[...new Set(deskItems().map(x=>x.group))];
 if(!groupList.includes(deskGroup))deskGroup='';
 $('#catalogHead').innerHTML='<div class="controls">'+catalogSearch()+
 choice('itemGroup',t('Category','Catégorie'),[t('All categories','Tout'),...groupList.map(groupLabel)],groupList.indexOf(deskGroup)+1,'filter')+'</div>';
}
function catalogSearch(){
 const name=esc(t('Search'));
 return '<div class="field">'+icon('search')+'<input autocomplete="off" type="search" id="itemSearch" aria-label="'+name+'" placeholder="'+name+'" value="'+esc(deskQuery)+'" maxlength="70" aria-keyshortcuts="Control+f" aria-controls="inventory"><small id="resultsCount" role="status"></small></div>';
}
Object.assign(icons,{
 Bottoms:'M6 3H18L21 21H14L12 10L10 21H3ZM6 6H18M12 3V6',
 Shoes:'M3 9L8 4 14 12 20 15Q22 16 21 20H3ZM3 17H20M12 10L10 12M14 12L12 14',
 Jackets:'M9 3H15L20 6 22 17 18 18 17 12V21H7V12L6 18 2 17 4 6 9 3 12 9 15 3M12 9V21',
 Hats:'M2 14V12A8 8 0 0 1 18 12V14L22 17H14L10 15H2ZM10 15V10Q10 5 7 5M10 14H18',
 Masks:'M4 13V9A8 7 0 0 1 20 9V13Q19 22 12 22Q5 22 4 13ZM7 9Q12 7 17 9V11Q12 13 7 11ZM10 17H14',
 Glasses:'M2 10H9V14A3.5 3.5 0 0 1 2 14ZM15 10H22V14A3.5 3.5 0 0 1 15 14ZM9 12Q12 10 15 12M2 10L5 6M22 10L19 6',
 Headphones:'M4 16V10A8 8 0 0 1 20 10V16M4 13H8V21H4ZM16 13H20V21H16Z',
 Necklaces:'M3 3Q4 14 12 16Q20 14 21 3M12 16L15 19L12 22L9 19Z',
 Watches:'M18 12A6 6 0 1 1 6 12 6 6 0 1 1 18 12ZM8 7L9 2H15L16 7M8 17L9 22H15L16 17M12 9V12L14 13',
 Bracelets:'M3 10A9 5 0 1 1 21 10A9 5 0 1 1 3 10M3 10V14A9 5 0 0 0 21 14V10M12 15V19',
 Rings:'M10 8L7 5L9 2H15L17 5L14 8M19 15A7 7 0 1 1 5 15A7 7 0 1 1 19 15'
});
const fabrics={'black':'101014','white':'f9f8f6','off-white':'e4e0d7','dark gray':'55555d','gray':'999ba3','grey':'999ba3','navy':'203965','blue':'447ddb','light blue':'9ed7ff','baby blue':'aadaf2','bright green':'75f382','green':'52a577','dark green':'195348','olive':'8b9251','yellow':'ffe577','gold':'e2b363','silver':'c6c6d1','orange':'f69351','red':'da414d','burgundy':'9c344f','pink':'ed7ea7','light pink':'fab8d2','purple':'a07aed','brown':'805242','tan':'bc9b7a','beige':'d8c3a0','teal':'18adac','cream':'f5eac8'};
Object.assign(fabrics,{ivory:'f2ebd6',indigo:'3c557d',walnut:'634238',coral:'f47965',sand:'bcaa85',sandstone:'ccad8e',taupe:'98847b',aquamarine:'64d1c5',leopard:'bb9063',denim:'506a92',bleach:'a7bfce','faded black':'38393d','earthy green':'4c5440','forest green':'214732','midnight blue':'18253d','deep gray':'47494c',lilac:'bea9d3',lilacpink:'df96c3',charcoal:'393941',maroon:'64303d',camo:'6c6d47',turquoise:'49bcb8',khaki:'a29d70',crimson:'af2235',mint:'94cbb4',lavender:'ae94c6',lime:'b1d44c'});
function garmentTone(item){
 if(!item)return;
 const shade=(item.name.match(/\(([^,)]+)/)?.[1]||item.name).trim().toLowerCase().split(/ & | \/ /)[0];
 if(Object.hasOwn(fabrics,shade))return fabrics[shade];
 const match=shade.split(/[ -]+/).find(word=>Object.hasOwn(fabrics,word));
 if(!match)return;
 const lift=/light|pale|bleach/.test(shade)?.41:/dark|deep|raw/.test(shade)?-.42:/fad|heather/.test(shade)?.19:0;
 return fabrics[match].match(/../g).map(s=>Math.round(parseInt(s,16)*(1-Math.abs(lift))+Math.max(lift,0)*244).toString(16).padStart(2,'0')).join('');
}
function clothingIcon(item){
 const shade=garmentTone(item);
 return '<span class="fabric">'+icon(groupGlyph(item.group))+
 (typeof shade==='string'?'<span class="swatch" style="background:#'+shade+'"></span>':'')+'</span>';
}
function inventoryCard(item){
 let active=false,action='',photo='',desc='',select=false;
 if(deskSection==='guns'){
  active=basket.weapons.some(x=>x.id===item.id);select=heldGun?.id===item.id;
  action='chooseGun:'+item.id;photo=gallery('items',item.id,'gear');desc=groupLabel(item.group);
 }else if(deskSection==='car'){
  active=basket.car===item.id;select=draft.car===item.id;action='pickCar:'+item.id;photo=gallery('cars',item.id,'car',select&&draft.black);desc=groupLabel(item.group);
 }else if(deskSection==='look'){
  return garmentCard(item);
 }else{
  active=draft[item.source].includes(item.key);action=(item.source==='saved'?'addSave:':'addLocal:')+item.key;
  photo='<span class="fabric">'+icon('workshop')+'</span>';desc=typeName(item.pack)+' · '+(item.source==='saved'?t('My creations','Mes créations'):item.pack.author);
 }
 const pick='<button class="pick '+(select?'focused':'')+'" data-act="'+esc(action)+'" aria-pressed="'+active+'" title="'+esc(itemName(item))+'">'+photo+
 '<span class="pLabel"><small>'+esc(desc)+'</small><b>'+esc(itemName(item))+'</b></span><i>'+icon(active?'check':deskSection==='saved'?'plus':'eye')+'</i></button>';
 if(deskSection!=='saved')return pick;
 const remove=creationTrash(item);
 return remove?'<div class="creationPick">'+pick+remove+'</div>':pick;
}
// Search once per item and locale. A filter keystroke must not translate the
// entire clothing catalogue, nor does the order of the words matter.
const catalogueText=value=>value.normalize('NFD').replace(/\p{M}/gu,'').toLowerCase();
const catalogueWords=query=>catalogueText(query).split(/\s+/).filter(Boolean);
const catalogueLabels=new WeakMap();
function catalogMatches(x,terms,lang){
 if(!terms.length)return true;
 let label=catalogueLabels.get(x);
 if(!label||label.lang!==lang){
  const text=catalogueText([itemName(x),x.name,x.id,x.group,groupLabel(x.group),x.subgroup,
   x.subgroup&&groupLabel(x.subgroup),x.pack?.author,x.pack?.model,x.pack?.character].join(' '));
  catalogueLabels.set(x,label={lang,text});
 }
 return terms.every(term=>label.text.includes(term));
}
// Filtered lists keep their original order. Reuse matching nodes even when
// their neighbours disappear, and parse all new cards in a single batch.
function syncInventory(view,entries){
 const old=view._entries;
 if(!old||view.children.length!==old.length){
  view.innerHTML=entries.join('');
 }else if(old.length!==entries.length||entries.some((html,i)=>old[i]!==html)){
  const pool=new Map(old.map((html,i)=>[html,view.children[i]]));
  const added=[];
  const nodes=entries.map(html=>{
   const node=pool.get(html);
   if(node)pool.delete(html);else added.push(html);
   return node;
  });
  for(const node of pool.values())node.remove();
  const template=document.createElement('template');
  if(added.length)template.innerHTML=added.join('');
  let cursor=view.firstElementChild;
  for(const node of nodes){
   if(node&&node===cursor)cursor=cursor.nextElementSibling;
   else view.insertBefore(node||template.content.firstElementChild,cursor);
  }
  while(view.children.length>entries.length)view.lastElementChild.remove();
 }
 view._entries=entries;
}
function inventory(reset){
 if(!$('#inventory'))return;
 globalThis.workshopMotion?.begin();
 const view=$('#inventory'),prev=view.scrollTop;
 const terms=catalogueWords(deskQuery),lang=languageCode();
 const items=deskSection==='look'&&deskGroup?wardrobe(draft.who).groups.get(deskGroup)||[]:deskItems();
 const rows=items.filter(x=>(!deskGroup||x.group===deskGroup)&&
  (deskSection!=='look'||!subtype||x.subgroup===subtype)&&catalogMatches(x,terms,lang));
 const count=$('#resultsCount');
 if(count&&count.textContent!==String(rows.length))count.textContent=String(rows.length);
 const tiles=['car','guns'].includes(deskSection);
 if(tiles&&!deskGroup&&!terms.length){
  const first=deskSection==='guns'?desk.guns.robbery.map(x=>x.id):[desk.cars.robbery];
  const rank=i=>first.includes(i.id)?first.indexOf(i.id):first.length;
  rows.sort((a,b)=>rank(a)-rank(b));
 }
 view.className=tiles?'objectList':'textList';
 // A changed inspector should not restart all thumbnail renders and fades.
 const entries=rows.slice(0,pageSize).map(inventoryCard);
 if(rows.length>pageSize)entries.push(btn('moreItems',t('Show more','Afficher plus')+' · '+(rows.length-pageSize),'down','ghost'));
 if(!entries.length){
  const filtered=terms.length||deskSection==='look'&&subtype||deskSection!=='look'&&deskGroup;
  entries.push('<div class="inventoryEmpty"><p>'+esc(t('No matching items.'))+'</p>'+
   (filtered?btn('clearCatalog',t('Clear filters'),'refresh','ghost'):'')+'</div>');
 }
 syncInventory(view,entries);
 view.scrollTop=reset?0:prev;
 showPortraits();
}
function optionWheel(id,label,choices,value,attributes=''){
 const index=choices.findIndex(([key])=>key===value);
 const opts=choices.map(([key,name],i)=>'<option value="'+esc(key)+'" '+(index===i?'selected':'')+'>'+esc(name)+'</option>').join('');
 return '<div class="optionWheel">'+button('cycleBack:'+id,t('Previous'),'icon','prev')+
  '<select id="'+id+'" aria-label="'+esc(label)+'" title="'+esc(choices[Math.max(index,0)][1])+'" '+attributes+'>'+opts+'</select>'+
  button('cycleNext:'+id,t('Next'),'icon','next')+'</div>';
}
function presetPicker(kind){
 const isLook=kind==='look',kit=findKit(kind);
 const choices=(isLook?desk.looks:desk.guns).presets.map(x=>[x.id,itemName(x)]);
 if(isLook)choices.push(['black',t('Black outfit')]);
 const allBlack=isLook&&draft.clothes.length===desk.looks[draft.who.toLowerCase()].length&&draft.clothes.every(id=>desk.looks[draft.who.toLowerCase()].includes(id));
 const active=allBlack?'black':kit?.id||'';
 const backup=undoKit?.key===draft.key&&undoKit.kind===kind;
 return '<div class="kitBar">'+
 '<div class="between"><b>'+t('Presets')+'</b>'+'<div class="row">'+(isLook?button('clearLook',t('Remove'),'icon','trash'):'')+(backup?btn('undoKit',t('Undo'),'backup','ghost'):'')+'</div></div>'+
 optionWheel('kit',t('Presets'),[['',t('Custom')],...choices],active)+'</div>';
}
function inspectAttachment(group){
 const input=[...document.querySelectorAll('select[data-gun]')].find(x=>x.dataset.gun===rig.id&&x.dataset.slot===group);
 if(!input)return;
 input.scrollIntoView({block:'nearest'});input.focus({preventScroll:true});
 stageInspect(group);
}
function partPicker(w){
 const gun=findGun(w.id);if(!gun)return '';
 const slots=[...new Set(gun.parts.map(p=>p.group))];
 if(!slots.length)return '<p class="lockedHint">'+t('No compatible attachments.','Aucun accessoire compatible.')+'</p>';
 return '<div class="partPanel">'+slots.map((group,i)=>{
  const choices=gun.parts.filter(x=>x.group===group);
  const opts=[['',t('Stock')],...choices.map(p=>[p.id,mangoItem(p)])];
  return '<div class="slotRow"><label for="part'+i+'">'+esc(groupLabel(group))+'</label>'+optionWheel('part'+i,groupLabel(group),opts,choices.find(p=>w.parts.includes(p.id))?.id||'','data-gun="'+esc(w.id)+'" data-slot="'+esc(group)+'"')+'</div>';
 }).join('')+'</div>';
}
const removeButton=(act,name)=>button(act,t('Remove ','Retirer ')+name,'icon','close');
const segment=(key,label,content,ico,extra='')=>'<section class="mGroup '+(deskSection===key?'current':'')+'"><div class="between"><button class="mHead" data-act="section:'+key+'">'+icon(ico)+label+'</button>'+extra+'</div>'+content+'</section>';
function inheritedPack(){
 return draftCount()===1&&basket.installed.length===1?state.packs.find(p=>p.id===basket.installed[0]):null;
}
function deskMount(){if($('#deskLayout'))refreshDesk(true);}
function refreshDesk(reset=false){
 const layout=$('#deskLayout');if(!layout)return;
 const focused=document.activeElement,act=focused?.dataset.act;
 const inInventory=focused?.closest('#inventory');
 globalThis.workshopMotion?.begin();
 const look=deskSection==='look', catalog=$('#catalog');
 layout.dataset.kind=deskSection;
 for(const [el,html] of [[$('.deskHead .shelfTabs'),deskTabs()],[$('#draftSlot'),draftSelector()]]){
  if(el._content!==html){el.innerHTML=html;el._content=html;}
 }
 manifest();
 layout.classList.toggle('choosing',look&&!!lookPick);
 if(look&&catalog.parentElement!==$('#deskLayout aside'))$('.editFoot').before(catalog);
 if(!look&&catalog.parentElement!==$('.inventoryPane'))$('.inventoryPane').append(catalog);
 catalog.hidden=look&&!lookPick;
 if(!catalog.hidden){
  if(reset||!$('#itemSearch'))deskControls();
  inventory(reset);
 }else{
  // Keep the shared thumbnail cache, but release per-card canvases when
  // leaving a clothing group. Only the visible grid reuses matching nodes.
  const view=$('#inventory');
  if(view.firstChild){view.replaceChildren();view._entries=null;}
 }
 stageMount();
 if(deskSection==='car')garageMounted();
 renderStudioTools();
 observeStudio();
 if(reset)$('#manifest').scrollTop=0;
 // After a mouse or keyboard pick the selected card may have been replaced.
 // Keep the focus in the grid, even when the inspector has a second button
 // with the same action (e.g. the remove-piece button).
 if(act&&!focused.isConnected&&!modal.open){
  const host=inInventory||$('.atelier');
  host.querySelector('[data-act="'+CSS.escape(act)+'"]')?.focus({preventScroll:true});
 }
}
function toggleEntry(list,key){
 const i=list.indexOf(key);if(i===-1)list.push(key);else list.splice(i,1);
}
function submitDraft(play=false){
 if(deskPending||!draftCount()||!$('#draftName'))return;
 const title=$('#draftName').value.trim()||t('My pack'),author=$('#draftAuthor').value.trim();
 if(!nameOK(title)||(author&&!nameOK(author))){
  $('.packError').textContent=t('Choose a short pack name and creator without special characters.');
  $('#'+(!nameOK(title)?'draftName':'draftAuthor')).focus();return;
 }
 if(basket.clothes.length&&lookNeeds(basket).length){
  dismiss();editActions('revisit','look');openGroup(lookNeeds()[0]);msg(t('Choose a top, bottoms and shoes.'),true);return;
 }
 Object.assign(draft,{title,author});keepDraft();savingPreset=null;sendKit({...basket,title,author},play);
}
function reviewCollection(p,token,created,installedKit=false){
 const saved=created&&singleDone();
 activeId=-1;shareItem=null;importItem={token,id:p.id};
 const entries=p.children||[p];
 const play=window.mangoOverlay&&p.equippable;
 const kitAction=play?btn(installedKit?'equipInstalled:'+p.id:'equipKit',t('Equip pack'),'play','primary'):'';
 const help=p.equippable?'<p>'+esc(play?t('Apply the outfit, weapons and vehicle in this pack. Use the matching character on foot.'):t('Open Local Packs in the game and choose Equip pack. Use the matching character on foot.'))+'</p>':
  '<p>'+fromFile()+'</p><p>'+t('Import each preset separately. For outfits, use the matching character and a free slot.','Importe chaque création séparément. Pour les tenues, utilise le bon personnage et un emplacement libre.')+'</p>';
 const body=entries.map(x=>'<div class="buildRow"><div class="between"><b>'+esc(x.title)+'</b><small>'+esc(typeName(x))+'</small></div><p>'+esc(packDetail(x))+'</p>'+
 (x.type==='car'&&x.description?'<p>'+esc(x.description)+'</p>':'')+contents(x)+'</div>').join('');
 const save=created?btn('ship:copy',t('Copy file','Copier'),'copyFile')+btn('ship:save',t('Save .mango','Enregistrer'),'download'):'';
 const importButton=!p.installed?btn('acceptPack',t('Add to Workshop','Ajouter au Workshop'),'workshop',play?'outline':'primary'):btn('dismiss',t('Close','Fermer'));
 show('<div class="bundlePanel dialogBody"><div class="eyebrow">'+(saved?esc(t('Saved'))+' · ':'')+esc(p.author)+' / '+entries.length+' '+t('selected','sélection(s)')+'</div><h2>'+esc(p.title)+'</h2><div class="buildList">'+body+'</div>'+
 '<div class="direction"><b>'+(p.installed?t('Already installed','Déjà installé'):t('In game','En jeu'))+'</b>'+help+'</div><p class="packError" role="alert"></p><div class="row foot">'+save+importButton+kitAction+'</div></div>');
}
function deskClick(action,id){
 if(studioCommand(action,id)||smartClick(action,id))return true;
 if(action==='subtype'){pickSubtype(id);return true;}
 if(editActions(action,id)||garageClick(action,id))return true;
 switch(action){

  case 'trailer':openTrailer();break;
  case 'releaseNotes':releaseNotes();break;
  case 'openDesk':openDesk(id);break;
  case 'cycleBack':case 'cycleNext':{
   const el=document.getElementById(id);if(!el)break;
   const start=id==='kit'?1:0,n=el.options.length-start;
   const old=el.selectedIndex, next=action==='cycleNext';
   el.selectedIndex=old<start?(next?start:n):start+(old-start+(next?1:-1)+n)%n;
   el.dispatchEvent(new Event('change',{bubbles:true}));
   document.querySelector('[data-act="'+action+':'+id+'"]')?.focus({preventScroll:true});break;
  }
  case 'undoKit':
   if(undoKit&&draft.key===undoKit.key){
    if(undoKit.kind==='look'){
     draft.clothes=undoKit.clothes;draft.Jason=undoKit.Jason;draft.Lucia=undoKit.Lucia;draft.who=undoKit.who;
    }else{gunSet=null;heldGun=undoKit.heldGun;focusGun=heldGun?.id||'';draft.weapons=clone(basket.weapons);}
    undoKit=null;lookPick=deskGroup=deskQuery='';refreshDesk(true);
   }
   break;
  case 'section':selectSection(id);refreshDesk(true,false);break;
  case 'chooseGun':case 'sectionGun':
   if(deskSection!=='guns')selectSection('guns');
   gunSet=null;
   if(id!==heldGun?.id||action==='sectionGun')glance(id);
   refreshDesk();$('#manifest').scrollTop=0;break;
  case 'primaryGun':
   basket.weapons.sort((a,b)=>Number(b.id===id)-Number(a.id===id));
   draft.weapons=clone(basket.weapons);keepDraft();refreshDesk();break;
  case 'chooseGroup':
   if(deskSection!=='look')selectSection('look');
   openGroup(id);break;
  case 'clearLook':draft.clothes=[];lookPick=deskGroup=deskQuery='';refreshDesk(true);stageInspect('');break;
  case 'who':
   if(id!==draft.who){
    smartReset();undoKit=null;
    const current=findKit('look');
    const wasPreset=draft.clothes.length===7&&draft.clothes.every(k=>desk.looks[draft.who.toLowerCase()].includes(k));
    draft[draft.who]=draft.clothes;draft.who=id;
    draft.clothes=draft[id]||(current?[...current[id.toLowerCase()]]:wasPreset?[...desk.looks[id.toLowerCase()]]:[]);
    lookPick=deskQuery=deskGroup='';refreshDesk(true);
   }break;
  case 'blackLook':draft.clothes=[...desk.looks[draft.who.toLowerCase()]];refreshDesk();break;
  case 'piece':{
   if(draft.clothes.includes(id))draft.clothes=draft.clothes.filter(x=>x!==id);
   else{
    const piece=findClothes(id);draft.clothes=draft.clothes.filter(x=>findClothes(x)?.group!==piece.group);
    draft.clothes.push(id);
   }
   refreshDesk();break;
  }
  case 'pickCar':if(id===draft.car){stageInspect('');break;}
   Object.assign(draft,carDefaults(),{car:id});refreshDesk();$('#manifest').scrollTop=0;break;
  case 'dropCar':Object.assign(draft,carDefaults());refreshDesk();break;
  case 'inspectLook':
   if(deskSection!=='look'){selectSection('look');refreshDesk(true,false);}
   stageInspect(rig.tracking===id?'':id);break;
  case 'inspectCar':stageInspect(rig.tracking===id?'':id);break;
  case 'carOption':
   draft[id]=!draft[id];
   if(id==='black'&&draft.black){draft.variant=draft.paintColor='';}
   if(id==='tint')draft.tintLevel=0;
   refreshDesk();stageInspect(id);break;
  case 'addSave':case 'addLocal':{
   const list=action==='addLocal'?draft.installed:draft.saved;
   if(!list.includes(id)&&draftCount()>=12){msg(t('12 presets maximum','12 créations maximum'),true);break;}
   toggleEntry(list,id);basket[action==='addLocal'?'installed':'saved']=[...list];keepDraft();refreshDesk();break;
  }
  case 'previewDraft':submitDraft();break;
  case 'playDraft':if(window.mangoOverlay)submitDraft(true);break;
  case 'equipKit':if(window.mangoOverlay&&importItem)send('equipKit',importItem);break;
  case 'ship':if(importItem)send('deliver',{...importItem,copy:id==='copy'});break;
  case 'clearCatalog':
   if(deskSection!=='look')deskGroup='';
   subtype=deskQuery='';pageSize=40;deskControls();inventory(true);$('#itemSearch').focus();break;
  case 'moreItems':{
   const next=pageSize;pageSize+=60;inventory(false);
   $('#inventory').querySelectorAll('.pick')[next]?.focus();break;
  }
  case 'trashDraft':confirmOp('dropDraft',t('Delete this draft from this PC? Exported files and the Workshop stay unchanged.','Supprimer ce brouillon du PC ? Le Workshop et les fichiers exportés seront conservés.'),t('Delete draft','Supprimer le brouillon'));break;
  case 'dropDraft':
   dismiss();readDrafts();drafts=drafts.filter(x=>x.key!==draft.key);
   localStorage.setItem(draftStore(),JSON.stringify(drafts));startPack('new');render();break;
  default:return false;
 }
 return true;
}
function deskResponse(d){
 if(Object.hasOwn(d,'stage')){stageResponse(d);return true;}
 if(d.error||d.incoming){deskPending=false;if(d.error)savingPreset=null;
  for(const node of document.querySelectorAll('[data-act=previewDraft],[data-act=playDraft],[data-act=saveSingle]'))node.disabled=false;}
 if(!d.desk&&!d.deskError)return false;
 if(d.session!==meta?.generation)return true;
 deskLoading=false;deskError=mangoLabel(d.deskError||'');desk=d.desk;
 if(desk&&studioTab==='desk')initDraft();
 if(page==='workshop'&&(studioTab==='desk'||studioTab==='templates'))render();
 return true;
}
document.addEventListener('change',e=>{
 const x=e.target;
 if(!$('#deskLayout'))return;
 if(x.id==='itemGroup'){
  x.parentElement.querySelector('strong').textContent=x.selectedOptions[0].textContent;
  deskGroup=[...new Set(deskItems().map(i=>i.group))][Number(x.value)-1]||'';pageSize=40;inventory(true);
 }else if(x.id==='drafts'){
  const d=drafts.find(v=>v.key===x.value);
  if(d){resumeDraft(d);render();}
 }else if(x.id==='kit'){
  if(!x.value){manifest();return;}
  if(deskSection==='look'||undoKit?.key!==draft.key||undoKit.kind!==deskSection)undoKit={...clone(draft),heldGun:clone(heldGun),kind:deskSection};
  if(x.value==='black'){
   draft.clothes=[...desk.looks[draft.who.toLowerCase()]];
   delete draft.Lucia;delete draft.Jason;
  }else{
   const row=templateRows().find(r=>r.kind===deskSection&&r.id===x.value);
   if(!row)return;
   if(row.kind==='guns'){
    previewSet(row);
    return;
   }
   applyTemplate(row);
  }
  lookPick=deskQuery=deskGroup='';refreshDesk(true);$('#kit').focus({preventScroll:true});
 }else if(x.id==='variant'){
  draft.variant=x.value;draft.black=false;draft.paintColor='';
  refreshDesk();$('#variant')?.focus({preventScroll:true});stageInspect('');
 }else if(x.id==='tintLevel'){
  draft.tintLevel=Number(x.value);refreshDesk();$('#tintLevel')?.focus({preventScroll:true});stageInspect('tint');
 }else if(x.dataset.gun){
  if(!heldGun||heldGun.id!==x.dataset.gun)return;
  const w=heldGun,g=findGun(w.id);
  w.parts=w.parts.filter(id=>byId(g.parts,id)?.group!==x.dataset.slot);
  if(x.value)w.parts.push(x.value);
  manifest();stageMount();observeStudio();document.getElementById(x.id)?.focus({preventScroll:true});stageInspect(x.dataset.slot);
 }
});
document.addEventListener('input',e=>{
 const x=e.target;
 if(!$('#deskLayout'))return;
 if(x.id==='itemSearch'){deskQuery=x.value;pageSize=40;inventory(true);}
 if(!x.readOnly&&(x.id==='draftName'||x.id==='draftAuthor')){
  draft[x.id==='draftName'?'title':'author']=x.value;

 }
});
document.addEventListener('focusin',event=>{
 const slot=event.target.closest('.slotRow')?.querySelector('select')?.dataset.slot;
 if(slot)stageFocus(slot);
});
document.addEventListener('keydown',e=>{
 if(e.altKey||e.ctrlKey||e.metaKey||modal.open||!['ArrowLeft','ArrowRight'].includes(e.key))return;
 const control=e.target.closest('.optionWheel')?.querySelector('select');
 if(!control)return;
 e.preventDefault();
 const forward=e.key==='ArrowRight',id=control.id;
 deskClick(forward?'cycleNext':'cycleBack',id);
 document.getElementById(id)?.focus({preventScroll:true});
});
// Use the visual grid, including its compact and wide layouts. Arrow keys
// move focus only. Enter/Space remain the way to actually try on a piece.
function gridDestination(i,n,columns,key){
 const remaining=n-i-1;
 if(key==='Home')return 0;
 if(key==='End')return n-1;
 if(key==='ArrowLeft')return Math.max(0,i-1);
 if(key==='ArrowRight')return Math.min(n-1,i+1);
 if(key==='ArrowUp')return i-columns;
 if(key==='ArrowDown'&&remaining>=columns)return i+columns;
 if(key==='ArrowDown'&&i-i%columns+columns<n)return n-1;
 return i;
}
document.addEventListener('keydown',e=>{
 if(page!=='workshop'||!desk||modal.open||e.isComposing||e.altKey||e.shiftKey||e.metaKey||!$('#opening').hidden||$('#content').inert)return;
 if(e.ctrlKey){
  if(e.key.toLowerCase()==='f'&&studioTab==='desk'){
   const input=$('#modelSearch')||$('#itemSearch');
   if(input?.getClientRects().length){e.preventDefault();input.select();}
  }
  return;
 }
 if(e.defaultPrevented)return;
 const input=e.target.matches('#itemSearch,#query');
 if(input){
  if(e.key!=='ArrowDown'&&e.key!=='Enter')return;
  const first=e.target.id==='itemSearch'?$('#inventory .pick'):$('#cards :is(.templateCard,.personal button,.installedKit,.shareCard button:not(.icon))');
  if(first){e.preventDefault();first.focus();}
  return;
 }
 if(!['ArrowDown','ArrowUp','ArrowLeft','ArrowRight','Home','End'].includes(e.key))return;
 const grid=e.target.closest('.templateShelf,#inventory,.studioChoices,.garagePalette');
 const rail=e.target.closest('.studio .shelfTabs,.atelier .shelfTabs,.lookBar,.kindFilters,.typeRail,.garageTabs,.outfitSteps');
 if(!grid&&!rail||!e.target.matches('button'))return;
 const container=grid||rail;
 const buttons=[...container.querySelectorAll(grid?.id==='inventory'?'.pick':':scope>button')];
 const index=buttons.indexOf(e.target);
 if(index<0||rail&&['ArrowDown','ArrowUp'].includes(e.key))return;
 const columns=grid?getComputedStyle(grid).gridTemplateColumns.split(' ').length:buttons.length;
 const target=gridDestination(index,buttons.length,columns,e.key);
 const dest=target<0?(grid?.id==='inventory'?$('#itemSearch'):grid?.matches('.templateShelf')?$('#query'):null):buttons[target];
 if(!dest)return;
 e.preventDefault();
 dest.focus({preventScroll:true});
 dest.scrollIntoView({block:'nearest',inline:'nearest'});
});
