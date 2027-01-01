'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs'),vm=require('node:vm');
const source=name=>fs.readFileSync(require.resolve('../'+name+'.js'),'utf8');
const app=source('app');
// Run the module catalogue and filtering logic without starting the Windows host.
const script=[source('library'),source('tools'),source('mods'),
 app.slice(app.indexOf('const section='),app.indexOf('const moduleTotal=')),
 app.slice(app.indexOf('function cards()'),app.indexOf('function moduleBackups()')),
 '({pinModule,cards,toolClick,installedMods,mods})'].join('\n');

function fixture(){
 const elements={
  '#cards':{querySelector:()=>null},'#content':{},'#opening':{hidden:true},
  '#smartQuery':{value:'',focus(){},removeAttribute(){}},'#smartList':{},'#forgetCommands':{},
  '#miFiles':{querySelector:()=>null,insertAdjacentHTML(_,html){this.innerHTML+=html;}},
  '#miFilters':{},'#miNotice':{},'[data-act="miScan"]':{}
 };
 const chip={dataset:{category:'fun'},setAttribute(){},querySelector:()=>chip};
 const env={
  page:'library',q:'',filter:0,moduleCategory:'all',state:{modules:[true,false,true,false,true,false,false,false,true,false]},
  meta:{ready:true,generation:2},modal:{addEventListener(){}},activeId:-1,
  localStorage:{removeItem(key){delete this[key];}},mangoModCatalogue:[],mangoMotion:{matches:true},
  window:{layoutText:x=>x,smartCategory:x=>x},ResizeObserver:class{},
  document:{querySelector:()=>null,querySelectorAll:()=>[chip],addEventListener(){}},
  $:selector=>elements[selector],icon:()=>'',esc:x=>x,t:x=>x,languageCode:()=>'en',mangoLocale:()=>'en',
  send:action=>env.sent.push(action),sent:[],show:html=>{env.dialog=html;},dismiss(){},detail:i=>{env.selected=i;}
 };
 const api=vm.runInNewContext(script,env);
 // Capture what would reach the tile renderer, preserving original module indices.
 env.syncModules=(_,visible)=>{env.visible=Array.from(visible,x=>x.i);};
 return Object.assign(env,api,{chip});
}

test('pins persist by slug, respect category, state and search, and never activate modules',()=>{
 const s=fixture(),before=s.state.modules.slice();
 s.localStorage.modulePins='retired,tools';
 s.pinModule(3);
 assert.equal(s.localStorage.modulePins,'tools,playground');
 assert.deepEqual(s.visible.slice(0,4),[1,3,0,2]);
 s.moduleCategory='fun';s.cards();
 assert.deepEqual(s.visible,[3,0,2,5,9]);
 s.filter=1;s.cards();
 assert.deepEqual(s.visible,[0,2]);
 assert.equal(s.chip.textContent,2);
 s.filter=2;s.q='500 km';s.cards();
 assert.deepEqual(s.visible,[3]);
 s.pinModule(3);
 assert.equal(s.localStorage.modulePins,'tools');
 assert.deepEqual(s.state.modules,before);
 assert.deepEqual(s.sent,[]);
});

test('palette ranks recent commands before pins and saves only four distinct command IDs',()=>{
 const s=fixture(),input=s.$('#smartQuery'),forget=s.$('#forgetCommands');
 const open=()=>{input.value='';s.toolClick('smartSearchOpen');};
 const titles=()=>Array.from(s.$('#smartList').innerHTML.matchAll(/<strong>([^<]+)<\/strong>/g),m=>m[1]);
 const title=i=>s.mods()[i][0];
 s.localStorage.modulePins='tools';
 s.localStorage.quickIds='broken JSON';
 open();
 assert.equal(titles()[0],title(1));
 assert.equal(forget.hidden,true);
 for(const i of [2,3,4,8,7,3]){
  open();
  input.value=i===3?'500 km':title(i);input.oninput();
  assert.equal(titles()[0],title(i));
  assert.equal(forget.hidden,true);
  s.toolClick('smartPick','0');
  assert.equal(s.selected,i);
 }
 assert.deepEqual(JSON.parse(s.localStorage.quickIds),['detail|playground|3','detail|favorites_wheel|7','detail|super_speed|8','detail|powers|4']);
 open();
 assert.deepEqual(titles().slice(0,5),[3,7,8,4,1].map(title));
 assert.equal(forget.hidden,false);
 forget.onclick();
 assert.equal(s.localStorage.quickIds,undefined);
 assert.equal(titles()[0],title(1));
 assert.equal(forget.hidden,true);
});

test('Nextbot Studio and Nextbots share one result and one history entry',()=>{
 const s=fixture(),input=s.$('#smartQuery');
 const open=query=>{
  input.value='';s.toolClick('smartSearchOpen');
  input.value=query;input.oninput();
  return Array.from(s.$('#smartList').innerHTML.matchAll(/<strong>(Nextbots|Nextbot Studio)<\/strong>/g),m=>m[1]);
 };
 assert.deepEqual(open('Nextbot Studio'),['Nextbot Studio']);
 s.toolClick('smartPick','0');
 assert.equal(s.selected,0);
 assert.deepEqual(open('Nextbots'),['Nextbots']);
 s.toolClick('smartPick','0');
 assert.deepEqual(JSON.parse(s.localStorage.quickIds),['detail|nextbots|0']);
 assert.deepEqual(open(''),['Nextbots']);
});

test('duplicate comparison includes disabled copies but excludes unrelated files and resets after a clean scan',()=>{
 const s=fixture(),mods=s.installedMods;
 s.page='mods';mods.enter();
 const pair=[
  {name:'Demo',ext:'asi',file:'Demo.asi',path:'mods/Demo.asi',bytes:1024,enabled:true,duplicate:true},
  {name:'DEMO',ext:'asi',file:'DEMO.asi.disabled',path:'bin/mods/DEMO.asi.disabled',bytes:2048,enabled:false,duplicate:true}
 ];
 const other={name:'Demo',ext:'dll',file:'Demo.dll',path:'mods/Demo.dll',bytes:8192,enabled:true,duplicate:false};
 const scan=rows=>mods.response({type:'modsInventory',session:2,mods:rows});
 scan([...pair,other]);mods.click('miFilter','duplicates');
 const html=s.$('#miFiles').innerHTML;
 assert.doesNotMatch(html,/Demo\.dll/);
 const buttons=Array.from(html.matchAll(/data-act="miCompare:(\d+)"/g),m=>m[1]);
 assert.equal(buttons.length,2);
 for(const id of buttons){
  s.dialog='';mods.click('miCompare',id);
  for(const copy of pair)assert.ok(s.dialog.includes(copy.path),copy.path);
  assert.doesNotMatch(s.dialog,/Demo\.dll/);
 }
 assert.deepEqual(s.sent,['modsScan']);
 scan([other]);
 assert.doesNotMatch(s.$('#miFilters').innerHTML,/miFilter:duplicates/);
 assert.match(s.$('#miFiles').innerHTML,/Demo\.dll/);
});
