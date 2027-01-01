'use strict';
// Catalogue entries describe a possible origin, never authenticity or compatibility.
// Unknown files are first-class entries. No local paths are sent to the catalogue.
const installedMods=(()=>{
 const labels={
  nav:'Mods|Mods|Mods|Mods|Mods|Моды|Modlar|模组',
  name:'Installed mods|Mods installés|Installierte Mods|Mods instalados|Mods instalados|Установленные моды|Yüklü modlar|已安装的模组',
  all:'All files|Tous les fichiers|Alle Dateien|Todos los archivos|Todos os arquivos|Все файлы|Tüm dosyalar|所有文件',
  onState:'Enabled|Activé|Aktiv|Activado|Ativo|Включён|Açık|已启用',
  offState:'Disabled|Désactivé|Inaktiv|Desactivado|Desativado|Отключён|Kapalı|已禁用',
  enabled:'Enabled|Activés|Aktiv|Activados|Ativos|Включены|Açık|已启用',
  disabled:'Disabled|Désactivés|Inaktiv|Desactivados|Desativados|Отключены|Kapalı|已禁用',
  linked:'Listed|Référencés|Gelistet|Con ficha|Catalogados|В каталоге|Katalogda|已收录',
  duplicates:'Duplicates|Doublons|Duplikate|Duplicados|Duplicados|Дубликаты|Yinelenenler|重复项',
  paths:'File locations|Emplacements des fichiers|Dateispeicherorte|Ubicaciones de archivos|Locais dos arquivos|Расположение файлов|Dosya konumları|文件位置',
  duplicate:'Duplicate name|Nom en double|Doppelter Name|Nombre repetido|Nome duplicado|Повтор имени|Aynı ad|文件重名',
  local:'Local file|Fichier local|Lokale Datei|Archivo local|Arquivo local|Локальный файл|Yerel dosya|本地文件',
  refresh:'Rescan|Actualiser|Neu suchen|Buscar de nuevo|Atualizar|Обновить|Yeniden tara|重新扫描',
  found:'Matched by filename|Identifié par nom de fichier|Nach Dateiname zugeordnet|Coincidencia por nombre|Por nome de arquivo|По имени файла|Dosya adı eşleşti|按文件名匹配',
  note:'Catalogue matches use filenames only. Your file list stays on this PC.|Comparaison par nom de fichier uniquement. La liste reste sur ce PC.|Abgleich nur nach Dateinamen. Deine Liste bleibt auf diesem PC.|Solo se comparan los nombres. La lista se queda en este PC.|Comparamos só os nomes. A lista fica neste PC.|Сверяем только имена файлов. Список остаётся на этом ПК.|Sadece dosya adları eşleştirilir. Liste bu bilgisayarda kalır.|仅按文件名匹配。文件列表只保留在此电脑上。',
  query:'Search mods and folders|Rechercher un mod ou dossier|Mods und Ordner suchen|Buscar mods y carpetas|Buscar mods e pastas|Поиск модов и папок|Mod veya klasör ara|搜索模组和文件夹',
  scan:'Scanning local files…|Détection en cours…|Suche läuft…|Buscando archivos…|Buscando arquivos…|Поиск файлов…|Taranıyor…|正在扫描本地文件…',
  none:'No mods found in this installation|Aucun mod détecté sur cette installation|Keine Mods in dieser Installation|No hay mods en esta instalación|Nenhum mod nesta instalação|Моды не найдены|Bu kurulumda mod bulunamadı|当前安装中未找到模组',
  clear:'Clear filters|Réinitialiser les filtres|Filter löschen|Borrar filtros|Limpar filtros|Сбросить фильтры|Filtreleri temizle|清空筛选',
  noMatch:'No matching files|Aucun fichier correspondant|Keine passenden Dateien|Sin coincidencias|Nenhum resultado|Нет совпадений|Sonuç yok|没有匹配的文件',
  running:'Close the game to change external mods.|Ferme le jeu pour modifier les mods externes.|Schließe das Spiel, um externe Mods zu ändern.|Cierra el juego para cambiar mods externos.|Feche o jogo para alterar mods externos.|Закрой игру для изменения внешних модов.|Harici modları değiştirmek için oyunu kapat.|请先关闭游戏再修改外部模组。',
  protected:'Read only|Lecture seule|Schreibgeschützt|Solo lectura|Só leitura|Только чтение|Salt okunur|只读',
  conflict:'Filename conflict|Conflit de noms|Namenskonflikt|Conflicto de nombres|Conflito de nomes|Конфликт имён|Dosya adı çakışması|文件名冲突',
  changed:'Files changed. Rescan to continue.|Fichiers modifiés. Relance la détection.|Änderungen erkannt. Erneut suchen.|Archivos modificados. Vuelve a buscar.|Arquivos alterados. Atualize.|Файлы изменены. Обнови список.|Dosyalar değişti. Yeniden tara.|文件已更改，请重新扫描。',
  unavailable:'Mods folder unavailable|Dossier des mods indisponible|Mods-Ordner nicht verfügbar|Carpeta no disponible|Pasta indisponível|Папка недоступна|Klasöre erişilemiyor|模组文件夹不可用',
  partial:'Some files could not be scanned.|Certains fichiers n’ont pas pu être analysés.|Einige Dateien wurden übersprungen.|No se analizaron todos los archivos.|Alguns arquivos não puderam ser lidos.|Некоторые файлы не проверены.|Bazı dosyalar taranamadı.|部分文件无法扫描。',
  busy:'An operation is already in progress.|Une opération est déjà en cours.|Vorgang läuft bereits.|Hay una operación en curso.|Operação em andamento.|Операция уже выполняется.|İşlem devam ediyor.|操作正在进行中。',
  failed:'Unable to complete this action.|Impossible de terminer cette action.|Aktion fehlgeschlagen.|No se pudo completar.|Falha na operação.|Ошибка операции.|İşlem başarısız.|操作失败。',
  off:'Disable mod|Désactiver le mod|Mod deaktivieren|Desactivar mod|Desativar mod|Отключить мод|Modu kapat|禁用模组',
  on:'Enable mod|Activer le mod|Mod aktivieren|Activar mod|Ativar mod|Включить мод|Modu aç|启用模组',
  saved:'Mod updated|Modification enregistrée|Mod geändert|Mod actualizado|Mod atualizado|Мод изменён|Mod güncellendi|模组已更新',
  caution:'Only this file will be renamed. Changes apply next launch. Only enable mods you trust.|Seul ce fichier sera renommé. Effet au prochain lancement. Active uniquement les mods de confiance.|Nur diese Datei wird umbenannt. Gilt ab dem nächsten Start. Aktiviere nur vertrauenswürdige Mods.|Solo se renombra este archivo. Se aplica al reiniciar. Activa solo mods fiables.|Apenas este arquivo será renomeado. Vale no próximo início. Ative apenas mods confiáveis.|Переименуется только этот файл. Вступит в силу после перезапуска. Включай только проверенные моды.|Sadece bu dosya yeniden adlandırılır. Sonraki açılışta uygulanır. Sadece güvendiğin modları aç.|仅重命名此文件，下次启动时生效。请只启用可信模组。',
  index:'Mod catalogue|Catalogue de mods|Mod-Katalog|Catálogo de mods|Catálogo de mods|Каталог модов|Mod kataloğu|模组目录',
  check:'Scan again after closing the game.|Actualise après avoir fermé le jeu.|Nach Spielende erneut suchen.|Actualiza al cerrar el juego.|Atualize ao fechar o jogo.|После выхода обнови список.|Oyunu kapattıktan sonra yeniden tara.|关闭游戏后重新扫描。'
 };
 const text=key=>(labels[key]||labels.failed).split('|')[['en','fr','de','es','pt','ru','tr','zh'].indexOf(languageCode())]||labels.failed.split('|')[0];
 function buildIndex(catalogue){
  const out=new Map();
  for(const entry of catalogue){
   const route=/^https:\/\/gta6-mods\.fr\/(?:en\/)?([a-z0-9][a-z0-9-]{0,199})\/$/.exec(entry.url);
   if(!route||!entry.title||!entry.file||/[\/\\]/.test(entry.file))continue;
   const name=entry.file.toLowerCase();
   if(out.has(name)&&out.get(name)?.slug!==route[1])out.set(name,null);
   else out.set(name,{title:entry.title,slug:route[1],path:entry.url.slice("https://gta6-mods.fr/".length,-1)});
  }
  return out;
 }
 const catalog=buildIndex(mangoModCatalogue);
 const lookup=file=>catalog.get(file.replace(/\.disabled$/i,'').toLowerCase())||null;
 let session=-1,rows=[],mode='all',query='',report={},pending=false,proposal=null,active=false;
 const open=()=>page==='mods'&&meta?.ready;
 function scan(){
  if(!open()||pending)return;
  pending=true;proposal=null;
  send('modsScan');
  fill();
 }
 function enter(){
  if(session!==meta.generation){
   session=meta.generation;
   rows=[];report={};pending=false;mode='all';query='';proposal=null;active=false;
  }
  if(!active){active=true;scan();}
  else fill();
 }
 function leave(){active=false;}
 function response(d){
  if(d.type!=='modsInventory')return false;
  if(d.session!==session||session!==meta.generation)return true;
  pending=false;proposal=null;
  report=d;
  if(Array.isArray(d.mods)){
   rows=d.mods.map(m=>{
    const listing=lookup(m.file);
    return {...m,listing,terms:[m.file,m.name,m.path,m.ext,listing?.title,listing?'gta6-mods.fr':''].join(' ')};
   });
   if(mode==='duplicates'&&!rows.some(r=>r.duplicate))mode='all';
   rows.sort((a,b)=>Number(b.toggleable)-Number(a.toggleable)||Number(!!b.listing)-Number(!!a.listing)||
       a.file.localeCompare(b.file,mangoLocale(),{numeric:true})||a.path.localeCompare(b.path));
  }
  if(open()){
   fill();
   if(d.changed)msg(text('saved'));
   if(d.error)msg(text(d.error),true);
  }
  return true;
 }
 function view(){
  const loc=meta.targets[meta.selected];
  const root=loc?.mods||loc?.game||'';
  return '<div class="mi"><div class="miTop"><div><h2>'+esc(text('name'))+'</h2><p title="'+esc(root)+'">'+icon('folder')+esc(root)+'</p></div>'+
    '<div class="row">'+(window.mangoOverlay?'':button('folder',t('Open'),'outline','folder'))+btn('miScan',text('refresh'),'refresh','outline')+'</div></div>'+
    '<div class="miBar"><div id="miFilters"></div><label class="field">'+icon('search')+'<input autocomplete="off" type="search" maxlength="160" id="miQuery" placeholder="'+esc(text('query'))+'" aria-label="'+esc(text('query'))+'" value="'+esc(query)+'"></label></div>'+
    '<div id="miNotice" role="status"></div><div id="miFiles"></div>'+
    '<p class="miFoot">'+icon('info')+esc(text('note'))+'</p></div>';
 }
 function allows(r){
  return !pending&&!report.running&&!meta.running&&!window.mangoOverlay&&!report.error&&r.toggleable;
 }
 const formats=new Map();
 function sizeFormatter(bytes){
  const unit=bytes>1048575?'megabyte':'kilobyte',lang=mangoLocale(),id=lang+unit;
  if(!formats.has(id))formats.set(id,new Intl.NumberFormat(lang,{style:'unit',unit,maximumFractionDigits:1}));
  return formats.get(id).format(bytes/(unit==='megabyte'?1048576:1024));
 }
 function comparePaths(row){
  const key=m=>m.file.replace(/\.disabled$/i,'').toLowerCase();
  const name=key(row);
  const matches=rows.filter(m=>key(m)===name);
  if(!row.duplicate||matches.length<2)return;
  activeId=-1;
  show('<section class="dialogBody miCompare"><h2>'+esc(text('paths'))+'</h2><p>'+esc(row.file)+'</p><div>'+matches.map(m=>
   '<article><strong>'+esc(text(m.enabled?'onState':'offState'))+'</strong><span>'+esc(sizeFormatter(m.bytes))+'</span><bdi>'+esc(m.path)+'</bdi></article>').join('')+'</div></section>');
 }
 function card(r,i){
  const file=esc(r.file);
  const title=esc(r.listing?.title||r.name||r.file);
  const label=text(r.enabled?'onState':'offState');
  const disabled=!allows(r);
  const why=disabled?text(report.running||meta.running||window.mangoOverlay?'running':r.reason||report.error||'protected'):'';
  const site=r.listing?'<button type="button" class="miSource" data-act="miPage:'+i+'" title="'+esc(text('found'))+'" '+(window.mangoOverlay?'disabled':'')+'>GTA6-Mods.fr '+icon('arrow')+'</button>':'<small>'+esc(text('local'))+'</small>';
  const bytes=sizeFormatter(r.bytes);
  return '<article data-file="'+esc(r.path)+'" class="miRow '+(r.enabled?'':'miOff')+'"><div class="miFileIcon '+(r.listing?'miKnown':'')+'">'+icon(r.listing?'workshop':'files')+'</div>'+
   '<div class="miId"><strong title="'+title+'">'+title+'</strong><span title="'+esc(r.path)+'"><bdi>'+esc(r.path)+'</bdi></span></div>'+
   (r.duplicate?'<button class="miDupe" data-act="miCompare:'+i+'" title="'+esc(text('paths'))+'">'+esc(text('duplicate'))+icon('next')+'</button>':'')+'<span class="miType">'+esc(r.ext.toUpperCase())+'</span>'+
   '<small class="miBytes">'+esc(bytes)+'</small><div class="miProvider">'+site+'</div>'+
   '<div class="miState"><span'+(why?' title="'+esc(why)+'"':'')+'>'+esc(label)+'</span>'+
   (disabled?'<span class="miLock" title="'+esc(why)+'" aria-label="'+esc(why)+'">'+icon('miLock')+'</span>':
    '<button data-act="miToggle:'+i+'" role="switch" class="toggle" aria-checked="'+r.enabled+'" aria-label="'+esc(text(r.enabled?'off':'on'))+' · '+file+'"></button>')+'</div></article>';
 }
 let visible=[],limit=0;
 function more(){
  const box=$('#miFiles');
  if(!box)return;
  box.querySelector('.miMore')?.remove();
  const next=visible.slice(limit,limit+60);
  limit+=next.length;
  box.insertAdjacentHTML('beforeend',next.map(i=>card(rows[i],i)).join('')+(limit<visible.length?
   btn('miMore',limit+' / '+visible.length,'down','ghost miMore'):''));
 }
 function fill(){
  if(!open()||!$('#miFiles'))return;
  // Keep matching files in view while filtering or typing. No repeated fade on refresh.
  const motion=globalThis.mangoUI?.modPositions();
  const tabs={all:()=>true,enabled:r=>r.enabled,disabled:r=>!r.enabled,linked:r=>r.listing};
  if(rows.some(r=>r.duplicate))tabs.duplicates=r=>r.duplicate;
  const items=[];
  rows.forEach((r,i)=>{
   const key=r.terms;
   if(!query.trim()||smartMatches(key,query.trim()))items.push(i);
  });
  const prev=document.activeElement?.dataset.act;
  $('#miFilters').innerHTML=Object.entries(tabs).map(([k,filter])=>
   '<button type="button" data-act="miFilter:'+k+'" aria-pressed="'+(mode===k)+'">'+esc(text(k))+'<span>'+items.filter(i=>filter(rows[i])).length+'</span></button>').join('');
  if(prev?.startsWith('miFilter:'))$('#miFilters [aria-pressed=true]')?.focus({preventScroll:true});
  $('[data-act="miScan"]').disabled=pending;
  const messages=[pending?'scan':report.error,report.partial?'partial':'',(window.mangoOverlay||report.running||meta.running)?'running':''];
  $('#miNotice').innerHTML=messages.filter(Boolean).map(k=>'<p>'+icon('info')+esc(text(k))+'</p>').join('');
  visible=items.filter(i=>tabs[mode](rows[i]));limit=0;
  $('#miFiles').innerHTML=visible.length||pending||report.error?'':'<div class="miEmpty">'+icon('files')+esc(text(rows.length?'noMatch':'none'))+
    (rows.length?btn('miClear',text('clear'),'refresh','ghost'):'')+'</div>';
  more();
  if(motion)globalThis.mangoUI.moveMods(motion);
 }
 function click(action,id){
  if(!action.startsWith('mi')||!['miScan','miCompare','miFilter','miPage','miToggle','miConfirm','miClear','miMore'].includes(action))return false;
  if(!open())return true;
  const row=rows[Number(id)];
  if(action==='miScan'){scan();}
  else if(action==='miCompare'&&row?.duplicate)comparePaths(row);
  else if(action==='miMore')more();
  else if(action==='miClear'){query='';$('#miQuery').value='';mode='all';fill();}
  else if(action==='miFilter'&&['all','enabled','disabled','linked','duplicates'].includes(id)){mode=id;fill();}
  else if(action==='miPage'&&row?.listing&&!window.mangoOverlay)send('modPage',{slug:row.listing.path});
  else if(action==='miToggle'&&row&&allows(row)){
   proposal=row;
   activeId=-1;
   const title=text(row.enabled?'off':'on');
   show('<div class="dialogBody"><h2>'+esc(title)+'</h2><p>'+esc(text('caution'))+'</p><div class="path"><bdi>'+esc(row.path)+'</bdi></div><div class="between">'+btn('dismiss',t('Cancel'))+btn('miConfirm:'+id,title,'power','primary')+'</div></div>');
  }else if(action==='miConfirm'){
   if(!modal.open||!row||row!==proposal||!allows(row))return true;
   dismiss();proposal=null;pending=true;fill();
   send('modToggle',{id:row.id,enabled:!row.enabled});
  }
  return true;
 }
 document.addEventListener('input',e=>{if(e.target.id==='miQuery'){query=e.target.value;fill();}});
 document.addEventListener('keydown',e=>{if(open()&&!modal.open&&e.ctrlKey&&e.key==='f'){e.preventDefault();$('#miQuery')?.select();}});
 modal.addEventListener('close',()=>{proposal=null;});
 return {click,view,enter,leave,response,text,buildIndex,lookup};
})();
