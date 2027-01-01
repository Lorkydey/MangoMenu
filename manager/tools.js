'use strict';
const {smartEntry,smartAliases,smartMatches,toolClick,toolResponse,utilityModules,updateUtilities,controlTitle}=(()=>{
 const words={
  search:['Smart Search','Recherche intelligente','Schnellsuche','Búsqueda inteligente','Busca inteligente','Умный поиск','Akıllı arama','智能搜索'],
  hint:['Find a module, studio or F11 action','Module, atelier ou action F11','Modul, Studio oder F11-Aktion','Módulo, estudio o acción F11','Módulo, estúdio ou ação F11','Модуль, студия или действие F11','Modül, stüdyo veya F11 işlemi','查找模块、工作室或 F11 操作'],
  tools:['Manager tools','Outils du Manager','Manager-Werkzeuge','Herramientas','Ferramentas','Инструменты','Araçlar','管理工具'],
  controls:['Controller Designer','Configuration des commandes','Tastenbelegung','Configurar controles','Configurar comandos','Настройка управления','Tuş ayarları','按键设置'],
  keys:['Keyboard and controller','Clavier et manette','Tastatur und Controller','Teclado y mando','Teclado e controle','Клавиатура и геймпад','Klavye ve oyun kumandası','键盘和手柄'],
  vault:['Save Vault','Sauvegardes','Spielstände','Partidas guardadas','Jogos salvos','Сохранения','Kayıtlar','存档管理'],
  transfer:['Import and export story saves','Importer et exporter des parties','Spielstände übertragen','Importar y exportar partidas','Importar e exportar partidas','Импорт и экспорт сохранений','Kayıt aktarımı','导入或导出剧情存档'],
  locked:['Import creates a separate slot. Existing saves stay untouched.','Chaque import crée un emplacement séparé. Tes parties restent intactes.','Import in einen freien Platz. Bestehende Spielstände bleiben erhalten.','Se importará en una ranura libre sin sustituir partidas.','O jogo será importado em um espaço livre, sem substituir outros.','Импорт в свободный слот без замены сохранений.','Yalnızca boş yuvaya aktarılır. Mevcut kayıtlar korunur.','只导入到空槽位，已有存档不会被覆盖。'],
  running:['Close the game and use Mango Manager on Windows.','Ferme le jeu et ouvre Mango Manager sur Windows.','Spiel schließen und Mango Manager in Windows öffnen.','Cierra el juego y abre Mango Manager en Windows.','Feche o jogo e abra o Mango Manager no Windows.','Закрой игру и открой Mango Manager в Windows.','Oyunu kapatıp Windows’ta Mango Manager’ı aç.','请退出游戏，在 Windows 中打开 Mango Manager。'],
  location:['No unique VODKA save profile found next to the mods folder.','Aucun profil VODKA unique trouvé à côté du dossier mods.','Kein eindeutiges VODKA-Profil neben dem Mods-Ordner gefunden.','No hay un perfil VODKA único junto a mods.','Não há um perfil VODKA único junto a mods.','Не найден единственный профиль VODKA рядом с mods.','Mods yanında tek bir VODKA profili bulunamadı.','在 mods 旁未找到唯一的 VODKA 存档配置。'],
  exists:['Choose a new file name.','Choisis un nouveau nom de fichier.','Neuen Dateinamen wählen.','Elige un nombre nuevo.','Escolha outro nome.','Выбери другое имя файла.','Başka bir dosya adı seç.','请选择新的文件名。'],
  full:['No empty manual slot.','Aucun emplacement manuel libre.','Kein freier Speicherplatz.','No hay ranuras libres.','Nenhum espaço livre.','Свободных слотов нет.','Boş yuva yok.','没有可用的手动存档槽位。'],
  invalid:['Check the save format and folder access.','Vérifie le format et les droits d’accès au dossier.','Format und Ordnerzugriff prüfen.','Comprueba el formato y los permisos.','Confira o formato e as permissões.','Проверь формат и права доступа.','Biçimi ve klasör erişimini kontrol et.','请检查格式和文件夹权限。'],
  import:['Import a copy','Importer une copie','Kopie importieren','Importar copia','Importar cópia','Импортировать копию','Kopya aktar','导入副本'],
  export:['Export','Exporter','Exportieren','Exportar','Exportar','Экспорт','Dışa aktar','导出'],
  exported:['Export verified','Export vérifié','Export geprüft','Exportación verificada','Exportação verificada','Экспорт проверен','Dışa aktarım doğrulandı','导出已校验'],
  imported:['Copy added','Copie ajoutée','Kopie hinzugefügt','Copia añadida','Cópia adicionada','Копия добавлена','Kopya eklendi','已添加副本'],
  raw:['Import SARC','Importer SARC','SARC importieren','Importar SARC','Importar SARC','Импорт SARC','SARC içe aktar','导入 SARC'],
  folder:['SARC folder','Dossier SARC','SARC-Ordner','Carpeta SARC','Pasta SARC','Папка SARC','SARC klasörü','SARC 文件夹'],
  empty:['No results','Aucun résultat','Keine Treffer','Sin resultados','Sem resultados','Ничего не найдено','Sonuç yok','无结果'],
  actor:['Character Studio','Studio personnage','Charakterstudio','Estudio de personaje','Estúdio de personagem','Студия персонажа','Karakter stüdyosu','角色工作室'],
  bot:['Nextbot Studio','Studio Nextbot','Nextbot-Studio','Estudio Nextbot','Estúdio Nextbot','Студия Nextbot','Nextbot Stüdyosu','Nextbot 工作室']
 };
 const word=k=>words[k]?.[['en','fr','de','es','pt','ru','tr','zh'].indexOf(languageCode())]||words[k]?.[0]||k;
 const norm=v=>String(v||'').toLowerCase().normalize('NFKD').replace(/\p{M}/gu,'').replace(/[^\p{L}\p{N}]+/gu,' ').trim();
 const smartAliases=i=>['bot chase nextbot studio image son audio voix','physics build tools construction','roulette chaos random','tsunami extreme traffic 500km h tornado lspdfr police','powers strength','ads pub','cj','favorites favoris wheel shortcuts','super speed sprint course vitesse','dont stop driving drive driving conduite vitesse'][i]||'';
 function near(a,b){
  if(a.length<4||Math.abs(a.length-b.length)>1)return false;
  if(a.length>b.length)[a,b]=[b,a];
  let i=0;while(i<a.length&&a[i]===b[i])i++;
  if(i===a.length)return true;
  if(a.length!==b.length)return a.slice(i)===b.slice(i+1);
  return a.slice(i+1)===b.slice(i+1)||(a[i]===b[i+1]&&a[i+1]===b[i]&&a.slice(i+2)===b.slice(i+2));
 }
 function smartMatches(text,query){
  const n=norm(text),tokens=n.split(' ');
  return norm(query).split(' ').every(k=>n.includes(k)||tokens.some(x=>near(k,x)));
 }
 const smartEntry=()=>'<button class="smartKey" data-act="smartSearchOpen" aria-keyshortcuts="Control+k" title="'+esc(word('search'))+'" aria-label="'+esc(word('search'))+'">'+icon('search')+'<kbd>Ctrl K</kbd></button>';
 const tools=()=>[['controllerOpen','arcade',word('controls'),word('keys'),'controller designer keyboard hotkeys remap manette gamepad'],['vaultRead','backup',word('vault'),word('transfer'),'save vault import export backup partie gta vi sarc vodka']];
 const controlTitle=()=>word('controls');
 function utilityModules(){
  return '<section class="utilityModules"><h3>'+esc(word('tools'))+'</h3><div>'+tools().map(([action,ico,name,sub])=>
   '<button data-act="'+action+'"><i>'+icon(ico)+'</i><span>'+esc(name)+'<small>'+esc(sub)+'</small></span>'+icon('next')+'</button>').join('')+'</div></section>';
 }
 function updateUtilities(){
  const section=$('.utilityModules');if(!section)return;
  const items=tools();
  let any=false;
  section.querySelectorAll('button').forEach((el,i)=>{
   el.hidden=(moduleCategory!=='all'&&moduleCategory!=='utility')||filter!==0||!smartMatches(items[i].join(' '),q);
   if(!el.hidden)any=true;
  });
  section.hidden=!any;
  const empty=$('#cards .empty');
  if(empty)empty.hidden=any;
 }
 let choices=[],rows=[],pos=0,stamp=0,vaultRows=[],ticket='';
 function searchRows(){
  const moduleRows=mods().map(([name,desc,more],i)=>['detail',slugs[i],name,section().library,desc+' '+more+' '+smartAliases(i),i]);
  const wk=section().workshop;
  return [...moduleRows,...tools(),
   ['detail','nextbots',word('bot'),'Nextbots','voice image son audio',0],
   ['look','cj',word('actor'),wk,'outfits idle pose expression animation clothes tenues hair salon skin vêtements'],
   ['guns','tools',window.smartCategory('weapons'),wk,'armes weapons attachment guns firearm'],
   ['car','files',window.smartCategory('vehicles'),wk,'garage car vehicles voiture wheels paint'],
   ['saved','workshop',t('My creations'),wk,'packs presets saved creations'],
   ['mods','mods',installedMods.text('name'),'Mango Manager','asi lua plugins gta6-mods.fr scripts mods'],
   ['settings','settings',section().settings,'Mango Manager','options langue language'],
   ...window.mangoOverlay?[]:[['files','files',t('Installation'),section().settings,'mods game files']],
   ['layout','profiles',window.layoutText('Menu layout'),section().settings,'F11 layout disposition'],
   ...rows.map(x=>['layout','library',x.label,'F11  /  '+window.smartCategory(x.category),x.id+' '+x.category,x.id])];
 }
 // Store only internal command identifiers, never queries, save names or file paths.
 const keyOf=row=>row[0]+'|'+row[1]+'|'+String(row[5]??'');
 function recent(){try{const ids=JSON.parse(localStorage.quickIds||'[]');return Array.isArray(ids)?ids.filter(k=>typeof k==='string').slice(0,4):[];}catch{return [];}}
 let catalog=[];
 function indexRows(){
  catalog=searchRows().map(row=>({row,title:norm(row[2]),all:norm(row.slice(2,5).join(' ')),key:keyOf(row)}));
 }
 function filterResults(){
  const input=$('#smartQuery');
  if(!input)return;
  const query=norm(input.value),list=$('#smartList');
  const keys=query?[]:recent(),parts=query.split(' ');
  const rank=({title,all,row,key})=>{
   if(!query){
    const idx=keys.indexOf(key);
    if(idx>=0)return 12-idx;
    if(row[0]==='layout'&&row[5]!==undefined)return 0;
    if(row[0]==='detail'&&shelfPins().includes(row[1]))return 5;
    return 1;
   }
   if(title===query)return 20;
   if(title.startsWith(query))return 16;
   if(title.includes(query))return 12;
   if(parts.every(k=>all.includes(k)))return 8;
   if(smartMatches(title,query))return 4;
   return 0;
  };
  // Aliases such as Nextbot Studio open the same command. Keep the best
  // matching label, preferring the module name on ties and in recent items.
  const best=new Map();
  for(const entry of catalog){
   const score=rank(entry);
   if(score>(best.get(entry.key)?.score??0))best.set(entry.key,{score,row:entry.row});
  }
  choices=Array.from(best.values()).sort((a,b)=>b.score-a.score).map(x=>x.row);
  pos=0;
  const seen=choices.filter(r=>keys.includes(keyOf(r))).length;
  list.innerHTML=choices.map((row,i)=>{
   const [,ico,name,sub]=row;
   const header=!i&&seen?'<div class="recentLine">'+icon('clock')+esc(shelfText('recent'))+'</div>':'';
   const on=row[0]==='detail'&&enabled(row[5]);
   return header+'<button role="option" class="'+(seen&&i===seen?'sectionStart':'')+'" id="smartRow'+i+'" data-act="smartPick:'+i+'" tabindex="-1">'+icon(ico)+'<strong>'+esc(name)+'</strong>'+(on?'<i class="liveDot" title="'+esc(t('Enabled','Activés'))+'"></i>':'')+'<small>'+esc(sub)+'</small>'+icon('next')+'</button>';
  }).join('')||'<p>'+esc(word('empty'))+'</p>';
  $('#forgetCommands').hidden=keys.length===0;
  list.scrollTop=0;highlight();
 }
 function highlight(){
  const input=$('#smartQuery');
  $('#smartList [aria-selected=true]')?.setAttribute('aria-selected','false');
  const pick=$('#smartRow'+pos);
  if(!pick){input.removeAttribute('aria-activedescendant');return;}
  input.setAttribute('aria-activedescendant',pick.id);pick.setAttribute('aria-selected','true');if(pos)pick.scrollIntoView({block:'nearest'});else $('#smartList').scrollTop=0;
 }
 function palette(){
  if(!meta?.ready||document.querySelector('dialog[open]')||!$('#opening').hidden||$('#content').inert)return;
  activeId=-1;rows=[];
  show('<section class="smartPalette"><h2>'+esc(word('search'))+'</h2><label>'+icon('search')+'<input autocomplete="off" type="text" role="combobox" aria-expanded="true" aria-controls="smartList" id="smartQuery" maxlength="80" placeholder="'+esc(word('hint'))+'" aria-label="'+esc(word('search'))+'"></label><div id="smartList" role="listbox"></div><footer class="shortcutHints"><kbd>↑</kbd><kbd>↓</kbd>'+esc(shelfText('browse'))+'<kbd>↵</kbd>'+esc(shelfText('open'))+'<button id="forgetCommands" hidden>'+esc(shelfText('forget'))+'</button></footer></section>');
  const input=$('#smartQuery');input.oninput=filterResults;
  input.onkeydown=e=>{
   if(e.isComposing||!choices.length)return;
   if(e.key==='Enter'){e.preventDefault();e.stopPropagation();pick(pos);}
   else if(['ArrowUp','ArrowDown'].includes(e.key)){e.preventDefault();pos=(pos+choices.length+(e.key==='ArrowDown'?1:-1))%choices.length;highlight();}
  };
  $('#forgetCommands').onclick=()=>{localStorage.removeItem('quickIds');filterResults();input.focus();};
  indexRows();filterResults();input.focus();send('smartCatalog');
 }
 document.addEventListener('keydown',e=>{
  if(e.ctrlKey&&!e.altKey&&!e.shiftKey&&e.key.toLowerCase()==='k'&&!e.isComposing&&!e.repeat){
   e.preventDefault();palette();
  }
 });
 function pick(i){
  if(!choices[i])return;
  const [action,,,,,id]=choices[i],picked=keyOf(choices[i]);
  localStorage.quickIds=JSON.stringify([picked,...recent().filter(k=>k!==picked)].slice(0,4));
  dismiss();
  if(action==='detail')detail(id);
  else if(action==='controllerOpen')controllerClick(action);
  else if(action==='vaultRead')vault(action);
  else if(action==='layout')window.openLayoutEditor(id);
  else if(['look','car','guns','saved'].includes(action)){
   if(draft&&desk){openDesk();selectSection(action);refreshDesk(true,false);}
   else openDesk('browse-'+action);
  }else visitManagerPage(action);
 }
 function vaultFrame(html){
  activeId=-1;
  show('<section class="storyVault"><div class="vaultTop"><i>'+icon('backup')+'</i><div><small>GTA VI  /  VODKA</small><h2>'+esc(word('vault'))+'</h2></div></div>'+html+'</section>');
 }
 function vault(action,id){
  stamp++;
  if(window.mangoOverlay||meta.running){
   vaultFrame('<p>'+esc(word('running'))+'</p>');return;
  }
  const params={stamp};
  if(action==='vaultExport')params.revision=vaultRows[id]?.revision;
  if(action==='vaultCommit')params.ticket=ticket;
  ticket='';
  vaultFrame('<p aria-busy="true">'+icon('refresh')+' …</p>');
  send(action,params);
 }
 function vaultReply(d){
  if(d.stamp!==stamp||!modal.open||!$('.storyVault'))return;
  if(d.code){
   vaultFrame('<p role="alert">'+esc(word(d.code))+'</p>'+btn('vaultRead',t('Back'),'backup'));return;
  }
  const note='<p>'+esc(word('locked'))+'</p>';
  if(d.ticket){
   ticket=d.ticket;
   vaultFrame(note+'<div class="slotRoute">'+esc(d.from)+' → <strong>'+esc(d.target)+'</strong><small>'+Math.ceil(d.size/1024)+' KiB</small></div><div class="between">'+btn('vaultRead',t('Cancel'))+btn('vaultCommit',word('import'),'download','primary')+'</div>');return;
  }
  vaultRows=d.slots||[];
  const result=d.done?'<div class="vaultDone" role="status">'+icon('check')+esc(d.done==='export'?word('exported'):word('imported')+' · '+d.done)+'</div>':'';
  vaultFrame(note+result+'<div class="slotList">'+vaultRows.map((x,i)=>'<div><div><strong>'+esc(x.name)+'</strong><small>'+esc(new Date(x.date).toLocaleString(languageCode(),{dateStyle:'medium',timeStyle:'short'}))+' · '+Math.ceil(x.size/1024)+' KiB</small></div>'+btn('vaultExport:'+i,word('export'),'upload')+'</div>').join('')+'</div>'+
   '<details><summary>'+icon('folder')+' '+esc(word('folder'))+'</summary>'+esc(d.folder)+'</details><div class="vaultButtons">'+btn('vaultFile',word('import')+' · .mangosave','download','primary')+btn('vaultFolder',word('raw'),'folder')+'</div>');
 }
 function toolClick(action,id){
  if(action==='smartSearchOpen')palette();
  else if(action==='smartPick')pick(+id);
  else if(action.startsWith('vault'))vault(action,id);
  else return false;
  return true;
 }
 function toolResponse(d){
  if(!['smartCatalog','moduleCheck','vault'].includes(d.type))return false;
  if(d.session!==meta.generation)return true;
  if(d.type==='vault')vaultReply(d);
  if(d.type==='smartCatalog'&&d.language===languageCode()&&modal.open&&$('#smartQuery')){
   const current=choices[pos],top=$('#smartList').scrollTop;
   const moved=pos>0||top>0;
   rows=d.rows;indexRows();filterResults();
   if(current&&moved){
    const same=choices.findIndex(x=>keyOf(x)===keyOf(current));
    if(same>=0){pos=same;$('#smartList').scrollTop=top;highlight();}
   }
  }
  if(d.type==='moduleCheck'&&modal.open&&activeId===d.id&&d.errorText&&$('.modulePower')&&!enabled(d.id)){
   $('.modulePower').disabled=true;
   const action=d.errorText.startsWith('Favorites shortcut conflict.')?btn('controllerOpen',word('controls'),'arcade','ghost'):'';
   $('.moduleSheet .dialogBody')?.insertAdjacentHTML('afterbegin','<div class="compatNote" role="alert">'+icon('info')+'<span>'+esc(mangoLabel(d.errorText))+action+'</span></div>');
  }
  return true;
 }
 return {smartEntry,smartAliases,smartMatches,toolClick,toolResponse,utilityModules,updateUtilities,controlTitle};
})();
