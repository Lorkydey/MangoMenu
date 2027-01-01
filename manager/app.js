'use strict';
window.addEventListener('error',e=>{window.testFailure=e.message+' '+e.filename+':'+e.lineno});
const $=s=>document.querySelector(s), host=window.chrome.webview;
// The preview renderer also runs in isolation in the offline test harness.
globalThis.mangoMotion={get matches(){return document.documentElement.dataset.motion==='off';}};
const icons={
 pin:'M14 3l7 7-3 1-4 5 .4 3-9.5-9.5L8 10l5-4zM10 14l-7 7',
 rowView:'M4 5h16M4 12h16M4 19h16',
 layoutGrid:'M3 4h18v16H3z M9 4v16M9 10h12',
 clock:'M12 7v5l3 2M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0',
 mods:'M4 3h7v7H4z M14 14h7v7h-7z M4 14h7v7H4z M17.5 2l4.5 4.5-4.5 4.5L13 6.5z',
 miLock:'M5 10h14v11H5z M8 10V7a4 4 0 0 1 8 0v3 M12 14v3',
 arcade:'M6 5h12c2 0 3 2 3.5 5l1 7c.3 2.6-2 3.8-3.8 2l-3.6-3.8H8.9L5.3 19c-1.8 1.8-4.1.6-3.8-2l1-7C3 7 4 5 6 5ZM8 8v5M5.5 10.5h5M15.5 11.6h.1M18 9.2h.1',
 power:'M12 2v10M7 5a9 9 0 1 0 10 0',cj:'M4 20a8 7 0 0 1 16 0M16 7a4 4 0 1 1-8 0 4 4 0 1 1 8 0',
 library:'M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z',
 workshop:'M12 2 2 7.5 12 13 22 7.5 12 2 M2 7.5v10L12 23l10-5.5v-10 M12 13v10 M7 5l10 5.3',
 profiles:'M12 3 2 8l10 5 10-5z M2 12l10 5 10-5 M2 16l10 5 10-5',
 settings:'M9.5 3 10 1h4l.5 2 3 1.8 2-.5 2 3.4-1.6 1.5v3.6l1.6 1.5-2 3.5-2-.5-3 1.7L14 21h-4l-.5-2-3-1.7-2 .5-2-3.5 1.6-1.5V9.2L2.5 7.7l2-3.4 2 .5z M15.4 11a3.4 3.4 0 1 1-6.8 0 3.4 3.4 0 1 1 6.8 0',
 down:'m6 9 6 6 6-6',files:'M3 5.5h18v6H3z M3 14h18v5H3z M6 8.5h.2M6 16.5h.2 M10 8.5h7M10 16.5h7',info:'M3 12a9 9 0 1 1 18 0 9 9 0 1 1-18 0M12 11v5M12 7.5v.5',
 search:'M18 10.5a7.5 7.5 0 1 1-15 0 7.5 7.5 0 0 1 15 0M16 16l5 5',min:'M4 12h16',max:'M5 5h14v14H5Z',close:'M5 5l14 14M19 5 5 19',
 profiles2:'M20 21v-2a6 6 0 0 0-6-6h-4a6 6 0 0 0-6 6v2 M16 6a4 4 0 1 1-8 0 4 4 0 1 1 8 0',
 nextbots:'M4 21V10a8 8 0 1 1 16 0v11l-4-3-4 3-4-3zM9 10v1M15 10v1',
 player:'M12 12a4.5 4.5 0 1 0 0-9 4.5 4.5 0 1 0 0 9M3 21a9 7 0 0 1 18 0',
 super_speed:'M3 5h10M1 10h6M3 15h4m9-13L8 13h5l-2 9 11-13h-6l2-7z',
 dont_stop_driving:'M3 18a10 10 0 1 1 18 0H3ZM12 15l5-7m-5 0V6M6 11l1 1m11 1h1',
 favorites_wheel:'M12 2l3.1 6.4 7 1-5.1 5 1.2 7-6.2-3.3-6.2 3.3 1.2-7-5.1-5 7-1z',
 tools:'M12 7a6 6 0 0 0-8-4l4 4-2 2-4-4a6 6 0 0 0 7 8l8 8a3 3 0 0 0 4-4l-8-8z M21 3l-5 5M3 21l5-5',
 chaos:'M3 6h3c6 0 6 12 12 12h3m-3-3 3 3-3 3M3 18h3q2 0 4-3M14 9q2-3 4-3h3l-3-3m3 3-3 3',
 playground:'M2 7q3-4 6 0t6 0t8 0M2 12q3-4 6 0t6 0t8 0M2 17q3-4 6 0t6 0t8 0',
 powers:'M14 2 4 14h7l-1 8 10-12h-7z',parody:'M3 5h18v13H3zM8 21h8M12 18v3M6 9h6M6 13h3M16 9l2 2M18 9l-2 2',
 check:'m4 12 5 5L20 6',folder:'M2 6q0-2 2-2h6l2 3h8q2 0 2 2v9q0 2-2 2H4q-2 0-2-2z M2 10h20',
 refresh:'M20 11a8 8 0 0 0-14-4L3 10m0-6v6h6M4 13a8 8 0 0 0 14 4l3-3m0 6v-6h-6',
 backup:'M3 10a9 9 0 1 1 1 7M3 4v6h6M12 7v5l3 2',download:'M12 3v12m-5-5 5 5 5-5M4 16v4h16v-4',
 upload:'M12 15V3m-5 5 5-5 5 5M4 16v4h16v-4',arrow:'M6 18 18 6 M6 6h12v12',
 filter:'M3 7h3m4 0h11M3 17h11m4 0h3 M10 7a2 2 0 1 1-4 0 2 2 0 1 1 4 0 M18 17a2 2 0 1 1-4 0 2 2 0 1 1 4 0',
 theme:'M4 13 15 2l7 7-11 11H4z M9 8l7 7M2 22h19', challenge:'M7 3h10v7a5 5 0 0 1-10 0zM7 5H3v2q0 4 4 4M17 5h4v2q0 4-4 4M12 15v6M7 21h10',
};
const icon=k=>'<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" stroke-linecap="round" aria-hidden="true"><path d="'+(icons[k]||icons.workshop)+'"/></svg>';
const esc=s=>String(s??'').replace(/[<>"'&]/g,k=>'&#'+k.charCodeAt(0)+';');
const send=(action,params={})=>host.postMessage({session:meta?.generation??0,fr,lang:languageCode(),action,...params});
let state,meta,page='library',filter=0,q='',activeId=-1,latest='',wait=false;
let fr=languageCode()==='fr',toastTimer;
const t=mangoT;
let didCheck=false,available='';
function newer(build,current){
 const parse=v=>/^v?(\d+)\.(\d+)\.(\d+)(?:[-.](alpha|beta|rc)[.-]?(\d+)?)?$/i.exec(v);
 const parts=m=>[+m[1],+m[2],+m[3],['alpha','beta','rc',''].indexOf((m[4]||'').toLowerCase()),Number(m[5]||0)];
 const x=parse(build),y=parse(current);if(!x||!y)return false;
 const a=parts(x),b=parts(y);return a.some((v,i)=>v>b[i]&&a.slice(0,i).every((n,j)=>n===b[j]));
}
function checkStartup(){
 if(didCheck||localStorage.updates==='off')return;
 didCheck=true;
 if(Date.now()-Number(localStorage.lastCheck||0)<43200000&&Number(localStorage.lastCheck)<=Date.now()){
  updateBanner(localStorage.releaseTag||'');return;
 }
 send('latest',{background:true});
}
function updateBanner(tag){
 const prev=available;
 available=newer(tag,meta.version)?tag:'';
 if((available||prev)&&(page==='library'||page==='settings')){
  if(modal.open)modal.addEventListener('close',()=>render(),{once:true});
  else render();
 }
}
function versionNotice(){
 return available?'<div class="releaseBar">'+icon('download')+'<b>'+esc(t('Update available'))+' · '+esc(available)+'</b>'+btn('release:'+available,t('View release'),'arrow','ghost')+'</div>':'';
}
const section=()=>({mods:installedMods.text('nav'),library:t('Library','Bibliothèque'),workshop:t('Workshop'),settings:t('Settings','Réglages')});
const slugs=['nextbots','tools','chaos','playground','powers','parody','cj','favorites_wheel','super_speed','dont_stop_driving'];
const mods=()=>[
 ['Nextbots',t('Custom chases and voices','Poursuites et voix sur mesure'),t('Choose an image and a voice, set the pack size and start a chase. The bots keep pace when you switch vehicles.','Choisis une image et une voix, règle le nombre de poursuivants et lance la traque. Les bots adaptent leur vitesse à ton véhicule.'),'Nextbots','fun'],
 ['Physgun & Toolgun',t('Grab, build and weld','Saisis, construis et soude'),t('Move objects with the Physgun. Use the Toolgun to place props and weld them to vehicles.','Déplace des objets avec le Physgun. Place des accessoires et soude-les aux véhicules avec le Toolgun.'),'Physgun / Toolgun','utility'],
 ['Chaos Roulette',t('Random events and challenges','Événements et défis aléatoires'),t('Pick a timer, choose your effects and see what happens next. Includes timed challenges.','Choisis la durée et les effets à mélanger, ou lance un défi chronométré.'),'Chaos Roulette','fun'],
 ['Playground',t('Tsunamis, tornadoes and traffic','Tsunamis, tornades et trafic'),t('Flood the coast, call in a tornado or try extreme traffic. Playground also includes patrols and NPC possession.','Inonde la côte, déclenche une tornade ou teste le trafic extrême. Patrouilles et contrôle des PNJ sont aussi inclus.'),'Playground','fun'],
 ['Colossus Powers',t('Super strength and shockwaves','Force et ondes de choc'),t('Choose Atlas or Ember to lift cars, jump over streets and send shockwaves through traffic.','Choisis Atlas ou Ember pour soulever des voitures, bondir et projeter des ondes de choc.'),'Colossus Powers','player'],
 ['EA Mod & Mobile Ads',t('Parody ads and fake paywalls','Fausses pubs et faux achats'),t('Try ridiculous pop-ups or pretend purchases for everyday actions. No real money is involved.','Ajoute des pubs absurdes ou des achats fictifs aux actions de tous les jours. Aucun paiement réel.'),'EA Mod / Mobile Ads','fun'],
 [t('Become CJ'),t('Play as CJ in story mode.'),t('Play as CJ in story mode.'),t('F11 → Fun → Become CJ'),'player'],
 [t('Favorites Wheel'),t('Quick access to pinned actions'),t('Pin an action with Ctrl+P. Close the menu, hold Alt+X and use the arrow keys to choose a favorite. Release to use it. For a controller, set a shortcut in Hotkeys and use the right stick.'),'F11 → Mango Manager → '+t('Favorites Wheel'),'utility'],
 [t('Super Speed'),t('Sprint at up to 5× speed'),t('Pick a speed and switch on the trail. Hold sprint on foot to accelerate.'),'Super Speed','player'],
 [t("Don't Stop Driving"),t('Stay above the speed limit'),t('Choose a minimum speed and a duration. Start in the driver’s seat and keep moving until time runs out.'),"Don't Stop Driving",'fun']
];
const enabled=i=>state.modules[i];
const moduleTotal=()=>state.modules.filter(Boolean).length+' / '+slugs.length;
const button=(key,title,kind='icon',ico='',label='')=>'<button class="'+kind+'" data-act="'+key+'" title="'+esc(title)+'" aria-label="'+esc(title)+'">'+(ico?icon(ico):'')+esc(label)+'</button>';
const btn=(key,txt,ico='',kind='outline')=>button(key,txt,kind,ico,txt);
const choice=(id,label,options,idx,ico='')=>'<label class="choice">'+(ico?icon(ico):'')+'<strong>'+esc(options[idx])+'</strong>'+icon('down')+'<select id="'+id+'" aria-label="'+esc(label)+'">'+options.map((s,i)=>'<option value="'+i+'" '+(i===idx?'selected':'')+'>'+esc(s)+'</option>').join('')+'</select></label>';
const sw=(key,label,value)=>'<button data-act="'+key+'" class="toggle" role="switch" aria-label="'+esc(label)+'" aria-checked="'+value+'"></button>';
const msg=(value,err=false)=>{
 const node=$('#toast');node.textContent=value;node.className='show'+(err?' error':'');
 clearTimeout(toastTimer);toastTimer=setTimeout(()=>node.className='',err?5200:2300);
};
const line=(name,body,control)=>'<div class="line"><div><h3>'+esc(name)+'</h3><p>'+esc(body)+'</p></div>'+control+'</div>';
const title=(name,sub,buttons='')=>'<div class="pageTitle between"><div><h2>'+esc(name)+'</h2><p>'+esc(sub)+'</p></div><div class="row">'+buttons+'</div></div>';
const empty=label=>'<div class="empty">'+icon('search')+'<h3>'+esc(label)+'</h3>'+btn('clear',t('Clear filters','Effacer les filtres'),'','ghost')+'</div>';
let moduleCategory='all';
function categoryBar(){
 const categories=[['all',t('All','Tous')],['fun',t('Fun','Fun')],['player',t('Player')],['utility',t('Utility')]];
 return '<div class="moduleCategories" role="group" aria-label="'+esc(t('Module categories'))+'">'+
  categories.map(([id,label])=>'<button data-act="moduleCategory:'+id+'" data-category="'+id+'" aria-pressed="'+(moduleCategory===id)+'">'+
   esc(label)+'<span></span></button>').join('')+'<i class="categoryInk" aria-hidden="true"></i></div>';
}
function toolbar(name,total,options){
 return '<div class="toolbar moduleBar"><div class="row"><h2>'+name+'</h2><span class="total">'+total+'</span></div>'+categoryBar()+'<div class="controls"><div class="field">'+icon('search')+'<input id="query" type="search" maxlength="70" placeholder="'+t('Search','Rechercher')+'" aria-label="'+t('Search','Rechercher')+'" value="'+esc(q)+'"></div>'+choice('filter',t('Filter','Filtrer'),options,filter,'filter')+shelfControl()+'</div></div>';
}
function locationSummary(){
 const a=meta.audit,loc=meta.targets[meta.selected];
 let warning=mangoLabel(meta.warning||a?.warning||'');
 if(a?.conflictFiles?.length)warning=mangoHealth.inspect(a).title?'':t('A required file differs from the expected version. Nothing will be overwritten.','La version d’un fichier requis diffère de celle attendue. Aucun fichier ne sera remplacé.');
 const issue=meta.conflict||meta.stale||a?.conflicts>0||!!warning||!!a?.duplicate;
 const fresh=a?.total>0&&a.total===a.missing;
 const status=a?.parked?t('Disabled'):issue?t('Review needed','À vérifier'):!loc?t('Choose a game','Choisis un jeu'):!loc.mods?t('Choose a mods folder','Choisis un dossier de mods'):fresh?t('Ready to install','Prêt à installer'):a?.missing?t('Files missing','Fichiers manquants'):mangoHealth.inspect(a).title|| (meta.ready?t('Installed','Installé'):t('Check files','Vérifie les fichiers'));
 return {a,loc,warning,issue,fresh,status};
}
function library(){
 const {a,issue,status}=locationSummary();
 const panel=mangoHealth.view(a,true);
 const attention=!panel&&(issue||a?.missing);
 return panel+(a?.parked?note(t('Mango Menu will stay off until you resume it.')):'')+'<div class="libHead">'+newsHeader(attention,status)+shelfTools()+'</div>'+
 toolbar(t('My modules','Mes modules'),moduleTotal(),[t('All statuses'),t('Enabled','Activés'),t('Disabled','Désactivés')])+'<div class="grid" data-shelf="'+shelfMode()+'" id="cards"></div>'+utilityModules();
}
const note=(s)=>s?'<div class="notice">'+icon('info')+'<span>'+esc(s)+'</span></div>':'';
function fileList(label,n,list,kind){
 const info='<span class="row"><i class="'+kind+'"></i>'+esc(label)+'</span><b>'+n+'</b>';
 if(!n||!list?.length)return '<div class="stat">'+info+'</div>';
 return '<details class="statGroup"><summary class="stat">'+info+icon('down')+'</summary><div class="filenames">'+
 list.map(x=>'<div>'+esc(x)+'</div>').join('')+(n>list.length?'<div>+ '+(n-list.length)+'</div>':'')+'</div></details>';
}
function locations(){
 const {a,loc,warning,issue,fresh,status}=locationSummary();
 const header=button('settingsHome',t('Back to settings'),'settingsHome','prev',t('Settings'))+
 title(t('Installation','Installation'),t('Check where GTA VI loads your mods.','Vérifie où GTA VI charge tes mods.'),
 btn('scan',t('Scan again','Relancer la détection'),'refresh')+btn('browse',t('Browse','Parcourir'),'folder',!loc?'primary':'outline'));
 const list=meta.targets.map((x,i)=>'<button class="place '+(i===meta.selected?'here':'')+'" data-act="choose:'+i+'">'+
 '<span class="folderIcon">'+icon('folder')+'</span><span class="placeText"><b>'+esc(x.label)+'</b><small>'+esc(x.mods||x.game)+'</small></span><i>'+(i===meta.selected?icon('check'):'')+'</i></button>').join('');
 const choose=meta.targets.length&&(!loc||meta.targets.length>1)?'<h3 class="minor">'+t('Detected locations','Dossiers détectés')+'</h3><div class="places">'+list+'</div>':'';
 if(!loc)return header+note(warning)+(choose||'<div class="group blank">'+icon('files')+'<h3>'+t('Locate GTA VI','Localise GTA VI')+'</h3><p>'+
 t('Choose the folder with game_scarlett_master.exe, common.rpf and levels.rpf.','Choisis le dossier contenant game_scarlett_master.exe, common.rpf et levels.rpf.')+'</p>'+btn('browse',t('Select game folder','Choisir le dossier du jeu'),'folder','primary')+'</div>');
 const main=t('Game files','Fichiers du jeu'),mods=t('Mods folder','Dossier des mods');
 const route='<section class="surface routes"><div class="row cap">'+icon('files')+'<h3>GTA VI</h3><small>'+esc(loc.label)+'</small></div>'+
 '<div class="pathRow"><i>'+icon('check')+'</i><div><b>'+main+'</b><code>'+esc(loc.game)+'</code></div></div>'+
 '<div class="pathRow"><i class="'+(loc.mods?'':'pending')+'">'+icon(loc.mods?'check':'folder')+'</i><div><b>'+mods+'</b><code>'+esc(loc.mods||t('Select your active mods folder.','Choisis ton dossier de mods actif.'))+'</code></div></div>'+
 (a?.sharedShader?'<div class="customPath">'+icon('check')+'<span>'+t('Verified shader in TsunamiRuntime','Shader vérifié dans TsunamiRuntime')+'</span></div>':'')+
 '<div class="row toolsRow">'+btn('mods',t('Choose mods folder','Choisir le dossier des mods'),'folder',loc.mods?'outline':'primary')+
 (meta.exists?btn('folder',t('Open','Ouvrir'),'arrow','ghost'):'')+'</div></section>';
 const blocked=issue||meta.running||!a?.canInstall;
 let action='';
 if(a?.missing&&!blocked)action=btn('review',fresh?t('Install Mango Menu','Installer Mango Menu'):t('Repair installation','Réparer l’installation'),'download','primary');
 else if(meta.ready&&!a?.missing)action=btn('page:workshop',t('Browse packs','Voir les packs'),'workshop','primary');
 if(a?.coreMatches&&!a.conflicts&&(!a.parked||!issue))action='<div class="switchLine">'+(meta.running?'<p>'+t('Close the game before switching Mango Menu.')+'</p>':btn('pauseCore',a.parked?t('Resume Mango Menu'):t('Pause Mango Menu'),a.parked?'play':'power',a.parked?'primary':'outline'))+'</div>'+action;
 else if(issue)action=btn('scan',t('Check again','Revérifier'),'refresh');
 const stat='<section class="surface summary"><div class="row cap">'+icon('workshop')+'<h3>Mango Menu</h3><small>v'+esc(meta.version)+'</small></div>'+
 '<div class="row health"><span class="lamp '+(issue||a?.missing?'warn':'')+'"></span>'+esc(status)+'</div>'+
 (a?.total?'<div class="filemeter">'+['present','preserved','missing','conflicts'].map(k=>'<i class="'+k+'" style="width:'+(100*a[k]/a.total)+'%"></i>').join('')+'</div>'+
 fileList(t('Verified','Vérifiés'),a.present,null,'present')+fileList(t('Kept as is','Conservés'),a.preserved,a.preservedFiles,'preserved')+
 fileList(t('Missing','Manquants'),a.missing,a.missingFiles,'missing')+(a.conflicts?fileList(t('Conflicts','Conflits'),a.conflicts,a.conflictFiles,'conflicts'):''):'<p>'+t('Select the mods folder to check Mango files.','Indique le dossier des mods pour vérifier les fichiers Mango.')+'</p>')+
 '<div class="summaryFoot">'+action+'</div></section>';
 const plugins=meta.ready?'<div style="margin-top:16px">'+btn('page:mods',installedMods.text('name'),'mods')+'</div>':meta.plugins?.length?'<section class="surface inventory"><div class="row cap">'+icon('library')+'<h3>'+t('Detected plugins','Plugins détectés')+'</h3><small>'+meta.plugins.length+'</small></div>'+
 meta.plugins.map(file=>'<div class="row pluginName">'+icon('files')+'<span>'+esc(file)+'</span><small>'+esc(file.split('.').pop().toUpperCase())+'</small></div>').join('')+'</section>':'';
 return header+mangoHealth.view(a)+note(meta.stale?t('Files changed. Scan again.','Fichiers modifiés. Relance la détection.'):warning)+
 note(meta.conflict?t('Another menu was detected in this folder. Resolve the conflict before installing.','Un autre menu a été détecté ici. Résous le conflit avant l’installation.'):'')+
 note(meta.running&&a?.missing?t('Close the game before installing.','Ferme le jeu avant l’installation.'):'')+
 '<div class="installGrid"><div>'+route+choose+'</div><div>'+stat+plugins+'</div></div>';
}
function reviewInstall(){
 const {a,loc,fresh,issue}=locationSummary();
 if(!a?.canInstall||meta.running||issue)return;
 const title=fresh?t('Install Mango Menu','Installer Mango Menu'):t('Repair installation','Réparer l’installation');
 const text=mangoInstallText(a.missing);
 activeId=-1;
 show('<div class="dialogBody"><h2>'+esc(title)+'</h2><p>'+esc(text)+'</p><div class="path">'+esc(loc.mods)+'</div><div class="between">'+btn('dismiss',t('Cancel','Annuler'))+btn('setup:'+meta.generation,t('Confirm','Confirmer'),'download','primary')+'</div></div>');
}
function cards(){
 if(!$('#cards'))return;
 const query=q.trim().toLowerCase();
 if(page==='library'){
  const items=mods();
  // Keep the search field and filter anchored while the result count changes.
  // Keep the original module indices for the F11 bridge, even in a filtered view.
  const matching=items.map(([name,desc,,,category],i)=>({name,desc,category,i,on:enabled(i)}))
   .filter(({name,desc,on,i})=>(!filter||(filter===1)===on)&&smartMatches(name+' '+desc+' '+smartAliases(i),query));

  const matches=(item,category)=>category==='all'||item.category===category;
  for(const chip of document.querySelectorAll('.moduleCategories button')){
   const id=chip.dataset.category;
   chip.setAttribute('aria-pressed',String(moduleCategory===id));
   chip.querySelector('span').textContent=matching.filter(x=>matches(x,id)).length;
  }
  refreshBar($('.moduleCategories'));
  const pinned=shelfPins();
  const visible=matching.filter(x=>matches(x,moduleCategory)).map(x=>({...x,pinned:pinned.includes(slugs[x.i])}));
  visible.sort((a,b)=>Number(b.pinned)-Number(a.pinned));
  syncModules($('#cards'),visible);updateUtilities();
 }else workshopCards();
}
function moduleBackups(){
 if(!meta.ready)return '';
 const hint=t('Back up module switches before testing a new combination. Your game saves are separate.');
 return '<div class="group">'+line(t('Module backups'),hint,btn('backup',t('Save'),'backup'))+
  state.backups.map(b=>line(new Date(b.date).toLocaleString(mangoLocale()),'',btn('restore:'+b.id,t('Restore','Restaurer'),'backup'))).join('')+'</div>';
}
function installEntry(){
 if(window.mangoOverlay)return '';
 const {a,issue,status}=locationSummary();
 const severity=issue||a?.missing||!meta.ready||mangoHealth.inspect(a).title?'warn':a?.parked?'off':'';
 return '<button type="button" class="installEntry" data-act="page:files">'+
  '<span class="installGlyph">'+icon('files')+'</span>'+
  '<span class="installInfo"><strong>'+esc(t('Installation'))+'</strong><small>'+esc(t('Check where GTA VI loads your mods.'))+'</small></span>'+
  '<span class="installHealth"><i aria-hidden="true" class="lamp '+severity+'"></i>'+esc(status)+'</span>'+icon('next')+'</button>';
}
function settings(){
 const language=line(t('Language','Langue'),t('For the desktop app only.','Pour l’application Windows uniquement.'),choice('lang',t('Language'),mangoLanguages().map(x=>x.name),mangoLanguages().findIndex(x=>x.code===languageCode())));
 const tools=meta.ready?line(window.layoutText('Menu layout'),window.layoutText('Customize the F11 menu.'),btn('menuLayout',window.layoutText('Menu layout'),'settings'))+controllerEntry():'';
 const links=window.mangoOverlay?'':line('mango://',t('Allow module links on this Windows account. Links only open a preview.','Autoriser les liens sur ce compte Windows. Ils ouvrent uniquement un aperçu.'),meta.protocol<0?t('Already in use','Déjà utilisé'):sw('protocol','mango://',meta.protocol===1));
 const updates=line(t('Check on startup'),t('Notify me when an update is available.'),sw('autoCheck',t('Check on startup'),localStorage.updates!=='off'))+
 line(t('Updates','Mises à jour'),latest||'Mango Menu · v'+meta.version,'<div class="row">'+btn('latest',wait?t('Checking…','Recherche…'):t('Check now','Vérifier'),'refresh')+btn('release','GitHub','arrow')+'</div>');
 return mangoUI.preferences(language,tools,links,updates);
}
let currentLibrary='';
function render(){
 if(!state)return;
 if(page==='workshop')globalThis.workshopMotion?.begin();
 const focus=document.activeElement,wasQuery=focus?.id==='query',cursor=wasQuery?focus.selectionStart:0,key=focus?.dataset.act;
 const preserve=rememberDeskFocus();
 const sections=section();
 const priorUI=mangoUI.capture();
 // Keep initial setup reachable before the library is usable. The in-game
 // overlay must never enter a file-management view.
 if(!meta.ready&&page!=='settings')page='files';
 if(window.mangoOverlay&&page==='files')page='settings';
 const inSettings=page==='settings'||page==='files';
 $('#nav').innerHTML=(meta.ready?['library','mods','workshop']:[]).map(k=>button('page:'+k,sections[k],page===k?'active':'',k,sections[k])).join('');
 $('#actions').innerHTML=(meta.ready?smartEntry():'')+button('page:settings',sections.settings,'icon'+(inSettings?' gold':''),'settings');
 $(inSettings?'#actions [data-act="page:settings"]':'#nav button.active')?.setAttribute('aria-current',page==='files'?'location':'page');
 $('#window').innerHTML=button('min',t('Minimize','Réduire'),'','min')+button('max',t('Maximize','Agrandir'),'','max')+button('close',t('Close','Fermer'),'','close');
 $('#alert').textContent=mangoLabel(state.warning||'');
 document.documentElement.lang=languageCode();

 const was=$('#content .wrap')?.dataset.view;
 const view=page==='workshop'?page+studioTab:page;
 // Status polls and module toggles should update the same controls in place.
 const stamp=page==='library'?JSON.stringify([languageCode(),meta.generation,meta.version,available,meta.trailer,meta.ready,meta.audit?.parked,meta.audit?.missing,meta.audit?.conflicts,locationSummary().status]):'';
 if(stamp&&stamp===currentLibrary&&was===view){
  $('.moduleBar .total').textContent=moduleTotal();
  $('#query').value=q;
  const selector=$('#filter');
  selector.value=filter;
  selector.parentElement.querySelector('strong').textContent=selector.options[filter].text;
 }else{
  let body=page==='files'?locations():page==='library'?library():page==='workshop'?workshop():page==='mods'?installedMods.view():settings();
  resizeBar.disconnect();
  $('#content').innerHTML='<div data-view="'+view+'" class="wrap '+(was!==view?'entrance':'')+'">'+(page==='settings'?versionNotice():'')+body+'</div>';
 }
 currentLibrary=stamp;
 if(page==='mods')installedMods.enter();else installedMods.leave();
 if(studioTab!=='desk'||page!=='workshop')detachStage();
 if(page==='workshop'&&studioTab==='desk')deskMount();
 cards();
 if(wasQuery&&$('#query')){$('#query').focus();$('#query').setSelectionRange(cursor,cursor);}
 else if(key&&!$('#modal').open)document.querySelector('[data-act="'+CSS.escape(key)+'"]')?.focus({preventScroll:true});
 if(activeId>=0&&$('#modal').open) detail(activeId);
 restoreDeskFocus(preserve);
 mangoUI.sync(priorUI,was,view);
}
const modal=$('#modal');
function show(html){
 stopTrailer();
 modal.innerHTML=button('dismiss',t('Close','Fermer'),'icon x','close')+html;
 modal.querySelector('h2').id='modalName';
 if(!modal.open)modal.showModal();
}
function detail(i){moduleDetail(i);}
function confirmOp(action,desc,label){
 activeId=-1;
 show('<div class="dialogBody"><h2>'+esc(label)+'</h2><p>'+esc(desc)+'</p><div class="between">'+btn('dismiss',t('Cancel','Annuler'))+btn(action,label,'','primary')+'</div></div>');
}
function dismiss(){activeId=-1; modal.close();}
modal.addEventListener('cancel',()=>activeId=-1);
modal.addEventListener('click',e=>{if(e.target===modal){const r=modal.getBoundingClientRect();if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)dismiss();}});
function visitManagerPage(id){
 const from=page;
 watchWorkshop(id);
 page=id;filter=0;q='';moduleCategory='all';
 $('#toast').className='';$('#content').scrollTop=0;render();
 if(page==='files')$('.settingsHome')?.focus({preventScroll:true});
 else if(from==='files'&&page==='settings')$('.installEntry')?.focus({preventScroll:true});
}
document.addEventListener('click',e=>{
 const target=e.target.closest('button[data-act]');if(!target)return;
 const [action,id]=target.dataset.act.split(':');
 if(action.startsWith('nextbot')){nextbotClick(action,id);return;}
 if(action.startsWith('controller')){controllerClick(action,id);return;}
 if(installedMods.click(action,id)||toolClick(action,id))return;
 if(stageClick(action)||deskClick(action,id)||studioClick(action,id))return;
 switch(action){
  case 'pinModule':pinModule(+id);break;
  case 'shelfMode':changeShelfMode();break;
  case 'moduleCategory':
   if(page==='library'&&moduleCategory!==id){moduleCategory=id;cards();}
   break;
  case 'page':visitManagerPage(id);break;
  case 'menuLayout':window.openLayoutEditor();break;
  case 'settingsHome':visitManagerPage('settings');break;
  case 'clear':q='';filter=0;moduleCategory='all';render();break;
  case 'pauseCore':confirmOp('doPark',meta.audit.parked?t('Load the menu again?'):t('Mango Menu will stay off until you resume it.'),meta.audit.parked?t('Resume Mango Menu'):t('Pause Mango Menu'));break;
  case 'doPark':dismiss();send('park',{disabled:!meta.audit.parked});break;
  case 'autoCheck':localStorage.updates=localStorage.updates==='off'?'on':'off';didCheck=false;available='';checkStartup();render();break;
  case 'toggle':if(modal.open)dismiss();send(action,{slot:state.slot,id:+id,enabled:!enabled(+id)});break;
  case 'detail':detail(Number(id));break;
  case 'dismiss':dismiss();break;
  case 'protocol':
    if(meta.protocol)send('protocol',{enabled:false});
    else confirmOp('register',t('Register mango:// links for your Windows account. You can turn this off here at any time. No module is enabled automatically.','Associe les liens mango:// à ton compte Windows. Tu peux couper cette option ici à tout moment. Aucun module ne s’active tout seul.'),t('Enable links','Activer les liens'));break;
  case 'register':dismiss();send('protocol',{enabled:true});break;
  case 'openModule':
   if(window.mangoOverlay&&modal.open&&activeId===+id&&enabled(+id))send('overlayReturn',{id:+id});
   break;
  case 'remove':confirmOp('doRemove:'+id,t('Move the manager copy to Workshop / Removed. Existing game saves will not change.','Déplace la copie du gestionnaire dans Workshop / Removed. Les parties enregistrées restent intactes.'),t('Remove pack','Retirer le pack'));break;
  case 'restore':confirmOp('doRestore:'+id,t('Replace your current module switches with this backup?'),t('Restore','Restaurer'));break;
  case 'doRemove':case 'doRestore':dismiss();send(action==='doRemove'?'remove':'restore',{id});break;
  case 'install':send(action,{id});break;
  case 'release':send('release',{tag:id||''});break;
  case 'latest':if(!wait){wait=true;render();send(action);}break;
  case 'review':reviewInstall();break;
  case 'setup':dismiss();send('setup',{session:+id});break;
  case 'choose':send('choose',{id:+id});break;
  default:send(action);
 }
});
document.addEventListener('change',e=>{
 const n=Number(e.target.value);
 switch(e.target.id){
  case 'filter':filter=n;if(page==='library'){e.target.parentElement.querySelector('strong').textContent=e.target.options[n].text;cards();}else render();break;
  case 'lang':localStorage.lang=mangoLanguages()[n].code;fr=languageCode()==='fr';latest='';$('#toast').className='';render();break;
 }
});
document.addEventListener('input',e=>{if(e.target.id==='query'){q=e.target.value;cards();}});
document.addEventListener('keydown',e=>{
 if(e.ctrlKey&&e.key==='f'&&!modal.open&&!e.altKey&&!e.isComposing){const search=$(page==='mods'?'#miQuery':'#query');if(search){e.preventDefault();search.select();}}
 if(page!=='files'||e.key!=='Escape'||e.defaultPrevented||e.isComposing||e.repeat||
    e.altKey||e.shiftKey||e.metaKey||e.ctrlKey||modal.open||!$('#opening').hidden||$('#content').inert)return;
 e.preventDefault();
 visitManagerPage('settings');
});
host.addEventListener('message',e=>{
 const d=e.data;
 if(d.type?.startsWith('nextbot')){nextbotResponse(d);return;}
 if(d.type?.startsWith('controller')){controllerResponse(d);return;}
 if(installedMods.response(d)||toolResponse(d)||deskResponse(d)||studioResponse(d))return;
 if(Object.hasOwn(d,'busy')){
  if(d.busy){clearTimeout(toastTimer);$('#toast').className='';$('#toast').textContent='';}
  $('#busy').hidden=!d.busy;
  $('#busy span').textContent=d.busy==='setup'?t('Installing Mango Menu…','Installation de Mango Menu…'):t('Checking game files…','Vérification des fichiers…');
  $('#content').inert=$('#nav').inert=$('#actions').inert=!!d.busy;
  return;
 }
 if(d.error){d.error=mangoLabel(d.error);wait=false;if(modal.open)dismiss();if(!state)$('#alert').textContent=d.error;msg(d.error,true);render();return;}
 if(d.state){
  const reset=meta&&((meta.ready&&!d.meta.ready)||meta.selected!==d.meta.selected);
  const reload=meta&&meta.generation!==d.meta.generation;
  state=d.state;meta=d.meta;if(!didCheck)setTimeout(checkStartup,650);
  if(reload)changeStudioTarget();
  if(!meta.ready&&page!=='settings'&&mangoHealth.inspect(meta.audit).title)$('#content').scrollTop=0;
  if(!meta.ready&&modal.open)dismiss();
  if(reset){q='';filter=0;moduleCategory='all';$('#content').scrollTop=0;}
  render();
 }
 if(meta?.ready && d.preview>=0){endIntro(true);detail(d.preview);}
 if(d.updateFailed){wait=false;if(!d.background){latest=t('Update check failed');render();}}
 if(d.latest&&(!d.background||localStorage.updates!=='off')){
  localStorage.lastCheck=String(Date.now());localStorage.releaseTag=d.latest;
  localStorage.releaseHeadline=String(d.headline||'').slice(0,90);
  if(!d.background){
   wait=false;
   latest=d.latest.replace(/^v/,'')===meta.version?t('You have the published version.'):t('Most recent release · ')+d.latest;
  }
  updateBanner(d.latest);
  if(!d.background&&!available)render();
 }
 if(d.done){
  const messages={setup:t('Mango Menu installed and verified','Mango Menu installé et vérifié'),backup:t('Module settings saved'),restore:t('Module settings restored'),install:t('Pack installed','Pack installé'),import:t('Pack imported','Pack importé'),remove:t('Pack removed','Pack retiré')};
  if(messages[d.done])msg(messages[d.done]);
 }
});
$('#busy span').textContent=t('Checking game files…','Vérification des fichiers…');
