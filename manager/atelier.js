'use strict';
// A preview belongs to the editor. Only explicit additions go into a pack.
let basket=null,heldGun=null,lookFold='wear',lookPick='',savingPreset=null,gunSet=null;
const carDefaults=()=>({car:'',variant:'',tintLevel:0,black:false,tint:false,carParts:[],dirt:-1,paintColor:'',trimColor:''});
const blankKit=()=>({weapons:[],who:'Jason',clothes:[],...carDefaults(),saved:[],installed:[]});
const driveFields=x=>Object.fromEntries(Object.entries(carDefaults()).map(([k,v])=>[k,x[k]??v]));
const presetKey=()=>draftStore()+'.presets';
let presetGroup='';
const groupOfPreset=p=>typeof p?.folder==='string'?p.folder.trim():'';
function folders(){
 return [...new Set(localPresets().map(groupOfPreset).filter(Boolean))].sort((a,b)=>a.localeCompare(b));
}
function folderField(value=''){
 return '<label class="packField">'+esc(t('Category · optional'))+
  '<input list="presetCategories" maxlength="32" id="presetFolder" autocomplete="off" placeholder="'+esc(t('New or existing category'))+'" value="'+esc(value)+'"></label>'+
  '<datalist id="presetCategories">'+folders().map(s=>'<option value="'+esc(s)+'"></option>').join('')+'</datalist>';
}
function changeFolder(key){
 const item=localPresets().find(p=>p.key===key);if(!item)return;
 activeId=-1;
 show('<div class="dialogBody singleSave"><h2>'+esc(item.title)+'</h2>'+folderField(groupOfPreset(item))+
 '<div class="foot row">'+btn('dismiss',t('Cancel'))+btn('movePersonal:'+key,t('Save'),'check','primary')+'</div></div>');
 $('#presetFolder').focus();
}
function folderBar(){
 const names=folders();
 if(!names.includes(presetGroup))presetGroup='';
 return names.length?choice('folderFilter',t('Category'),[t('All categories'),...names],names.indexOf(presetGroup)+1,'layers'):'';
}
document.addEventListener('change',e=>{
 if(e.target.id!=='folderFilter')return;
 presetGroup=folders()[Number(e.target.value)-1]||'';
 e.target.closest('label').querySelector('strong').textContent=e.target.selectedOptions[0].textContent;
 cards();
});
const clone=x=>structuredClone(x);
const gearName=id=>itemName(findGun(id));
const carName=id=>itemName(byId(desk.cars.items,id));
const requiredClothes=['Tops','Bottoms','Shoes'];
function lookNeeds(x=draft){
 const {index}=wardrobe(x.who);
 const worn=new Set(x.clothes.map(id=>index.get(id)?.group));
 return requiredClothes.filter(g=>!worn.has(g));
}
function groupsOf(x){return Number(!!x.weapons.length)+Number(!!x.car)+Number(!!x.clothes.length)+x.saved.length+x.installed.length;}
function recall(item){
 resetStudioHistory();
 gunSet=null;basket=clone({...blankKit(),...item});
 heldGun=clone(draft.weapons.find(x=>x.id===focusGun)||draft.weapons[0]||null);
 lookFold='wear';lookPick='';savingPreset=null;
}
function glance(id){
 const w=draft.weapons.find(x=>x.id===id);
 heldGun=clone(w||{id,parts:[]});focusGun=id;
}
function portable(kind){
 const kit=blankKit();
 if(kind==='guns'&&heldGun)kit.weapons=[clone(heldGun)];
 if(kind==='look')Object.assign(kit,{who:draft.who,clothes:[...draft.clothes]});
 if(kind==='car')Object.assign(kit,clone(driveFields(draft)));
 return kit;
}
function previewTitle(){
 if(deskSection==='car')return carName(draft.car);
 if(deskSection==='look')return draft.who+' · '+(findKit('look')?itemName(findKit('look')):t('Outfit'));
 return gearName(heldGun?.id);
}
function packed(){
 if(deskSection==='guns')return heldGun&&basket.weapons.some(w=>w.id===heldGun.id&&w.parts.length===heldGun.parts.length&&w.parts.every(i=>heldGun.parts.includes(i)));
 if(deskSection==='look')return basket.who===draft.who&&basket.clothes.length===draft.clothes.length&&basket.clothes.every(k=>draft.clothes.includes(k));
 return draft.car===basket.car&&JSON.stringify(driveFields(draft))===JSON.stringify(driveFields(basket));
}
function inKit(){
 if(deskSection==='guns')return basket.weapons.some(x=>x.id===heldGun?.id);
 return deskSection==='look'?!!basket.clothes.length:!!basket.car;
}
function canUse(){
 if(deskSection==='look'&&lookNeeds().length){
  openGroup(lookNeeds()[0]);msg(t('Choose a top, bottoms and shoes.'),true);return false;
 }
 return !!groupsOf(portable(deskSection));
}
function includePreview(){
 if(!canUse())return;
 const prev=clone(basket);
 if(deskSection==='guns'){
  const group=findGun(heldGun.id).group;
  const max={'Long Guns':2,Handguns:2,Melee:1,Throwables:1}[group]||1;
  const i=basket.weapons.findIndex(x=>x.id===heldGun.id);
  if(i<0&&(basket.weapons.length>=6||basket.weapons.filter(x=>findGun(x.id)?.group===group).length>=max)){
   msg(groupLabel(group)+' · '+t('Limit reached. Remove a weapon first.'),true);return;
  }
  if(i<0)basket.weapons.push(clone(heldGun));else basket.weapons[i]=clone(heldGun);
 }else if(deskSection==='car')Object.assign(basket,clone(driveFields(draft)));
 else {basket.clothes=[...draft.clothes];basket.who=draft.who;}
 if(groupsOf(basket)>12){basket=prev;msg(t('12 presets maximum'),true);return;}
 draft.weapons=clone(basket.weapons);
 keepDraft();refreshDesk(false,false);globalThis.workshopMotion?.receipt();msg(t('Added to pack'));
}
function readLocal(key){
 try{const x=JSON.parse(localStorage.getItem(key)||'[]');return Array.isArray(x)?x:[];}catch{return [];}
}
function putLocal(key,rows){
 try{localStorage.setItem(key,JSON.stringify(rows));return true;}catch{msg(t('Could not save this draft locally.'),true);return false;}
}
const goodId=k=>/^[a-f0-9-]{36}$/.test(k);
function localPresets(){
 if(!desk)return [];
 return readLocal(presetKey()).filter(x=>x&&goodId(x.key)&&typeof x.title==='string'&&
  (x.kind==='look'&&['Lucia','Jason'].includes(x.who)&&Array.isArray(x.clothes)&&x.clothes.length>0&&x.clothes.every(id=>wardrobe(x.who).index.has(id))||
   x.kind==='car'&&byId(desk.cars.items,x.car)||
   x.kind==='guns'&&x.weapons?.length===1&&findGun(x.weapons[0]?.id)&&Array.isArray(x.weapons[0].parts)));
}
function askPreset(){
 if(!canUse())return;
 savingPreset=null;
 activeId=-1;
 const val=previewTitle().slice(0,42);
 show('<div class="dialogBody singleSave"><div class="eyebrow">'+esc(typeName({type:deskSection}))+' · .mango</div><h2>'+esc(t('Save preset'))+'</h2>'+
 '<label class="packField">'+esc(t('Name'))+'<input autocomplete="off" id="presetTitle" maxlength="56" value="'+esc(val)+'"></label>'+
 folderField(presetGroup)+'<p>'+esc(t('Only this selection will be saved.'))+'</p><p class="packError" role="alert"></p><div class="row foot">'+
 btn('dismiss',t('Cancel'))+btn('saveSingle',t('Save preset'),'pin','primary')+'</div></div>');
 $('#presetTitle').select();
}
function nameOK(s){
 return !!s.trim()&&!/^[#;]/.test(s.trim())&&!/[|\x00-\x1f]/.test(s)&&new TextEncoder().encode(s.trim()).length<=56;
}
function saveSingle(){
 if(deskPending||!$('#presetTitle'))return;
 const title=$('#presetTitle').value.trim();
 if(!nameOK(title)){
  $('.packError').textContent=t('Choose a short pack name and creator without special characters.');
  $('#presetTitle').focus();return;
 }
 const entry={...portable(deskSection),kind:deskSection,key:crypto.randomUUID(),title,folder:$('#presetFolder').value.trim(),author:nameOK(draft.author||'')?draft.author:''};
 savingPreset=entry;
 sendKit(entry);
}
function sendKit(kit,play=false){
 const {title,author,who,clothes,saved,installed,weapons}=kit;
 deskPending=true;
 for(const node of document.querySelectorAll('[data-act=saveSingle],[data-act=previewDraft],[data-act=playDraft]'))node.disabled=true;
 send(play?'playDesign':'design',{title,author,who,clothes,saved,installed,...driveFields(kit),guns:weapons.map(w=>w.id),parts:weapons.map(w=>w.parts)});
}
function singleDone(){
 const entry=savingPreset;savingPreset=null;
 if(!entry)return false;
 const list=readLocal(presetKey());
 const saved=putLocal(presetKey(),[entry,...list]);
 if(saved){presetGroup='';manifest();}
 return saved;
}
function editPersonal(key){
 const item=localPresets().find(p=>p.key===key);if(!item)return;
 if(!draft)startPack('new');
 selectSection(item.kind);
 if(item.kind==='look'){draft.who=item.who;draft.clothes=[...item.clothes];delete draft.Lucia;delete draft.Jason;}
 if(item.kind==='car')Object.assign(draft,driveFields(item));
 if(item.kind==='guns'){gunSet=null;heldGun=clone(item.weapons[0]);focusGun=heldGun.id;}
 rememberShelf();
 studioTab='desk';if(modal.open)dismiss();render();$('#content').scrollTop=0;
}
function preselCards(rows){
 return '<div class="personalGrid">'+rows.map(p=>{
 const img=p.kind==='car'?gallery('cars',p.car,'car',p.black):p.kind==='guns'?gallery('items',p.weapons[0].id,'gear'):'<span class="lookStrip avatar" data-look="'+esc(p.key)+'"><img alt="" src="'+(p.who==='Jason'?'jason.png':'lucia.jpg')+'"></span>';
 const detail=p.kind==='car'?carName(p.car):p.kind==='guns'?gearName(p.weapons[0].id):p.who+' · '+mangoCount(p.clothes.length,'piece');
 return '<div class="personal"><button data-act="personal:'+p.key+'">'+img+'<span><b>'+esc(p.title)+'</b><small>'+esc(groupOfPreset(p)||detail)+'</small></span></button>'+(studioTab==='templates'?button('changeFolder:'+p.key,t('Category'),'icon','layers'):'')+button('dropPersonal:'+p.key,t('Remove'),'icon','trash')+'</div>';
 }).join('')+'</div>';
}
function quickSlots(){
 const list=localPresets().filter(p=>p.kind===deskSection);
 const presets={guns:desk.guns,look:desk.looks}[deskSection]?.presets||[];
 if(!list.length&&!presets.length)return;
 activeId=-1;
 show('<div class="dialogBody recallPanel"><h2>'+t('Presets')+'</h2>'+
 (list.length?preselCards(list):'')+
 presets.map(item=>btn('selectKit:'+item.id,itemName(item),'layers')).join('')+'</div>');
}
function removePart(action,key){
 const entries=modal.querySelector('.packEntries');
 const pos=entries?.scrollTop||0;
 const index=entries?[...entries.querySelectorAll('.packLine')].indexOf(document.activeElement.closest('.packLine')):-1;
 const del=action==='removeGun';
 if(del){
  basket.weapons=basket.weapons.filter(w=>w.id!==key);
  draft.weapons=clone(basket.weapons);
 }else if(action==='removeLook'){basket.clothes=[];}
 else if(action==='removeVehicle')Object.assign(basket,carDefaults());
 else if(action==='removeItem'){
  const source=key[0]==='s'?'saved':'installed';
  basket[source]=basket[source].filter(id=>id!==key.slice(1));draft[source]=[...basket[source]];
 }
 keepDraft();refreshDesk(false,false);
 if(modal.open){
  overview();
  const list=modal.querySelector('.packEntries');
  list.scrollTop=pos;
  const rows=list.querySelectorAll('.packLine');
  const next=rows[index]||rows[rows.length-1];
  next?.querySelector('button')?.focus({preventScroll:true});
 }
}
function overview(){
 activeId=-1;
 const row=(action,name,remove,ico,sub='')=>'<div class="packLine"><button data-act="'+esc(action)+'">'+
  '<i>'+icon(ico)+'</i><span>'+esc(name)+(sub?'<small>'+esc(sub)+'</small>':'')+'</span>'+icon('next')+'</button>'+removeButton(esc(remove),name)+'</div>';
 const sets=sources().filter(p=>basket[p.source].includes(p.key));
 let html=basket.weapons.map((w,i)=>row('browseGun:'+w.id,gearName(w.id),'removeGun:'+w.id,'gear',
  [i?'':t('Starting weapon'),w.parts.length?mangoCount(w.parts.length,'attachment'):''].filter(Boolean).join(' · '))).join('');
 if(basket.weapons.length>1)html='<div class="packLoadout" role="group" aria-labelledby="packLoadoutTitle"><h3 id="packLoadoutTitle">'+esc(t('Loadout'))+' · '+esc(mangoCount(basket.weapons.length,'weapon'))+'</h3>'+html+'</div>';
 if(basket.clothes.length)html+=row('revisit:look',basket.who,'removeLook','outfit',mangoCount(basket.clothes.length,'piece'));
 if(basket.car)html+=row('revisit:car',carName(basket.car),'removeVehicle','car',[t('Vehicle'),basket.carParts?.length?mangoCount(basket.carParts.length,'part'):'',basket.black?t('Factory black'):'',basket.tint?t('Window tint'):''].filter(Boolean).join(' · '));
 for(const p of sets)html+=row('revisit:saved',p.pack.title,'removeItem:'+p.source[0]+p.key,'layers',typeName(p.pack));
 const source=inheritedPack();
 const equip=window.mangoOverlay&&draftCount()>1&&!basket.saved.length&&!basket.installed.length;
 const count=draftCount();
 const summary=count?'<div class="packCapacity" title="'+esc(t('12 presets maximum'))+'">'+
  '<b>'+esc(mangoCount(count,'preset'))+'</b><meter min="0" max="12" value="'+count+'" aria-label="'+esc(t('12 presets maximum'))+'"></meter><span>'+count+' / 12</span></div>':'';
 show('<div class="dialogBody packOverview"><h2>'+esc(t('My pack'))+'</h2>'+
 '<div class="packInputs">'+[['draftName',t('Pack name'),'title'],['draftAuthor',t('Creator · optional'),'author']].map(([id,label,key])=>'<label class="packField">'+esc(label)+'<input autocomplete="off" id="'+id+'" maxlength="56" placeholder="'+esc(label)+'" value="'+esc((source||draft)[key])+'" '+(source?'readonly':'')+'></label>').join('')+'</div>'+
 summary+'<div class="packEntries">'+(html||'<p>'+esc(t('Choose an item and click Add to pack.'))+'</p>')+'</div>'+
 '<p class="packError" role="alert"></p><div class="between">'+button('trashDraft',t('Delete draft'),'icon','trash')+
 '<div class="row">'+btn('dismiss',t('Back'))+btn('previewDraft',t('Review & save'),'next',equip?'outline':'primary')+(equip?btn('playDraft',t('Equip pack'),'play','primary'):'')+'</div></div></div>');
 $('[data-act="previewDraft"]').disabled=!draftCount()||deskPending;
 if(equip)$('[data-act="playDraft"]').disabled=deskPending;
 if(!source&&!draft.title)$('#draftName').focus({preventScroll:true});
}
function selectedKit(kind){
 return kind==='guns'?basket.weapons.length:kind==='car'?Number(!!basket.car):kind==='look'?Number(!!basket.clothes.length):basket.saved.length+basket.installed.length;
}
Object.assign(icons,{
 studioScissors:'M8.2 8.2 21 21M8.2 15.8 21 3M9 6a3 3 0 1 1-6 0 3 3 0 1 1 6 0ZM9 18a3 3 0 1 1-6 0 3 3 0 1 1 6 0Z',
 studioBody:'M9 5a3 3 0 1 0 6 0 3 3 0 0 0-6 0ZM3 8l6 3-1 10m13-13-6 3 1 10M9 16h6',
 studioExpression:'M22 12a10 10 0 1 1-20 0 10 10 0 0 1 20 0ZM8 14q4 6 8 0M8 9h.4m7.2 0h.4',
 studioInk:'M15 3l6 6-7 9-9 2 2-9ZM5 20l5.5-5.5M14 5l5 5M3 22l1-1M10 13a1 1 0 1 0 2 0 1 1 0 1 0-2 0Z',
 face:'M4 13v-3a8 8 0 0 1 16 0v3a8 8 0 0 1-16 0ZM4 10Q11 10 13 5Q15 9 20 9M9 12h.2M15 12h.2M10 16q2 2 4 0',
 shine:'M12 3l2 7 7 2-7 2-2 7-2-7-7-2 7-2ZM18 2v4m-2-2h4',
 eye:'M2 12Q12 -3 22 12Q12 27 2 12ZM9 12a3 3 0 1 0 6 0 3 3 0 1 0-6 0',
});
const groupGlyph=g=>({Tops:'outfit',Hairstyles:'studioScissors','Hair Color':'theme','Facial Hair':'face','Facial Hair Color':'theme',Makeup:'shine',Nails:'shine',Tattoos:'studioInk',Eyebrows:'eye',Piercings:'Rings',Grills:'shine','Chest Hair':'face'}[g]||g);
const wear=['Tops','Jackets','Bottoms','Shoes'];
const extras=['Hats','Masks','Glasses','Headphones','Necklaces','Watches','Bracelets','Rings'];
const sectionOf=g=>wear.includes(g)?'wear':extras.includes(g)?'extras':'beauty';
function openGroup(group){
 subtype='';lookFold=sectionOf(group);lookPick=deskGroup=group;deskQuery='';pageSize=40;
 refreshDesk(true,false);stageInspect(group);
}
// Keep category controls above the scrolling inspector. Actor selection lives on the stage.
function lookRail(){
 const groups=[...wardrobe(draft.who).groups.keys()];
 const nav=[['wear',t('Clothing')],['extras',t('Accessories')],['beauty',t('Salon')]].filter(([key])=>groups.some(g=>sectionOf(g)===key));
 nav.push(['studio',t('Studio')]);
 if(!nav.some(([key])=>key===lookFold))lookFold='wear';
 if(lookPick&&!groups.includes(lookPick))lookPick=deskGroup='';
 return '<div class="lookBar">'+nav.map(([key,label])=>'<button data-act="fold:'+key+'" aria-pressed="'+(lookFold===key)+'"><span>'+esc(label)+'</span></button>').join('')+'</div>';
}
function lookPanel(){
 if(smartActive())return smartPanel();
 if(fitting.current())return fitting.panel();
 const {groups}=wardrobe(draft.who),need=lookNeeds();
 const head=lookFold==='wear'&&!lookPick?'<div class="lookTop">'+presetPicker('look')+smartButton()+'</div>':'';
 let body='';
 if(lookPick){
  const piece=draft.clothes.map(findClothes).find(g=>g?.group===lookPick);
  body='<div class="pickHead">'+btn('fold:'+lookFold,groupLabel(lookPick),'prev','ghost')+
    (piece?button('piece:'+piece.id,t('Remove ')+itemName(piece),'icon','trash'):'')+'</div>';
  body='<div class="filterHeader">'+body+'</div>';
 }else{
  const list=[...groups.keys()].filter(g=>sectionOf(g)===lookFold);
  body='<div class="lookTypes">'+list.map(g=>{
   const item=draft.clothes.map(findClothes).find(x=>x?.group===g);
   const name=item?itemName(item):mangoCount(groups.get(g).length,'piece');
   return  '<div class="typeRow'+(item?' worn':need.includes(g)?' needed':'')+'">'+
   '<button data-act="chooseGroup:'+esc(g)+'">'+(item?clothingIcon(item):'<span class="fabric">'+icon(groupGlyph(g))+'</span>')+
   '<span><b>'+esc(groupLabel(g))+(need.includes(g)?'<em>'+esc(t('Required'))+'</em>':'')+'</b><small title="'+esc(name)+'">'+esc(name)+'</small></span>'+icon('next')+'</button>'+
   (item?button('inspectLook:'+esc(g),t('3D preview'),'icon','search')+removeButton('piece:'+item.id,itemName(item)):'')+'</div>';
  }).join('')+'</div>';
 }
 return lookPick?'<div class="pickerTop">'+body+'</div>':head+body;
}
function previewSet(row){
 gunSet={...row,entries:clone(row.x.weapons)};
 heldGun=gunSet.entries[0];focusGun=heldGun.id;refreshDesk(true);
}
function setPanel(){
 if(!gunSet)return '';
 return '<div class="setPreview"><h4>'+t('Preview loadout')+'</h4>'+gunSet.entries.map(w=>button('tryGun:'+w.id,gearName(w.id),heldGun===w?'current':'','gear',gearName(w.id))).join('')+
 btn('includeSet',t('Add loadout'),'plus','primary')+'</div>';
}
function gunPanel(){
 const chips=draft.weapons.map((w,i)=>'<div class="loadChip">'+button('sectionGun:'+w.id,gearName(w.id),heldGun?.id===w.id?'focus':'','',gearName(w.id))+
 (i?button('primaryGun:'+w.id,t('Start with this weapon'),'icon','pin'):'<span class="isPrimary" title="'+esc(t('Starting weapon'))+'">'+icon('pin')+'</span>')+removeButton('removeGun:'+w.id,gearName(w.id))+'</div>').join('');
 return '<div class="gunControls">'+presetPicker('guns')+setPanel()+
 (chips?'<div class="gearChips"><h4>'+t('Loadout')+' · '+basket.weapons.length+'/6</h4>'+chips+'</div>':'')+
 (heldGun?'<div class="gearHeading"><span>'+esc(gearName(heldGun.id))+'</span><small>'+esc(packed()?t('In pack'):t('Preview'))+'</small></div>'+partPicker(heldGun):
 '<div class="pickHint">'+icon('gear')+'<p>'+t('Pick a weapon to edit its attachments.')+'</p></div>')+'</div>';
}
function outfitSteps(missing){
 const next=missing.includes(lookPick)?lookPick:missing[0];
 const hint=t('Choose a top, bottoms and shoes.');
 return '<div class="outfitSteps" role="group" aria-label="'+esc(hint)+'" title="'+esc(hint)+'">'+requiredClothes.map((g,i)=>{
  const selected=draft.clothes.map(findClothes).find(piece=>piece?.group===g);
  const title=groupLabel(g)+' · '+(selected?itemName(selected):t('Required'));
  const state=selected?'done':g===next?'next':'';
  return '<button class="'+state+'" data-act="outfitStep:'+g+'" aria-pressed="'+(lookPick===g)+'" aria-label="'+esc(title)+'" title="'+esc(title)+'"><i>'+
   (selected?icon('check'):i+1)+'</i><span>'+esc(groupLabel(g))+'</span></button>';
 }).join('')+'</div>';
}
function previewReady(){
 return deskSection==='guns'?!!heldGun:deskSection==='look'?!lookNeeds().length:!!draft.car;
}
function editBar(){
 if(deskSection==='saved')return '<p>'+esc(t('My creations'))+' · '+selectedKit('saved')+'</p>';
 const recall=localPresets().some(p=>p.kind===deskSection)?btn('recall',t('My presets'),'layers','ghost'):'';
 if(deskSection==='look'&&!smartActive()){
  const missing=lookNeeds();
  if(missing.length)return recall+outfitSteps(missing);
 }
 const ready=previewReady();
 const same=ready&&packed();
 const title=same?t('In pack'):inKit()?t('Update pack'):t('Add to pack');
 return recall+'<div class="actionPair">'+btn('askPreset',t('Save preset'),'pin','outline')+btn('addPreview',title,same?'check':'plus','primary')+'</div>';
}
function manifest(){
 const el=$('#manifest');if(!el)return;
 globalThis.workshopMotion?.begin();
 const pos=el.scrollTop;
 let rail=$('#fittingNav');
 if(deskSection==='look'&&!smartActive()){
  const markup=lookRail();
  if(!rail){rail=document.createElement('div');rail.id='fittingNav';el.before(rail);}
  if(rail._content!==markup){rail.innerHTML=markup;rail._content=markup;}
 }else rail?.remove();
 el.innerHTML=deskSection==='guns'?gunPanel():deskSection==='look'?lookPanel():deskSection==='car'?garagePanel():
  '<div class="savedSummary"><h3>'+t('Other creations')+'</h3>'+sources().filter(p=>draft[p.source].includes(p.key)).map(p=>'<div class="pieceRow"><span>'+esc(p.pack.title)+'</span>'+removeButton((p.source==='saved'?'addSave:':'addLocal:')+esc(p.key),'')+'</div>').join('')+'</div>';
 const foot=$('.editFoot');
 const studio=fitting.current();
 const html=studio?fitting.foot():fitting.salonApply()+editBar();
 if(foot._content!==html){foot.innerHTML=html;foot._content=html;}
 if(foot.querySelector('.actionPair')){
  const ready=previewReady();
  $('[data-act=askPreset]').disabled=!ready||deskPending;
  $('[data-act=addPreview]').disabled=!ready||packed();
 }
 el.scrollTop=pos;
 const count=$('#packCount'),number=draftCount();
 if(count.textContent!==String(number))count.textContent=number;
 const detail=[draft.title||t('My pack'),mangoCount(number,'preset'),t('12 presets maximum')].join(' · ');
 count.parentElement.title=detail;
 count.parentElement.setAttribute('aria-label',detail);
}
function createStrip(){
 const cards=[
  ['look',studioWord('name'),'outfit','looks.jpg'],
  ['guns',t('Weapons'),'gear','guns.png'],
  ['car',t('Vehicle'),'car','tempesta.png'],
  ['robbery',t('Robbery'),'layers','scene.jpg']];
 return '<div class="studioChoices">'+cards.map(([id,label,ico,src])=>
 '<button class="entryCard '+id+'" data-act="'+(id==='robbery'?'openDesk:robbery':'browse:'+id)+'"><img alt="" src="'+src+'"><span>'+icon(ico)+
 '<small>'+esc(id==='robbery'?t('Full pack'):t('Customize'))+'</small><b>'+esc(label)+'</b></span>'+icon('next')+'</button>').join('')+'</div>';
}
function editActions(action,id){
 switch(action){
  case 'outfitStep':
   if(deskSection==='look'&&requiredClothes.includes(id)){
    if(lookPick!==id)openGroup(id);
    $('#itemSearch')?.focus({preventScroll:true});
   }
   break;
  case 'browse':
   if(!desk){openDesk('browse-'+id);break;}
   if(!draft)startPack('new');
   rememberShelf();studioTab='desk';selectSection(id);render();$('#content').scrollTop=0;break;
  case 'fold':
   lookFold=id;lookPick=deskGroup=deskQuery='';refreshDesk(true,false);stageInspect('');break;
  case 'tryGun':
   if(gunSet){heldGun=gunSet.entries.find(x=>x.id===id);focusGun=heldGun.id;refreshDesk();}break;
  case 'includeSet':
   if(!gunSet)break;
   if(draftCount()>=12&&!basket.weapons.length){msg(t('12 presets maximum'),true);break;}
   if(basket.weapons.length)confirmOp('applySet',t('Update pack')+' · '+gunSet.title,t('Update pack'));
   else editActions('applySet');break;
  case 'applySet':
   if(!gunSet)break;
   if(modal.open)dismiss();
   basket.weapons=clone(gunSet.entries);draft.weapons=clone(basket.weapons);gunSet=undoKit=null;keepDraft();refreshDesk();msg(t('Added to pack'));break;
  case 'askPreset':askPreset();break;
  case 'saveSingle':saveSingle();break;
  case 'addPreview':includePreview();break;
  case 'packOverview':overview();break;
  case 'removeGun':case 'removeVehicle':case 'removeItem':case 'removeLook':
   removePart(action,id);break;
  case 'personal':editPersonal(id);break;
  case 'changeFolder':changeFolder(id);break;
  case 'movePersonal':{
   const group=$('#presetFolder').value.trim();
   if(putLocal(presetKey(),readLocal(presetKey()).map(p=>p.key===id?{...p,folder:group}:p))){presetGroup='';dismiss();render();}
   break;
  }
  case 'dropPersonal':confirmOp('erasePersonal:'+id,t('Delete this preset?'),t('Delete preset'));break;
  case 'erasePersonal':
   putLocal(presetKey(),readLocal(presetKey()).filter(x=>x.key!==id));dismiss();render();break;
  case 'recall':quickSlots();break;
  case 'selectKit':
   dismiss();$('#kit').value=id;$('#kit').dispatchEvent(new Event('change',{bubbles:true}));break;
  case 'revisit':
   dismiss();selectSection(id);
   if(id==='look'){draft.who=basket.who;draft.clothes=[...basket.clothes];}
   if(id==='car')Object.assign(draft,driveFields(basket));refreshDesk(true,false);break;
  case 'browseGun':dismiss();gunSet=null;selectSection('guns');glance(id);refreshDesk(true,false);break;
  case 'kindFilter':globalThis.workshopMotion?.begin();filter=Number(id);
   document.querySelectorAll('.kindFilters button').forEach(el=>el.setAttribute('aria-pressed',el.dataset.act==='kindFilter:'+id));cards();break;
  default:return false;
 }
 return true;
}
window.addEventListener('storage',e=>{
 if(!meta?.ready||page!=='workshop')return;
 if(e.key===draftStore())readDrafts();
 if(e.key===presetKey()&&studioTab==='templates'&&!modal.open)render();
});
document.addEventListener('keydown',e=>{
 if(e.key==='Enter'&&e.target.id==='presetTitle'&&!e.isComposing){e.preventDefault();saveSingle();}
});
