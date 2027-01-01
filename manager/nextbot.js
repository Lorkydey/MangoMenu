'use strict';
const {nextbotEntry,nextbotClick,nextbotResponse}=(()=>{
 const words={
  fresh:['New Nextbot','Nouveau Nextbot','Neuer Nextbot','Nuevo Nextbot','Novo Nextbot','Новый Nextbot','Yeni Nextbot','新建 Nextbot'],
  image:['Choose image','Choisir une image','Bild auswählen','Elegir imagen','Escolher imagem','Выбрать картинку','Görsel seç','选择图片'],
  voice:['Add voice','Ajouter une voix','Stimme hinzufügen','Añadir voz','Adicionar voz','Добавить голос','Ses ekle','添加语音'],
  silent:['Remove voice','Retirer la voix','Stimme entfernen','Quitar voz','Remover voz','Убрать голос','Sesi kaldır','移除语音'],
  play:['Test voice','Tester la voix','Stimme testen','Probar voz','Testar voz','Проверить голос','Sesi dene','试听语音'],
  stop:['Stop','Arrêter','Stopp','Detener','Parar','Стоп','Durdur','停止'],
  volume:['Preview volume','Volume de l’aperçu','Vorschau-Lautstärke','Volumen de prueba','Volume da prévia','Громкость пробы','Önizleme sesi','试听音量'],
  style:['Preview style','Effet de l’aperçu','Vorschau-Effekt','Efecto de prueba','Efeito da prévia','Эффект пробы','Önizleme efekti','试听效果'],
  original:['Original','Originale','Original','Original','Original','Оригинал','Orijinal','原声'],
  rising:['Rising','Montante','Ansteigend','Ascendente','Ascendente','Восходящий','Yükselen','渐高'],
  falling:['Falling','Descendante','Abfallend','Descendente','Descendente','Нисходящий','Alçalan','渐低'],
  squeaky:['Squeaky','Aiguë','Piepsig','Aguda','Aguda','Писклявый','İnce','尖声'],
  deep:['Deep','Grave','Tief','Grave','Grave','Низкий','Kalın','低沉'],
  wobble:['Wobble','Ondulante','Schwankend','Ondulada','Oscilante','Вибрация','Dalgalı','颤音'],
  preview:['Preview only','Aperçu uniquement','Nur Vorschau','Solo prueba','Apenas prévia','Только для пробы','Sadece önizleme','仅供试听'],
  copy:['Save a copy','Enregistrer une copie','Kopie speichern','Guardar copia','Salvar uma cópia','Сохранить копию','Kopya kaydet','保存副本'],
  archive:['Archive','Archiver','Archivieren','Archivar','Arquivar','В архив','Arşivle','归档'],
  archived:['Archived','Archivé','Archiviert','Archivado','Arquivado','В архиве','Arşivde','已归档'],
  reload:['In game, reload Nextbots to update the list.','En jeu, recharge les Nextbots pour actualiser la liste.','Lade Nextbots im Spiel neu, um die Liste zu aktualisieren.','Vuelve a cargar los Nextbots en el juego para actualizar la lista.','Recarregue os Nextbots no jogo para atualizar a lista.','Обнови список Nextbots в игре.','Listeyi güncellemek için oyunda Nextbots’u yeniden yükle.','在游戏中重新加载 Nextbots 以更新列表。'],
  saved:['Saved','Enregistré','Gespeichert','Guardado','Salvo','Сохранено','Kaydedildi','已保存'],
  restored:['Restored','Restauré','Wiederhergestellt','Restaurado','Restaurado','Восстановлено','Geri yüklendi','已还原'],
  badName:['Use a valid folder name.','Choisis un nom de dossier valide.','Gültigen Ordnernamen wählen.','Usa un nombre de carpeta válido.','Use um nome de pasta válido.','Укажи допустимое имя папки.','Geçerli bir klasör adı seç.','请使用有效的文件夹名称。'],
  badImage:['Choose a visible PNG or JPEG.','Choisis une image PNG ou JPEG visible.','Sichtbares PNG oder JPEG wählen.','Elige un PNG o JPEG visible.','Escolha um PNG ou JPEG visível.','Выбери видимое изображение PNG или JPEG.','Görünür bir PNG veya JPEG seç.','请选择可见的 PNG 或 JPEG 图片。'],
  badVoice:['Cannot play this clip. Try another file.','Son illisible. Essaie un autre fichier.','Ton nicht abspielbar. Andere Datei wählen.','No se puede reproducir. Prueba otro archivo.','Erro de reprodução. Tente outro arquivo.','Не удалось воспроизвести. Выбери другой файл.','Ses çalınamadı. Başka bir dosya dene.','无法播放，请换个音频文件。'],
  size:['16 MiB per file maximum','16 Mio maximum par fichier','Max. 16 MiB pro Datei','Máx. 16 MiB por archivo','Máx. 16 MiB por arquivo','До 16 МиБ на файл','Dosya başına en fazla 16 MiB','每个文件上限为 16 MiB'],
  dimensions:['Image too large. Try 2048 × 2048.','Image trop grande. Essaie 2048 × 2048.','Bild zu groß. Versuche 2048 × 2048.','Imagen demasiado grande. Prueba 2048 × 2048.','Imagem muito grande. Tente 2048 × 2048.','Изображение слишком велико. Попробуй 2048 × 2048.','Görsel çok büyük. 2048 × 2048 dene.','图片过大，请尝试 2048 × 2048。'],
  files:['Check local files and refresh the list.','Vérifie les fichiers locaux et actualise la liste.','Lokale Dateien prüfen und Liste aktualisieren.','Revisa los archivos locales y actualiza la lista.','Confira os arquivos locais e atualize a lista.','Проверь локальные файлы и обнови список.','Yerel dosyaları kontrol et ve listeyi yenile.','请检查本地文件并刷新列表。'],
  exists:['Name taken. Choose another.','Nom déjà pris. Choisis-en un autre.','Name vergeben. Anderen wählen.','Nombre en uso. Elige otro.','Nome em uso. Escolha outro.','Имя занято. Выбери другое.','Ad kullanımda. Başka bir ad seç.','名称已存在，请换个名称。'],
  full:['64 Nextbots or folders maximum','64 Nextbots ou dossiers maximum','Max. 64 Nextbots oder Ordner','Máx. 64 Nextbots o carpetas','Máx. 64 Nextbots ou pastas','До 64 Nextbots или папок','En fazla 64 Nextbot veya klasör','最多 64 个 Nextbot 或文件夹']
 };
 const word=k=>words[k][Math.max(0,['en','fr','de','es','pt','ru','tr','zh'].indexOf(languageCode()))];
 const styles=['original','rising','falling','squeaky','deep','wobble'];
 // Same seven control points as mango_next_audio.cpp. Only the preview
 // changes speed. The game has its own style and gain controls.
 const curves=[[1,1,1,1,1,1,1],[.8,.85,.9,1,1.15,1.38,1.72],[1.52,1.4,1.22,1,.89,.76,.62],
  [1.6,1.85,1.45,1.7,1.48,1.8,1.6],[.72,.62,.8,.68,.82,.73,.60],[.9,1.55,.74,1.45,.75,1.6,.89]];
 let session=null,list=[],selectedId=null,photo=null,voice=null,name='',busy=false,edited=false,notice='',issue='';
 let style=0,volume=70,audio=null,clipUrl='',clipReady=false,playing=false,frame=0;
 const selected=()=>list.find(row=>row.id===selectedId);
 const visible=()=>modal.open&&session===meta?.generation&&$('#nextbotStudio');
 const active=()=>selected()?.name===name.trim();
 const canSave=()=>!busy&&photo&&name.trim()&&!active()&&(!voice||clipReady);
 function copyName(base){
  base=base.replace(/[\\/]/g,'-').trim().slice(0,48);
  const taken=new Set(list.map(p=>p.name.toLowerCase()));
  let candidate=base;
  for(let n=2;taken.has(candidate.toLowerCase());n++){
   const suffix=' '+n;
   candidate=base.slice(0,48-suffix.length)+suffix;
  }
  return candidate;
 }
 const picker=(id,label,options,option)=>{
  const current=options.find(([key])=>key===option)||options[0];
  return '<label class="choice"><strong>'+esc(current[1])+'</strong>'+icon('down')+
   '<select id="'+id+'" aria-label="'+esc(label)+'">'+options.map(([key,title])=>
    '<option value="'+esc(key)+'"'+(key===current[0]?' selected':'')+'>'+esc(title)+'</option>').join('')+'</select></label>';
 };
 function body(){
  const profile=selected(),title=word('fresh');
  const choices=[['',title],...list.map(row=>[row.id,(row.archived?word('archived')+' · ':'')+row.name])];
  const preview=photo?'<img alt="" src="'+esc(photo.url)+'"><small>'+photo.width+' × '+photo.height+'</small>':
   icon('nextbots')+'<b>'+esc(word('image'))+'</b><small>PNG · JPEG</small>';
  const move=profile?.managed&&!edited?btn('nextbotMove',profile.archived?t('Restore'):word('archive'),profile.archived?'backup':'files','ghost'):'';
  const sound=voice?'<div class="nbControls"><div class="nbMix">'+
   '<button data-act="nextbotTest" class="outline"'+(!clipReady?' disabled':'')+'>'+esc(word(playing?'stop':'play'))+'</button>'+
   picker('nextbotStyle',word('style'),styles.map((s,i)=>[String(i),word(s)]),String(style))+
   '<input type="range" min="0" max="100" step="5" id="nextbotVolume" aria-label="'+esc(word('volume'))+'" value="'+volume+'">'+
   '<output for="nextbotVolume">'+volume+'%</output></div><small>'+esc(word('preview'))+' · 12 s</small></div>':'';
  return '<div class="nbHead"><h3>Nextbot Studio</h3>'+picker('nextbotList','Nextbots',choices,selectedId)+
   button('nextbotList',t('Refresh'),'icon','refresh')+'</div>'+
   '<div class="nbDraft"><button class="nbPicture" title="'+esc(word('image'))+'" aria-label="'+esc(word('image'))+'" data-act="nextbotImage">'+preview+'</button>'+
   '<div class="nbFields"><input id="nextbotName" autocomplete="off" maxlength="48" placeholder="'+esc(t('Name'))+'" aria-label="'+esc(t('Name'))+'" value="'+esc(name)+'">'+
   '<div class="nbVoice"><button class="outline" data-act="nextbotVoice" title="'+esc(voice?.name||word('voice'))+'">'+icon('upload')+'<span>'+esc(voice?.name||word('voice'))+'</span></button>'+
   (voice?button('nextbotSilent',word('silent'),'icon','close'):'')+'</div>'+
   '<small>'+(voice?esc(photo?.name||word('image')):'WAV · MP3 · M4A · FLAC · 12 s')+'</small></div></div>'+
   sound+'<div class="nbFooter"><div class="nbMessage" role="status"'+(issue?' data-error':'')+'>'+
    esc(issue?word(issue):notice?word(notice)+' · '+word('reload'):word('size'))+'</div>'+move+
   '<button class="primary" data-act="nextbotSave"'+(canSave()?'':' disabled')+'>'+icon('check')+esc(profile?word('copy'):t('Save'))+'</button></div>';
 }
 function refresh(focus){
  const node=visible();if(!node)return;
  node.inert=busy;node.setAttribute('aria-busy',String(busy));
  node.innerHTML=body();
  if(focus)node.querySelector(focus)?.focus({preventScroll:true});
 }
 function controls(){
  if(!visible())return;
  const play=$('[data-act="nextbotTest"]');
  if(play){play.disabled=!clipReady;play.textContent=word(playing?'stop':'play');}
  $('[data-act="nextbotSave"]').disabled=!canSave();
  const move=$('[data-act="nextbotMove"]');
  if(move)move.disabled=!active();
 }
 function stop(){
  playing=false;cancelAnimationFrame(frame);
  audio?.pause();controls();
 }
 function release(){
  stop();
  if(clipUrl)URL.revokeObjectURL(clipUrl);
  clipUrl='';audio=null;clipReady=false;
 }
 function tick(){
  if(!playing)return;
  if(!visible()||audio.ended||audio.currentTime>=12){stop();return;}
  const pos=6*audio.currentTime/(Math.min(12,audio.duration)||12);
  const i=Math.min(5,Math.floor(pos)),curve=curves[style];
  audio.playbackRate=curve[i]+(curve[i+1]-curve[i])*(pos-i);
  frame=requestAnimationFrame(tick);
 }
 function failVoice(){
  release();issue='badVoice';refresh();
 }
 async function loadVoice(){
  release();
  if(!voice)return;
  const file=voice;
  try{
   const response=await fetch(file.url);
   if(!response.ok)throw Error();
   const bytes=await response.arrayBuffer();
   if(voice!==file)return;
   const type={'.mp3':'audio/mpeg','.wav':'audio/wav','.m4a':'audio/mp4','.flac':'audio/flac'}[file.ext];
   const player=audio=new Audio();
   player.preload='auto';
   player.preservesPitch=false;
   player.oncanplay=()=>{if(audio===player){clipReady=true;controls();}};
   player.onended=()=>{if(audio===player)stop();};
   player.ontimeupdate=()=>{if(audio===player&&playing&&player.currentTime>=12)stop();};
   player.onerror=()=>{if(audio===player)failVoice();};
   player.src=clipUrl=URL.createObjectURL(new Blob([bytes],{type}));
  }catch{if(voice===file)failVoice();}
 }
 function nextbotEntry(){
  if(session!==meta.generation){
   session=meta.generation;
   list=[];selectedId=photo=voice=null;name=issue=notice='';busy=edited=false;
   release();
   queueMicrotask(()=>nextbotClick('nextbotList'));
  }
  return '<section class="tryModule" id="nextbotStudio" aria-label="Nextbot Studio"'+(busy?' inert':'')+'>'+body()+'</section>';
 }
 function nextbotClick(action,id){
  if(!visible()||busy)return true;
  if(action==='nextbotTest'){
   if(playing)stop();
   else if(audio&&clipReady){
    const player=audio;
    playing=true;player.volume=volume/100;player.currentTime=0;
    tick();controls();
    player.play().catch(()=>{if(player===audio&&playing)failVoice();});
   }
   return true;
  }
  if(action==='nextbotSave'&&!canSave())return true;
  if(action==='nextbotMove'){
   if(!selected()?.managed||edited||!active())return true;
   id=selectedId;
  }
  stop();busy=true;
  const node=$('#nextbotStudio');
  node.inert=true;node.setAttribute('aria-busy','true');
  send(action,{id,name:name.trim()});
  return true;
 }
 function nextbotResponse(d){
  if(!d.type?.startsWith('nextbot'))return false;
  if(d.session!==session||session!==meta.generation)return true;
  busy=false;
  if(d.type==='nextbotError'){
   issue=Object.hasOwn(words,d.issue)?d.issue:'files';refresh();return true;
  }
  if(d.type==='nextbotCancel'){refresh();return true;}
  issue=notice='';
  if(d.list)list=d.list;
  if(d.type==='nextbotNew'){name='';selectedId=null;edited=false;}
  if(d.type==='nextbotList'&&!selected())selectedId=null;
  if(d.name!=null){name=d.name;selectedId=d.selectedId;edited=false;}
  if(d.type==='nextbotSave')notice='saved';
  if(d.type==='nextbotMove')notice=selected()?.archived?'archived':'restored';
  if(['nextbotImage','nextbotVoice','nextbotSilent'].includes(d.type)){
   edited=true;
   if(active())name=copyName(name);
   if(d.type==='nextbotImage'&&!name)name=copyName(d.image.name.replace(/\.[^.]+$/,''));
  }
  photo=d.image;
  if(d.voice?.url!==voice?.url){voice=d.voice;loadVoice();}
  refresh(d.type==='nextbotImage'||d.type==='nextbotNew'?'#nextbotName':null);
  if(d.type==='nextbotImage'&&visible())$('#nextbotName').select();
  return true;
 }
 modal.addEventListener('close',stop);
 modal.addEventListener('input',e=>{
  if(e.target.id==='nextbotName'){
   name=e.target.value;
   if(issue||notice){
    issue=notice='';
    const status=$('#nextbotStudio .nbMessage');
    status.removeAttribute('data-error');status.textContent=word('size');
   }
   controls();
  }
  if(e.target.id==='nextbotVolume'){
   volume=Number(e.target.value);
   if(audio)audio.volume=volume/100;
   $('#nextbotStudio output').textContent=volume+'%';
  }
 });
 modal.addEventListener('change',e=>{
  if(e.target.id==='nextbotList')nextbotClick(e.target.value?'nextbotOpen':'nextbotNew',e.target.value);
  if(e.target.id==='nextbotStyle'){
   style=Number(e.target.value);
   e.target.closest('.choice').querySelector('strong').textContent=word(styles[style]);
  }
 });
 return {nextbotEntry,nextbotClick,nextbotResponse};
})();
