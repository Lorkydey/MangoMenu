'use strict';
// A separate dialog keeps unsaved edits alive across status refreshes in Settings.
(() => {
 // Columns match the language picker, after English.
 const columns = ['fr','de','es','pt','ru','tr','zh'];
 const words = {
  'Menu layout':['Disposition du menu','Menülayout','Diseño del menú','Layout do menu','Вид меню','Menü düzeni','菜单布局'],
  'Customize the F11 menu.':['Personnalise le menu F11.','Passe das F11-Menü an.','Personaliza el menú F11.','Personalize o menu F11.','Настрой меню F11.','F11 menüsünü özelleştir.','自定义 F11 菜单。'],
  'Modern':['Moderne','Modern','Moderno','Moderno','Современный','Modern','现代'],
  'Classic':['Classique','Klassisch','Clásico','Clássico','Классический','Klasik','经典'],
  'These changes apply to the Modern menu.':['Ces changements s’appliquent au menu moderne.','Diese Änderungen gelten für das moderne Menü.','Estos cambios se aplican al menú moderno.','Estas alterações valem para o menu moderno.','Изменения применяются к современному меню.','Bu değişiklikler modern menü için geçerlidir.','这些更改适用于现代菜单。'],
  'Categories':['Catégories','Kategorien','Categorías','Categorias','Категории','Kategoriler','分类'],
  'Quick Access':['Accès rapide','Schnellzugriff','Acceso rápido','Acesso rápido','Быстрый доступ','Hızlı Erişim','快捷访问'],
  'Money':['Argent','Geld','Dinero','Dinheiro','Деньги','Para','金钱'],
  'Appearance':['Apparence','Darstellung','Aspecto','Aparência','Внешний вид','Görünüş','外观'],
  'Police':['Police','Polizei','Policía','Polícia','Полиция','Polis','警察'],
  'World':['Monde','Welt','Mundo','Mundo','Мир','Dünya','世界'],
  'Fun':['Délire','Spaß','Diversión','Diversão','Веселье','Eğlence','娱乐'],
  'Settings':['Paramètres','Einstellungen','Configuración','Configurações','Настройки','Ayarlar','设置'],
  'New category':['Nouvelle catégorie','Neue Kategorie','Nueva categoría','Nova categoria','Новая категория','Yeni kategori','新建分类'],
  'Delete category':['Supprimer la catégorie','Kategorie löschen','Eliminar categoría','Excluir categoria','Удалить категорию','Kategoriyi sil','删除分类'],
  'Category name':['Nom de la catégorie','Kategoriename','Nombre de la categoría','Nome da categoria','Название категории','Kategori adı','分类名称'],
  'Enter a category name.':['Saisis un nom de catégorie.','Gib einen Kategorienamen ein.','Escribe un nombre de categoría.','Digite o nome da categoria.','Введи название категории.','Bir kategori adı gir.','请输入分类名称。'],
  'Invalid menu layout.':['Disposition du menu invalide.','Ungültiges Menülayout.','Diseño de menú no válido.','Layout de menu inválido.','Недопустимый формат меню.','Menü düzeni geçersiz.','菜单布局无效。'],
  'Menu layout changed. Reopen the editor.':['La disposition du menu a changé. Rouvre l’éditeur.','Das Menülayout wurde geändert. Öffne den Editor erneut.','El diseño del menú cambió. Vuelve a abrir el editor.','O layout do menu mudou. Abra o editor novamente.','Вид меню изменился. Открой редактор снова.','Menü düzeni değişti. Düzenleyiciyi yeniden aç.','菜单布局已更改。请重新打开编辑器。'],
  'Drag to reorder':['Glisse pour réorganiser','Zum Sortieren ziehen','Arrastra para reordenar','Arraste para reordenar','Перетащи для изменения порядка','Sıralamak için sürükle','拖动以排序'],
  'Move up':['Monter','Nach oben','Subir','Mover para cima','Переместить вверх','Yukarı taşı','上移'],
  'Move down':['Descendre','Nach unten','Bajar','Mover para baixo','Переместить вниз','Aşağı taşı','下移'],
  'Show':['Afficher','Einblenden','Mostrar','Mostrar','Показать','Göster','显示'],
  'Hide':['Masquer','Ausblenden','Ocultar','Ocultar','Скрыть','Gizle','隐藏'],
  'Always visible':['Toujours visible','Immer sichtbar','Siempre visible','Sempre visível','Всегда видно','Her zaman görünür','始终显示'],
  'Hidden category':['Catégorie masquée','Ausgeblendete Kategorie','Categoría oculta','Categoria oculta','Скрытая категория','Gizli kategori','分类已隐藏'],
  'Hidden actions still appear in search.':['Les actions masquées restent accessibles via la recherche.','Die Suche findet auch ausgeblendete Aktionen.','Las acciones ocultas siguen apareciendo en las búsquedas.','As ações ocultas continuam aparecendo na busca.','Скрытые действия по-прежнему доступны в поиске.','Gizlenen eylemler aramada görünmeye devam eder.','搜索时仍能找到已隐藏的操作。'],
  'Move this category or change its visibility in the list.':['Déplace cette catégorie ou modifie sa visibilité dans la liste.','Verschiebe diese Kategorie in der Liste oder ändere ihre Sichtbarkeit.','Mueve esta categoría o cambia su visibilidad en la lista.','Mova esta categoria ou altere a visibilidade dela na lista.','Перемести категорию в списке или измени её видимость.','Listede bu kategoriyi taşı veya görünürlüğünü değiştir.','可在列表中移动或隐藏此分类。'],
  'All actions':['Toutes les actions','Alle Aktionen','Todas las acciones','Todas as ações','Все действия','Tüm eylemler','全部操作'],
  'Selected':['Sélection','Auswahl','Selección','Seleção','Выбрано','Seçilenler','已选'],
  'Search actions':['Rechercher une action','Aktionen suchen','Buscar acciones','Buscar ações','Поиск действий','Eylem ara','搜索操作'],
  'Pick up to 30 actions.':['Choisis jusqu’à 30 actions.','Wähle bis zu 30 Aktionen.','Elige hasta 30 acciones.','Escolha até 30 ações.','Выбери до 30 действий.','En fazla 30 eylem seç.','最多选择 30 个操作。'],
  'Reset':['Réinitialiser','Zurücksetzen','Restablecer','Redefinir','Сбросить','Sıfırla','重置'],
  'Restore the default menu and remove custom categories?':['Rétablir le menu d’origine et supprimer les catégories personnalisées ?','Standardmenü wiederherstellen und eigene Kategorien entfernen?','¿Restaurar el menú original y eliminar las categorías personalizadas?','Restaurar o menu padrão e remover as categorias personalizadas?','Восстановить стандартное меню и удалить свои категории?','Varsayılan menü geri yüklensin ve özel kategoriler silinsin mi?','恢复默认菜单并删除自定义分类？'],
  'Discard unsaved changes?':['Abandonner les modifications non enregistrées ?','Ungespeicherte Änderungen verwerfen?','¿Descartar los cambios sin guardar?','Descartar alterações não salvas?','Отменить несохранённые изменения?','Kaydedilmemiş değişiklikler silinsin mi?','放弃未保存的更改？'],
  'Discard':['Abandonner','Verwerfen','Descartar','Descartar','Отменить изменения','Vazgeç','放弃'],
  'Export .mango':['Exporter .mango','Als .mango exportieren','Exportar .mango','Exportar .mango','Экспорт .mango','.mango dosyasına aktar','导出 .mango'],
  'Layout exported':['Disposition exportée','Layout exportiert','Diseño exportado','Layout exportado','Меню экспортировано','Düzen dışa aktarıldı','布局已导出'],
  'Save to apply in game':['Enregistre pour appliquer en jeu','Speichern, um im Spiel anzuwenden','Guarda para aplicar en el juego','Salve para aplicar no jogo','Сохрани для применения в игре','Oyunda uygulamak için kaydet','保存后在游戏中生效'],
  'Loading…':['Chargement…','Wird geladen…','Cargando…','Carregando…','Загрузка…','Yükleniyor…','正在加载…']
 };
 const label = window.layoutText = key => Object.hasOwn(words,key) ?
  words[key][columns.indexOf(languageCode())] || key : mangoLabel(key);

 const categories = {
  player:['Player','cj'], police:['Police','shield'], money:['Money','wallet'],
  vehicles:['Vehicles','car'], weapons:['Weapons','aim'],
  appearance:['Appearance','theme'], world:['World','globe'], fun:['Fun','arcade'],
  quick:['Quick Access','powers'], manager:['Mango Manager','library'], settings:['Settings','settings']
 };
 // Editing, dragging and keyboard navigation use only actual home rows.
 // Keep the v1 order intact on disk when the user only edits visibility.
 const children=['police','money'];
 const rootOrder=order=>order.filter(id=>!children.includes(id));
 let originalOrder;
 function fileOrder(){
  const roots=rootOrder(originalOrder);
  if(roots.length===draft.order.length&&roots.every((id,i)=>id===draft.order[i]))return originalOrder;
  return draft.order.flatMap(id=>id==='player'?[id,...children]:[id]);
 }
 const expanded=new Set();
 const paths = {
  modern:'M3 4h18v16H3z M9 4v16 M12 9h6m-6 4h4',
  classic:'M3 4h18v16H3z M3 9h18 M7 13h8m-8 3h6',
  grip:'M9 5v.5m6-.5v.5M9 12v.5m6-.5v.5M9 19v.5m6-.5v.5',
  shield:'M12 2l8 3v6q0 7-8 11-8-4-8-11V5z M9 11l2 2 4-4',
  car:'M3 11l3-6h12l3 6v7H3zM3 11h18M6 14h2m8 0h2M5 18v2m14-2v2',
  aim:'M12 2v5m0 10v5M2 12h5m10 0h5M4 12a8 8 0 1 1 16 0 8 8 0 1 1-16 0',
  wallet:'M20 9V7H5a2 2 0 0 1 0-4h12v4M3 5v14a2 2 0 0 0 2 2h15v-4m1-6h-5a3 3 0 0 0 0 6h5z',
  globe:'M3 12a9 9 0 1 0 18 0 9 9 0 1 0-18 0M3 12h18 M12 3q-8 9 0 18 8-9 0-18',
  show:'M2 12Q12 -3 22 12 12 27 2 12z M9 12a3 3 0 1 1 6 0 3 3 0 0 1-6 0',
  hide:'M3 3l18 18M6 6Q3 8 2 12q5 9 14 6M10 5q8-1 12 7l-2 3M9 9a4 4 0 0 0 6 6',
  lock:'M5 10h14v11H5z M8 10V7a4 4 0 0 1 8 0v3M12 14v3',
  add:'M12 4v16M4 12h16', up:'m6 15 6-6 6 6',
  trash:'M3 6h18M9 6V3h6v3M6 6l1 15h10l1-15M10 10v7m4-7v7'
 };
 const glyph = name => Object.hasOwn(paths,name) ?
  '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="'+paths[name]+'"/></svg>' : icon(name);
 const buttonHtml = (id,text,symbol,kind='icon',extra='') =>
  '<button type="button" class="'+kind+'" data-layout="'+id+'" aria-label="'+esc(text)+'" title="'+esc(text)+'" '+extra+'>'+
  glyph(symbol)+(kind==='icon'?'':'<span>'+esc(text)+'</span>')+'</button>';
 const control = key => editor.querySelector('[data-layout="'+key+'"]');
 const editor = document.createElement('dialog');
 editor.id='layoutEditor';
 editor.setAttribute('aria-labelledby','layoutTitle');
 document.body.append(editor);
 const confirmBox = document.createElement('dialog');
 confirmBox.id='layoutConfirm';
 confirmBox.className='dialogBody';
 confirmBox.setAttribute('aria-labelledby','layoutQuestion');
 document.body.append(confirmBox);

 let draft, catalog, initial, selected, pending, selectedOnly, onConfirm;
 const group = id => draft.groups.find(g=>g.id===id);
 const categoryName = id => group(id)?.title || (Object.hasOwn(categories,id)?label(categories[id][0]):label('New category'));
 const categoryPath = id => children.includes(id)?categoryName('player')+' › '+categoryName(id):categoryName(id);
 const categoryIcon = id => glyph(Object.hasOwn(categories,id)?categories[id][1]:'folder');
 const isHidden = id => draft.hidden.includes(id);
 const dirty = () => draft && JSON.stringify(draft)!==initial;
 function ask(question,answer,callback){
  onConfirm=callback;
  confirmBox.innerHTML='<h2 id="layoutQuestion">'+esc(question)+'</h2><div class="between">'+
   buttonHtml('cancel',label('Cancel'),'close','outline')+buttonHtml('confirm',label(answer),'check','primary')+'</div>';
  confirmBox.showModal();
 }
 confirmBox.addEventListener('keydown',e=>{if(e.key==='Escape')e.stopPropagation();});
 confirmBox.addEventListener('click',e=>{
  const button=e.target.closest('[data-layout]');
  if(!button)return;
  confirmBox.close();
  if(button.dataset.layout==='confirm')onConfirm();
 });
 function close(toGame=false){
  if(pending==='save')return;
  const finish=()=>toGame?send('close'):editor.close();
  if(dirty())ask(label('Discard unsaved changes?'),'Discard',finish);
  else finish();
 }
 editor.addEventListener('cancel',e=>{e.preventDefault();close();});
 // Leave the normal F11 key-up path in overlay.js alone for a clean draft.
 // A modal editor otherwise obscures the header's return control.
 if(window.mangoOverlay)document.addEventListener('keydown',e=>{
  if(!editor.open||e.key!=='F11'||e.altKey||e.ctrlKey||e.metaKey||e.isComposing)return;
  if(!pending&&!confirmBox.open&&!dirty())return;
  e.preventDefault();e.stopPropagation();
  if(!pending&&!confirmBox.open&&!e.repeat)close(true);
 },true);

 function frame(){
  editor.innerHTML='<div class="ml-top">'+glyph('profiles')+'<h2 id="layoutTitle">'+esc(label('Menu layout'))+'</h2>'+
   '<div class="ml-mode" role="group" aria-labelledby="layoutTitle">'+
   buttonHtml('modern',label('Modern'),'modern','ml-choice')+buttonHtml('classic',label('Classic'),'classic','ml-choice')+
   '</div>'+buttonHtml('close',label('Close'),'close')+'</div>'+
   '<div class="ml-note">'+glyph('info')+esc(label('These changes apply to the Modern menu.'))+'</div>'+
   '<div class="ml-panels"><section class="ml-nav" aria-labelledby="layoutCategories">'+
   '<div class="ml-head"><h3 id="layoutCategories">'+esc(label('Categories'))+'</h3><span id="layoutTotal"></span></div>'+
   '<ol id="layoutOrder"></ol>'+buttonHtml('new',label('New category'),'add','outline')+'</section>'+
   '<section id="layoutDetail"></section></div>'+
   '<div class="ml-foot">'+buttonHtml('reset',label('Reset'),'backup','ghost')+
   (window.mangoOverlay?buttonHtml('return',label('Back to game'),'arcade','ghost'):
    buttonHtml('import',label('Import .mango'),'download','ghost')+
    buttonHtml('export',label('Export .mango'),'upload','ghost'))+
   '<span id="layoutStatus" role="status"></span>'+buttonHtml('save',label('Save'),'check','primary')+'</div>';
  showMode();
  showCategories();
  showDetail();
  status();
  focusCategory(selected);
 }
 function showMode(){
  for(const mode of ['modern','classic'])control(mode).setAttribute('aria-pressed',String(mode===draft.mode));
  editor.querySelector('.ml-note').hidden=draft.mode!=='classic';
 }
 function status(text='',error=false){
  const node=$('#layoutStatus');
  node.textContent=text||(dirty()?label('Save to apply in game'):'');
  node.classList.toggle('danger',error);
  control('save').disabled=!dirty();
 }
 function movers(name,index,total){
  return buttonHtml('up',label('Move up')+' · '+name,'up','icon',index===0?'disabled':'')+
   buttonHtml('down',label('Move down')+' · '+name,'down','icon',index===total-1?'disabled':'');
 }
 function showCategories(){
  const list=$('#layoutOrder');
  const top=list.scrollTop;
  $('#layoutTotal').textContent=draft.order.filter(id=>!isHidden(id)).length+' / '+draft.order.length;
  list.innerHTML=draft.order.map((id,i)=>{
   const name=categoryName(id),hidden=isHidden(id),active=id===selected;
   const visibility=id==='settings' ? buttonHtml('lock',label('Always visible'),'lock','icon','disabled') :
    buttonHtml('visibility',label(hidden?'Show':'Hide')+' · '+name,hidden?'hide':'show');
   return '<li data-category-id="'+esc(id)+'" class="ml-category'+(hidden?' ml-hidden':'')+(active?' ml-active':'')+'">'+
    '<span class="ml-grip" title="'+esc(label('Drag to reorder'))+'">'+glyph('grip')+'</span>'+
    '<button data-layout="select" aria-pressed="'+active+'" aria-keyshortcuts="Alt+ArrowUp Alt+ArrowDown" title="'+esc(name)+'">'+
    categoryIcon(id)+'<bdi>'+esc(name)+'</bdi></button>'+movers(name,i,draft.order.length)+visibility+'</li>';
  }).join('');
  list.scrollTop=top;
  control('new').disabled=draft.groups.length>=8;
  control('new').title=label('New category')+' · '+draft.groups.length+' / 8';
 }
 function focusCategory(id,button='select'){
  const row=$('#layoutOrder').children[draft.order.indexOf(id)];
  (row.querySelector('[data-layout="'+button+'"]:enabled')||row.querySelector('button')).focus({preventScroll:true});
  row.scrollIntoView({block:'nearest'});
 }
 function showDetail(){
  const custom=group(selected);
  const items=custom||catalog.some(item=>item.category===selected);
  const title=custom?'<input id="layoutName" maxlength="32" spellcheck="false" autocomplete="off" dir="auto" aria-label="'+
   esc(label('Category name'))+'" placeholder="'+esc(label('Category name'))+'" value="'+esc(custom.title)+'">'+
   buttonHtml('delete',label('Delete category'),'trash') : '<h3>'+esc(categoryName(selected))+'</h3>';
  const hint=custom?'Pick up to 30 actions.':items?'Hidden actions still appear in search.':
   selected==='settings'?'Always visible':'Move this category or change its visibility in the list.';
  const tabs=custom?'<div class="ml-tabs">'+buttonHtml('all',label('All actions'),'library','ml-choice')+
   buttonHtml('selected',label('Selected'),'check','ml-choice')+'</div>':'';
  $('#layoutDetail').innerHTML='<div class="ml-heading"><span class="ml-symbol">'+categoryIcon(selected)+'</span>'+title+
   '<span id="layoutCount"></span></div><p><strong id="layoutHidden" hidden>'+esc(label('Hidden category'))+' · </strong>'+
   esc(label(hint))+'</p>'+tabs+(items?'<label class="ml-search">'+glyph('search')+
   '<input type="search" id="layoutSearch" maxlength="80" autocomplete="off" aria-label="'+esc(label('Search actions'))+
   '" placeholder="'+esc(label('Search actions'))+'"></label><ul id="layoutItems"></ul>':'');
  $('#layoutHidden').hidden=!isHidden(selected);
  if(items)showItems();
 }
 function showItems(){
  const list=$('#layoutItems'),top=list.scrollTop;
  const custom=group(selected);
  if(custom){
   control('all').setAttribute('aria-pressed',String(!selectedOnly));
   control('selected').setAttribute('aria-pressed',String(selectedOnly));
  }
  const locale=languageCode();
  const normalized=s=>s.toLocaleLowerCase(locale).normalize('NFD').replace(/\p{M}/gu,'');
  const query=normalized($('#layoutSearch').value.trim());
  const pool=custom?catalog:catalog.filter(item=>item.category===selected);
  if(selected==='player'){
   // Match the native menu. These two links have visibility controls but
   // only their actions, never the links, are eligible for custom groups.
   const sections=children.map(id=>({id,label:categoryName(id),category:id,rows:catalog.filter(item=>item.category===id)}));
   pool.splice(pool.findIndex(item=>item.id==='heal')+1,0,...sections);
  }
  const shown=selectedOnly?custom.items.map(id=>pool.find(item=>item.id===id)).filter(Boolean):pool;
  $('#layoutCount').textContent=custom?custom.items.length+' / 30':
   pool.filter(item=>!isHidden(item.id)).length+' / '+pool.length;
  const matches=item=>!query||normalized(item.label+' '+categoryPath(item.category)).includes(query);
  function renderItem(item){
   if(item.rows){
    const rows=item.rows.filter(matches);
    if(!rows.length&&query)return '';
    const open=!!query||expanded.has(item.id),hidden=isHidden(item.id);
    const count=item.rows.filter(row=>!isHidden(row.id)).length+' / '+item.rows.length;
    const visibility=buttonHtml('sectionVisibility',label(hidden?'Show':'Hide')+' · '+item.label,hidden?'hide':'show');
    return '<li class="ml-section'+(hidden?' ml-hidden':'')+'" data-section-id="'+item.id+'">'+
     '<div><button data-layout="section" aria-expanded="'+open+'"'+(query?' disabled':'')+'>'+
     '<span class="ml-check">'+categoryIcon(item.id)+'</span><span>'+esc(item.label)+'</span><small>'+count+'</small>'+
     (query?'':glyph('down'))+'</button>'+visibility+'</div>'+
     (open?'<ul aria-label="'+esc(item.label)+'">'+rows.map(renderItem).join('')+'</ul>':'')+'</li>';
   }
   if(!matches(item))return '';
   const checked=custom?custom.items.includes(item.id):!isHidden(item.id);
   const disabled=custom&&!checked&&custom.items.length>=30;
   const meta=custom?'<small>'+esc(categoryPath(item.category))+'</small>':'';
   const symbol=custom?(checked?'check':'add'):(checked?'show':'hide');
   const arrows=selectedOnly&&!query?movers(item.label,custom.items.indexOf(item.id),custom.items.length):'';
   return '<li data-item-id="'+esc(item.id)+'"><button data-layout="item" aria-pressed="'+checked+'" '+(disabled?'disabled':'')+'>'+
    '<span class="ml-check">'+glyph(symbol)+'</span><span>'+esc(item.label)+'</span>'+meta+'</button>'+arrows+'</li>';
  }
  list.innerHTML=shown.map(renderItem).join('')||'<li class="ml-empty">'+glyph('search')+esc(label(selectedOnly&&!query?'Pick up to 30 actions.':'No matches'))+'</li>';
  list.scrollTop=top;
 }

 function toggleHidden(id){
  if(id==='settings')return;
  if(isHidden(id))draft.hidden=draft.hidden.filter(x=>x!==id);
  else draft.hidden.push(id);
 }
 function select(id,button='select'){
  selected=id;
  selectedOnly=false;
  showCategories();
  showDetail();
  focusCategory(id,button);
 }
 function create(){
  if(draft.groups.length>=8)return;
  let n=1;
  while(group('custom'+n))n++;
  const id='custom'+n;
  draft.groups.push({id,title:label('New category')+' '+n,items:[]});
  draft.order.splice(draft.order.indexOf(selected)+1,0,id);
  select(id);
  $('#layoutName').select();
  status();
 }
 function remove(){
  const index=draft.order.indexOf(selected);
  draft.order.splice(index,1);
  draft.groups=draft.groups.filter(g=>g.id!==selected);
  draft.hidden=draft.hidden.filter(id=>id!==selected);
  select(draft.order[Math.max(index-1,0)]);
  status();
 }
 function reset(){
  originalOrder=Object.keys(categories);
  draft={revision:draft.revision,mode:'modern',order:rootOrder(originalOrder),hidden:[],groups:[]};
  expanded.clear();
  selected='player';
  selectedOnly=false;
  frame();
 }
 function focusItem(id,button='item'){
  const row=Array.from($('#layoutItems').children).find(row=>row.dataset.itemId===id);
  const next=row?.querySelector('[data-layout="'+button+'"]:enabled')||row?.querySelector('button')||control('all')||$('#layoutSearch');
  next.focus({preventScroll:true});
  next.scrollIntoView({block:'nearest'});
 }
 function toggleItem(id){
  const custom=group(selected);
  if(!custom)toggleHidden(id);
  else if(custom.items.includes(id))custom.items=custom.items.filter(x=>x!==id);
  else if(custom.items.length<30)custom.items.push(id);
  showItems();
  focusItem(id);
  status();
 }
 function move(id,to,button='select',item=false){
  const ids=item?group(selected).items:draft.order;
  const from=ids.indexOf(id);
  if(from<0||to<0||to>=ids.length||to===from)return;
  ids.splice(to,0,ids.splice(from,1)[0]);
  if(item){showItems();focusItem(id,button);}
  else{showCategories();focusCategory(id,button);}
  status();
 }
 function step(target,delta,button){
  const category=target.closest('[data-category-id]')?.dataset.categoryId;
  const item=target.closest('[data-item-id]')?.dataset.itemId;
  if(category)move(category,draft.order.indexOf(category)+delta,button);
  else if(item&&selectedOnly&&!$('#layoutSearch').value.trim()){
   move(item,group(selected).items.indexOf(item)+delta,button,true);
  }
 }

 // Pointer capture also works in a WebView with native drag and drop disabled.
 let drag;
 function stopDrag(){
  if(!drag)return;
  drag.row.classList.remove('ml-dragging');
  if(drag.row.hasPointerCapture(drag.pointer))drag.row.releasePointerCapture(drag.pointer);
  drag.target?.classList.remove('ml-before','ml-after');
  cancelAnimationFrame(drag.frame);
  drag=null;
 }
 function updateDrag(){
  if(!drag.target&&Math.abs(drag.y-drag.start)<4)return;
  const list=$('#layoutOrder'),rect=list.getBoundingClientRect();
  const y=drag.y;
  if(y<rect.top+24)list.scrollTop-=6;
  if(y>rect.bottom-24)list.scrollTop+=6;
  const rows=Array.from(list.children);
  const before=rows.findIndex(row=>y<row.getBoundingClientRect().top+row.offsetHeight/2);
  const index=before<0?rows.length:before;
  drag.target?.classList.remove('ml-before','ml-after');
  drag.target=rows[index]||rows.at(-1);
  drag.target.classList.add(before<0?'ml-after':'ml-before');
  drag.to=index>drag.from?index-1:index;
 }
 function dragFrame(){
  updateDrag();
  drag.frame=requestAnimationFrame(dragFrame);
 }
 editor.addEventListener('pointerdown',e=>{
  if(pending||drag||e.button!==0||!e.target.closest('.ml-grip'))return;
  const row=e.target.closest('[data-category-id]');
  e.preventDefault();
  row.setPointerCapture(e.pointerId);
  row.classList.add('ml-dragging');
  const from=draft.order.indexOf(row.dataset.categoryId);
  drag={row,pointer:e.pointerId,start:e.clientY,y:e.clientY,from,to:from};
  dragFrame();
 });
 editor.addEventListener('pointermove',e=>{if(drag?.pointer===e.pointerId)drag.y=e.clientY;});
 editor.addEventListener('pointerup',e=>{
  if(drag?.pointer!==e.pointerId)return;
  drag.y=e.clientY;
  updateDrag();
  const {row,to}=drag;
  stopDrag();
  move(row.dataset.categoryId,to);
 });
 editor.addEventListener('lostpointercapture',stopDrag);
 editor.addEventListener('pointercancel',stopDrag);
 editor.addEventListener('close',stopDrag);

 editor.addEventListener('keydown',e=>{
  if(e.isComposing)return;
  if(e.key==='Escape'){
   e.stopPropagation();
   if(drag){e.preventDefault();stopDrag();}
   else if($('#layoutSearch')?.value){
    e.preventDefault();
    $('#layoutSearch').value='';
    showItems();
   }
  }
  if(pending||drag)return;
  if(e.ctrlKey&&!e.altKey&&!e.shiftKey){
   if(e.key.toLowerCase()==='f'){e.preventDefault();$('#layoutSearch')?.select();}
   if(e.key.toLowerCase()==='s'){e.preventDefault();control('save')?.click();}
  }
  if(['ArrowUp','ArrowDown'].includes(e.key)&&e.target.closest('[data-category-id],[data-item-id]')){
   const delta=e.key==='ArrowUp'?-1:1;
   if(e.altKey){
    e.preventDefault();
    step(e.target,delta,e.target.dataset.layout);
   }else if(e.target.dataset.layout==='select'){
    e.preventDefault();
    const category=e.target.closest('[data-category-id]').dataset.categoryId;
    const next=draft.order[draft.order.indexOf(category)+delta];
    if(next)select(next);
   }
  }
  if(e.key==='ArrowRight'&&e.target.dataset.layout==='select'&&$('#layoutSearch')){
   e.preventDefault();
   $('#layoutSearch').focus();
  }
  if(e.key==='Enter'&&e.target.id==='layoutName')$('#layoutSearch').focus();
 });
 editor.addEventListener('input',e=>{
  if(pending)return;
  if(e.target.id==='layoutSearch'){
   $('#layoutItems').scrollTop=0;
   showItems();
  }
  if(e.target.id==='layoutName'){
   group(selected).title=e.target.value;
   showCategories();
   status();
  }
 });
 editor.addEventListener('click',e=>{
  const button=e.target.closest('button[data-layout]');
  if(!button||drag)return;
  const action=button.dataset.layout;
  if(action==='close'){close();return;}
  if(pending)return;
  const category=button.closest('[data-category-id]')?.dataset.categoryId;
  switch(action){
   case 'retry':read();break;
   case 'return':close(true);break;
   case 'modern':case 'classic':draft.mode=action;showMode();status();break;
   case 'select':select(category);break;
   case 'up':case 'down':step(button,action==='up'?-1:1,action);break;
   case 'visibility':
    toggleHidden(category);showCategories();focusCategory(category,action);
    $('#layoutHidden').hidden=!isHidden(selected);
    status();break;
   case 'section':case 'sectionVisibility':{
    const id=button.closest('[data-section-id]').dataset.sectionId;
    if(action==='sectionVisibility')toggleHidden(id);
    else if(expanded.has(id))expanded.delete(id);
    else expanded.add(id);
    showItems();
    const target=editor.querySelector('[data-section-id="'+id+'"] [data-layout="'+action+'"]');
    target.focus({preventScroll:true});
    target.scrollIntoView({block:'nearest'});
    status();break;
   }
   case 'item':toggleItem(button.closest('[data-item-id]').dataset.itemId);break;
   case 'all':case 'selected':
    selectedOnly=action==='selected';
    $('#layoutSearch').value='';
    $('#layoutItems').scrollTop=0;
    showItems();break;
   case 'new':create();break;
   case 'delete':ask(label('Delete category')+' · '+categoryName(selected),'Delete category',remove);break;
   case 'reset':ask(label('Restore the default menu and remove custom categories?'),'Reset',reset);break;
   case 'import':
    if(dirty())ask(label('Discard unsaved changes?'),'Import .mango',()=>request('import'));
    else request('import');
    break;
   case 'export':case 'save':request(action);break;
  }
 });

 function setPending(action){
  pending=action;
  editor.setAttribute('aria-busy',String(!!action));
  editor.querySelectorAll('.ml-mode,.ml-panels,.ml-foot').forEach(node=>node.inert=!!action);
 }
 function request(action){
  const params={};
  if(action==='save'||action==='export'){
   const invalid=draft.groups.find(g=>!g.title.trim()||/[<>\p{Cc}]/u.test(g.title));
   if(invalid){
    select(invalid.id);
    $('#layoutName').focus();
    status(label(invalid.title.trim()?'Remove special characters.':'Enter a category name.'),true);
    return;
   }
   params.json=JSON.stringify({...draft,order:fileOrder(),groups:draft.groups.map(g=>({...g,title:g.title.trim()}))});
  }
  setPending(action);
  if(action!=='read')status(label('Loading…'));
  send('layout'+action[0].toUpperCase()+action.slice(1),params);
 }
 function read(){
  draft=null;
  editor.innerHTML='<div class="ml-top">'+glyph('profiles')+'<h2 id="layoutTitle">'+esc(label('Menu layout'))+'</h2>'+
   buttonHtml('close',label('Close'),'close')+'</div><div class="ml-message" role="status">'+esc(label('Loading…'))+'</div>';
  if(!editor.open)editor.showModal();
  request('read');
 }
 let searchTarget='';
 window.smartCategory=id=>Object.hasOwn(categories,id)?label(categories[id][0]):id;
 window.openLayoutEditor=(id='')=>{if(!editor.open){searchTarget=typeof id==='string'?id:'';read();}};

 host.addEventListener('message',e=>{
  const data=e.data;
  if(!editor.open||!pending||!data||(!data.layout&&!data.layoutAction&&!data.layoutError&&!data.error))return;
  if(data.layoutAction&&data.layoutAction!==pending)return;
  const action=pending;
  setPending(null);
  const error=data.layoutError||data.error;
  if(error){
   const cancelled=error==='cancel';
   if(!draft){
    if(cancelled){editor.close();return;}
    editor.querySelector('.ml-message').innerHTML=esc(label(error))+buttonHtml('retry',label('Retry'),'refresh','outline');
   }else status(cancelled?'':label(error),!cancelled);
   return;
  }
  if(action==='export'){status(label('Layout exported'));return;}
  const {revision,order,hidden,groups,mode}=data.layout;
  catalog=data.layout.catalog;
  originalOrder=[...order];
  if(action!=='save')expanded.clear();
  draft={revision,mode:mode==='classic'?'classic':'modern',order:rootOrder(order),
   hidden:hidden.filter(id=>id!=='settings'),groups:groups.map(({id,title,items})=>({id,title,items:[...items]}))};
  if(action!=='import')initial=JSON.stringify(draft);
  if(action==='read'||!draft.order.includes(selected))selected='player';
  selectedOnly=false;
  const found=action==='read'&&searchTarget&&catalog.find(x=>x.id===searchTarget);
  searchTarget='';
  if(found)selected=children.includes(found.category)?'player':found.category;
  frame();
  if(found&&$('#layoutSearch')){
   $('#layoutSearch').value=found.label;
   showItems();
   $('#layoutSearch').select();
  }
  if(action==='save')status(label('Saved'));
 });
})();
