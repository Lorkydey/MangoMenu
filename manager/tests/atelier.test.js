'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs'),vm=require('node:vm');
const source=['desk','atelier','catalog','garage'].map(file=>fs.readFileSync(require.resolve('../'+file+'.js'),'utf8')).join('\n');

function atelier(){
 const listeners={},scope={
  window:{addEventListener(){}},icons:{},modal:{open:false,addEventListener(){}},
  document:{hidden:false,createElement:()=>({addEventListener(){}}),addEventListener:(type,fn)=>{listeners[type]=fn;}},
  localStorage:{getItem:()=>null},mangoLabel:x=>x,mangoItem:item=>item.name,mangoCount:n=>String(n),
  meta:{path:'Mock',generation:1},languageCode:()=>scope.lang,lang:'fr',
  icon:name=>'<svg>'+name+'</svg>',esc:x=>x,t:x=>x,btn:key=>key,smartActive:()=>false,structuredClone,
  clearTimeout(){},setTimeout(){},page:'workshop',rig:{},$:()=>null,
 };
 vm.runInNewContext(source+'\n'+String.raw`
  draft={...blankKit(),who:'Jason'};
  desk={looks:{items:[],presets:[]},cars:{items:[]},guns:{items:[]}};
  deskSection='look';basket=blankKit();
  Object.assign(this,{draft,desk,basket,wardrobe,findClothes,lookNeeds,editBar,gridDestination,
   catalogMatches,catalogueWords,syncInventory,nextPortrait,portraits,missing,artMetrics,paintHex});
 `,scope);
 return scope;
}
test('outfit steps follow actor-specific items and keep the preview separate from the pack',()=>{
 const s=atelier();
 const items=s.desk.looks.items=[
  {id:'top',who:'Jason',group:'Tops',name:'Shirt'},
  {id:'top',who:'Lucia',group:'Tops',name:'Hoodie'},
  {id:'jeans',who:'Both',group:'Bottoms',name:'Jeans'},
  {id:'boots',who:'Jason',group:'Shoes',name:'Boots'}
 ];
 assert.equal(s.wardrobe('Jason'),s.wardrobe('Jason'));
 assert.deepEqual([...s.wardrobe('Jason').groups.keys()],['Tops','Bottoms','Shoes']);
 assert.equal(s.findClothes('top'),items[0]);
 assert.equal((s.editBar().match(/outfitStep:/g)||[]).length,3);
 s.draft.clothes=['top','jeans'];
 assert.deepEqual([...s.lookNeeds()],['Shoes']);
 assert.match(s.editBar(),/class="next" data-act="outfitStep:Shoes"/);
 assert.doesNotMatch(s.editBar(),/addPreview/);
 s.draft.clothes.push('boots');
 assert.match(s.editBar(),/addPreview/);
 assert.equal(s.basket.clothes.length,0);
 s.draft.who='Lucia';
 assert.equal(s.findClothes('top'),items[1]);
 assert.deepEqual([...s.lookNeeds()],['Shoes']);
 s.desk.looks.items=[];
 assert.equal(s.findClothes('top'),undefined);
});
test('catalogue search folds accents, matches words in any order and reindexes on language change',()=>{
 const s=atelier(),item={id:'a101',group:'Tops',subgroup:'T-shirts',name:'Étoilé (Bleu)'};
 let reads=0;
 s.mangoItem=()=>{reads++;return s.lang==='fr'?'Rayé':'Striped';};
 const matches=query=>s.catalogMatches(item,s.catalogueWords(query),s.lang);
 assert.ok(matches('BLEU etoile'));
 assert.ok(matches('rayE a101'));
 assert.ok(!matches('bleu rouge'));
 assert.equal(reads,1);
 s.lang='en';
 assert.ok(matches('shirt striped'));
 assert.ok(!matches('raye'));
 assert.equal(reads,2);
});
test('keyboard focus moves by visible columns including a short last row',()=>{
 const {gridDestination:go}=atelier();
 assert.equal(go(0,7,3,'ArrowUp'),-3);
 assert.equal(go(5,7,3,'ArrowDown'),6);
 assert.equal(go(6,7,3,'ArrowDown'),6);
 assert.equal(go(6,7,3,'ArrowUp'),3);
 assert.equal(go(2,7,3,'ArrowRight'),3);
 assert.equal(go(0,7,3,'ArrowLeft'),0);
 assert.equal(go(1,7,4,'End'),6);
 assert.equal(go(6,7,4,'Home'),0);
});
test('garage normalizes short and long hex codes and rejects partial or invalid input',()=>{
 const {paintHex}=atelier();
 for(const [input,expected] of [['#fb2','FFBB22'],[' 0088aA ','0088AA'],['#FFFfff','FFFFFF'],['000','000000']])
  assert.equal(paintHex(input),expected);
 for(const raw of ['','0000','34','##AAA','red','ffffff20','zzzzzz','fff;'])assert.equal(paintHex(raw),'');
});
test('narrowing a search retains already-rendered thumbnails without rebuilding the list',()=>{
 const s=atelier(),entries=['one','two','three','four'];
 const children=entries.map((name,i)=>({name,remove(){children.splice(children.indexOf(this),1);},
  get nextElementSibling(){return children[children.indexOf(this)+1];}}));
 const view={_entries:entries,children,get firstElementChild(){return children[0];},insertBefore(){assert.fail('Unnecessary move');}};
 const kept=[children[1],children[3]];
 s.syncInventory(view,['two','four']);
 assert.deepEqual(children,kept);
 s.syncInventory(view,['two','four']);
 assert.deepEqual(children,kept);
});
test('preview queue measures before painting, skips distant items and serves memory hits while loading',()=>{
 const s=atelier(),events=[];
 function box(key,y){
  return {dataset:{model:'car',key},classList:{contains:()=>false,add:()=>events.push('class '+key)},
   getBoundingClientRect:()=>{events.push('read '+key);return {height:80,top:y,bottom:y+80};},
   prepend:()=>events.push('draw '+key)};
 }
 s.innerHeight=500;
 s.document.querySelectorAll=()=>[box('a',120),box('b',540),box('c',900)];
 s.document.createElement=()=>({getContext:()=>({drawImage(){}})});
 s.$=sel=>sel.startsWith('#stage')?{}:null;
 for(const id of ['a','b','c'])s.portraits.set('car:'+id,{width:2,height:2});
 s.nextPortrait();
 assert.deepEqual(events,['read a','read b','read c','draw a','class a','draw b','class b']);
 assert.equal(s.artMetrics.hits,2);
 s.document.hidden=true;s.nextPortrait();assert.equal(s.artMetrics.hits,2);
});
