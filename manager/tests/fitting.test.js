'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const vm=require('node:vm');
const fs=require('node:fs');
const path=require('node:path');
const src=fs.readFileSync(path.join(__dirname,'..','character.js'),'utf8');
function studio(){
 const calls=[],storage=new Map(),listener={};
 const ctx={
  window:{},draft:{who:'Jason',clothes:[]},rig:{},lookFold:'studio',deskSection:'look',lookPick:'',
  languageCode:()=>'en',groupLabel:key=>key,deskItems:()=>[{group:'Tattoos'},{group:'Hairstyles'}],mangoCount:n=>n+(n===1?' piece':' pieces'),
  manifest(){},stageInspect(){},wakeStage(){},smartActive(){return false;},$(){return {};},
  t:s=>s,icon:s=>s,esc:s=>s,mangoLookText:s=>s,send:(name,payload)=>calls.push([name,payload]),
  document:{addEventListener:(key,handler)=>listener[key]=handler},
  localStorage:{getItem:key=>storage.get(key),setItem:(key,val)=>storage.set(key,val)}
 };
 const fit=vm.runInNewContext(src+'\nfitting;',ctx);
 const view=k=>fit.command('fitView',k);
 function slide(field,value,min,max){
  const target={dataset:{shape:field},value,min,max,parentElement:{style:{setProperty(key,percent){assert.equal(key,'--pct');assert.equal(percent,100*(value-min)/(max-min)+'%');}},querySelector(){return {};}}};
  listener.input({target});listener.change({target});
 }
 return {fit,view,slide,ctx,calls,storage};
}
test('Fitting only sends edited values, only on explicit overlay apply',()=>{
 const {fit,view,slide,ctx,calls}=studio();
 view('B');assert.equal(fit.selection(),'');
 fit.command('fitRegion','4');slide('biceps',110,-100,150);
 slide('triceps',151,-100,150);slide('hip_width',40,-50,150);
 assert.equal(fit.selection(),'0 B biceps=110');
 fit.command('fitApply');assert.equal(calls.length,0);
 ctx.window.mangoOverlay=true;fit.command('fitApply');
 assert.equal(calls[0][0],'studioApply');assert.equal(calls[0][1].selection,'0 B biceps=110');
 view('F');assert.equal(fit.selection(),'');
 slide('head_w',-40,-100,100);assert.equal(fit.selection(),'0 F head_w=-40');
 fit.command('fitReset');assert.equal(fit.selection(),'0 F head_w=0');
 assert.equal(calls.length,1);
});
test('Actor settings and temporary emotions are independent by character',()=>{
 const {fit,view,slide,ctx,calls}=studio();
 view('idle');fit.command('fitOption','5');assert.equal(fit.selection(),'0 I 5');
 view('mood');fit.command('fitOption','2');slide('seconds',16,0,300);
 assert.equal(fit.selection(),'0 E 2 16');
 ctx.draft.who='Lucia';assert.equal(fit.selection(),'1 E 0 0');
 fit.command('fitOption','3');assert.equal(fit.selection(),'1 E 3 0');
 ctx.draft.who='Jason';assert.equal(fit.selection(),'0 E 2 16');
 fit.command('fitOption','0');assert.equal(fit.selection(),'0 E 0 0');
 assert.equal(calls.length,0);
});
test('legacy drafts keep appearance, idle and mood, dropping only the retired walk field',()=>{
 const {fit,view,storage,ctx,calls}=studio();
 const key='mango.fitting.1.Jason';
 const kept={B:{biceps:86},F:{jaw_s:10},idle:3,mood:2,seconds:55};
 storage.set(key,JSON.stringify({...kept,walk:4}));
 assert.deepEqual(JSON.parse(JSON.stringify(fit.state())),kept);
 ctx.window.mangoOverlay=true;
 view('walk');fit.command('fitOption','1');fit.command('fitApply');
 assert.equal(fit.selection(),'');assert.equal(calls.length,0);
 view('idle');fit.command('fitOption','5');
 assert.deepEqual(JSON.parse(storage.get(key)),{...kept,idle:5});
});
test('Invalid stored fitting values are rejected and controls cover the catalog',()=>{
 const {fit,storage}=studio();
 storage.set('mango.fitting.1.Jason',JSON.stringify({B:{other:1,butt_size:-51,biceps:150},F:{jaw_s:101},seconds:301,idle:6,walk:-1,mood:0.5}));
 assert.equal(JSON.stringify(fit.state()),JSON.stringify({B:{biceps:150},F:{},idle:0,mood:0,seconds:0}));
 for(const [key,count] of [['B',36],['F',30]])assert.equal(new Set(Object.values(fit.shapes[key]).flat().map(x=>x[0])).size,count);
});
test('Hair and tattoo preview buttons are for the correct player inside the overlay',()=>{
 const {fit,view,ctx,calls}=studio();
 ctx.draft.who='Lucia';view('ink');fit.command('fitApply');assert.equal(calls.length,0);
 ctx.window.mangoOverlay=true;ctx.window.mangoActor='Jason';assert.doesNotMatch(fit.foot(),/fitApply/);fit.command('fitApply');assert.equal(calls.length,0);
 ctx.window.mangoActor='Lucia';assert.match(fit.foot(),/fitApply/);
 fit.command('fitApply');view('hair');fit.command('fitApply');
 assert.deepEqual(calls.map(([name,payload])=>[name,payload.id]),[['studioViewer',1],['studioViewer',3]]);
});

test('story model and variation are independent from pack contents, matching the overlay actor',()=>{
 const {fit,view,ctx,calls,storage}=studio();
 Object.assign(ctx,{
  desk:{models:[['cs_cal','0','0','45'],['cs_ali','1','0','3']]},
  languageCode:()=>'fr',meta:{generation:1},requestAnimationFrame:()=>1,
  btn:s=>s,button:s=>s,$:()=>({focus(){}})
 });
 view('models');assert.match(fit.panel(),/fitDonor:cs_cal/);assert.doesNotMatch(fit.panel(),/fitDonor:cs_ali/);
 fit.command('fitDonor','cs_ali');fit.command('fitDonor','cs_cal');fit.command('fitStep','prev');
 assert.equal(storage.get('mango.studio.model.1.Jason'),'["cs_cal",44]');
 fit.command('fitPreview');fit.command('fitRestore');assert.equal(calls.length,0);
 ctx.window.mangoOverlay=true;ctx.window.mangoActor='Lucia';fit.command('fitPreview');assert.equal(calls.length,0);
 ctx.window.mangoActor='Jason';fit.command('fitPreview');fit.command('fitRestore');
 assert.deepEqual(calls.map(x=>x[1].selection),['0 M cs_cal 44','0 R']);
 ctx.draft.who='Lucia';ctx.window.mangoActor='Lucia';fit.command('fitPreview');
 assert.equal(calls.length,2);
 assert.match(fit.panel(),/fitDonor:cs_ali/);fit.command('fitDonor','cs_ali');fit.command('fitPreview');
 assert.equal(calls[2][1].selection,'1 M cs_ali 0');
 assert.equal(ctx.draft.clothes.length,0);
});

test('Studio overview shows all seven tools, per-actor edits and the tattoo inventory',()=>{
 const {fit,view,slide,ctx}=studio();
 const first=fit.panel();
 assert.match(first,/<h3>Appearance<\/h3>/);
 assert.match(first,/<h3>Pose & expression<\/h3>/);
 assert.deepEqual([...first.matchAll(/data-act="fitView:([^"]+)"/g)].map(m=>m[1]),['F','B','hair','ink','models','idle','mood']);
 ctx.languageCode=()=>'fr';
 const fr=fit.panel();
 assert.match(fr,/<h3>Pose et expression<\/h3>/);
 assert.match(fr,/<b>Morphologie<\/b>/);
 ctx.languageCode=()=>'en';
 assert.equal((first.match(/data-act="fitView:/g)||[]).length,7);
 assert.match(first,/1 piece/);
 assert.doesNotMatch(first,/changedCount/);
 view('F');fit.command('fitRegion','1');slide('jaw_w',10,-100,100);
 view('');assert.match(fit.panel(),/changedCount">1</);
 ctx.draft.who='Lucia';assert.doesNotMatch(fit.panel(),/changedCount/);
});
