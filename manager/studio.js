'use strict';
Object.assign(icons,{
 share:'M8 11l8-5M8 13l8 5M8 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0M22 5a3 3 0 1 1-6 0 3 3 0 1 1 6 0M22 19a3 3 0 1 1-6 0 3 3 0 1 1 6 0',
 paste:'M8 5H5q-1 0-1 1v15h16V6q0-1-1-1h-3M8 3h8v4H8zM8 12h8M8 16h6',
 copyFile:'M8 8h13v13H8zM4 16H3V3h13v1',
 play:'M7 4v16l13-8z',
 trash:'M3 6h18M9 6V3h6v3m-10 0 1 15h12l1-15M10 10v7m4-7v7',
 outfit:'M8 3l-6 3 2 6 3-1v10h10V11l3 1 2-6-6-3q-4 6-8 0Z',
});
let studioTab='templates', saves=null, readError='', shareItem=null, importItem=null;
const categories=['','look','car','guns','scene','theme','form'];
const categoryLabels=()=>[t('All types','Tout'),t('Outfits','Tenues'),t('Vehicles','Véhicules'),t('Loadouts','Armes'),t('Scenes','Scènes'),t('Themes','Thèmes'),t('Forms','Apparences')];
const typeName=p=>categoryLabels()[categories.indexOf(p.type)]||p.type;
const fromFile=()=> 'F11 → Mango Manager → '+esc(t('Open local packs in game'));
const lookPath=()=>t('F11 → Player → Outfit Studio → Saved Looks','F11 → Joueur → Atelier de tenues → Looks enregistrés');
function watchWorkshop(dest){
 if(dest===page||!meta?.ready)return;
 if(dest==='workshop'||page==='workshop'){
  saves=null;readError='';
  send('watch',{enabled:dest==='workshop'});
 }
}
function changeStudioTarget(){
 resetDeskTarget();
 if(modal.open && (shareItem||importItem||modal.querySelector('.deleteConfirm')))dismiss();
 saves=shareItem=importItem=null;readError=presetGroup='';studioTab='templates';
 if(page==='workshop'&&meta.ready)send('watch',{enabled:true});
}
function packDetail(p){

 switch(p.type){
  case 'look':return [p.character||p.model,p.count?mangoCount(p.count,'piece'):''].filter(Boolean).join(' · ');
  case 'car':return [p.model,p.parts?mangoCount(p.parts,'part'):''].filter(Boolean).join(' · ');
  case 'guns':return [mangoCount(p.count,'weapon'),mangoCount(p.parts,'attachment')].join(' · ');
  case 'scene':return mangoCount(p.count,'object');
  case 'theme':return '#'+p.accent.slice(0,6)+'  ·  #'+p.accent2.slice(0,6);
  default:return p.description||typeName(p);
 }
}
function contents(p){
 const names=(p.items||[]).map(name=>{const piece=p.type==='look'&&desk?.looks?.items.find(i=>i.name===name);return piece?mangoItem(piece):mangoLabel(name);});
 if(!names.length)return '';
 const label=p.type==='look'?t('Identified pieces','Pièces reconnues'):t('Weapons','Armes');
 return '<details class="contents"><summary>'+esc(label)+'<small>'+names.length+'</small>'+icon('down')+'</summary><ul>'+names.map(name=>'<li>'+esc(name)+'</li>').join('')+'</ul></details>';
}
function packArt(p){
 const car=p.type==='car',gun=p.type==='guns',id=car?p.model:p.primary;
 if((car||gun)&&/^[a-zA-Z0-9_]{1,64}$/.test(id)){
  const detail=car?esc(p.model):esc((p.items||[]).map(mangoLabel).join(' · '));
  return '<div class="packArt modelBanner '+(car?'rideArt':'gunArt')+'" title="'+detail+'">'+
   gallery(car?'cars':'items',id,car?'car':'gear',car&&p.factoryBlack)+'<span>'+esc(typeName(p))+'</span></div>';
 }
 const theme=p.type==='theme'&&/^[a-f0-9]{16}$/i.test(p.accent+p.accent2);
 const portrait=p.character==='Jason'?'jason.png':p.character==='Lucia'?'lucia.jpg':'sunset.jpg';
 const path=({look:portrait,car:'ride.jpg',guns:'guns.png',scene:'scene.jpg',chaos:'chaos.jpg',form:'powers.jpg'})[p.type]||(p.title==='Car Roulette'?'parody.png':'sunset.jpg');
 return '<div title="'+t('Category artwork','Illustration de la catégorie')+'" class="packArt '+esc(p.type)+'" '+(theme?'style="--a:#'+p.accent.slice(0,6)+';--b:#'+p.accent2.slice(0,6)+'"':'')+'>'+
 (theme?icon('theme'):'<img alt="" src="'+path+'">')+'<span>'+esc(typeName(p))+'</span></div>';
}
const tabRows=key=>key==='mine'?(saves||[]):state.packs.filter(p=>p.installed&&p.type!=='challenge'&&(p.local||p.type!=='chaos')).map(pack=>({key:pack.id,pack}));
function requestTemplates(){
 if(!desk&&!deskError&&!deskLoading){deskLoading=true;send('catalog');}
}
const shelfTemplates=new WeakMap();
function templateRows(){
 if(!desk)return [];
 const language=languageCode(),cached=shelfTemplates.get(desk);
 if(cached?.language===language)return cached.rows;
 const outfits=desk.looks.presets.map((x,i)=>({kind:'look',id:x.id,title:itemName(x),name:x.name,who:portraitActor(i),x}));
 const guns=desk.guns.presets.map(x=>({kind:'guns',id:x.id,title:itemName(x),name:x.name,x}));
 const cars=desk.cars.items.flatMap(car=>car.variants.map(x=>({kind:'car',id:car.id+'_'+x.key,title:itemName(x),name:car.name,car,x})));
 const rows=[...outfits,...guns,...cars];
 shelfTemplates.set(desk,{language,rows});
 return rows;
}
function templateImage(row){
 if(row.kind==='car')return gallery('cars',row.car.id,'car');
 if(row.kind==='guns'){
  const gun=row.x.weapons.map(a=>findGun(a.id)).find(a=>a?.group==='Long Guns')||findGun(row.x.weapons[0].id);
  return gallery('items',gun.id,'gear');
 }
 // Show the actual pieces while portraits load or if a model is unavailable.
 // Use the actor that will appear first when the preset opens.
 const {index}=wardrobe(row.who);
 const parts=row.x[row.who.toLowerCase()].map(id=>index.get(id)).filter(Boolean);
 const swatches=requiredClothes.map(group=>parts.find(p=>p.group===group)).filter(Boolean).map(piece=>{
  const tone=garmentTone(piece);
  return '<i'+(tone?' style="--cloth:#'+tone+'"':'')+'>'+icon(groupGlyph(piece.group))+'</i>';
 }).join('');
 return '<span class="sampleLook" aria-hidden="true">'+swatches+'</span>'+
  ['Jason','Lucia'].map(who=>'<span class="lookStrip model'+who+'" data-look="'+esc(row.id)+'" data-actor="'+who+'" aria-hidden="true"></span>').join('');
}
function templateCards(query){
 const grid=$('#cards');
 grid.className='templateGrid';
 if(!desk){
  grid.innerHTML=deskError?'<div class="empty">'+esc(deskError)+btn('retryCatalog',t('Retry'),'refresh')+'</div>':'<div class="empty"><i class="spinner"></i>'+esc(t('Reading the game catalogs…'))+'</div>';
  return;
 }
 const terms=catalogueWords(query);
 const matches=(kind,...words)=>{
  if(filter&&categories[filter]!==kind)return false;
  if(!terms.length)return true;
  const text=catalogueText([...words,typeName({type:kind})].join(' '));
  return terms.every(term=>text.includes(term));
 };
 const list=presetGroup?[]:templateRows().filter(row=>matches(row.kind,row.title,row.name,row.id,row.kind==='look'?'Jason Lucia':''));
 const personal=localPresets().filter(p=>(!presetGroup||groupOfPreset(p)===presetGroup)&&matches(p.kind,p.title,groupOfPreset(p),p.kind==='look'?p.who:p.kind==='car'?carName(p.car):gearName(p.weapons[0].id)));
 const html=(personal.length?'<section class="templateGroup"><h3>'+esc(t('My presets'))+'<small>'+personal.length+'</small></h3>'+preselCards(personal)+'</section>':'')+['look','guns','car'].map(kind=>{
  const entries=list.filter(row=>row.kind===kind);
  if(!entries.length)return '';
  const label=typeName({type:kind});
  return '<section class="templateGroup"><h3>'+esc(label)+'<small>'+entries.length+'</small></h3><div class="templateShelf">'+entries.map(row=>{
   const note=kind==='look'?'Jason & Lucia':kind==='car'?row.car.name:mangoCount(row.x.weapons.length,'weapon');
   return '<button class="templateCard '+kind+' '+esc(row.id)+'" data-act="openDesk:'+kind+'-'+esc(row.id)+'" title="'+esc(row.title)+'">'+templateImage(row)+
    '<span class="templateTitle"><b>'+esc(row.title)+'</b><small>'+esc(note)+'</small></span>'+icon('next')+'</button>';
  }).join('')+'</div></section>';
 }).join('')||empty(t('No matches'));
 if(grid._content===html)return;
 grid._content=html;
 // Templates are immutable for this catalogue. A narrower query can keep the
 // existing portraits and gallery images instead of decoding them again.
 const existing=new Map([...grid.querySelectorAll('.templateCard')].map(card=>[card.dataset.act,card]));
 const template=document.createElement('template');
 template.innerHTML=html;
 for(const card of template.content.querySelectorAll('.templateCard')){
  const old=existing.get(card.dataset.act);
  if(old)card.replaceWith(old);
 }
 grid.replaceChildren(template.content);
 showPortraits();
}
function workshop(){
 if(studioTab==='desk')return deskPage();
 const templates=studioTab==='templates',mine=studioTab==='mine';
 if(templates)requestTemplates();
 const tabs=[['templates',t('Presets')],['mine',t('My creations')],['installed',t('Installed packs')]];
 const resume=draft||drafts.length||localStorage.getItem(draftStore())?.length>2;
 const actions=button('refresh',t('Refresh'),'icon','refresh')+button('pastePack',t('Paste file'),'icon','paste')+btn('import',t('Import .mango'),'download')+
  (resume?btn('openDesk',t('Continue'),'pin','outline'):'')+btn('openDesk:new',t('New pack'),'plus','primary');
 const head=title(t('Workshop'),'',actions);
 const banner=templates?createStrip():'';
 const bar=tabs.map(([key,label])=>'<button data-act="tab:'+key+'" aria-pressed="'+(studioTab===key)+'">'+esc(label)+'<small>'+(key==='templates'?(desk?templateRows().length+localPresets().length:'…'):key==='mine'&&!saves?'…':tabRows(key).length)+'</small></button>').join('');
 const tools='<div class="controls"><div class="field">'+icon('search')+'<input type="search" id="query" maxlength="70" placeholder="'+t('Search','Rechercher')+'" aria-label="'+t('Search','Rechercher')+'" value="'+esc(q)+'" aria-keyshortcuts="Control+f" aria-controls="cards"></div>'+(templates?'':choice('filter',t('Filter','Filtrer'),categoryLabels(),filter,'filter'))+'</div>';
 const filters=templates?'<div class="kindFilters">'+[0,1,3,2].map(i=>'<button data-act="kindFilter:'+i+'" aria-pressed="'+(i===filter)+'">'+esc(categoryLabels()[i])+'</button>').join('')+folderBar()+'</div>':'';
 return '<div class="studio">'+head+banner+'<div class="toolbar"><div class="shelfTabs">'+bar+'</div>'+tools+'</div>'+filters+
 (studioTab==='installed'?'<div class="workHint">'+icon('info')+fromFile()+'</div>':'')+(mine&&readError?note(readError):'')+'<div class="grid" id="cards"></div></div>';
}
function installedKits(){
 if(studioTab!=='installed'||!state.kits?.length)return [];
 const items=new Map(tabRows('installed').map(x=>[x.pack.id,x.pack]));
 return state.kits.map(k=>({...k,installed:true,equippable:true,children:k.items.map(id=>items.get(id))}))
  .filter(k=>k.children.every(Boolean));
}
function kitRows(query){
 return installedKits().filter(k=>
  (!filter||k.children.some(p=>p.type===categories[filter]))&&
  smartMatches([k.title,k.author,...k.children.flatMap(p=>[p.title,packDetail(p),...(p.items||[])])].join(' '),query)
 ).map(k=>'<button class="installedKit" data-act="viewKit:'+esc(k.id)+'"><span class="kitStack">'+icon('layers')+'</span>'+
  '<span class="kitLabel"><b>'+esc(k.title)+'</b><small>'+esc(mangoCount(k.children.length,'preset'))+'</small></span>'+
  '<span class="kitItems">'+k.children.map(p=>'<span>'+icon(p.type==='guns'?'gear':p.type==='look'?'outfit':'car')+
   esc(p.type==='guns'?mangoCount(p.count,'weapon'):p.type==='look'?p.character||typeName(p):p.model||typeName(p))+'</span>').join('')+'</span>'+
  icon('next')+'</button>').join('');
}
// A creation belongs to the game. The X in the pack only edits a draft.
function creationTrash(row){
 const mine=row.source==='saved';
 if(mine?!row.ticket:!row.pack.local||!row.pack.removable)return '';
 const label=mine?t('Delete creation'):t('Remove from Workshop');
 return button((mine?'deleteSaved:':'remove:')+esc(row.key),label+' · '+row.pack.title,'icon creationTrash','trash');
}
function askDeleteSave(key){
 const item=saves?.find(x=>x.key===key);
 if(!item?.ticket||page!=='workshop')return;
 const category=item.favorite?t('Favorite vehicle'):typeName(item.pack);
 const duplicate=item.copies>1?'<p>'+esc(t('Only this copy will be removed.'))+'</p>':'';
 activeId=-1;
 show('<div class="dialogBody deleteSave"><h2>'+esc(t('Delete creation?'))+'</h2>'+
  '<div class="deletionTarget">'+icon('trash')+'<span><small>'+esc(category)+'</small><b>'+esc(item.pack.title)+'</b></span></div>'+
  '<p>'+esc(t('This removes the save from Mango Menu and your drafts. Exported files stay unchanged.'))+'</p>'+duplicate+
  '<div class="between">'+btn('dismiss',t('Cancel'))+btn('eraseSaved:'+esc(item.ticket),t('Delete creation'),'trash','outline deleteConfirm')+'</div></div>');
 modal.querySelector('.deleteSave [data-act=dismiss]').focus({preventScroll:true});
}
function deleteSaved(ticket){
 if(page!=='workshop'||!modal.open||!modal.querySelector('.deleteConfirm')||
    modal.querySelector('.deleteConfirm').dataset.act!=='eraseSaved:'+ticket)return;
 const item=saves?.find(x=>x.ticket===ticket);
 dismiss();
 if(!item){msg(t('This save changed. Refresh and try again.'),true);return;}
 send('deleteCreation',{id:item.key,ticket});
}
function detachCreation(source,id){
 // Make drafts exportable even if this item was added in an earlier session.
 const prune=x=>{
  if(!Array.isArray(x?.[source])||!x[source].includes(id))return false;
  x[source]=x[source].filter(key=>key!==id);
  return true;
 };
 prune(draft);prune(basket);prune(undoKit);
 pruneStudioHistory(prune);
 const key=draftStore(),stored=readLocal(key);
 let changed=false;
 for(const entry of stored){
  if(!prune(entry))continue;
  const previous=entry.revision;
  entry.revision=crypto.randomUUID();
  if(draft&&draft.key===entry.key&&draft.revision===previous)draft.revision=entry.revision;
  changed=true;
 }
 if(changed&&!putLocal(key,stored))return false;
 readDrafts();
 return true;
}
document.addEventListener('keydown',e=>{
 if(e.key!=='Delete'||e.repeat||e.defaultPrevented||e.isComposing||e.altKey||e.ctrlKey||e.shiftKey||e.metaKey||
    page!=='workshop'||modal.open||!$('#opening').hidden)return;
 const card=e.target.closest('.creationPick,.shareCard');
 const trash=card?.querySelector('.creationTrash');
 if(trash&&e.target.closest('button')){e.preventDefault();trash.click();}
});
function workshopCards(){
 globalThis.workshopMotion?.begin();
 const mine=studioTab==='mine', list=tabRows(studioTab), query=q.trim().toLowerCase();
 if(studioTab==='templates'){templateCards(query);return;}
 $('#cards').innerHTML=kitRows(query)+list.map(row=>{
  const {key,pack:p}=row;
  const detail=packDetail(p);
  if(filter&&categories[filter]!==p.type||query&&!smartMatches([p.title,p.type,p.author,p.description,detail,typeName(p),...(p.items||[]).map(mangoLabel)].join(' '),query))return '';
  const share=btn('share:'+key,t('Share','Partager'),'share',mine?'primary':'outline');
  const op=p.installed||mine?share:btn('install:'+p.id,t('Install','Installer'),'download','primary');
  const credit=mine?t('Saved in game','Enregistré en jeu'):p.author;
  const desc=mine||['guns','car','look','scene'].includes(p.type)?detail:(p.description||detail);
  const info=mine?creationTrash({...row,source:'saved'}):p.removable&&studioTab==='installed'?button('remove:'+p.id,t('Remove from Workshop','Retirer du Workshop'),'icon','trash'):'';
  return '<article class="shareCard">'+packArt(p)+'<div class="shareInfo"><h3 title="'+esc(p.title)+'">'+esc(p.title)+'</h3><p title="'+esc(desc)+'">'+esc(desc)+'</p><div class="between"><span>'+icon(mine?'profiles':'profiles2')+'<small>'+esc(credit)+'</small></span><div class="row">'+info+op+'</div></div></div></article>';
 }).join('')||(filter||query?empty(t('No matches','Aucun résultat')):mine&&!saves?'<div class="empty">'+t('Reading saves…','Lecture des créations…')+'</div>':
 '<div class="empty noSaves">'+icon(mine?'profiles':'workshop')+'<h3>'+(mine?t('No saved creations yet','Aucune création pour le moment'):t('No packs installed','Aucun pack installé'))+'</h3><p>'+(mine?t('Save an outfit, vehicle, loadout, scene or custom theme in F11.','Sauvegarde une tenue, un véhicule, un équipement, une scène ou un thème dans F11.'):t('Import .mango'))+'</p>'+btn('openDesk',t('Open Pack Studio'),'workshop','outline')+'</div>');
}
function sharePanel(key){
 const item=tabRows(studioTab).find(x=>x.key===key);
 if(!item)return;
 const p=item.pack,mine=studioTab==='mine';
 activeId=-1;shareItem={key,mine};importItem=null;
 const field=(id,label,max,value,hint='')=>'<label class="packField">'+label+'<input type="text" autocomplete="off" spellcheck="false" maxlength="'+max+'" id="'+id+'" placeholder="'+esc(hint)+'" value="'+esc(value)+'"></label>';
 const edit=field('packTitle',t('Name','Nom'),80,p.title)+field('packCreator',t('Creator','Créateur'),80,localStorage.creator||'',t('Optional nickname','Pseudo facultatif'))+
 field('packNote',t('Description','Description'),168,'',t('Optional note for the recipient','Note facultative pour le destinataire'));
 const read='<p class="byline">'+esc(p.title)+' · '+esc(p.author)+'</p><p>'+esc(p.description)+'</p>';
 show('<div class="sharePanel">'+packArt(p)+'<div class="dialogBody"><h2>'+t('Share creation','Partager la création')+'</h2><p class="packStats">'+esc(packDetail(p))+'</p>'+(mine?edit:read)+contents(p)+
 '<div class="shareNotice">'+icon('info')+t('Copy the .mango file to paste it into a chat, or save it on your PC.','Copie le fichier .mango pour le coller dans une discussion ou enregistre-le sur ton PC.')+'</div>'+
 '<p class="packError" role="alert"></p><div class="row foot">'+btn('savePack',t('Save file','Enregistrer'),'download')+btn('copyPack',t('Copy file','Copier le fichier'),'copyFile','primary')+'</div></div></div>');
 if(mine)$('#packTitle').focus({preventScroll:true});
}
function savePack(copy){
 if(!shareItem)return;
 const {key:id,mine}=shareItem;
 const payload={id,mine,copy};
 if(mine){
  for(const [key,input,max] of [['title','#packTitle',80],['author','#packCreator',80],['description','#packNote',168]]){
   const el=$(input),v=el.value.trim();
   let err='';
   if(key==='title'&&!v)err=t('Enter a name.','Donne un nom à ta création.');
   else if(/[\x00-\x1f|]/.test(v)||/^[#;]/.test(v))err=t('Remove special characters.','Retire les caractères spéciaux.');
   else if(new TextEncoder().encode(v).length>max)err=t('Shorten this field.','Raccourcis ce champ.');
   if(err){$('.packError').textContent=err;el.focus();return;}
   payload[key]=v;
  }
 }
 $('.packError').textContent='';send('export',payload);
}
function reviewPack(p,token){
 activeId=-1;shareItem=null;importItem={token,id:p.id};
 const exists=p.installed||state.packs.some(x=>x.installed&&p.id===x.id);
 const look=p.type==='look'?mangoLookText(p.character):'';
 show('<div class="sharePanel">'+packArt(p)+'<div class="dialogBody"><h2>'+esc(p.title)+'</h2><p class="packStats">'+esc(packDetail(p))+'</p><p class="byline">'+icon('profiles2')+esc(p.author)+'</p>'+
 (p.description?'<p>'+esc(p.description)+'</p>':'')+
 contents(p)+'<div class="direction"><b>'+(exists?t('Already installed','Déjà installé'):t('Use it in game','Utilisation en jeu'))+'</b><p>'+fromFile()+'</p>'+(look?'<p>'+esc(look)+'</p>':'')+'</div>'+
 '<div class="row foot">'+btn('dismiss',exists?t('Close','Fermer'):t('Cancel','Annuler'))+(!exists?btn('acceptPack',t('Add to Workshop','Ajouter au Workshop'),'download','primary'):'')+'</div></div></div>');
}
function switchShelf(key){
 const back=studioTab==='desk'&&shelfPosition?.tab===key?shelfPosition:null;
 shelfPosition=null;
 studioTab=key;q=back?.q||'';filter=back?.filter||0;render();
 $('#content').scrollTop=back?.scroll||0;
 if(back?.act)$('#content [data-act="'+CSS.escape(back.act)+'"]')?.focus({preventScroll:true});
}
function studioClick(action,id){
 switch(action){
  case 'clear':
   if(page!=='workshop')return false;
   q=presetGroup='';filter=0;render();$('#query')?.focus();break;
  case 'tab':switchShelf(id);break;
  case 'retryCatalog':deskError='';requestTemplates();render();break;
  case 'deleteSaved':askDeleteSave(id);break;
  case 'eraseSaved':deleteSaved(id);break;
  case 'share':sharePanel(id);break;
  case 'viewKit':{
   const group=installedKits().find(k=>k.id===id);
   if(group)reviewCollection(group,null,false,true);
   break;
  }
  case 'equipInstalled':if(window.mangoOverlay&&importItem?.id===id)send('equipInstalled',{id});break;
  case 'savePack':case 'copyPack':savePack(action==='copyPack');break;
  case 'acceptPack':if(importItem)send('confirmImport',importItem);break;
  case 'introEnabled':localStorage.opening=localStorage.opening==='off'?'on':'off';render();break;
  case 'introSound':localStorage.introSound=localStorage.introSound==='off'?'on':'off';render();break;
  case 'replay':startIntro(true);break;
  default:return false;
 }
 return true;
}
function studioResponse(d){
 if(d.error&&modal.open&&$('.packError')){$('.packError').textContent=mangoLabel(d.error);return true;}
 if(d.done==='deleteCreation'||(d.done==='remove'&&d.id)){
  if(d.session!==meta?.generation)return true;
  const mine=d.done==='deleteCreation';
  if(mine&&saves)saves=saves.filter(x=>x.ticket!==d.ticket);
  const stillInstalled=!mine&&state.packs.some(p=>p.installed&&p.id===d.id);
  const ok=stillInstalled||detachCreation(mine?'saved':'installed',d.id);
  if(page==='workshop')render();
  if(ok)msg(mine?t('Creation deleted'):t('Pack removed'));
  return true;
 }
 if(d.creations||d.incoming){
  if(page==='workshop'&&meta?.generation===d.session){
   if(d.creations){saves=d.creations;readError=mangoLabel(d.creationError||'');if(studioTab!=='desk'||deskSection==='saved')render();}
   else if(d.incoming.type==='bundle'||d.created)reviewCollection(d.incoming,d.token,!!d.created);
   else reviewPack(d.incoming,d.token);
  }
  return true;
 }
 if(d.done==='exported'||d.done==='copiedPack'){
  if(shareItem?.mine&&$('#packCreator'))localStorage.creator=$('#packCreator').value.trim();
  if(modal.open)dismiss();
  msg(d.done==='exported'?t('File saved','Fichier enregistré'):t('File copied. Paste it with Ctrl + V.','Fichier copié. Colle-le avec Ctrl + V.'));
  return true;
 }
 if(d.done==='confirmImport'){
  if(modal.open)dismiss();
  switchShelf('installed');msg(t('Added to Workshop','Ajouté au Workshop'));return true;
 }
 return false;
}
modal.addEventListener('close',()=>{shareItem=importItem=null;});
document.addEventListener('keydown',e=>{
 if(e.ctrlKey&&!e.altKey&&!e.shiftKey&&e.key.toLowerCase()==='v'&&!e.repeat&&page==='workshop'&&!modal.open&&!e.target.closest('input,textarea,[contenteditable]')&&$('#opening').hidden){
  e.preventDefault();send('pastePack');
 }
});

// The same four beats as the in-game mark. Start the audio only once WebView
// can paint the logo. Scanning the installation runs independently underneath.
function openingSettings(){
 const enabled=localStorage.opening!=='off',audio=localStorage.introSound!=='off';
 const intro=t('Opening animation','Animation d’ouverture'),sound=t('Signature sound','Son signature');
 return line(intro,t('Play when Mango Manager opens.','À l’ouverture de Mango Manager.'),'<div class="row">'+btn('replay',t('Replay','Rejouer'),'play')+sw('introEnabled',intro,enabled)+'</div>')+
 line(sound,t('Play the Mango sound with the animation.','Jouer le son de Mango avec l’animation.'),sw('introSound',sound,audio));
}
const opening=$('#opening');
let introTicket=0,introTimer,oldFocus;
function endIntro(skip){
 if(opening.hidden)return;
 ++introTicket;clearTimeout(introTimer);
 opening.hidden=true;opening.classList.remove('go');
 if(skip)send('sound',{on:false});
 if(oldFocus?.isConnected)oldFocus.focus({preventScroll:true});
 oldFocus=null;
}
async function startIntro(replay){
 const reduced=globalThis.mangoMotion.matches;
 if(!replay&&(localStorage.opening==='off'||reduced)){opening.hidden=true;return;}
 const ticket=++introTicket;
 oldFocus=document.activeElement;
 opening.hidden=false;
 $('#skipIntro').innerHTML=t('Skip','Passer')+' <kbd>Esc</kbd>';
 $('#skipIntro').focus({preventScroll:true});
 introTimer=setTimeout(()=>endIntro(true),6000);
 const frame=()=>new Promise(resolve=>requestAnimationFrame(resolve));
 try{
  await Promise.race([Promise.all([$('.fruit img').decode(),document.fonts.ready]),new Promise(resolve=>setTimeout(resolve,450))]);
 }catch{}
 await frame();await frame();
 if(ticket!==introTicket)return;
 const rect=$('.brand img').getBoundingClientRect();
 const fruit=$('.fruit').getBoundingClientRect();
 opening.style.setProperty('--homeX',(rect.x+rect.width/2-innerWidth/2)+'px');
 opening.style.setProperty('--homeY',(rect.y+rect.height/2-innerHeight/2)+'px');
 opening.style.setProperty('--homeS',rect.height/fruit.height);
 opening.style.setProperty('--slide',(fruit.x+fruit.width/2-innerWidth/2)+'px');
 opening.classList.add('go');
 if(localStorage.introSound!=='off')send('sound',{on:true});
 clearTimeout(introTimer);introTimer=setTimeout(()=>endIntro(false),4280);
}
$('.glints').innerHTML=Array.from({length:24},(_,i)=>'<i style="--spin:'+i*15+'deg;--reach:'+(14+((i*33)%17))+'vmin;--wait:'+(100+(i%6)*29)+'ms"></i>').join('');
opening.addEventListener('click',()=>endIntro(true));
document.addEventListener('keydown',e=>{
 if(opening.hidden)return;
 if(e.altKey&&e.key==='F4')return;
 e.preventDefault();e.stopImmediatePropagation();
 if(['Escape','Enter',' '].includes(e.key))endIntro(true);
},true);
if(window.mangoOverlay)endIntro(true);else startIntro(false);
window.addEventListener('DOMContentLoaded',()=>send('ready'),{once:true});
