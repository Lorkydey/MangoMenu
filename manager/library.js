'use strict';
// A tile keeps its image, focus and switch while the library is filtered.
// Moving the previous rectangles gives a second click a continuous starting point.
const motionOK=()=>!globalThis.mangoMotion.matches;
const glide='cubic-bezier(.18,.85,.23,1)';
const libraryTiles=new WeakMap();
function syncModules(grid,visible){
 const useMotion=motionOK();
 const known=libraryTiles.get(grid);
 const items=known||new Map();
 if(!known)libraryTiles.set(grid,items);
 const newKeys=new Set(visible.map(m=>m.i));
 const before=new Map();
 for(const [id,node] of items){
  if(useMotion&&node.isConnected){
   const rect=node.getBoundingClientRect();
   before.set(id,{rect,opacity:getComputedStyle(node).opacity});
  }
 }
 const origin=grid.getBoundingClientRect();
 grid.querySelector('.empty')?.remove();
 // Leaving posters are taken out of the grid immediately, but stay available
 // if the user switches back before their exit animation finishes.
 for(const [id,node] of items){
  if(newKeys.has(id)||!node.isConnected||node.inert)continue;
  const start=before.get(id);
  node.getAnimations().forEach(a=>a.cancel());
  if(!start){node.remove();continue;}
  const {rect,opacity}=start;
  node.inert=true;
  const style=node.style;
  style.position='absolute';style.left=rect.left-origin.left+'px';style.top=rect.top-origin.top+'px';
  style.width=rect.width+'px';style.height=rect.height+'px';style.zIndex='0';
  const fade=node.animate([{opacity,transform:'scale(1)'},{opacity:0,transform:'translateY(7px) scale(.93)'}],
    {duration:142,easing:'ease-out'});
  fade.onfinish=()=>{if(node.inert)node.remove();};
 }
 let next=grid.querySelector('.tile:not([inert])');
 const changes=[];
 for(const [position,{name,desc,i,on,pinned}] of visible.entries()){
  let node=items.get(i);
  if(!node){
   node=document.createElement('article');
   node.className='tile';node.dataset.module=i;
   node.innerHTML='<button class="details" aria-label="'+esc(name)+'" data-act="detail:'+i+'">'+moduleArt(i,name)+
    '<span class="info"><b class="rowLabel">'+esc(name)+'</b><small>'+esc(desc)+'</small></span></button>'+sw('toggle:'+i,name,on)+button('pinModule:'+i,name,'shelfPin','pin');
   items.set(i,node);
  }
  const returning=node.inert||!node.isConnected;
  if(known&&returning){
   node.getAnimations().forEach(a=>{a.onfinish=null;a.cancel();});
   node.removeAttribute('style');node.inert=false;
  }
  if(node===next)next=next.nextElementSibling;
  else if(returning||typeof grid.moveBefore!=='function')grid.insertBefore(node,next);
  else grid.moveBefore(node,next);
  const pin=node.querySelector('.shelfPin');
  if(pin.getAttribute('aria-pressed')!==String(pinned)){
   pin.setAttribute('aria-pressed',String(pinned));
   pin.title=shelfText(pinned?'unpin':'pin');
   pin.setAttribute('aria-label',pin.title+' · '+name);
  }
  while(next?.inert)next=next.nextElementSibling;
  if(!known)node.style.setProperty('--i',position);
  node.classList.toggle('offtile',!on);
  const control=node.querySelector('.toggle');
  if(control.ariaChecked!==String(on))control.ariaChecked=String(on);
  if(known)changes.push({node,i,position,returning});
 }
 if(!visible.length)grid.insertAdjacentHTML('beforeend',empty(t('No matching modules','Aucun module trouvé')));
 if(!known)return;
 grid.classList.add('filteredOnce');
 // Batch layout reads before starting compositor animations.
 for(const {node} of changes)node.getAnimations().forEach(a=>a.cancel());
 if(!useMotion)return;
 const targets=changes.map(({node})=>node.getBoundingClientRect());
 for(const [n,{node,i,position}] of changes.entries()){
  const start=before.get(i),end=targets[n];
  if(start){
   const r=start.rect,dx=r.left-end.left,dy=r.top-end.top;
   if(Math.abs(dx)+Math.abs(dy)+Math.abs(r.width-end.width)<.75&&start.opacity==='1')continue;
   node.animate([{transform:'translate('+dx+'px,'+dy+'px) scale('+r.width/end.width+','+r.height/end.height+')',opacity:start.opacity},
    {transform:'none',opacity:1}],{duration:415,easing:glide});
  }else{
   node.animate([{transform:'translate(0,14px) scale(.97)',opacity:0},{transform:'none',opacity:1}],
    {duration:300,delay:Math.min(position*27,128),easing:glide,fill:'backwards'});
  }
 }
}
function moveTab(bar,animate){
 const tab=bar?.querySelector('[aria-pressed=true]');
 const ink=bar?.querySelector('.categoryInk');
 if(!ink||!tab||!tab.offsetWidth)return;
 const from=ink.getBoundingClientRect(),to=tab.getBoundingClientRect();
 ink.getAnimations().forEach(a=>a.cancel());
 Object.assign(ink.style,{width:tab.offsetWidth+'px',height:tab.offsetHeight+'px',left:tab.offsetLeft+'px',top:tab.offsetTop+'px'});
 if(!animate||!motionOK()||!from.width)return;
 ink.animate([{transform:'translateX('+(from.left-to.left)+'px) scaleX('+from.width/to.width+')'},{transform:'none'}],
  {duration:355,easing:glide});
}
const resizeBar=new ResizeObserver(([entry])=>moveTab(entry.target,false));
function refreshBar(bar){
 if(!bar)return;
 moveTab(bar,!!bar.dataset.laidOut);
 if(bar.dataset.laidOut)return;
 bar.dataset.laidOut='1';resizeBar.disconnect();resizeBar.observe(bar);
}
function moduleGuide(i){
 const tips=['Add a PNG or JPG to the Nextbots folder to give your pursuers a face.',
  'Try welding a prop to a car, then take it for a drive.',
  'Set the interval to 30 seconds for a new surprise every half minute.',
  'Start at the beach for a close view of the wave.',
  'Try a running jump over a line of parked cars.',
  'Turn on both options for fake ads and payment prompts.',
  'Switch to CJ on foot. You can still draw and use your weapons.',
  'Pin your most used actions before opening the wheel.',
  'Start at 2× in an open space.',
  'You have five seconds to recover if you slow down.'];
 return t(tips[i]);
}
function moduleDetail(i){
 const [name,,desc,path,category]=mods()[i],on=enabled(i);
 const label={fun:t('Fun'),utility:t('Utility'),player:t('Player')}[category];
 const route=path.startsWith('F11 → ')?path:'F11 → '+t('Fun')+' → '+mangoLabel(path);
 const art=moduleArt(i,name);
 const crumb=route.split(' → ').map(v=>'<span>'+esc(v)+'</span>').join(' <i>→</i> ');
 const already=activeId===i&&modal.open;
 const toggle=btn('toggle:'+i,on?t('Disable module'):t('Enable module'),'power','modulePower '+(on?'outline':'primary'));
 const routeButton=window.mangoOverlay&&on?btn('openModule:'+i,t('In game'),'arrow','gameRoute'):'';
 activeId=i;
 show('<section class="moduleSheet" data-item="'+i+'"><div class="moduleHero">'+art+
  '<div class="moduleTitle"><div class="moduleFacts">'+esc(label)+'</div><h2>'+esc(name)+'</h2>'+toggle+'</div></div>'+
  '<div class="dialogBody"><p>'+esc(desc)+'</p>'+
  (i===0?nextbotEntry():'<div class="tryModule">'+esc(moduleGuide(i))+'</div>')+
  '<div class="moduleAccess"><div class="path">'+crumb+'</div>'+routeButton+'</div></div></section>');
 if(!on)send('moduleCheck',{id:i});
 const title=modal.querySelector('#modalName');
 title.tabIndex=-1;title.focus({preventScroll:true});
 modal.scrollTop=0;
 if(already||!motionOK())return;
 const hero=modal.querySelector('.moduleHero');
 const source=$('#cards [data-module="'+i+'"] .artbox');
 const rect=source?.getBoundingClientRect(),dest=hero.getBoundingClientRect();
 const x=rect?Math.max(-45,Math.min(45,(rect.left-dest.left)*.09)):0;
 hero.querySelector('.artbox').animate([{opacity:.42,transform:'translate('+x+'px,8px) scale(1.07)'},{opacity:1,transform:'none'}],
  {duration:370,easing:glide});
 modal.querySelectorAll('.moduleTitle,.dialogBody>p,.tryModule,.moduleAccess').forEach((el,n)=>{
  el.animate([{opacity:0,transform:n?'translateY(12px)':'translateY(-5px)'},{opacity:1,transform:'none'}],
   {duration:330,delay:45+n*32,easing:glide,fill:'backwards'});
 });
}

// Library order and density are local UI preferences, never module activation.
const shelfText=id=>({
 pin:['Pin to top','Épingler en haut','Oben anheften','Fijar arriba','Fixar no topo','Закрепить вверху','Başa sabitle','置顶'],
 unpin:['Unpin','Désépingler','Lösen','Desfijar','Desafixar','Открепить','Sabitlemeyi kaldır','取消置顶'],
 compact:['Compact view','Vue compacte','Kompakte Ansicht','Vista compacta','Visão compacta','Компактный вид','Kompakt görünüm','紧凑视图'],
 gallery:['Gallery view','Vue galerie','Galerieansicht','Vista de galería','Galeria','Галерея','Galeri görünümü','画廊视图'],
 shortcuts:['Quick access','Accès rapide','Schnellzugriff','Acceso rápido','Acesso rápido','Быстрый доступ','Hızlı erişim','快速访问'],
 recent:['Recent','Récents','Zuletzt','Recientes','Recentes','Недавние','Son kullanılan','最近'],
 forget:['Clear recent items','Effacer les éléments récents','Verlauf löschen','Borrar recientes','Limpar recentes','Очистить недавние','Geçmişi sil','清空最近项目'],
 open:['Open','Ouvrir','Öffnen','Abrir','Abrir','Открыть','Aç','打开'],
 browse:['Navigate','Parcourir','Navigieren','Navegar','Navegar','Навигация','Gezin','浏览']
})[id][Math.max(0,['en','fr','de','es','pt','ru','tr','zh'].indexOf(languageCode()))];
function shelfMode(){return localStorage.moduleView==='list'?'list':'gallery';}
function shelfPins(){return (localStorage.modulePins||'').split(',').filter(k=>slugs.includes(k));}
function shelfControl(){
 const list=shelfMode()==='list';
 return button('shelfMode',shelfText(list?'gallery':'compact'),'shelfButton',list?'library':'rowView');
}
function shelfTools(){
 const controller=controlTitle();
 const rows=[['menuLayout','layoutGrid',window.layoutText('Menu layout')],['controllerOpen','arcade',controller||'Controller Designer'],['page:workshop','workshop',section().workshop]];
 return '<aside class="shelfTools"><h2>'+esc(shelfText('shortcuts'))+'</h2>'+rows.map(([act,ico,label])=>
 '<button data-act="'+act+'" title="'+esc(label)+'">'+icon(ico)+'<span>'+esc(label)+'</span>'+icon('next')+'</button>').join('')+'</aside>';
}
function changeShelfMode(){
 const grid=$('#cards');
 if(!grid)return;
 const list=shelfMode()!=='list';
 localStorage.moduleView=list?'list':'gallery';
 grid.dataset.shelf=shelfMode();
 const btn=$('.shelfButton');
 btn.innerHTML=icon(list?'library':'rowView');
 btn.title=shelfText(list?'gallery':'compact');btn.setAttribute('aria-label',btn.title);
 if(motionOK())grid.animate([{opacity:.55,transform:'translateY(4px)'},{opacity:1,transform:'none'}],{duration:218,easing:glide});
}
function pinModule(i){
 const grid=$('#cards');
 if(!grid||!slugs[i])return;
 const prev=shelfPins(),slug=slugs[i];
 localStorage.modulePins=(prev.includes(slug)?prev.filter(k=>k!==slug):[...prev,slug]).join(',');
 cards();
 const pin=grid.querySelector('[data-act="pinModule:'+i+'"]');
 pin?.focus({preventScroll:true});
 if(pin&&motionOK())pin.animate([{transform:'scale(.83)'},{transform:'scale(1.12)',offset:.6},{transform:'none'}],{duration:235,easing:glide});
}
document.addEventListener('keydown',e=>{
 if(e.defaultPrevented||e.isComposing||e.altKey||e.ctrlKey||e.metaKey||page!=='library'||modal.open||!$('#opening').hidden||$('#content').inert)return;
 if(e.target.id==='query'&&e.key==='Escape'&&q){e.preventDefault();e.target.value=q='';cards();return;}
 if(e.target.closest?.('input,textarea,select,[contenteditable=true],[role=listbox],[role=option]'))return;
 if(e.key==='/'&&$('#query')){e.preventDefault();$('#query').select();return;}
 const cur=e.target.closest?.('#cards .tile:not([inert])');
 if(!cur)return;
 if(e.key.toLowerCase()==='p'&&!e.repeat){e.preventDefault();pinModule(Number(cur.dataset.module));return;}
 const nodes=[...document.querySelectorAll('#cards .tile:not([inert])')];
 const cols=getComputedStyle($('#cards')).gridTemplateColumns.split(' ').length;
 const to={ArrowLeft:-1,ArrowRight:1,ArrowDown:cols,ArrowUp:-cols}[e.key];
 if(!to)return;
 const dest=nodes[nodes.indexOf(cur)+to];
 e.preventDefault();
 if(dest)dest.querySelector('.details').focus();
});
