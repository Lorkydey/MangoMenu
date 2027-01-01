'use strict';

// The fitting room is a local draft per character. Only an explicit overlay
// action may send a request to the current game. No changes to .mango packs.
const fitting=(()=>{
 const shapes={
 "B": {
  "Chest": [
   [ "chest_fat", "Chest Fat", -100],
   [ "chest_muscle", "Chest Muscle", -100],
   [ "breast_size", "Breast Size", -50],
   [ "breast_height", "Breast Height", -50],
   [ "breast_spacing", "Breast Spacing", -50],
   [ "breast_round", "Breast Roundness", -50],
   [ "cleavage", "Cleavage", -50],
   [ "chest_height", "Chest Height", -50]
  ],
  "Belly & Waist": [
   [ "belly_fat", "Belly Fat", -100],
   [ "belly_muscle", "Belly Muscle", -100],
   [ "belly_round", "Belly Roundness", -50],
   [ "love_handles", "Love Handles", -100],
   [ "love_handles_muscle", "Love Handles Muscle", -100]
  ],
  "Hips & Butt": [
   [ "hip_fat", "Hip Fat", -100],
   [ "hip_muscle", "Hip Muscle", -100],
   [ "hip_width", "Hip Width", -50],
   [ "hip_height", "Hip Height", -50],
   [ "butt_fat", "Butt Fat", -100],
   [ "butt_muscle", "Butt Muscle", -100],
   [ "butt_size", "Butt Size", -50]
  ],
  "Legs": [
   [ "thigh_fat", "Thigh Fat", -100],
   [ "thigh_muscle", "Thigh Muscle", -100],
   [ "calf_fat", "Calf Fat", -100],
   [ "calf_muscle", "Calf Muscle", -100]
  ],
  "Arms & Shoulders": [
   [ "shoulder_fat", "Shoulder Fat", -100],
   [ "shoulder_muscle", "Shoulder Muscle", -100],
   [ "upper_arm_fat", "Upper Arm Fat", -100],
   [ "upper_arm_muscle", "Upper Arm Muscle", -100],
   [ "biceps", "Biceps", -100],
   [ "triceps", "Triceps", -100],
   [ "forearm_fat", "Forearm Fat", -100],
   [ "forearm_muscle", "Forearm Muscle", -100]
  ],
  "Back & Neck": [
   [ "back_fat", "Back Fat", -100],
   [ "back_muscle", "Back Muscle", -100],
   [ "neck_fat", "Neck Fat", -100],
   [ "neck_muscle", "Neck Muscle", -100]
  ]
 },
 "F": {
  "Head": [
   [ "head_w", "Head Width", -100],
   [ "head_h", "Head Height", -100],
   [ "head_d", "Head Depth", -100],
   [ "occ", "Back of the Head", -100]
  ],
  "Jaw & Chin": [
   [ "jaw_s", "Jaw Size", -100],
   [ "jaw_w", "Jaw Width", -100],
   [ "jaw_f", "Jaw Forward", -100],
   [ "jaw_u", "Jaw Height", -100],
   [ "chin_s", "Chin Size", -100],
   [ "chin_w", "Chin Width", -100],
   [ "chin_f", "Chin Forward", -100],
   [ "chin_u", "Chin Height", -100]
  ],
  "Cheeks": [
   [ "cheek_s", "Cheek Fullness", -100],
   [ "cheek_o", "Cheeks Out", -100],
   [ "cheek_u", "Cheek Height", -100]
  ],
  "Eyes": [
   [ "eye_s", "Eye Size", -100],
   [ "eye_o", "Eye Spacing", -100],
   [ "eye_u", "Eye Height", -100],
   [ "eye_f", "Eye Depth", -100],
   [ "iris_s", "Iris Size", -100],
   [ "pupil_s", "Pupil Size", -100]
  ],
  "Ears": [
   [ "ear_s", "Ear Size", -100],
   [ "ear_o", "Ears Out", -100],
   [ "ear_u", "Ear Height", -100],
   [ "ear_lobe", "Earlobe Size", -100],
   [ "ear_top_u", "Ear Tips Height", -100],
   [ "ear_top_o", "Ear Tips Out", -100]
  ],
  "Teeth & Neck": [
   [ "teeth_s", "Teeth Size", -100],
   [ "throat", "Throat", -100],
   [ "neck_w", "Neck Sides", -100]
  ]
 }
};
 const options={
  idle:['Default','Arms crossed','Check map','Cheer','Exhausted','Hip-hop'],
  mood:['Default','Cheerful','Stern','Surprised','Tired']
 };
 const tools={
  models:['3D Model','layers','Preview in game'],
  F:['Face Studio','face','Head, jaw, cheeks, eyes, ears and neck.'],
  B:['Body Studio','studioBody','Adjust muscle, fat and shape by region.'],
  idle:['Idle Animation','player','Stand still for five seconds. Move to stop.'],
  mood:['Emotion Editor','studioExpression','Expression only. Your face shape stays unchanged.'],
  ink:['Tattoo Studio','studioInk','Preview Camera'],
  hair:['Hair Studio','studioScissors','Browse cuts by length. Select a style to wear it.']
 };
 const salon=['Hairstyles','Hair Color','Facial Hair','Facial Hair Color'];
 const storageKey=who=>'mango.fitting.1.'+who;
 const blank=()=>({B:{},F:{},idle:0,mood:0,seconds:0});
 function load(who){
  const out=blank();
  try{
   const data=JSON.parse(localStorage.getItem(storageKey(who)));
   if(!data)return out;
   for(const [k,list] of Object.entries(options))if(Number.isInteger(data[k])&&list[data[k]])out[k]=data[k];
   if(Number.isInteger(data.seconds)&&data.seconds>=0&&data.seconds<=300)out.seconds=data.seconds;
   for(const k of ['B','F'])for(const [field,,min] of Object.values(shapes[k]).flat()){
    const n=data[k]?.[field];
    if(Number.isInteger(n)&&n>=min&&n<=(k==='B'?150:100))out[k][field]=n;
   }
  }catch{}
  return out;
 }
 let area='',region=0,model='',data=blank();
 function state(who=draft.who){
  if(model!==who){model=who;data=load(who);}
  return data;
 }
 const current=()=>deskSection==='look'&&lookFold==='studio'&&!lookPick&&!smartActive();
 function save(){
  try{localStorage.setItem(storageKey(model),JSON.stringify(data));}catch{msg(t('Could not save this draft locally.'),true);}
  rig.fitDirty=true;wakeStage();
 }
 function nav(key,title,detail,ico){
  return '<button class="studioLink" data-act="'+key+'">'+icon(ico)+'<span><b>'+esc(title)+'</b>'+
   (detail?'<small>'+esc(detail)+'</small>':'')+'</span>'+icon('next')+'</button>';
 }
 const edited=k=>Object.keys(data[k]).length;
 const active=()=>area==='F'||area==='B';
 const control=(name,idx,title,value)=>'<button data-act="'+name+':'+idx+'" aria-pressed="'+(idx===value)+'">'+esc(title)+'</button>';
 function range(field,label,min,max,value,changed){
  return '<label class="studioScale" style="--pct:'+100*(value-min)/(max-min)+'%"><span>'+esc(t(label))+'</span><output>'+(field==='seconds'?(value?value+' s':esc(t('Hold'))):value)+'</output>'+
    '<input type="range" min="'+min+'" max="'+max+'" step="1" value="'+value+'" data-shape="'+field+'" aria-label="'+esc(t(label))+'"></label>';
 }
 const toolName=id=>studioWord(({F:'face',B:'build',hair:'cut',ink:'tattoos',idle:'pose',mood:'expression',models:'models'})[id]);
 function toolRow(id){
  const [,ico,hint]=tools[id];
  const count=shapes[id]?edited(id):0;
  const detail=options[id]?t(options[id][data[id]]):
   id==='ink'?mangoCount(deskItems().filter(x=>x.group==='Tattoos').length,'piece'):'';
  return '<button class="studioLink" data-act="fitView:'+id+'" title="'+esc(t(hint))+'">'+icon(ico)+
   '<b>'+esc(toolName(id))+'</b>'+
   (count?'<span class="changedCount">'+count+'</span>':detail?'<small>'+esc(detail)+'</small>':'')+icon('next')+'</button>';
 }
 function toolGroup(label,ids){
  return '<h3>'+esc(studioWord(label))+'</h3>'+ids.map(toolRow).join('');
 }
 function panel(){
  state();
  if(!area)return '<section class="studioList studioGrid">'+
   toolGroup('appearance',['F','B','hair','ink','models'])+toolGroup('attitude',['idle','mood'])+'</section>';
  let result='<section class="studioList"><div class="studioCrumb">'+btn('fitView:',toolName(area),'prev','ghost')+
    (active()||options[area]?button('fitReset',t('Reset selection'),'icon','backup'):'')+'</div>';
  if(area==='models')result+=modelPicker.panel();
  else if(active()){
   const titles=Object.keys(shapes[area]);
   result+='<div class="studioPills">'+titles.map((title,i)=>control('fitRegion',i,t(title),region)).join('')+'</div>';
   for(const [key,label,min] of shapes[area][titles[region]])result+=range(key,label,min,area==='F'?100:150,data[area][key]??0,Object.hasOwn(data[area],key));
  }else if(options[area]){
   const mood=area==='mood';
   result+='<p>'+esc(t(tools[area][2]))+'</p><div class="studioPills poses'+(mood?' expressions':'')+'">'+options[area].map((s,i)=>
    mood?'<button data-act="fitOption:'+i+'" aria-pressed="'+(i===data.mood)+'"><span data-emotion="'+i+'">'+icon('face')+'</span>'+esc(t(s))+'</button>':
    control('fitOption',i,t(s),data[area])).join('')+'</div>';
   if(mood)requestAnimationFrame(moodPortraits);
   if(area==='mood'&&data.mood)result+=range('seconds','Duration',0,300,data.seconds,true)+'<p>'+esc(t('Zero holds the expression until you change it.'))+'</p>';
   result+='<div class="studioSet">'+Object.keys(options).map(k=>'<div><small>'+esc(t(tools[k][0]))+'</small><b>'+esc(t(options[k][data[k]]))+'</b></div>').join('')+'</div>';
  }else{
   const groups=area==='ink'?['Tattoos']:salon;
   for(const group of groups){
    const count=deskItems().filter(x=>x.group===group).length;
    if(count)result+=nav('chooseGroup:'+esc(group),groupLabel(group),mangoCount(count,'piece'),groupGlyph(group));
   }
   if(area==='hair')result+='<p>'+esc(t(tools.hair[2]))+'</p>';
  }
  return result+'</section>';
 }
 function foot(){
  if(!area)return '';
  const overlay=window.mangoOverlay;
  if(!overlay)return '<div class="studioNote">'+icon('pad')+esc(t('Open Manager from F11 to apply.'))+'</div>';
  if(window.mangoActor&&window.mangoActor!==model)return '<div class="studioNote">'+icon('player')+esc(mangoLookText(model))+'</div>';
  if(area==='models')return modelPicker.foot();
  const view=area==='hair'||area==='ink';
  return '<div class="studioConfirm">'+(active()?'<small>'+esc(t('Only edited sliders will change.'))+'</small>':'')+
   '<button class="primary" data-act="fitApply" '+(active()&&!edited(area)?'disabled':'')+'>'+esc(view?t('Preview in game'):t('Apply in game'))+icon('next')+'</button></div>';
 }
 function selection(){
  const s=state(),who=model==='Lucia'?1:0;
  if(active())return edited(area)?who+' '+area+' '+Object.entries(s[area]).map(([k,v])=>k+'='+v).join(' '):'';
  // Apply just the tool on screen. Changing the idle pose must not replay a timed expression.
  if(area==='idle')return who+' I '+s.idle;
  if(area==='mood')return [who,'E',s.mood,s.mood?s.seconds:0].join(' ');
  return '';
 }
 function update(){
  manifest();$('#manifest').scrollTop=0;rig.fitDirty=true;wakeStage();
 }
 function move(){
  stageInspect(area==='F'||area==='hair'||area==='mood'?'Hairstyles':area==='B'?['Tops','Tops','Bottoms','Bottoms','Tops','Tops'][region]:'');
 }
 function salonApply(){
  if(!window.mangoOverlay||(window.mangoActor&&window.mangoActor!==draft.who)||deskSection!=='look'||![...salon,'Tattoos'].includes(lookPick))return '';
  const row=draft.clothes.map(findClothes).find(g=>g?.group===lookPick);
  return row?'<div class="wearNow">'+btn('fitWear:'+row.id,t('Apply in game'),'next','ghost')+'</div>':'';
 }
 function command(key,id){
  if(key==='fold'||(key==='who'&&id!==draft.who)){
   area='';region=0;
  }
  if(!key.startsWith('fit')||deskSection!=='look')return false;
  if(key==='fitWear'){
   if(window.mangoOverlay&&(!window.mangoActor||window.mangoActor===draft.who)&&/^[a-f0-9]{8}$/i.test(id)&&draft.clothes.includes(id)&&[...salon,'Tattoos'].includes(lookPick)&&findClothes(id)?.group===lookPick)
    send('studioApply',{selection:(draft.who==='Lucia'?1:0)+' W '+id.toUpperCase()});
   return true;
  }
  if(!current())return false;
  state();
  if(area==='models'&&modelPicker.command(key,id))return true;
  switch(key){
   case 'fitView':{
    const previous=area;
    area=Object.hasOwn(tools,id)?id:'';region=0;update();move();
    const target=$('#manifest [data-act="fitView:'+(area?'':previous)+'"]');
    target?.focus?.({preventScroll:true});
    if(!area)target?.scrollIntoView?.({block:'nearest'});
    break;
   }
   case 'fitRegion':
    if(active()&&Object.values(shapes[area])[+id]){region=+id;update();move();}
    break;
   case 'fitOption':
    if(options[area]?.[+id]){data[area]=+id;save();update();move();}
    break;
   case 'fitReset':
    if(active())for(const k of Object.keys(data[area]))data[area][k]=0;
    else if(options[area]){data[area]=0;if(area==='mood')data.seconds=0;}
    save();update();break;
   case 'fitApply':
    if(area==='models')return true;
    if(!window.mangoOverlay||(window.mangoActor&&window.mangoActor!==model))return true;
    if(area==='ink'||area==='hair')send('studioViewer',{id:(area==='hair'?2:0)+(model==='Lucia'?1:0)});
    else if(selection())send('studioApply',{selection:selection()});
    break;
   default:return false;
  }
  return true;
 }
 function slide(el){
  const field=el.dataset.shape;
  if(!field||!current())return;
  const value=Number(el.value);
  if(!Number.isInteger(value)||value<+el.min||value>+el.max)return;
  state();
  if(field==='seconds'&&area==='mood')data.seconds=value;
  else if(active()&&Object.values(shapes[area])[region].some(v=>v[0]===field))data[area][field]=value;
  else return;
  el.parentElement.style.setProperty('--pct',(100*(value-Number(el.min))/(Number(el.max)-Number(el.min)))+'%');
  el.parentElement.querySelector('output').textContent=field==='seconds'?(value?value+' s':t('Hold')):value;
  const apply=$('[data-act=fitApply]');if(apply)apply.disabled=false;
  rig.fitDirty=true;wakeStage();
 }
 document.addEventListener('input',e=>{if(e.target.dataset?.shape)slide(e.target);else modelPicker.input(e);});
 document.addEventListener('change',e=>{if(e.target.dataset?.shape&&current())save();});
 return {current,panel,foot,command,salonApply,state,selection,load,shapes,options};
})();

const {studioWord,studioCommand,observeStudio,resetStudioHistory,pruneStudioHistory,renderStudioTools,cameraSelection}=(()=>{
 const words={
  appearance:['Appearance','Apparence','Aussehen','Apariencia','Aparência','Внешность','Görünüm','外观'],
  attitude:['Pose & expression','Pose et expression','Haltung & Mimik','Postura y expresión','Postura e expressão','Поза и мимика','Duruş ve ifade','姿势与表情'],
  build:['Physique','Morphologie','Körperbau','Complexión','Físico','Телосложение','Vücut','体型'],
  cut:['Hair','Coiffure','Frisur','Peinado','Cabelo','Причёска','Saç','发型'],
  tattoos:['Tattoos','Tatouages','Tattoos','Tatuajes','Tatuagens','Татуировки','Dövmeler','纹身'],
  pose:['Idle pose','Pose au repos','Ruhepose','Postura en reposo','Pose em repouso','Поза в покое','Duruş','待机姿势'],
  expression:['Expression','Expression','Mimik','Expresión','Expressão','Мимика','Yüz ifadesi','表情'],
  name:['Character Studio','Studio personnage','Charakterstudio','Estudio de personaje','Estúdio de personagem','Студия персонажа','Karakter stüdyosu','角色工作室'],
  undo:['Undo','Annuler','Rückgängig','Deshacer','Desfazer','Отменить','Geri al','撤销'],
  redo:['Redo','Rétablir','Wiederholen','Rehacer','Refazer','Повторить','Yinele','重做'],
  full:['Full body','En pied','Ganzkörper','Cuerpo entero','Corpo inteiro','В полный рост','Tam boy','全身'],
  face:['Face','Visage','Gesicht','Cara','Rosto','Лицо','Yüz','面部'],
  top:['Torso','Buste','Oberkörper','Torso','Tronco','Торс','Gövde','上身'],
  shoes:['Shoes','Chaussures','Schuhe','Calzado','Calçados','Обувь','Ayakkabı','鞋子'],
  compare:['Before / After','Avant / Après','Vorher / Nachher','Antes / Después','Antes / Depois','До / После','Önce / Sonra','前后对比'],
  before:['Before','Avant','Vorher','Antes','Antes','До','Önce','之前'],
  after:['After','Après','Nachher','Después','Depois','После','Sonra','之后'],
  pin:['Set as before','Définir comme avant','Als Vorher festlegen','Fijar como antes','Definir como antes','Запомнить как «До»','Önce olarak ayarla','设为对比基准'],
  pinned:['Reference updated','Référence mise à jour','Referenz aktualisiert','Referencia actualizada','Referência atualizada','Образец обновлён','Referans güncellendi','已更新对比基准'],
  lighting:['Lighting','Éclairage','Licht','Iluminación','Iluminação','Освещение','Aydınlatma','灯光'],
  inside:['Indoor','Intérieur','Innen','Interior','Interior','В помещении','İç mekân','室内'],
  outside:['Outdoor','Extérieur','Draußen','Exterior','Exterior','На улице','Dış mekân','室外'],
  night:['Night','Nuit','Nacht','Noche','Noite','Ночь','Gece','夜晚'],
  models:['3D model','Modèle 3D','3D-Modell','Modelo 3D','Modelo 3D','3D-модель','3B model','3D 模型'],
  preview:['Preview in F11','Aperçu dans F11','Vorschau in F11','Vista previa en F11','Ver em F11','Просмотр в F11','F11’de önizle','在 F11 中预览'],
  restore:['Original appearance','Apparence d’origine','Originalaussehen','Aspecto original','Aparência original','Исходный облик','Orijinal görünüm','原始外观'],
  variation:['Variation','Variante','Variante','Variante','Variante','Вариант','Varyasyon','变体'],
  previewHelp:['Choose a model here. Preview it and confirm in F11.','Choisis un modèle ici. Prévisualise-le et confirme dans F11.','Modell wählen, in F11 ansehen und bestätigen.','Elige un modelo aquí. Revísalo y confirma en F11.','Escolha um modelo aqui. Confira e confirme em F11.','Выберите модель. Просмотр и подтверждение в F11.','Buradan bir model seç. F11’de incele ve onayla.','在此选择模型，在 F11 里预览并确认。'],
  more:['Show more','Voir plus','Mehr anzeigen','Ver más','Ver mais','Показать ещё','Daha fazla','显示更多'],
  story:['Story characters','Personnages de l’histoire','Storyfiguren','Personajes de la historia','Personagens da história','Сюжетные персонажи','Hikâye karakterleri','剧情角色'],
  law:['Police','Police','Polizei','Policía','Polícia','Полиция','Polis','警察'],
  gangs:['Gangs','Gangs','Gangs','Pandillas','Gangues','Банды','Çeteler','帮派'],
  staff:['Workers','Métiers','Berufe','Trabajadores','Trabalhadores','Профессии','Çalışanlar','职业'],
  street:['Pedestrians','Passants','Passanten','Peatones','Pedestres','Прохожие','Yayalar','行人'],
  other:['Missions & others','Missions et autres','Missionen & Sonstige','Misiones y otros','Missões e outros','Миссии и прочее','Görevler ve diğerleri','任务和其他'],
  camera:['Camera','Caméra','Kamera','Cámara','Câmera','Камера','Kamera','镜头']
 };
 const studioWord=key=>words[key][Math.max(0,['en','fr','de','es','pt','ru','tr','zh'].indexOf(languageCode()))];
 const frames={full:'',face:'Hairstyles',top:'Tops',shoes:'Shoes'};
 let last=null;
 const past=[],future=[];
 function resetStudioHistory(){
  last=null;past.length=future.length=0;smartReset();
 }
 // Keep snapshots small. Never put saved files, thumbnails, GPU state or pack
 // identity / revisions on the undo stack. A snapshot is one meaningful edit.
 const capture=()=>{
  const keys=[...Object.keys(blankKit()),'Jason','Lucia'];
  const form=Object.fromEntries(keys.filter(k=>Object.hasOwn(draft,k)).map(k=>[k,draft[k]]));
  const body=structuredClone({form,basket,heldGun,gunSet,focusGun});
  return {key:draft.key,section:deskSection,body,signature:JSON.stringify(body)};
 };
 function historyButtons(){
  const bar=$('#deskHistory');if(!bar)return;
  if(!bar.firstChild){
   bar.innerHTML=button('deskUndo',studioWord('undo')+' (Ctrl+Z)','icon','backup')+
    button('deskRedo',studioWord('redo')+' (Ctrl+Y)','icon','backup');
  }
  bar.firstElementChild.disabled=!past.length||deskPending;
  bar.lastElementChild.disabled=!future.length||deskPending;
 }
 // Removing a file is not a reversible pack edit. Keep unrelated undo steps.
 function pruneStudioHistory(prune){
  const clean=snapshot=>{
   if(!snapshot)return;
   prune(snapshot.body.form);prune(snapshot.body.basket);
   snapshot.signature=JSON.stringify(snapshot.body);
  };
  clean(last);
  for(const stack of [past,future]){
   let adjacent=last;
   for(let i=stack.length-1;i>=0;i--){
    const entry=stack[i].snapshot;
    clean(entry);
    if(entry.signature===adjacent?.signature)stack.splice(i,1);
    else adjacent=entry;
   }
  }
  historyButtons();
 }
 function observeStudio(){
  if(!draft||!basket||!$('#deskLayout'))return;
  const now=capture();
  if(!last||last.key!==now.key){past.length=future.length=0;}
  else if(now.signature!==last.signature){
   past.push({snapshot:last,section:now.section});
   if(past.length>50)past.shift();
   future.length=0;
  }
  last=now;historyButtons();
 }
 function restore(from,to){
  if(!from.length||!draft||!last||last.key!==draft.key||deskPending||modal.open)return;
  const {snapshot,section}=from.pop();
  if(snapshot.key!==draft.key){resetStudioHistory();return;}
  const packChanged=JSON.stringify(snapshot.body.basket)!==JSON.stringify(basket);
  to.push({snapshot:last,section});
  const data=structuredClone(snapshot.body);
  if(section!==deskSection||draft.who!==data.form.who){
   smartReset();deskSection=section;lookFold='wear';lookPick=deskGroup=deskQuery='';pageSize=40;
  }
  delete draft.Jason;delete draft.Lucia;
  Object.assign(draft,data.form);
  ({basket,heldGun,gunSet,focusGun}=data);
  // Handle a different editor saving the same pack through keepDraft's
  // revision check. Never overwrite another editor's revision.
  if(packChanged)keepDraft();
  undoKit=null;
  last=snapshot;
  refreshDesk(true);
 }
 function renderStudioTools(){
  const stage=$('#stage');if(!stage)return;
  const bar=stage.querySelector('.studioCamera');
  if(deskSection!=='look'){bar?.remove();return;}
  if(bar){cameraSelection();return;}
  const nav=document.createElement('div');
  nav.className='studioCamera';nav.setAttribute('role','group');nav.setAttribute('aria-label',studioWord('camera'));
  nav.innerHTML=Object.keys(frames).map(key=>button('studioFrame:'+key,studioWord(key),'','',studioWord(key))).join('');
  stage.append(nav);cameraSelection();
 }
 function cameraSelection(){
  globalThis.workshopMotion?.camera();
  const target=rig.active||'';
  for(const node of document.querySelectorAll('.studioCamera button')){
   node.setAttribute('aria-pressed',String(frames[node.dataset.act.split(':')[1]]===target));
  }
 }
 function studioCommand(action,id){
  if(studioControlClick(action,id)||fitting.command(action,id))return true;
  if(action==='deskUndo')restore(past,future);
  else if(action==='deskRedo')restore(future,past);
  else if(action==='studioFrame'&&deskSection==='look'&&Object.hasOwn(frames,id))stageInspect(frames[id]);
  else return false;
  return true;
 }
 document.addEventListener('keydown',e=>{
  if(!e.ctrlKey||e.altKey||e.metaKey||e.defaultPrevented||e.isComposing||modal.open||!$('#deskHistory')||!draft||deskPending)return;
  if(e.target.closest?.('input,textarea,select,[contenteditable=true],[role=listbox],[role=combobox]'))return;
  const k=e.key.toLowerCase();if(k!=='z'&&k!=='y')return;
  e.preventDefault();studioCommand(e.shiftKey||k==='y'?'deskRedo':'deskUndo');
 });
 return {studioWord,studioCommand,observeStudio,resetStudioHistory,pruneStudioHistory,renderStudioTools,cameraSelection};
})();


// A fitting can be compared with the first outfit loaded for this draft
// or a reference taken at any time. No game state is read back or edited.
function releaseComparison(){
 const c=rig.compare;
 if(c){
  document.querySelector('#stage')?.classList.remove('comparing');
  c.canvas?.remove();
  c.gpu?.dispose();
  c.gpu=null;rig.compare=null;
 }
 if(typeof document.querySelectorAll==='function')
  document.querySelectorAll('#stage .studioToolbar,#stage .compareBar').forEach(x=>x.remove());
}
function studioLoaded(model){
 if(!rig.compare)rig.compare={draftKey:draft.key,enabled:false,split:50,before:model,skirt:rig.mesh.skirt,fit:null};
 const c=rig.compare;
 c.live=model;
 c.moods=null;
 if($('[data-emotion]'))requestAnimationFrame(moodPortraits);
}
function paintComparison(r,matrix,sx,sy){
 const c=r.compare,canvas=c.canvas;
 if(!canvas?.isConnected||!c.gpu)return;
 if(canvas.width!==r.canvas.width)canvas.width=r.canvas.width;
 if(canvas.height!==r.canvas.height)canvas.height=r.canvas.height;
 const ref={look:true,mesh:{skirt:c.skirt},outfit:c.outfit,paint:r.paint,tinted:0,
  lens:r.lens,shiftX:r.shiftX,shiftY:r.shiftY,studio:true,scene:r.scene,
  idle:r.idle,clothResponse:r.clothResponse,fitting:c.fit};
 c.gpu.draw(matrix,sx,sy,ref,[0,0,0,0]);
}
function compareSplit(value){
 const c=rig.compare;
 if(!c||!Number.isFinite(value))return;
 c.split=stageLimit(value,0,100);
 $('#stage').style.setProperty('--split',c.split+'%');
}
function studioControls(box){
 const c=rig.compare;
 let controls=box.querySelector('.studioToolbar');
 if(!controls){
  controls=document.createElement('div');controls.className='studioToolbar';box.append(controls);
 }
 if(!rig.floor||!box.contains(rig.floor)){
  rig.floorTransform=rig.floorStance=rig.floorOpacity=null;
  rig.floor=document.createElement('div');rig.floor.className='studioFloor';
  rig.floor.setAttribute('aria-hidden','true');box.prepend(rig.floor);
 }
 const title=box.querySelector('.stageTitle');
 let cast=title.querySelector('.castSwitch');
 if(!cast){
  cast=document.createElement('div');cast.className='castSwitch';cast.setAttribute('role','group');
  for(const name of ['Jason','Lucia']){
   const pick=document.createElement('button');
   pick.type='button';pick.dataset.act='who:'+name;pick.textContent=name;cast.append(pick);
  }
  title.prepend(cast);
 }
 cast.setAttribute('aria-label',studioWord('name'));
 for(const pick of cast.children)pick.setAttribute('aria-pressed',String(pick.dataset.act==='who:'+draft.who));
 const lighting=[t('Studio'),studioWord('inside'),studioWord('outside'),studioWord('night')];
 const html='<div class="lightStrip" role="group" aria-label="'+esc(studioWord('lighting'))+'">'+
  lighting.map((label,i)=>button('setScene:'+i,label,'sceneChoice','scene'+i,label)).join('')+'</div>'+
  (c?'<div class="compareControls">'+button('compareLook',studioWord('compare'),'','splitLook',studioWord('compare'))+
    button('captureLook',studioWord('pin'),'','captureLook')+'</div>':'');
 if(controls._content!==html){controls.innerHTML=html;controls._content=html;}
 for(const b of controls.querySelectorAll('.sceneChoice'))b.setAttribute('aria-pressed',String(+b.dataset.act.split(':')[1]===rig.scene));
 if(!c)return;
 controls.querySelector('[data-act=compareLook]').setAttribute('aria-pressed',String(c.enabled));
 controls.querySelector('[data-act=captureLook]').disabled=rig.loaded!==rig.key;
 const surface=box.querySelector('.modelSurface');
 box.classList.toggle('comparing',c.enabled);
 if(!c.enabled){
  box.querySelector('.compareBar')?.remove();c.canvas?.remove();
  if(c.upload){c.gpu?.clear();c.upload=null;}
  return;
 }
 if(!c.canvas){
  const canvas=document.createElement('canvas');
  canvas.className='previousLook';canvas.setAttribute('aria-hidden','true');
  canvas.addEventListener('webglcontextlost',e=>{
   e.preventDefault();c.gpu=null;c.canvas=null;c.enabled=false;canvas.remove();
   if(c===rig.compare&&box.isConnected)studioControls(box);
  });
  c.canvas=canvas;
 }
 if(!c.gpu||c.upload!==c.before){
  try{
   c.gpu??=stageGL(c.canvas);
   c.gpu.load(c.before,true,false);c.upload=c.before;
   c.outfit=new Map(c.before.zones.map(b=>[b.zone,null]));
  }catch{
   c.enabled=false;studioControls(box);msg(t('Preview unavailable'),true);return;
  }
 }
 if(!surface.contains(c.canvas))surface.append(c.canvas);
 if(!box.querySelector('.compareBar')){
  const bar=document.createElement('div');bar.className='compareBar';
  bar.innerHTML='<b>'+esc(studioWord('before'))+'</b><input type="range" min="0" max="100" step="1" value="'+c.split+
   '" aria-label="'+esc(studioWord('compare'))+'"><b>'+esc(studioWord('after'))+'</b>';
  const input=bar.querySelector('input');
  input.oninput=e=>compareSplit(+e.target.value);
  const handle=document.createElement('i');
  handle.setAttribute('aria-hidden','true');
  handle.innerHTML=icon('prev')+icon('next');
  const drag=e=>{
   const bounds=box.getBoundingClientRect();
   compareSplit((e.clientX-bounds.left)*100/bounds.width);
   input.value=c.split;
  };
  handle.onpointerdown=e=>{
   if(e.button!==0)return;
   e.preventDefault();e.stopPropagation();
   handle.setPointerCapture(e.pointerId);drag(e);
  };
  handle.onpointermove=e=>{if(handle.hasPointerCapture(e.pointerId))drag(e);};
  bar.append(handle);box.append(bar);
 }
 compareSplit(c.split);
}
function studioControlClick(key,id){
 if(!['setScene','compareLook','captureLook'].includes(key)||!rig.look)return false;
 const c=rig.compare;
 if(key==='setScene'&&/^[0-3]$/.test(id)){
  rig.scene=+id;
 }else if(c&&key==='compareLook')c.enabled=!c.enabled;
 else if(c&&key==='captureLook'&&rig.loaded===rig.key){
  c.before=c.live;c.skirt=rig.mesh.skirt;
  c.fit=fitting.current()?fitData(fitting.state()):null;
  msg(studioWord('pinned'));
 }
 rig.fitDirty=true;studioControls($('#stage'));wakeStage();
 document.querySelector('[data-act="'+key+(key==='setScene'?':'+id:'')+'"]')?.focus({preventScroll:true});
 return true;
}

// The same local mesh and lens supply all five portraits. Reuse the
// existing card renderer and keep the result in memory for this outfit.
function moodPortraits(){
 const c=rig.compare;
 if(!c?.live||!$('[data-emotion]')||rig.loaded!==rig.key||!fitting.current())return;
 const fit=fitting.state(),signature=JSON.stringify([fit.B,fit.F]);
 if(!c.moods||c.signature!==signature){
  const portraits=[];
  try{
   tileCanvas.width=216;tileCanvas.height=146;
   tileGpu??=stageGL(tileCanvas,true);
   if(!tileGpu)return;
   tileGpu.load(c.live,true,false);
   const preview={look:true,lens:.18,studio:true,paint:[-1,0,0],tinted:0,
    shiftX:0,shiftY:(rig.id==='Lucia'?.394:.408)*5.6,
    outfit:new Map(c.live.zones.map(b=>[b.zone,null])),fitting:fitData(fit)};
   for(let i=0;i<5;i++){
    preview.fitting.expression=expressionAt(i,0,false);preview.fitDirty=true;
    tileGpu.draw(stageRotation(-.045,.006),11.2*146/216,11.2,preview,[0,0,0,0]);
    const frame=document.createElement('canvas');frame.width=216;frame.height=146;
    frame.getContext('2d').drawImage(tileCanvas,0,0);portraits.push(frame);
   }
   c.moods=portraits;c.signature=signature;
  }catch(err){console.warn(err.message);return;}
  finally{tileGpu?.clear();}
 }
 for(const slot of document.querySelectorAll('[data-emotion]')){
  const frame=c.moods[+slot.dataset.emotion];if(frame)slot.replaceChildren(frame);
 }
}

const modelPicker=(()=>{
 const groups=['story','law','gangs','staff','street','street','other'];
 let previous='',query='',group='',limit=40,selected=null,variant=0,all=[];
 const lead=()=>draft.who==='Lucia'?'1':'0';
 const key=()=> 'mango.studio.model.1.'+draft.who;
 function load(){
  const stamp=meta.generation+':'+draft.who;
  if(previous===stamp)return;
  previous=stamp;query=group='';limit=40;selected=null;variant=0;
  all=(desk.models||[]).filter(row=>row[1]===lead()).map(([name,,cat,n])=>({
   name,count:+n,group:groups[+cat],title:name.replace(/^(cs|ig)_/,'').replace(/_/g,' ').replace(/\b[a-z]/g,k=>k.toUpperCase())
  }));
  try{
   const [id,n]=JSON.parse(localStorage.getItem(key()));
   selected=all.find(x=>x.name===id);
   if(selected&&Number.isInteger(n)&&n>=0&&n<selected.count)variant=n;
  }catch{}
 }
 function persist(){
  try{localStorage.setItem(key(),JSON.stringify([selected.name,variant]));}catch{}
 }
 function filtered(){
  const q=query.toLowerCase().trim();
  return all.filter(x=>(!group||x.group===group)&&(!q||x.name.includes(q)||x.title.toLowerCase().includes(q)));
 }
 function list(){
  const valid=filtered();
  const count=$('#modelCount');if(count)count.textContent=String(valid.length);
  return valid.slice(0,limit).map(x=>'<button data-act="fitDonor:'+x.name+'" aria-pressed="'+(selected===x)+'"><span>'+
   esc(x.title)+'</span><small>'+x.count+'</small>'+icon(selected===x?'check':'next')+'</button>').join('')+
   (valid.length>limit?btn('fitMore',studioWord('more'),'down','ghost'):'');
 }
 function details(){
  if(!selected)return '';
  return '<div class="modelVariant"><strong>'+esc(selected.title)+'</strong><div>'+
   button('fitStep:prev',t('Previous'),'icon','prev')+
   '<span>'+esc(studioWord('variation'))+' <b id="modelNumber">'+(variant+1)+' / '+selected.count+'</b></span>'+
   button('fitStep:next',t('Next'),'icon','next')+'</div>'+
   (selected.count>1?'<input id="modelRange" type="range" min="0" max="'+(selected.count-1)+'" step="1" value="'+variant+'" aria-label="'+esc(studioWord('variation'))+'">':'')+'</div>';
 }
 function panel(){
  load();
  const available=[...new Set(all.map(x=>x.group))];
  requestAnimationFrame(()=>{if($('#modelCount'))$('#modelCount').textContent=String(filtered().length);});
  return '<p>'+esc(studioWord('previewHelp'))+'</p><div id="modelDetails">'+details()+'</div>'+
   '<div class="modelField">'+icon('search')+'<input id="modelSearch" type="search" maxlength="70" value="'+esc(query)+'" aria-label="'+esc(t('Search'))+'" placeholder="'+esc(t('Search'))+'"><small id="modelCount"></small></div>'+
   '<div class="studioPills modelGroups">'+['',...available].map(g=>'<button data-act="fitCategory:'+g+'" aria-pressed="'+(group===g)+'">'+esc(g?studioWord(g):t('All categories'))+'</button>').join('')+'</div>'+
   '<div id="modelList">'+list()+'</div>';
 }
 function foot(){
  return '<div class="modelFoot">'+btn('fitRestore',studioWord('restore'),'backup','ghost')+
   '<button class="primary" data-act="fitPreview" '+(!selected?'disabled':'')+'>'+esc(studioWord('preview'))+icon('next')+'</button></div>';
 }
 function refresh(){
  $('#modelList').innerHTML=list();
  $('#modelDetails').innerHTML=details();
  const preview=$('[data-act="fitPreview"]');if(preview)preview.disabled=!selected;
 }
 function command(action,id){
  if(action==='fitPreview'||action==='fitRestore'){
   if(!window.mangoOverlay||window.mangoActor!==draft.who||previous!==meta.generation+':'+draft.who)return true;
   if(action==='fitRestore')send('studioApply',{selection:lead()+' R'});
   else if(selected&&all.includes(selected)&&variant>=0&&variant<selected.count)
    send('studioApply',{selection:lead()+' M '+selected.name+' '+variant});
   return true;
  }
  if(action==='fitDonor'){
   const model=all.find(x=>x.name===id);
   if(!model)return true;
   if(selected!==model){selected=model;variant=0;persist();}
   refresh();$('#manifest').scrollTop=0;
   $('#modelRange')?.focus({preventScroll:true});
  }else if(action==='fitStep'&&selected){
   variant=(variant+(id==='prev'?-1:1)+selected.count)%selected.count;
   persist();$('#modelDetails').innerHTML=details();$('[data-act="fitStep:'+id+'"]')?.focus({preventScroll:true});
  }else if(action==='fitMore'){limit+=40;$('#modelList').innerHTML=list();}
  else if(action==='fitCategory'&&(!id||groups.includes(id))){
   group=id;limit=40;manifest();$('#manifest').scrollTop=0;
  }else return false;
  return true;
 }
 function input(e){
  if(e.target.id==='modelSearch'){query=e.target.value;limit=40;$('#modelList').innerHTML=list();}
  if(e.target.id==='modelRange'&&selected){
   const value=+e.target.value;
   if(Number.isInteger(value)&&value>=0&&value<selected.count){
    variant=value;persist();$('#modelNumber').textContent=(variant+1)+' / '+selected.count;
   }
  }
 }
 return {panel,foot,command,input};
})();
