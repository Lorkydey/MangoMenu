'use strict';
const {controllerEntry,controllerClick,controllerResponse}=(()=>{
 const words={
  title:['Controller Designer','Configuration des commandes','Tastenbelegung','Configurar controles','Configurar comandos','Настройка управления','Tuş ayarları','按键设置'],
  intro:['Assign a key or two controller buttons to each menu action.','Associe une touche ou deux boutons de manette à chaque action du menu.','Weise jeder Menüaktion eine Taste oder zwei Controller-Tasten zu.','Asigna una tecla o dos botones del mando a cada acción del menú.','Atribua uma tecla ou dois botões do controle a cada ação do menu.','Назначь клавишу или две кнопки геймпада для каждого действия меню.','Her menü eylemine bir tuş veya iki kumanda düğmesi ata.','为各项菜单操作分配一个按键或两个手柄按钮。'],
  open:['Edit controls','Configurer','Bearbeiten','Editar controles','Editar controles','Настроить','Düzenle','编辑按键'],
  action:['Menu action','Action du menu','Menüaktion','Acción del menú','Ação do menu','Действие меню','Menü eylemi','菜单操作'],
  key:['Keyboard','Clavier','Tastatur','Teclado','Teclado','Клавиатура','Klavye','键盘'],
  pad:['Controller','Manette','Controller','Mando','Controle','Геймпад','Kumanda','手柄'],
  auto:['Auto','Auto','Auto','Auto','Auto','Авто','Otomatik','自动'],
  none:['None','Aucun','Keine','Ninguno','Nenhum','Нет','Yok','无'],
  reset:['Defaults','Par défaut','Standard','Predeterminados','Padrão','По умолчанию','Varsayılan','恢复默认'],
  clean:['Clean recording','Enregistrement sans interface','Aufnahme ohne HUD','Grabar sin interfaz','Gravar sem interface','Запись без интерфейса','Arayüzsüz kayıt','纯净录制'],
  menu:['Open / close menu','Ouvrir / fermer le menu','Menü öffnen / schließen','Abrir / cerrar menú','Abrir / fechar menu','Открыть / закрыть меню','Menüyü aç / kapat','打开或关闭菜单'],
  ghost:['Ghost observer','Mode spectateur','Geistbeobachter','Observador fantasma','Observador fantasma','Призрачный наблюдатель','Hayalet gözlemci','幽灵观察'],
  noclip:['Noclip','Vol libre','Noclip','Vuelo libre','Voo livre','Полёт сквозь объекты','Serbest uçuş','穿墙飞行'],
  first_person:['First person','Vue à la première personne','Egoperspektive','Primera persona','Primeira pessoa','Вид от первого лица','Birinci şahıs','第一人称'],
  waypoint:['Teleport to waypoint','Se téléporter au repère','Zum Wegpunkt teleportieren','Teletransporte al destino','Teleportar ao destino','Телепорт к метке','İşarete ışınlan','传送至导航点'],
  undo_teleport:['Undo last teleport','Annuler la téléportation','Teleport rückgängig machen','Deshacer teletransporte','Desfazer teleporte','Отменить телепорт','Işınlanmayı geri al','撤销上次传送'],
  auto_drive:['Drive to waypoint','Conduite auto vers le repère','Zum Wegpunkt fahren','Conducir al destino','Dirigir até o destino','Автопилот до метки','İşarete otomatik sür','自动驾驶至导航点'],
  vehicle_jump:['Vehicle jump','Saut du véhicule','Fahrzeugsprung','Salto del vehículo','Salto do veículo','Прыжок машины','Araçla zıpla','车辆跳跃'],
  restore_character:['Restore character','Rétablir le personnage','Figur wiederherstellen','Restaurar personaje','Restaurar personagem','Вернуть персонажа','Karakteri geri yükle','恢复角色'],
  reload_plugins:['Reload plugins','Recharger les plugins','Plugins neu laden','Recargar plugins','Recarregar plugins','Перезагрузить плагины','Eklentileri yeniden yükle','重新加载插件'],
  favorites_wheel:['Favorites wheel','Roue des favoris','Favoritenrad','Rueda de favoritos','Roda de favoritos','Колесо избранного','Favoriler çarkı','收藏轮盘'],
  pair:['Choose two different buttons.','Choisis deux boutons compatibles.','Wähle zwei passende Tasten.','Elige dos botones compatibles.','Escolha dois botões compatíveis.','Выбери две совместимые кнопки.','İki uyumlu düğme seç.','请选择两个兼容的按钮。'],
  wheel:['The wheel uses B to cancel. LB + RB is reserved.','B annule la sélection. LB + RB est réservé.','B bricht ab. LB + RB ist reserviert.','B cancela. LB + RB está reservado.','B cancela. LB + RB está reservado.','B отменяет выбор. LB + RB зарезервировано.','B iptal eder. LB + RB ayrılmıştır.','B 用于取消。LB + RB 已保留。'],
  used:['In use by','Déjà utilisé par','Belegt durch','En uso por','Em uso por','Используется для','Kullanan','已占用'],
  shared:['Also used by','Également utilisée par','Auch belegt durch','También la usa','Também usada por','Также используется для','Ayrıca kullanan','同时用于'],
  migrated:['Unavailable key reset to Auto','Touche indisponible remise sur Auto','Nicht verfügbare Taste auf Auto zurückgesetzt','Tecla no disponible restablecida a Auto','Tecla indisponível redefinida para Auto','Занятая клавиша заменена на «Авто»','Kullanılamayan tuş Otomatik olarak sıfırlandı','不可用的按键已重置为自动'],
  review:['Review keys','Vérifier les touches','Tasten prüfen','Revisar teclas','Verificar teclas','Проверить клавиши','Tuşları incele','检查按键'],
  invalid:['Resolve conflicts','Résoudre les conflits','Konflikte beheben','Resolver conflictos','Resolver conflitos','Устранить конфликты','Çakışmaları çöz','解决冲突'],
  clear:['No conflicts found','Aucun conflit détecté','Keine Konflikte gefunden','Sin conflictos','Nenhum conflito','Конфликтов нет','Çakışma yok','未发现冲突'],
  changed:['Settings changed. Reopen the designer.','Les réglages ont changé. Rouvre cet éditeur.','Einstellungen geändert. Editor erneut öffnen.','Los ajustes cambiaron. Abre el editor de nuevo.','Os ajustes mudaram. Reabra o editor.','Настройки изменились. Открой редактор заново.','Ayarlar değişti. Düzenleyiciyi yeniden aç.','设置已更改，请重新打开编辑器。'],
  running:['Close the game before applying.','Ferme le jeu avant d’appliquer.','Schließe zuerst das Spiel.','Cierra el juego antes de aplicar.','Feche o jogo antes de aplicar.','Перед применением закрой игру.','Uygulamadan önce oyunu kapat.','应用前请先关闭游戏。'],
  failed:['Check access to settings.ini.','Vérifie l’accès à settings.ini.','Zugriff auf settings.ini prüfen.','Comprueba el acceso a settings.ini.','Verifique o acesso a settings.ini.','Проверь доступ к settings.ini.','settings.ini erişimini kontrol et.','请检查 settings.ini 的访问权限。'],
  apply:['Apply controls','Appliquer','Übernehmen','Aplicar','Aplicar','Применить','Uygula','应用设置'],
  saved:['Controls saved for the next launch.','Commandes enregistrées pour le prochain démarrage.','Steuerung für den nächsten Start gespeichert.','Controles guardados para el próximo inicio.','Controles salvos para a próxima inicialização.','Настройки сохранены до следующего запуска.','Kontroller sonraki açılış için kaydedildi.','按键设置已保存，下次启动时生效。'],
  inactive:['Enable the wheel in Library.','Active la roue dans la bibliothèque.','Rad in der Bibliothek aktivieren.','Activa la rueda en la biblioteca.','Ative a roda na biblioteca.','Включи колесо в библиотеке.','Çarkı kütüphaneden etkinleştir.','请在库中启用轮盘。']
 };
 const word=k=>words[k][Math.max(0,['en','fr','de','es','pt','ru','tr','zh'].indexOf(languageCode()))];
 const families=['Xbox','PlayStation','Nintendo'];
 // Same physical order as ui.cpp. The INI always uses the Xbox names.
 const labels=[[],['L1','R1','L2','R2','L3','R3','Share','Options','Cross','Circle','Square','Triangle'],
  ['L','R','ZL','ZR','L Stick','R Stick','−','+','B','A','Y','X']];
 const arrows={Up:'↑',Down:'↓',Left:'←',Right:'→'};
 let model=null,ticket=0,family=0,saving=false,approved=false;
 const panel=()=>modal.open&&$('#controllerDesigner');
 const controllerEntry=()=>meta.ready?line(word('title'),word('intro'),btn('controllerOpen',word('open'),'arcade')):'';
 const bindingLabel=(s,i)=>labels[family][i]||arrows[s]||s;
 const title=()=>'<h2 id="modalName">'+esc(word('title'))+'</h2>';
 function open(){
  activeId=-1;model=null;saving=approved=false;
  show('<section id="controllerDesigner"><div class="controllerTop">'+title()+'<p>…</p></div></section>');
  send('controllerRead',{ticket:++ticket});
 }
 function keyLabel(i,name){
  if(name==='none')return word('none');
  if(name!=='auto')return name;
  if(model.keys[i]!=='auto')return word('auto');
  const actual=model.check.effective[i];
  if(actual==='none'&&model.runtime==='darner'&&model.names[i]==='ghost')return word('auto')+' · '+word('none');
  return actual==='none'?word('auto'):word('auto')+' · '+actual;
 }
 function row(name,i){
  const key=model.keys[i],pad=model.pads[i].split('+'),label=word(name);
  const keys=['auto',...(i?['none']:[]),...model.options];
  const options=model.buttons.map(bindingLabel);
  const keyChoice=name==='reload_plugins'?'<span class="controllerLocked" title="ViceHook.ini">'+
    esc(keyLabel(i,key))+' <small>ViceHook</small></span>':choice('controllerKey'+i,label+' · '+word('key'),keys.map(k=>keyLabel(i,k)),keys.indexOf(key));
  const padChoice=(slot,n)=>choice('controller'+slot+i,label+' · '+word('pad')+' '+(n+1),
   [n?'—':word('none'),...options],model.buttons.indexOf(pad[n])+1);
  const hint=name==='ghost'&&model.runtime==='darner'?'<small>F9 · '+esc(word('used'))+' Darner (FPS)</small>':
   name==='favorites_wheel'&&!enabled(7)?'<small>'+esc(word('inactive'))+'</small>':'';
  return '<div class="controllerRow" id="controllerRow'+i+'"><div>'+esc(label)+hint+'</div>'+
    keyChoice+'<div class="controllerPair">'+padChoice('A',0)+'<span>+</span>'+padChoice('B',1)+'</div>'+
    '<small class="controllerIssue"></small></div>';
 }
 function renderRows(focus){
  const body=$('#controllerRows'),top=body.scrollTop;
  body.innerHTML=model.names.map(row).join('');
  body.scrollTop=top;
  if(focus)$('#'+focus)?.focus({preventScroll:true});
 }
 function draw(){
  $('#controllerDesigner').innerHTML='<div class="controllerTop"><div>'+title()+'<p>'+esc(word('intro'))+'</p></div>'+
   choice('controllerFamily',word('pad'),families,family,'arcade')+'</div>'+
   '<div class="controllerHead"><span>'+esc(word('action'))+' · '+esc(model.runtime.toUpperCase())+'</span><span>'+esc(word('key'))+'</span><span>'+esc(word('pad'))+'</span></div>'+
   '<div id="controllerRows"></div><div class="controllerBottom">'+btn('controllerReset',word('reset'),'backup','ghost')+
   '<span id="controllerStatus" role="status"></span>'+btn('controllerSave',word('apply'),'check','primary')+'</div>';
  renderRows();feedback();
 }
 function problem(detail){
  if(!detail)return '';
  if(detail==='@pair')return word('pair');
  if(detail==='@wheel')return word('wheel');
  const owner=model.names.includes(detail)?word(detail):detail.replace('@wheel',word('favorites_wheel'));
  return word('used')+' '+owner;
 }
 const applyButton=()=>$('[data-act="controllerSave"]');
 function feedback(){
  const {check,names}=model;
  let count=0,warnings=0;
  names.forEach((name,i)=>{
   const el=$('#controllerRow'+i),kb=check.keyboard[i]||(name==='favorites_wheel'&&check.wheelFallback),pad=check.controller[i];
   const issue=el.querySelector('.controllerIssue');
   const kind=name==='favorites_wheel'&&kb===check.wheelFallback?'Alt+X':word('key');
   const shared=check.shared?.[i],migrated=check.migrated?.[i];
   issue.textContent=[kb?kind+' · '+problem(kb):'',pad?word('pad')+' · '+problem(pad):'',
    migrated?migrated+' · '+word('migrated'):'',shared?word('shared')+' '+shared:''].filter(Boolean).join(' / ');
   if(kb||pad)count++;
   if(shared||migrated)warnings++;
   el.classList.toggle('hasConflict',!!(kb||pad));
   el.classList.toggle('hasWarning',!!(shared||migrated)&&!(kb||pad));
   el.querySelectorAll('select').forEach(select=>{
    select.setAttribute('aria-invalid',String(!!(select.id.startsWith('controllerKey')?kb:pad)));
   });
   const key=$('#controllerKey'+i);
   if(key){
    key.options[0].textContent=keyLabel(i,'auto');
    key.parentElement.querySelector('strong').textContent=keyLabel(i,model.keys[i]);
   }
  });
  const blocked=window.mangoOverlay||meta.running;
  approved=check.valid&&check.dirty&&!blocked;
  applyButton().disabled=!approved;
  $('#controllerStatus').innerHTML=count?btn('controllerConflict',word('invalid')+' ('+count+')','info','ghost'):
   warnings&&!blocked?btn('controllerReview',word('review')+' ('+warnings+')','info','ghost'):
   esc(word(blocked?'running':'clear'));
 }
 function request(action){
  saving=action==='controllerSave';approved=false;
  applyButton().disabled=true;
  $('#controllerStatus').textContent='…';
  $('#controllerRows').inert=saving;
  send(action,{ticket:++ticket,session:model.session,revision:model.revision,keys:model.keys,pads:model.pads});
 }
 document.addEventListener('change',e=>{
  if(!model||!panel()||saving)return;
  const {id,selectedIndex:n}=e.target;
  if(id==='controllerFamily'){
   family=n;e.target.parentElement.querySelector('strong').textContent=families[n];renderRows();request('controllerCheck');return;
  }
  const found=/^controller(Key|A|B)(\d+)$/.exec(id);
  if(!found)return;
  const [,part,index]=found,i=Number(index);
  if(part==='Key')model.keys[i]=['auto',...(i?['none']:[]),...model.options][n];
  else {
   const pair=model.pads[i]==='none'?['','']:model.pads[i].split('+');
   const slot=part==='A'?0:1;
   pair[slot]=model.buttons[n-1]||'';
   model.pads[i]=!pair[slot]?'none':pair.join('+');
  }
  renderRows(id);request('controllerCheck');
 });
 function controllerClick(action){
  if(!action.startsWith('controller'))return false;
  if(action==='controllerOpen'){open();return true;}
  if(!model||!panel()||saving)return true;
  if(action==='controllerReset'){
   model.names.forEach((name,i)=>{
    if(name!=='reload_plugins')model.keys[i]='auto';
    model.pads[i]=i?'none':'RB+Left';
   });
   renderRows();request('controllerCheck');
  }else if(action==='controllerConflict'){
   const first=$('#controllerRows [aria-invalid="true"]');
   first?.scrollIntoView({block:'center'});first?.focus({preventScroll:true});
  }else if(action==='controllerReview'){
   $('#controllerRows .hasWarning')?.scrollIntoView({block:'center'});
  }else if(action==='controllerSave'&&approved){
   if(meta.running||window.mangoOverlay)feedback();else request('controllerSave');
  }
  return true;
 }
 function controllerResponse(d){
  if(!d.type?.startsWith('controller'))return false;
  if(d.ticket!==ticket||d.session!==meta.generation||!panel())return true;
  saving=false;
  if(d.type==='controllerError'){
   if(model){
    $('#controllerRows').inert=false;
    $('#controllerStatus').textContent=word(d.code);
   }else $('#controllerDesigner p').textContent=word(d.code);
  }else if(d.type==='controllerRead'){
   model=d;draw();
  }else if(d.type==='controllerCheck'&&model){
   model.check=d.check;feedback();
  }else if(d.type==='controllerSave'){
   model=null;dismiss();msg(word('saved'));
  }
  return true;
 }
 return {controllerEntry,controllerClick,controllerResponse};
})();
