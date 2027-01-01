'use strict';

// Suggestions belong to the editor. Nothing reaches the saved preset, pack or
// live character until the same explicit actions as a hand-picked outfit.
const {smartButton,smartPanel,smartActive,smartReset,smartClick,smartSuggest}=(()=>{
 const managed=['Tops','Bottoms','Shoes','Jackets','Hats','Glasses','Masks'];
 const required=new Set(managed.slice(0,3));
 // English design and garment family are supplied by OutfitDesk before the
 // UI localizes names. Keeping the catalogue as the only source of IDs allows
 // both characters to use the same style rules.
 const styles={
  street:{
   Tops:/T-shirts|Hoodies|Sweatshirts|Jerseys|Crop tops|Sweaters & crew necks/,
   Bottoms:/Cargo pants|Jeans|Joggers & track pants/,
   Shoes:/High-tops|Low-tops|Sneakers|Trainers/,
   Hats:/Caps|Beanies|Bucket hats/,
   tones:['mono','ocean','sand','berry']
  },
  coast:{
   Tops:/Resort shirts|Tank tops|Crop tops|Polo shirts/,
   Bottoms:/Shorts|Swim shorts|Skirts & sarongs/,
   Shoes:/Sandals|Slides & flip-flops|Flats & slip-ons/,
   Glasses:/Round & oval|Aviators|Cat-eye & butterfly/,
   tones:['ocean','sand','berry']
  },
  suit:{
   Tops:/Shirts & blouses|Polo shirts/,
   Bottoms:/Trousers & chinos|Skirts & sarongs/,
   Shoes:/Dress shoes|Heels/,
   Jackets:/Suit jackets & blazers/,
   tones:['mono','sand','ocean']
  },
  sport:{
   Tops:/Tank tops|Jerseys|T-shirts|Crop tops/,
   Bottoms:/Joggers & track pants|Shorts|Leggings/,
   Shoes:/Trainers|High-tops|Low-tops/,
   Hats:/Caps|Visors/,
   tones:['ocean','berry','mono']
  },
  biker:{
   Tops:/T-shirts|Tank tops|Crop tops/,
   Bottoms:/Jeans|Cargo pants/,
   Shoes:/Boots/,
   Jackets:/Biker & racing jackets|Denim & trucker jackets/,
   Glasses:/Angular frames|Aviators/,
   tones:['mono','sand']
  },
  stealth:{
   Tops:/Hoodies|Sweatshirts|Sweaters & crew necks/,
   Bottoms:/Cargo pants|Jeans|Joggers & track pants/,
   Shoes:/Boots|High-tops/,
   Masks:/Ski masks|Neck gaiters|Bandanas/,
   tones:['mono']
  }
 };
 const palettes={
  mono:['dark','ash','light'],
  ocean:['blue','light','dark'],
  sand:['sand','light','earth'],
  berry:['red','dark','light']
 };
 const chips={dark:'#343441',ash:'#888998',light:'#f1e8db',blue:'#6caeed',sand:'#e3b681',earth:'#79634e',red:'#dd5769'};
 const tones={
  dark:/\b(black|charcoal|midnight|onyx|graphite|jet|ebony|anthracite)\b/,
  light:/\b(white|ivory|cream|bone|oatmeal|ecru|pearl|off.white)\b/,
  ash:/\b(grey|gray|silver|steel|slate|smoke)\b/,
  blue:/\b(blue|teal|navy|turquoise|aquamarine|aqua|indigo|denim|azure|mint|cyan)\b/,
  sand:/\b(tan|beige|sand|khaki|stone|sandstone|peach|blonde|yellow|gold)\b/,
  earth:/\b(brown|olive|taupe|green|camo|cocoa|chocolate|walnut|caramel|mocha|rust)\b/,
  red:/\b(red|rose|pink|magenta|maroon|coral|purple|wine|burgundy|crimson|lilac|orange)\b/
 };
 const toneOf=piece=>{
  const label=piece?.name||'';
  const swatch=(label.match(/\(([^,&/)]+)/)?.[1]||label).toLowerCase();
  return Object.keys(tones).find(k=>tones[k].test(swatch));
 };
 const draw=(options,rng)=>options[Math.floor(rng()*options.length)];
 function paletteFor(style,requested,kept,rng){
  if(Object.hasOwn(palettes,requested))return requested;
  // Match a locked statement piece first, then fall back to the style.
  for(const piece of kept.values()){
   const tone=toneOf(piece);
   if(!tone||['dark','light','ash'].includes(tone))continue;
   const pair=Object.keys(palettes).find(k=>palettes[k].includes(tone));
   if(pair)return pair;
  }
  return draw(style.tones,rng);
 }
 function smartSuggest(items,who,current,styleKey,paletteKey,locked,rng=Math.random){
  if(!Object.hasOwn(styles,styleKey)||!['Jason','Lucia'].includes(who))return null;
  const style=styles[styleKey];
  const inventory=items.filter(i=>i.who===who||i.who==='Both');
  const byId=new Map(inventory.map(i=>[i.id,i]));
  const before=new Map(),keep=new Map(),other=[];
  for(const id of current){
   const piece=byId.get(id);
   if(!piece)return null; // Never silently discard an unavailable saved piece.
   if(!managed.includes(piece.group)){other.push(id);continue;}
   before.set(piece.group,piece);
   if(locked.has(piece.group))keep.set(piece.group,piece);
  }
  const tone=paletteFor(style,paletteKey,keep,rng),[accent,base,trim]=palettes[tone];
  const neutral=['dark','ash','light'];
  const colors={
   Tops:[accent,base,trim],
   Jackets:[accent,trim,base],Bottoms:[trim,base,accent],
   Shoes:[base,trim,accent],Hats:[accent,trim,base],
   Glasses:[trim,accent,base],Masks:[trim,accent,base]
  };
  if(styleKey==='suit'){
   colors.Tops=['light',base,accent];
   colors.Bottoms=colors.Jackets=[accent,trim,base];
   colors.Shoes=['dark','earth',accent];
  }
  if(styleKey==='biker'||styleKey==='street')colors.Bottoms=['dark','blue',trim];
  if(tone==='mono'&&styleKey!=='suit')colors.Bottoms=['dark','ash','light'];
  if(styleKey==='coast')colors.Bottoms=['light','sand',base];
  if(styleKey==='stealth'&&tone==='mono'){
   for(const g of managed)colors[g]=['dark','ash'];
  }
  const chosen=new Map(keep);
  function choose(group){
   if(chosen.has(group)||!style[group])return;
   // Avoid layering thick sleeves and conflicting headwear over locked items.
   if(group==='Jackets'&&/Hoodies|Sweatshirts|Sweaters/.test(chosen.get('Tops')?.subgroup||''))return;
   if(group==='Hats'&&(chosen.has('Masks')||other.some(id=>byId.get(id).group==='Headphones')))return;
   if(group==='Masks'&&(chosen.has('Hats')||chosen.has('Glasses')))return;
   if(group==='Glasses'&&chosen.has('Masks'))return;
   const stock=inventory.filter(i=>i.group===group);
   let pool=stock.filter(i=>style[group].test(i.subgroup));
   if(group==='Tops'&&chosen.has('Jackets')){
    const thin=pool.filter(i=>!/Hoodies|Sweatshirts|Sweaters/.test(i.subgroup));
    pool=thin.length?thin:stock.filter(i=>/T-shirts|Tank tops|Crop tops/.test(i.subgroup));
   }
   // The game groups thermals with work boots and denim with gym shorts.
   // Prefer suitable cuts before choosing a shade, retaining sparse catalogs.
   const cuts={
    sport:{Bottoms:/jogger|sweatpants|basketball|training|track|bike shorts|cycle shorts|leggings/i},
    biker:{Shoes:/leather|logger|side zip|work boots|tactical/i,Jackets:/biker|racer|racing|riders/i},
    stealth:{Shoes:/tactical|work boots|logger|high tops/i},
    suit:{Bottoms:/suit|dress|crease|pencil skirt|chinos/i}
   }[styleKey]?.[group];
   if(cuts){
    const preferred=pool.filter(x=>cuts.test(x.name)&&!(styleKey==='sport'&&/leather/i.test(x.name)));
    if(preferred.length)pool=preferred;
   }
   if(!pool.length&&required.has(group))pool=stock;
   if(!pool.length)return;
   const order=colors[group],was=before.get(group)?.id;
   // Prefer exact hues. Keep a unique matching piece rather than pulling in
   // unrelated colors on the second roll. Other slots can still change.
   const grades=pool.map(item=>{
    const hue=toneOf(item),index=order.indexOf(hue);
    let score=index>=0?6-index*2:neutral.includes(hue)?1:0;
    if(styleKey==='suit'&&group==='Bottoms'&&/suit|dress|crease/i.test(item.name))score+=1;
    if(styleKey==='stealth'&&tone==='mono'&&hue==='dark')score+=2;
    return {item,score};
   });
   const best=Math.max(...grades.map(q=>q.score));
   const matches=grades.filter(q=>q.score===best);
   const alternatives=matches.filter(q=>q.item.id!==was);
   chosen.set(group,draw(alternatives.length?alternatives:matches,rng).item);
  }
  for(const group of managed)choose(group);
  if([...required].some(g=>!chosen.has(g)))return null;
  return managed.filter(g=>chosen.has(g)).map(g=>chosen.get(g).id).concat(other);
 }
 const strings={
  title:['Smart Outfit','Tenue intelligente','Outfit-Assistent','Atuendo inteligente','Visual inteligente','Подбор образа','Akıllı kombin','智能搭配'],
  style:['Style','Style','Stil','Estilo','Estilo','Стиль','Tarz','风格'],
  street:['Streetwear','Streetwear','Streetwear','Urbano','Urbano','Уличный','Sokak','街头'],
  coast:['Beach','Plage','Strand','Playa','Praia','Пляж','Plaj','海滩'],
  suit:['Formal','Chic','Elegant','Formal','Social','Деловой','Resmî','正装'],
  sport:['Sport','Sport','Sport','Deportivo','Esportivo','Спорт','Spor','运动'],
  biker:['Biker','Moto','Biker','Motero','Moto','Байкер','Motorcu','机车'],
  stealth:['Stealth','Discrétion','Tarnung','Sigilo','Discreto','Скрытный','Gizlilik','潜行'],
  palette:['Colors','Couleurs','Farben','Colores','Cores','Цвета','Renkler','配色'],
  auto:['Auto','Auto','Auto','Auto','Auto','Авто','Otomatik','自动'],
  mono:['Monochrome','Monochrome','Monochrom','Monocromo','Monocromático','Монохром','Tek renk','黑白灰'],
  ocean:['Ocean','Océan','Ozean','Océano','Oceano','Океан','Okyanus','海洋'],
  sand:['Sand','Sable','Sand','Arena','Areia','Песок','Kum','沙色'],
  berry:['Berry','Fruits rouges','Beere','Frutos rojos','Frutas vermelhas','Ягоды','Orman meyvesi','莓果'],
  generate:['Generate outfit','Créer une tenue','Outfit erstellen','Crear atuendo','Criar visual','Подобрать образ','Kombin oluştur','生成搭配'],
  reroll:['Shuffle','Autre tenue','Neu mischen','Combinar de nuevo','Outra combinação','Другой вариант','Karıştır','换一套'],
  keep:['Keep outfit','Garder la tenue','Übernehmen','Usar atuendo','Usar visual','Оставить','Kombini koru','保留搭配'],
  lockHint:['Lock pieces to keep them','Verrouille les pièces à garder','Teile zum Behalten sperren','Fija las prendas que quieras conservar','Fixe as peças que quer manter','Закрепи нужные вещи','Korunacak parçaları kilitle','锁定要保留的单品'],
  lock:['Lock','Verrouiller','Sperren','Fijar','Fixar','Закрепить','Kilitle','锁定'],
  unlock:['Unlock','Déverrouiller','Entsperren','Soltar','Desafixar','Открепить','Kilidi aç','解锁'],
  incomplete:['Missing pieces for this character.','Pièces manquantes pour ce personnage.','Für diese Figur fehlen Teile.','Faltan prendas para este personaje.','Faltam peças para este personagem.','Не хватает вещей для персонажа.','Bu karakter için parçalar eksik.','该角色缺少所需单品。'],
  noChange:['Try another color or unlock a piece.','Change de couleur ou déverrouille une pièce.','Wähle eine andere Farbe oder entsperre ein Teil.','Cambia de color o suelta una prenda.','Mude a cor ou desafixe uma peça.','Смени цвет или открепи вещь.','Başka bir renk seç veya bir parçanın kilidini aç.','请更换配色或解锁单品。']
 };
 const label=key=>strings[key][Math.max(0,['en','fr','de','es','pt','ru','tr','zh'].indexOf(languageCode()))];
 let session=null;
 function smartReset(){session=null;}
 function smartActive(){
  return !!session&&draft===session.draft&&draft.who===session.who&&deskSection==='look'&&!lookPick;
 }
 function smartButton(){
  return '<button class="smartLaunch" data-act="smartOpen">'+icon('shine')+esc(label('title'))+icon('next')+'</button>';
 }
 function swatches(id){
  if(id==='auto')return esc(label(id));
  return '<span class="smartDots" aria-hidden="true">'+palettes[id].map(c=>'<i style="background:'+chips[c]+'"></i>').join('')+'</span>';
 }
 function choiceRow(list,action,selected,render){
  return list.map(id=>'<button data-act="'+action+':'+id+'" aria-pressed="'+(selected===id)+'" aria-label="'+esc(label(id))+
   '" title="'+esc(label(id))+'">'+render(id)+'</button>').join('');
 }
 function pieceRow(item){
  const on=session.locks.has(item.group);
  const title=label(on?'unlock':'lock')+' · '+groupLabel(item.group)+' · '+itemName(item);
  const lock=on?'M7 10V7a5 5 0 0 1 10 0v3':'M7 10V7a5 5 0 0 1 10 0';
  return '<button data-act="smartLock:'+item.group+'" aria-pressed="'+on+'" title="'+esc(title)+'" aria-label="'+esc(title)+'">'+
   clothingIcon(item)+'<span><small>'+esc(groupLabel(item.group))+'</small><b>'+esc(itemName(item))+'</b></span>'+
   '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" aria-hidden="true">'+
   '<path d="'+lock+'M12 15v2"/><rect x="4" y="10" width="16" height="11" rx="3"/></svg></button>';
 }
 function smartPanel(){
  const {style,palette,rolled}=session;
  const items=draft.clothes.map(findClothes).filter(Boolean);
  const rows=managed.map(group=>items.find(x=>x.group===group)).filter(Boolean);
  return '<section class="smartEditor">'+
   '<div class="smartHeading">'+btn('smartKeep',label('title'),'prev','ghost')+'<span>'+esc(draft.who)+'</span></div>'+
   '<div class="smartCap">'+esc(label('style'))+'</div>'+
   '<div class="smartStyles">'+choiceRow(Object.keys(styles),'smartStyle',style,k=>esc(label(k)))+'</div>'+
   '<div class="smartCap">'+esc(label('palette'))+'<span>'+esc(label(palette))+'</span></div>'+
   '<div class="smartColors">'+choiceRow(['auto',...Object.keys(palettes)],'smartPalette',palette,swatches)+'</div>'+
   '<div class="smartControls">'+btn('smartRoll',label(rolled?'reroll':'generate'),'chaos','primary')+
   (rolled?btn('smartKeep',label('keep'),'check','outline'):'')+'</div>'+
   (rows.length?'<div class="smartCap">'+esc(label('lockHint'))+icon('pin')+'</div><div class="smartItems">'+rows.map(pieceRow).join('')+'</div>':'')+
   '</section>';
 }
 function smartClick(action,id){
  if(!['smartOpen','smartStyle','smartPalette','smartLock','smartRoll','smartKeep'].includes(action))return false;
  if(!draft||deskSection!=='look')return true;
  if(action==='smartOpen'){
   session={draft,who:draft.who,style:'street',palette:'auto',rolled:false,locks:new Set()};
   lookPick=deskGroup=deskQuery='';
   refreshDesk(true);stageInspect('');
   $('[data-act="smartStyle:street"]')?.focus({preventScroll:true});
   return true;
  }
  if(!smartActive())return true;
  if(action==='smartKeep'){
   smartReset();refreshDesk(true);
   $('[data-act="smartOpen"]')?.focus({preventScroll:true});
   return true;
  }
  if(action==='smartStyle'&&Object.hasOwn(styles,id))session.style=id;
  if(action==='smartPalette'&&(id==='auto'||Object.hasOwn(palettes,id)))session.palette=id;
  if(action==='smartLock'&&managed.includes(id)){
   if(session.locks.has(id))session.locks.delete(id);
   else if(draft.clothes.some(key=>findClothes(key)?.group===id))session.locks.add(id);
  }
  if(action==='smartRoll'){
   const ids=smartSuggest(deskItems(),draft.who,draft.clothes,session.style,session.palette,session.locks);
   if(!ids){msg(label('incomplete'),true);return true;}
   if(ids.length===draft.clothes.length&&ids.every(k=>draft.clothes.includes(k))){
    msg(label('noChange'));return true;
   }
   draft.clothes=ids;
   session.rolled=true;
   refreshDesk();
  }else manifest();
  const key=id?action+':'+id:action;
  document.querySelector('[data-act="'+CSS.escape(key)+'"]')?.focus({preventScroll:true});
  return true;
 }
 return {smartButton,smartPanel,smartActive,smartReset,smartClick,smartSuggest};
})();
