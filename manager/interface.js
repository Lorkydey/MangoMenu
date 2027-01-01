'use strict';
// Visual preferences belong to this WebView profile. They never touch a game file.
globalThis.mangoUI=(()=>{
 const words={
  appearance:'Appearance|Apparence|Darstellung|Aspecto|Aparência|Оформление|Görünüm|外观',
  color:'Accent color|Couleur d’accent|Akzentfarbe|Color de acento|Cor de destaque|Цвет акцента|Vurgu rengi|强调色',
  amber:'Mango|Mangue|Mango|Mango|Manga|Манго|Mango|芒果',
  coral:'Coral|Corail|Koralle|Coral|Coral|Коралл|Mercan|珊瑚',
  mint:'Mint|Menthe|Minze|Menta|Menta|Мята|Nane|薄荷',
  blue:'Ice|Glacier|Eis|Hielo|Gelo|Лёд|Buz|冰蓝',
  lilac:'Lilac|Lilas|Flieder|Lila|Lilás|Сирень|Leylak|丁香',
  still:'Turn on interface animations to play on startup.|Active les animations de l’interface pour la lire au démarrage.|Aktiviere Oberflächenanimationen für die Wiedergabe beim Start.|Activa las animaciones de la interfaz para reproducirla al iniciar.|Ative as animações da interface para reproduzir ao iniciar.|Включите анимации интерфейса для показа при запуске.|Başlangıçta oynatmak için arayüz animasyonlarını aç.|启用界面动画后可在启动时播放。',
  motion:'Interface animations|Animations de l’interface|Oberflächenanimationen|Animaciones de la interfaz|Animações da interface|Анимации интерфейса|Arayüz animasyonları|界面动画',
  system:'Disabled in Windows|Désactivées dans Windows|In Windows deaktiviert|Desactivadas en Windows|Desativadas no Windows|Отключены в Windows|Windows’ta kapalı|已在 Windows 中关闭',
  general:'General|Général|Allgemein|General|Geral|Основные|Genel|通用',
  startup:'Startup & updates|Démarrage et mises à jour|Start und Updates|Inicio y actualizaciones|Inicialização e atualizações|Запуск и обновления|Başlangıç ve güncellemeler|启动和更新'
 };
 const word=k=>words[k].split('|')[Math.max(0,mangoLanguages().findIndex(l=>l.code===languageCode()))];
 const accents=['amber','coral','mint','blue','lilac'];
 const root=document.documentElement;
 const mq=matchMedia('(prefers-reduced-motion: reduce)');
 const reduced=()=>mq.matches||localStorage.mangoMotion==='off';
 function apply(){
  root.dataset.accent=accents.includes(localStorage.mangoAccent)?localStorage.mangoAccent:'amber';
  root.dataset.motion=reduced()?'off':'on';
 }
 apply();
 mq.addEventListener('change',()=>{
  apply();
  if(page==='settings'&&state)render();
 });
 // Fine, offset contours on the installation card. One animated layer, no canvas work.
 const lines=Array.from({length:22},(_,i)=>
  '<path d="M-30 '+(84+i*3)+' C110 '+(-56+i*8)+' 152 '+(192+i*2)+' 236 '+(64+i*3.1)+' S324 '+(50+i*2)+' 435 '+(-120+i*7)+'"/>').join('');
 const engraving='<svg aria-hidden="true" class="silk" viewBox="0 0 360 144" preserveAspectRatio="none" fill="none" stroke="currentColor" stroke-width=".76">'+lines+'</svg>';
 function appearance(){
  const accent=key=>'<button type="button" class="tone" data-tone="'+key+'" title="'+word(key)+'" aria-label="'+word(key)+'" aria-pressed="'+(root.dataset.accent===key)+'">'+icon('check')+'</button>';
  return '<section class="uiDesign"><h3>'+word('appearance')+'</h3><div class="uiPalette"><div>'+word('color')+'<span id="toneName">'+word(root.dataset.accent)+'</span></div>'+
   '<div class="toneList" role="group" aria-label="'+word('color')+'">'+accents.map(accent).join('')+'</div></div>'+
   '<label class="uiMotion"><span>'+word('motion')+(mq.matches?'<small>'+word('system')+'</small>':'')+'</span>'+
   '<button type="button" role="switch" class="toggle" aria-checked="'+!reduced()+'" aria-label="'+word('motion')+'" id="motionSwitch"'+(mq.matches?' disabled':'')+'></button></label></section>';
 }
 // The manual replay remains available when motion is reduced.
 function openingHint(){
  const toggle=$('[data-act="introEnabled"]');
  if(!toggle)return;
  toggle.disabled=reduced();
  toggle.setAttribute('aria-checked',String(!toggle.disabled&&localStorage.opening!=='off'));
  const detail=toggle.closest('.line').querySelector('p');
  if(!detail.dataset.hint)detail.dataset.hint=detail.textContent;
  detail.textContent=toggle.disabled?word('still'):detail.dataset.hint;
 }
 function preferences(language,tools,links,updates){
  const overlay=window.mangoOverlay;
  const slot=(heading,rows,symbol)=>'<section class="uiSection"><h3>'+icon(symbol)+heading+'</h3><div class="group">'+rows+'</div></section>';
  return '<div class="uiHead"><h2>'+esc(t('Settings','Réglages'))+'</h2></div>'+
   (overlay?mangoHealth.view(meta.audit,true):'')+
   '<div class="uiColumns"><aside class="uiRail"><section class="uiProduct"><div class="uiNote">'+engraving+
   '<img src="logo.png" alt=""><b>Mango Menu</b><span>v'+esc(meta.version)+'</span></div>'+installEntry()+'</section>'+appearance()+moduleBackups()+'</aside>'+
   '<div class="uiPane">'+slot(word('general'),language+tools+links,'settings')+
   slot(overlay?esc(t('Updates')):word('startup'),(overlay?'':openingSettings())+updates,'refresh')+'</div></div>';
 }
 document.addEventListener('click',e=>{
  const swatch=e.target.closest('button[data-tone]');
  if(swatch&&accents.includes(swatch.dataset.tone)){
   localStorage.mangoAccent=swatch.dataset.tone;
   apply();
   for(const a of document.querySelectorAll('.toneList .tone'))a.setAttribute('aria-pressed',String(a===swatch));
   $('#toneName').textContent=word(root.dataset.accent);
  }else if(e.target.closest('#motionSwitch')&&!mq.matches){
   localStorage.mangoMotion=reduced()?'on':'off';
   apply();
   openingHint();
   $('#motionSwitch').setAttribute('aria-checked',String(!reduced()));
  }
 });
 const curve='cubic-bezier(.2,.8,.2,1)';
 function capture(){
  const switches=new Map();
  if(page==='settings')for(const el of document.querySelectorAll('.uiPane .toggle'))switches.set(el.dataset.act,el.ariaChecked);
  return {nav:$('#nav .active')?.getBoundingClientRect(),switches,lang:document.activeElement?.id==='lang'};
 }
 function sync(prior,was,view){
  if(view==='settings')openingHint();
  if(view==='settings'&&prior.lang)$('#lang')?.focus({preventScroll:true});
  if(reduced())return;
  const after=$('#nav .active'),before=prior.nav;
  if(after&&before&&was!==view){
   const b=after.getBoundingClientRect();
   if(b.width&&Math.abs(before.left-b.left)>1){
    after.animate([{transform:'translateX('+(before.left-b.left)+'px) scaleX('+before.width/b.width+')'},{transform:'none'}],
     {pseudoElement:'::before',duration:320,easing:curve});
   }
  }
  if(view==='settings'&&was===view){
   for(const el of document.querySelectorAll('.uiPane .toggle')){
    const priorValue=prior.switches.get(el.dataset.act);
    if(priorValue!==undefined&&priorValue!==el.ariaChecked)el.classList.add('switched');
   }
  }
  if(was===view||!was)return;
  const order=id=>id.startsWith('workshop')?2:({library:0,mods:1,settings:3,files:4}[id]??0);
  const delta=order(view)-order(was);
  if(delta)$('#content .wrap')?.style.setProperty('--shift',Math.sign(delta)*13+'px');
 }
 function modPositions(){
  if(reduced()||document.hidden)return null;
  const host=$('#miFiles').getBoundingClientRect();
  const rows=new Map();
  for(const node of document.querySelectorAll('#miFiles .miRow')){
   const r=node.getBoundingClientRect();
   if(r.bottom>=0&&r.top<=innerHeight)rows.set(node.dataset.file,r.top-host.top);
  }
  return {rows,filter:$('#miFilters [aria-pressed=true]')?.getBoundingClientRect()};
 }
 function moveMods({rows,filter}){
  const host=$('#miFiles').getBoundingClientRect();
  const active=$('#miFilters [aria-pressed=true]');
  if(filter&&active){
   const after=active.getBoundingClientRect();
   if(after.width&&Math.abs(filter.left-after.left)>1)active.animate([
    {transform:'translateX('+(filter.left-after.left)+'px) scaleX('+filter.width/after.width+')',transformOrigin:'left'},
    {transform:'none',transformOrigin:'left'}],{duration:270,easing:curve,pseudoElement:'::after'});
  }
  const plan=[];
  for(const node of document.querySelectorAll('#miFiles .miRow')){
   const r=node.getBoundingClientRect();
   if(r.top>innerHeight)break;
   if(r.bottom>=0)plan.push([node,rows.get(node.dataset.file),r.top-host.top]);
  }
  for(const [row,from,to] of plan){
   if(from===undefined)row.classList.add('miArrive');
   else if(Math.abs(from-to)>1)row.animate([{translate:'0 '+(from-to)+'px'},{translate:'0 0'}],{duration:250,easing:curve});
  }
 }
 return {preferences,capture,sync,reduced,modPositions,moveMods};
})();
