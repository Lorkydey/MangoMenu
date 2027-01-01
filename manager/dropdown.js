'use strict';
// Preserve the native select as the value, tab stop and change-event target.
// One popup lives outside scrolling panes, inside the active dialog if any.
(()=>{
 const single='select:not([multiple]):not(:disabled)';
 const isSingle=el=>el?.matches?.(single)&&el.size<=1;
 let open=null;
 function dismiss(){
  if(!open)return;
  const {select,list,anchor,observer}=open;
  open=null;
  observer.disconnect();
  list.remove();
  anchor.classList.remove('picking');
  select.setAttribute('aria-expanded','false');
  select.removeAttribute('aria-activedescendant');
  select.removeAttribute('aria-controls');
 }
 function place(){
  const {list,anchor}=open, r=anchor.getBoundingClientRect();
  const gap=6,pad=10,w=document.documentElement.clientWidth,h=document.documentElement.clientHeight;
  const below=h-r.bottom-gap-pad,above=r.top-gap-pad;
  list.style.minWidth=Math.min(Math.max(184,r.width),w-pad*2)+'px';
  const up=below<list.offsetHeight&&above>below;
  list.dataset.side=up?'above':'below';
  list.style.maxHeight=Math.min(328,up?above:below)+'px';
  const left=anchor.closest('header,.controls')?r.right-list.offsetWidth:r.left;
  list.style.left=Math.round(Math.max(pad,Math.min(w-list.offsetWidth-pad,left)))+'px';
  list.style.top=Math.round(up?r.top-gap-list.offsetHeight:r.bottom+gap)+'px';
 }
 function highlight(row,reveal=true){
  if(!row||row.ariaDisabled==='true')return;
  const {list,select}=open;
  open.active?.classList.remove('pointed');
  open.active=row;
  row.classList.add('pointed');
  select.setAttribute('aria-activedescendant',row.id);
  if(!reveal)return;
  // Do not call scrollIntoView: it may also shift an enclosing dialog.
  const top=row.offsetTop-5,end=top+row.offsetHeight+10;
  if(top<list.scrollTop)list.scrollTop=top;
  else if(end>list.scrollTop+list.clientHeight)list.scrollTop=end-list.clientHeight;
 }
 function choose(row){
  const {select,available}=open;
  if(!available.includes(row))return;
  const index=Number(row.dataset.index);
  dismiss();
  if(!select.isConnected||select.selectedIndex===index)return;
  select.selectedIndex=index;
  select.dispatchEvent(new Event('input',{bubbles:true}));
  select.dispatchEvent(new Event('change',{bubbles:true}));
  // A filter or language change can rebuild the entire toolbar.
  if(!select.isConnected&&select.id&&document.activeElement===document.body)
   document.getElementById(select.id)?.focus({preventScroll:true});
 }
 function show(select){
  dismiss();
  if(!isSingle(select)||!select.isConnected)return;
  select.focus({preventScroll:true});
  const anchor=select.closest('.choice,.optionWheel')||select;
  const list=document.createElement('div'),available=[];
  list.id='mango-options';
  list.dataset.owner=select.id;
  list.setAttribute('role','listbox');
  list.setAttribute('aria-label',select.getAttribute('aria-label')||select.title||select.id);
  const statuses=select.id==='filter'&&select.closest('.moduleBar');
  for(const opt of select.options){
   if(opt.hidden||opt.parentElement.hidden)continue;
   const row=document.createElement('div');
   row.id='mango-option-'+opt.index;
   row.dataset.index=opt.index;
   row.setAttribute('role','option');
   row.setAttribute('aria-selected',String(opt.selected));
   if(opt.matches(':disabled'))row.setAttribute('aria-disabled','true');
   else available.push(row);
   if(statuses){
    row.innerHTML='<i aria-hidden="true"></i>';
   }
   const text=document.createElement('span');
   text.textContent=opt.label;
   row.append(text);
   list.append(row);
  }
  if(!available.length)return;
  const dialog=select.closest('dialog[open]');
  if(list.showPopover)list.setAttribute('popover','manual');
  (dialog||document.body).append(list);
  list.showPopover?.();
  select.setAttribute('aria-controls',list.id);
  select.setAttribute('aria-expanded','true');
  anchor.classList.add('picking');
  const observer=new MutationObserver(records=>{
   if(!select.isConnected||!list.isConnected||select.matches(':disabled')||!select.getClientRects().length||
      records.some(r=>select.contains(r.target))||document.querySelector('dialog[open]')!==dialog)dismiss();
  });
  open={select,list,anchor,available,observer,active:null,typed:'',last:0};
  observer.observe(document.body,{subtree:true,childList:true,attributes:true,attributeFilter:['disabled','hidden','open']});
  place();
  highlight(available.find(x=>x.getAttribute('aria-selected')==='true')||available[0]);
  list.classList.add('shown');
 }
 const control=target=>isSingle(target)?target:target.closest?.('label.choice')?.querySelector(single);
 document.addEventListener('pointerdown',e=>{
  if(open&&!open.list.contains(e.target)&&control(e.target)!==open.select)dismiss();
 },true);
 document.addEventListener('mousedown',e=>{
  if(e.button!==0)return;
  const select=control(e.target);
  if(select){e.preventDefault();select.focus({preventScroll:true});}
  else if(open?.list.contains(e.target))e.preventDefault();
 },true);
 document.addEventListener('click',e=>{
  if(open?.list.contains(e.target)){
   e.preventDefault();e.stopPropagation();
   choose(e.target.closest('[role=option]'));return;
  }
  const select=control(e.target);
  if(!select)return;
  e.preventDefault();
  if(open?.select===select)dismiss();else show(select);
 },true);
 document.addEventListener('pointermove',e=>{
  if(e.pointerType==='mouse'&&open?.list.contains(e.target))highlight(e.target.closest('[role=option]'),false);
 });
 document.addEventListener('keydown',e=>{
  if(e.defaultPrevented||e.metaKey||e.ctrlKey||e.isComposing||!isSingle(e.target))return;
  const key=e.key;
  if(key==='Tab'){dismiss();return;}
  if(key==='Escape'&&!open)return;
  const step={ArrowUp:-1,ArrowDown:1,PageUp:-6,PageDown:6}[key];
  const type=key.length===1&&!e.altKey&&key!==' ';
  if(!type&&!step&&!['Enter',' ','Escape','Home','End','F4'].includes(key)){
   if(open&&(key==='ArrowLeft'||key==='ArrowRight')){e.preventDefault();e.stopImmediatePropagation();}
   return;
  }
  if(e.altKey&&!['ArrowUp','ArrowDown'].includes(key))return;
  e.preventDefault();e.stopImmediatePropagation();
  if(key==='Escape'||(open&&(e.altKey||key==='F4'))){dismiss();return;}
  if(open&&(key==='Enter'||key===' ')){if(!e.repeat)choose(open.active);return;}
  const starting=!open;
  if(starting)show(e.target);
  if(!open||e.altKey)return;
  const {available,active}=open,pos=available.indexOf(active);
  if(key==='Home')highlight(available[0]);
  else if(key==='End')highlight(available[available.length-1]);
  else if(step){
   if(!starting||key.startsWith('Page'))highlight(available[Math.min(available.length-1,Math.max(0,pos+step))]);
  }else if(type){
   const now=performance.now(),letter=key.toLocaleLowerCase();
   open.typed=now-open.last<650&&open.typed!==letter?open.typed+letter:letter;
   open.last=now;
   const start=pos+(open.typed.length===1?1:0);
   const sequence=available.slice(start).concat(available.slice(0,start));
   highlight(sequence.find(x=>x.textContent.trim().toLocaleLowerCase().startsWith(open.typed)));
  }
 },true);
 document.addEventListener('focusin',e=>{if(open&&e.target!==open.select&&!open.list.contains(e.target))dismiss();},true);
 document.addEventListener('scroll',e=>{if(open&&e.target!==open.list&&
   (e.target===document||e.target.contains?.(open.anchor)))dismiss();},true);
 window.addEventListener('blur',dismiss);
 window.addEventListener('resize',dismiss);
})();
