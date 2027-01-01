'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const source=fs.readFileSync(path.resolve(__dirname,'..','smart.js'),'utf8');
const inventory=[];
function add(who,group,subgroup,color){
 const id=inventory.length.toString(16).padStart(8,'0');
 inventory.push({who,group,subgroup,name:subgroup+' ('+color+')',id});
 return id;
}
const groups={
 Tops:['T-shirts','Tank tops','Shirts & blouses','Hoodies'],
 Bottoms:['Jeans','Trousers & chinos','Shorts','Joggers & track pants'],
 Shoes:['High-tops','Sandals','Dress shoes','Boots'],
 Jackets:['Suit jackets & blazers','Biker & racing jackets'],
 Hats:['Caps'],Glasses:['Aviators'],Masks:['Ski masks']
};
for(const who of ['Jason','Lucia'])for(const [group,types] of Object.entries(groups))
 for(const type of types)for(const color of ['Black','Blue','White','Red','Sand','Black','Blue','White'])
  add(who,group,type,color);
const salon=['Hairstyles','Hair Color','Facial Hair','Nails','Makeup','Watches','Headphones'].map(g=>add('Both',g,g,'Black'));
const item=id=>inventory.find(i=>i.id===id);
const get=(group,type,color)=>inventory.find(i=>i.group===group&&i.subgroup===type&&i.name.endsWith('('+color+')')).id;
function setup(){
 const warnings=[],renders=[];
 const ctx={draft:{who:'Jason',clothes:[...salon],weapons:['A'],vehicle:'B'},deskSection:'look',
  lookPick:'',deskGroup:'',deskQuery:'',deskItems:()=>inventory,findClothes:item,
  languageCode:()=>ctx.locale,refreshDesk:()=>renders.push('preview'),manifest:()=>renders.push('panel'),
  stageInspect(){},msg:text=>warnings.push(text),icon:()=>'',esc:s=>String(s).replaceAll('<','&lt;'),
  btn:(act,label)=>'<button data-act="'+act+'">'+label+'</button>',clothingIcon:()=>'',itemName:i=>i.name,
  groupLabel:k=>k,$:()=>null,document:{querySelector:()=>null},CSS:{escape:x=>x}};
 const api=vm.runInNewContext(source+'\n({smartButton,smartPanel,smartActive,smartReset,smartClick,smartSuggest})',ctx);
 return {...api,ctx,warnings,renders};
}
const {smartSuggest}=setup();
function suggest(current,style,palette,lock=[],who='Jason',catalog=inventory){
 return smartSuggest(catalog,who,current,style,palette,new Set(lock),()=>0);
}
test('Both leads get complete, varied and actor-specific outfits for all styles and colors',()=>{
 for(const who of ['Jason','Lucia'])for(const style of ['street','coast','suit','sport','biker','stealth']){
  for(const palette of ['auto','mono','ocean','sand','berry']){
   const ids=suggest([],style,palette,[],who);
   assert.ok(ids.every(id=>item(id).who===who));
   const slots=ids.map(id=>item(id).group);
   assert.equal(new Set(slots).size,slots.length);
   for(const g of ['Tops','Bottoms','Shoes'])assert.ok(slots.includes(g));
   assert.notDeepEqual(suggest(ids,style,palette,[],who),ids);
  }
 }
});
test('Auto uses a locked color, leaves salon and accessories alone and avoids clashing layers',()=>{
 const top=get('Tops','Hoodies','Blue');
 const current=[...salon,top],copy=[...current];
 const locked=suggest(current,'suit','auto',['Tops']);
 assert.deepEqual(current,copy);
 assert.ok(current.every(id=>locked.includes(id)));
 assert.equal(locked.some(id=>item(id).group==='Jackets'),false);
 assert.equal(locked.map(item).find(i=>i.group==='Bottoms').name,'Trousers & chinos (Blue)');
 const mask=get('Masks','Ski masks','Black');
 const hat=get('Hats','Caps','Black');
 assert.ok(!suggest([mask],'coast','auto',['Masks']).map(item).some(i=>i.group==='Glasses'));
 assert.ok(!suggest([hat],'stealth','auto',['Hats']).map(item).some(i=>i.group==='Masks'));
 assert.ok(!suggest(salon,'sport','auto').map(item).some(i=>i.group==='Hats'));
 assert.ok(suggest([],'stealth','auto').every(id=>item(id).name.endsWith('(Black)')));
});
test('Style cuts take precedence over a closer swatch when the game pools unrelated clothes',()=>{
 const names=['Denim Shorts (Black)','Track Shorts (White)','Ugglies (Gray)','Leather Work Boots (Black)'];
 const extra=names.map((name,n)=>({id:'extra'+n,who:'Jason',group:n<2?'Bottoms':'Shoes',subgroup:n<2?'Shorts':'Boots',name}));
 const catalog=extra.concat(inventory.filter(i=>i.group==='Tops'));
 assert.ok(suggest([],'sport','mono',[],'Jason',catalog).includes('extra1'));
 assert.ok(suggest([],'biker','mono',[],'Jason',catalog).includes('extra3'));
});
test('Invalid saved IDs, another actor and incomplete catalogs leave the look untouched',()=>{
 const noShoes=inventory.filter(x=>x.group!=='Shoes');
 assert.equal(suggest([], 'suit','auto',[],'Jason',noShoes),null);
 assert.equal(suggest(['ffffeeee'],'suit','mono'),null);
 assert.equal(suggest([get('Tops','Hoodies','Black')],'sport','auto',[],'Lucia'),null);
 assert.equal(suggest([],'constructor','auto'),null);
 const {ctx,smartClick,warnings}=setup();
 ctx.draft.clothes.push('ffffeeee');
 const previous=[...ctx.draft.clothes];
 smartClick('smartOpen');smartClick('smartRoll');
 assert.deepEqual(ctx.draft.clothes,previous);
 assert.equal(warnings.length,1);
});
test('Only Generate changes the draft and refreshes the 3D stage, keep returns to the editor',()=>{
 const {ctx,smartClick,smartActive,smartReset,smartPanel,renders}=setup();
 assert.equal(smartClick('vehicle'),false);
 smartClick('smartOpen');
 smartClick('smartStyle','coast');smartClick('smartPalette','ocean');
 assert.ok(smartActive());
 assert.deepEqual(ctx.draft.clothes,salon);
 assert.deepEqual(renders,['preview','panel','panel']);
 smartClick('smartRoll');
 const top=ctx.draft.clothes[0];
 assert.equal(item(top).name,'Tank tops (Blue)');
 assert.equal(renders.at(-1),'preview');
 smartClick('smartLock','Tops');
 assert.match(smartPanel(),/smartLock:Tops" aria-pressed="true"/);
 smartClick('smartStyle','stealth');smartClick('smartRoll');
 assert.equal(ctx.draft.clothes[0],top);
 assert.equal(ctx.draft.vehicle,'B');
 assert.deepEqual(ctx.draft.weapons,['A']);
 const ids=ctx.draft.clothes;
 smartClick('smartKeep');
 assert.equal(ctx.draft.clothes,ids);
 assert.equal(smartActive(),false);
 smartClick('smartOpen');ctx.draft={...ctx.draft};
 assert.equal(smartActive(),false);
 smartClick('smartOpen');smartReset();assert.equal(smartActive(),false);
});
test('Smart Outfit is available in all eight locales',()=>{
 const {ctx,smartClick,smartButton,smartPanel}=setup();
 const names=new Set();
 for(const locale of ['en','fr','de','es','pt','ru','tr','zh']){
  ctx.locale=locale;
  names.add(smartButton());
  smartClick('smartOpen');
  assert.doesNotMatch(smartPanel(),/undefined|null/);
  smartClick('smartRoll');
  assert.doesNotMatch(smartPanel(),/undefined|null/);
  smartClick('smartKeep');
 }
 assert.equal(names.size,8);
});
