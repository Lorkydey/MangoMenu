'use strict';
// Run with node --test tests/mods.test.js after updating the literal list with reviewed search results.
// This repeats the exact matching checks offline, without fetching or opening links.
const vm=require('node:vm');
const fs=require('node:fs');
const path=require('node:path');
const assert=require('node:assert/strict');
const root=path.resolve(__dirname,'..');
const data=fs.readFileSync(path.join(root,'mod-catalog.js'),'utf8');
const host=fs.readFileSync(path.join(root,'mods.js'),'utf8');
const k=host.indexOf('function buildIndex('), end=host.indexOf('let session=',k);
assert(k>=0&&end>k);
const {rows,lookup}=vm.runInNewContext(data+'\n'+host.slice(k,end)+'\n({rows:mangoModCatalogue,lookup});',Object.create(null),{timeout:1000,contextCodeGeneration:{strings:false,wasm:false}});
assert(Array.isArray(rows));
const test=require('node:test');
test('Exact file lookup, verified URLs and ambiguous names',()=>{
const unique=new Set(),routes=new Set(),languages=new Set();
for(const row of rows){
 assert.equal(Object.keys(row).sort().join(','),'file,title,url');
 assert(!/[\x00-\x1f<>:"/\\|?*]/.test(row.file));
 assert(/^[^.\s].+\.(asi|dll)$/i.test(row.file),row.file);
 assert(row.title.trim()===row.title&&row.title.length>0&&row.title.length<220);
 const key=row.file.toLowerCase();
 assert(!unique.has(key),key);
 unique.add(key);
 assert.equal(lookup(row.file).title,row.title);
 assert.equal(lookup(row.file.toUpperCase()+'.DISABLED').title,row.title);
 assert.equal(lookup('unrelated-'+row.file),null);
 assert.equal(lookup(row.file+'.backup'),null);
 const route=/^https:\/\/gta6-mods\.fr\/(?:en\/)?([a-z0-9][a-z0-9-]{0,199})\/$/.exec(row.url);
 assert(route,row.url);
 assert.equal(lookup(row.file).slug,route[1]);
 assert.equal('https://gta6-mods.fr/'+lookup(row.file).path+'/',row.url);
 routes.add(route[1]);languages.add(row.url);
}
for (const name of ['dinput8.dll','xinput1_4.dll','winmm.dll','dxgi.dll','version.dll','vi_radio.asi','modmee_character_4.asi','ScriptHookVI.dll','../ViceHook.dll','PedWanted911.asi.bak','PedWanted.asi','PedWanted9112.asi','PedWanted911.dll','notape.asi'])assert.equal(lookup(name),null,name);
assert.equal(lookup('PEDWANTED911.asi.disabled').slug,'ped-wanted-911');
assert.equal(lookup('ViceHook.dll').slug,'vicehook-gta-vi-script-hook-asi-loader-and-trainer');
assert.equal(lookup('MangoMenu.asi').slug,'mangomenu-gta-vi-mod-menu');
assert.equal(routes.size,languages.size);
});

test('Reject unsafe origins, odd paths and ambiguous matches',()=>{
 const make=vm.runInNewContext(host.slice(k,host.indexOf('const catalog=',k))+'\nbuildIndex');
 const a={title:'Test',file:'Demo.asi',url:'https://gta6-mods.fr/en/demo/'};
 for(const url of ['https://gta6-mods.fr.evil.invalid/demo/', 'https://gta6-mods.fr/../demo/', 'https://gta6-mods.fr/en/demo/?foo','http://gta6-mods.fr/en/demo/'])
  assert.equal(make([{...a,url}]).size,0);
 assert.equal(make([a,{...a,url:'https://gta6-mods.fr/other/'},a]).get('demo.asi'),null);
});
test('Inventory copy covers all eight languages',()=>{
 const labels=vm.runInNewContext(host.slice(host.indexOf('const labels='),host.indexOf('const text=key'))+'\nlabels');
 for(const [key,value] of Object.entries(labels)){
  const items=value.split('|');
  assert.equal(items.length,8,key);
  assert(items.every(v=>v.trim().length),key);
 }
 assert.equal(labels.onState.split('|')[1],'Activé');
 assert.equal(labels.offState.split('|')[1],'Désactivé');
});

function fixture(){
 const sent=[],modal={open:false,addEventListener(_,close){this.close=close;}};
 const env={
  modal,meta:{generation:11,ready:true,running:false},page:'mods',activeId:0,window:{mangoOverlay:false},
  document:{addEventListener(){}},$:()=>null,t:v=>v,btn:()=>'',esc:v=>v,languageCode:()=>'en',
  show(){modal.open=true;},dismiss(){modal.open=false;modal.close();},
  send:(action,payload)=>sent.push({action,payload})
 };
 const app=vm.runInNewContext(data+'\n'+host+'\ninstalledMods',env,{timeout:1000});
 const scanned=(id,session=11,toggleable=true)=>app.response({type:'modsInventory',session,mods:[
  {file:'PedWanted911.asi',path:'mods/PedWanted911.asi',id,enabled:true,toggleable}
 ]});
 app.enter();assert.equal(sent.shift().action,'modsScan');
 scanned('current');
 return {app,env,sent,scanned};
}
test('An in-game scan cannot open a link or change a file',()=>{
 const {env,app,sent}=fixture();
 env.window.mangoOverlay=true;
 for(const action of ['miPage','miToggle','miConfirm'])app.click(action,'0');
 assert(!env.modal.open);assert.equal(sent.length,0);
 env.window.mangoOverlay=false;
 app.click('miPage','0');
 assert.equal(sent.shift().payload.slug,'ped-wanted-911');
});
test('File changes require a current confirmation and a closed game',()=>{
 const {env,app,sent,scanned}=fixture();
 app.click('miConfirm','0');assert.equal(sent.length,0);
 app.click('miToggle','0');assert(env.modal.open);
 env.meta.running=true;
 app.click('miConfirm','0');assert.equal(sent.length,0);
 env.dismiss();env.meta.running=false;
 app.click('miToggle','0');scanned('newer');app.click('miConfirm','0');
 assert.equal(sent.length,0);env.dismiss();
 scanned('stale',10);
 app.click('miToggle','0');app.click('miConfirm','0');app.click('miConfirm','0');
 assert.equal(sent.length,1);assert.equal(sent[0].action,'modToggle');
 assert.equal(sent[0].payload.id,'newer');assert.equal(sent[0].payload.enabled,false);
 assert.equal(Object.keys(sent[0].payload).sort().join(','),'enabled,id');
 scanned('locked',11,false);app.click('miToggle','0');assert(!env.modal.open);
});
