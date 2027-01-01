'use strict';
// A single gesture often rebuilds the tabs, inspector and inventory in turn.
// Capture the old layout once and animate the final result before the next paint.
globalThis.workshopMotion=(()=>{
 const reduce=matchMedia('(prefers-reduced-motion: reduce)');
 const rest='cubic-bezier(.16,.84,.22,1)', glide='cubic-bezier(.2,.8,.18,1)';
 const enabled=()=>document.documentElement.dataset.motion!=='off'&&!reduce.matches&&!document.hidden&&typeof Element.prototype.animate==='function';
 const here=()=>document.querySelector('#content .studio, #content .atelier');
 const one=(el,sel)=>el?.querySelector(sel);
 const active=(root,sel)=>one(root,sel+' button[aria-pressed=true]');
 const id=node=>node?.dataset.act||'';
 const rect=node=>node?.getBoundingClientRect();
 const running=new Set();
 const rails=['.shelfTabs','.kindFilters','.lookBar','.garageTabs','.garageLayers','.studioCamera','.typeRail','.studioPills:not(.poses)'];
 const tileSelector='.templateCard,.personal,.shareCard,.installedKit,.pick';
 let pending=null;
 function play(node,frames,duration,delay=0,easing=rest,clean){
  if(!node||!node.isConnected||!enabled()){clean?.();return;}
  const a=node.animate(frames,{duration,easing,delay,fill:'backwards'});
  a.id='workshop';running.add(a);
  const end=()=>{running.delete(a);clean?.();};
  a.finished.then(end,end);
  return a;
 }
 function stop(){
  for(const a of running)a.cancel();
  running.clear();
 }
 reduce.addEventListener('change',()=>{if(reduce.matches)stop();});
 document.addEventListener('visibilitychange',()=>{if(document.hidden)stop();});
 new MutationObserver(()=>{if(!enabled())stop();})
  .observe(document.documentElement,{attributes:true,attributeFilter:['data-motion']});
 function rise(node,x,y,delay=0,duration=270){
  play(node,[{opacity:.08,translate:x+'px '+y+'px'},{opacity:1,translate:'0px 0px'}],duration,delay);
 }
 function pop(node,delay=0){
  play(node,[{scale:'.78',opacity:.25},{scale:'1.09',opacity:1,offset:.7},{scale:'1',opacity:1}],215,delay,'ease-out');
 }
 function railState(root,selector){
  const button=active(root,selector);
  if(!button)return null;
  const marker=one(button,'.flowInk');
  const box=rect(marker||button);
  if(!box.width)return null;
  return {key:id(button),button,box,traveling:!!marker};
 }
 // Retarget an interrupted transition from the ink's actual on-screen bounds.
 function moveInk(selector,old,next){
  if(!old||!next||old.key===next.key&&(!old.traveling||old.button===next.button))return;
  const button=next.button,prev=old.box,to=rect(button);
  const line=['.shelfTabs','.lookBar','.studioCamera'].includes(selector);
  const half=selector==='.studioCamera';
  const w=to.width*(half ? .5 : 1);
  const deltaX=(prev.left+prev.width/2)-(to.left+to.width/2);
  const deltaY=line?0:(prev.top+prev.height/2)-(to.top+to.height/2);
  if(Math.abs(deltaY)>to.height*2||Math.abs(deltaX)>innerWidth*.7)return;
  const ratio=prev.width*(half&&!old.traveling ? .5 : 1)/w;
  for(const stale of button.parentElement.querySelectorAll('.flowInk'))stale.remove();
  const marker=document.createElement('i');
  marker.className='flowInk '+(line?'flowLine':'flowPill');
  marker.setAttribute('aria-hidden','true');
  button.append(marker);
  play(marker,[
   {transform:'translate('+deltaX+'px,'+deltaY+'px) scaleX('+ratio+')'},
   {transform:'translate(0,0) scaleX(1)'}
  ],285,0,glide,()=>marker.remove());
 }
 function tiles(root){
  const grid=one(root,'#inventory,#cards'),map=new Map();
  if(!grid)return map;
  const bounds=rect(grid);
  if(!bounds.height)return map;
  const bottom=Math.min(innerHeight,bounds.bottom);
  for(const node of grid.querySelectorAll(tileSelector)){
   const box=rect(node);
   if(box.top>=bottom||map.size>=20)break;
   if(!box.width||box.bottom<Math.max(0,bounds.top))continue;
   const key=id(node)||id(one(node,'button[data-act]'));
   if(key)map.set(key,{node,box,checked:node.matches('.focused,[aria-pressed=true]')});
  }
  return map;
 }
 function snapshot(root){
  if(!root)return {};
  const scope=one(root,'#manifest');
  const railsNow=rails.map(s=>railState(root,s));
  const title=one(scope,'.studioCrumb .ghost,.pickHead .ghost,.gearHeading>span,.garageHeading strong');
  const route=one(root,'#deskLayout')?.dataset.kind||'shelf';
  const panel=[route,id(title),title?.textContent,id(active(root,'.lookBar')),
   id(active(root,'.garageTabs')),id(active(root,'.studioPills:not(.poses)')),id(active(root,'.castSwitch')),
   !!one(scope,'.studioGrid'),!!one(scope,'.lookTypes')].join('|');
  const choices=new Map();
  for(const s of root.querySelectorAll('.optionWheel select')){
   // The native change event is raised after selectedIndex has moved.
   const index=Array.from(s.options).findIndex(o=>o.defaultSelected);
   choices.set(s.id,{index:index<0?0:index,slot:s.dataset.slot,select:s});
  }
  return {root,scope,route,panel,rails:railsNow,tiles:tiles(root),choices,
   page:railsNow[0]?.key,
   count:one(root,'#packCount')?.textContent,add:one(root,'[data-act=addPreview]'),
   results:one(root,'#resultsCount')?.textContent,actor:id(active(root,'.castSwitch')),
   color:id(active(root,'.garagePalette')),open:id(one(root,'.garageModHead button[aria-expanded=true]')),
   changed:id(active(root,'.poses')),garage:new Map([...root.querySelectorAll('.garageModHead button[aria-expanded]')].map(b=>[id(b),one(b,'small')?.textContent]))};
 }
 function cards(old,now,first){
  let n=0;
  for(const [key,{node,box,checked}] of now.tiles){
   const prev=old.tiles?.get(key);
   if(!prev||old.route!==now.route){
    rise(node,0,first?14:7,(first?60:0)+Math.min(n++,10)*(first?21:10),first?340:206);
   }else if(prev.node!==node){
    const dx=prev.box.left-box.left,dy=prev.box.top-box.top;
    if((Math.abs(dx)>.5||Math.abs(dy)>.5)&&Math.abs(dy)<box.height*2.2&&Math.abs(dx)<box.width*2.2){
     play(node,[{translate:dx+'px '+dy+'px'},{translate:'0px 0px'}],260);
    }else if(Math.abs(dy)>=box.height*2.2)rise(node,0,7);
    if(checked&&!prev.checked){
     pop(one(node,':scope>i'));
     play(node,[{borderColor:'var(--bench-highlight)'},{borderColor:getComputedStyle(node).borderColor}],290);
    }
   }
  }
 }
 function inspector(old,now){
  const root=now.root,scope=now.scope;
  const changed=old.panel!==now.panel,section=old.route!==now.route;
  if(section){
   rise(one(root,'.editFoot'),0,8,64);
   rise(one(root,'#fittingNav'),0,6);
   rise(one(root,'#catalogHead'),0,5);
  }
  if(changed){
   const nested=!!one(scope,'.studioCrumb,.pickerTop');
   const from=old.rails?.find((r,i)=>r&&r.key!==now.rails[i]?.key&&now.rails[i]);
   const to=from&&now.rails[old.rails.indexOf(from)];
   const sign=from?(to.box.left>=from.box.left?1:-1):nested?1:-1;
   let n=0;
   const rows=scope.querySelectorAll('.typeRow,.studioLink,.studioCrumb,.studioScale,.studioSet,.poses,.pickerTop,.lookTop,.gunControls>*,.garagePanel>:not(.garageTabs,.garageHeading),.savedSummary,.pickHint');
   for(const node of rows){
    if(n===10)break;
    rise(node,sign*(section?13:9),section?6:0,Math.min(n++,7)*17,260);
   }
   if(!rows.length)rise(scope.firstElementChild,sign*10,0);
   if(old.actor&&now.actor&&old.actor!==now.actor)rise(active(root,'.castSwitch'),0,6);
   if(section)rise(one(scope,'.garageHeading'),0,7);
   if(one(scope,'.garagePalette'))[...scope.querySelectorAll('.garagePalette button')].forEach((b,i)=>{
    play(b,[{scale:'.82',opacity:.15},{scale:'1',opacity:1}],220,34+i*9);
   });
  }else{
   if(now.changed!==old.changed)pop(active(root,'.poses'));
   if(now.color!==old.color)pop(one(active(root,'.garagePalette'),'svg'));
   if(now.open&&old.open!==now.open)rise(one(scope,'.garageList:not([hidden])'),0,-5);
   for(const b of scope.querySelectorAll('.garageModHead button[aria-expanded]')){
    const name=one(b,'small');
    if(name&&old.garage.get(id(b))!==name.textContent)rise(name,0,5,0,165);
   }
  }
  for(const [key,{index,slot,select}] of now.choices){
   const before=old.choices?.get(key);
   if(!before||before.slot!==slot||index===before.index||section||changed&&key!=='kit')continue;
   rise(select,0,index>before.index?7:-7,0,175);
  }
 }
 function pack(old,now){
  if(!old.count||!now.count||old.root!==now.root)return;
  const added=old.receipt&&now.add&&old.route===now.route;
  if(old.count===now.count&&!added)return;
  const badge=one(now.root,'#packCount');
  const delay=added?150:0;
  if(added){
   pop(one(now.add,'svg'));
   const a=rect(now.add),b=rect(badge);
   const dot=document.createElement('i');
   dot.className='flowReceipt';dot.setAttribute('aria-hidden','true');
   dot.style.left=(a.left+a.width*.5)+'px';dot.style.top=a.top+'px';
   const dx=b.left+b.width*.5-a.left-a.width*.5,dy=b.top+b.height*.5-a.top;
   document.body.append(dot);
   play(dot,[{opacity:0,transform:'translate(0,0) scale(.5)'},{opacity:1,offset:.18},
    {transform:'translate('+(dx*.12-24)+'px,'+(dy*.52)+'px) scale(1)',offset:.52},
    {opacity:.85,offset:.86},{opacity:0,transform:'translate('+dx+'px,'+dy+'px) scale(.6)'}],
    345,0,'cubic-bezier(.34,0,.24,1)',()=>dot.remove());
  }
  if(old.count!==now.count){
   // Keep the actual count accessible throughout the roll.
   const direction=Number(old.count)<Number(now.count)?1:-1;
   for(const [text,start,end] of [[old.count,0,-direction],[now.count,direction,0]]){
    const digit=document.createElement('span');
    digit.className='flowDigit';digit.dataset.value=text;digit.setAttribute('aria-hidden','true');
    badge.append(digit);
    play(digit,[{translate:'0 '+start*100+'%'},{translate:'0 '+end*100+'%'}],260,delay,glide,()=>digit.remove());
   }
  }else pop(badge,delay);
  play(one(now.root,'.myPack'),[{scale:'1'},{scale:'1.038',offset:.36},{scale:'1'}],260,delay,'ease-out');
 }
 function finish(){
  const old=pending;pending=null;
  const root=here();
  if(!root||!enabled())return;
  const now=snapshot(root);
  const first=now.route!==old.route;
  // The main editor rail survives section changes even though its buttons are new.
  if(old.route&&((old.route==='shelf')===(now.route==='shelf')))
   rails.forEach((s,i)=>{if(!first||i===0)moveInk(s,old.rails[i],now.rails[i]);});
  if(now.route==='shelf'){
   if(first||old.page!==now.page){
    root.querySelectorAll('.entryCard').forEach((node,i)=>rise(node,0,15,i*42,355));
    rise(one(root,'.toolbar'),0,6,40);
    rise(one(root,'.kindFilters'),0,6,60);
   }
   if(now.tiles.size===0&&old.tiles?.size)rise(one(root,'#cards .empty'),0,7);
  }else if(now.scope){
   if(old.route==='shelf'||!old.route)rise(one(root,'.deskHead'),0,-6);
   inspector(old,now);
   pack(old,now);
   if(old.results&&now.results&&old.results!==now.results)rise(one(root,'#resultsCount'),0,5,0,165);
  }
  cards(old,now,first);
 }
 function begin(){
  if(!enabled()||pending)return;
  pending=snapshot(here());
  queueMicrotask(finish);
 }
 function camera(){
  if(pending||!enabled())return;
  const rail='.studioCamera',previous=railState(here(),rail);
  if(previous)queueMicrotask(()=>{if(!pending)moveInk(rail,previous,railState(here(),rail));});
 }
 function revealModel(nodes){
  if(!enabled())return;
  const box=document.querySelector('#stage');
  play(one(box,'.modelSurface'),[{opacity:.25},{opacity:1}],195);
  rise(one(box,'.stageTitle>b'),0,6,0,220);
  nodes.forEach(({line,dot,label},i)=>{
   const wait=55+Math.min(i,8)*19;
   line.setAttribute('pathLength','1');
   play(line,[{strokeDasharray:'1 1',strokeDashoffset:1},{strokeDasharray:'1 1',strokeDashoffset:0}],285,wait);
   pop(dot,wait);
   rise(label,0,label.classList.contains('upper')?4:-4,wait+90,155);
  });
 }
 function receipt(){if(pending)pending.receipt=true;}
 return {begin,camera,revealModel,receipt};
})();
