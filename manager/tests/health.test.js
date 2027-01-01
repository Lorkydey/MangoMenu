'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const source=name=>fs.readFileSync(path.join(__dirname,'..',name),'utf8');
function client(lang='en',overlay=false,overrides={}){
 const ctx={localStorage:{lang},window:{mangoOverlay:overlay},meta:{running:false,...overrides},
  icon:()=>'',esc:s=>String(s).replaceAll('<','&lt;'),btn:key=>'<button data-act="'+key+'"></button>'};
 return vm.runInNewContext(source('languages.js')+'\nconst t=mangoT;\n'+source('health.js')+'\nmangoHealth',ctx);
}
const base=()=>({total:243,missing:0,canInstall:false,dependencies:{
 'ViceHook.dll':'verified','MangoMenu.asi':'verified','MangoStage.dll':'verified','MangoOutfit.exe':'verified',
 'MangoMenu/MangoPreviewCache.exe':'verified','MangoMenu/characters/cj.msk':'verified','MangoMenu/mango_breaker.hlsl':'verified'}});
test('Dependency report stays quiet on healthy or deliberately paused installations',()=>{
 const ui=client(), a=base();
 assert.equal(ui.view(a,true),'');
 assert.ok(!ui.view(a).includes(' open>'));
 a.dependencies['MangoMenu.asi']='paused';
 a.dependencies['ViceHook.dll']='pinned';
 assert.equal(ui.view(a,true),'');
 assert.ok(ui.view(a).includes('Launcher version'));
 assert.ok(ui.view(a).includes('Paused'));
});
test('Eight languages, specific missing ViceHook warning and bounded repair action',()=>{
 const hints=new Set();
 for(const lang of ['en','fr','de','es','pt','ru','tr','zh']){
  const ui=client(lang),a=base();
  a.dependencies['ViceHook.dll']='missing';
  a.missing=12;a.canInstall=true;a.missingFiles=['irrelevant'];
  hints.add(ui.inspect(a).hint);
  assert.match(ui.view(a),/ViceHook\.dll/);
  assert.match(ui.view(a),/data-act="review"/);
  assert.doesNotMatch(ui.view(a),/undefined/);
  for(const field of ['running','conflict','stale'])assert.doesNotMatch(client(lang,false,{[field]:true}).view(a),/data-act="review"/);
  assert.doesNotMatch(client(lang,true).view(a,true),/data-act=/);
  assert.match(client(lang,true).view(a,true),/MangoManager\.exe/);
 }
 assert.equal(hints.size,8);
 for(const [,label] of source('health.js').matchAll(/^  \w+:'([^']+)'/gm)){
  assert.equal(label.split('|').filter(x=>x.trim()).length,8,label);
 }
});
test('Optional renderer issues explain re-extraction without invoking mod repair',()=>{
 const ui=client(),a=base();
 a.dependencies['MangoStage.dll']='different';
 assert.match(ui.view(a,true),/extract the complete Mango Manager/);
 assert.doesNotMatch(ui.view(a),/data-act="review"/);
 a.dependencies['ViceHook.dll']='disabled';
 assert.match(ui.view(a),/ViceHook\.dll\.disabled/);
 a.duplicate='<another copy>';
 assert.doesNotMatch(ui.view(a),/<another copy>/);
 assert.match(ui.view(a),/Duplicate installation/);
});
