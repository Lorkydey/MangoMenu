'use strict';
// A thin set of game-only controls around the same pages and editors as the
// desktop application. The native host alone can request this mode.
(()=>{
 if(!window.mangoOverlay)return;
 didCheck=true;
 const style=document.createElement('style');
 style.textContent=`
 header{-webkit-app-region:no-drag;padding-right:var(--edge)}
 #window,[data-act="page:files"],[data-act="pauseCore"],[data-act="setup"],[data-act="choose"],
 [data-act^="choose:"],[data-act="browse"],[data-act="mods"],.line:has([data-act="protocol"]),
 .line:has([data-act="autoCheck"]),.line:has([data-act="introEnabled"]),.line:has([data-act="introSound"]),
 [data-view="settings"] .pageTitle p,[data-view="settings"] .line:has(#lang) p{display:none!important}
 #overlayActions{display:flex;align-items:center;gap:8px;margin-left:12px;padding-left:14px;border-left:1px solid var(--line)}
 #overlayActions .return{display:flex;align-items:center;gap:10px;white-space:nowrap;padding:7px 10px 7px 13px;border-radius:10px;
 background:#ffb24414;color:#ffbf62;box-shadow:inset 0 0 0 1px #ffb24430;font-size:13px;font-weight:650}
 #overlayActions .return:hover{background:#ffb24426;color:#ffdca8}
 #overlayActions kbd{font-family:inherit;font-size:11px;padding:3px 6px;background:#ffb14422;border-radius:5px;color:inherit}
 #overlayActions .icon svg{width:18px;height:18px}
 @media(max-width:1210px){#overlayActions{gap:4px;padding-left:8px;margin-left:8px}#overlayActions .return span{display:none}#overlayActions .return{padding:7px}}
 @media(max-width:1040px){nav{gap:14px;margin-left:20px}header .brand{font-size:0}}
 `;
 document.head.append(style);
 const actions=document.createElement('div');
 actions.id='overlayActions';
 $('header').append(actions);
 function controls(){
  const local=esc(t('Open local packs in game')),back=esc(t('Back to game'));
  actions.innerHTML=(meta?.ready?'<button type="button" class="icon" aria-label="'+local+'" title="'+local+'">'+icon('workshop')+'</button>':'')+
   '<button type="button" class="return" aria-label="'+back+'" title="'+back+'"><span>'+back+'</span><kbd>F11</kbd></button>';
  if(meta?.ready)actions.querySelector('.icon').onclick=()=>send('overlayReturn',{id:-1});
  actions.querySelector('.return').onclick=()=>send('close');
 }
 controls();
 new MutationObserver(controls).observe($('#window'),{childList:true});
 // Wait for key-up before handing focus back to the game. Otherwise the
 // same F11 press would immediately reopen the native menu.
 let dismissKey='';
 document.addEventListener('keydown',e=>{
  if(e.defaultPrevented||e.isComposing||e.altKey||e.ctrlKey||e.metaKey||e.repeat)return;
  if(e.key==='F11'||(e.key==='Escape'&&!modal.open&&!e.target.closest?.('input,textarea,select,[contenteditable=true]'))){
   e.preventDefault();e.stopImmediatePropagation();dismissKey=e.key;
  }
 }); // Allow a zoomed or expanded 3D view to consume Escape first.
 document.addEventListener('keyup',e=>{
  if(dismissKey&&e.key===dismissKey){dismissKey='';e.preventDefault();e.stopImmediatePropagation();send('close');}
 },true);
 window.addEventListener('blur',()=>{dismissKey='';});
})();
