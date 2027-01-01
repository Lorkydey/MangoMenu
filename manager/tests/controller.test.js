'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const src=fs.readFileSync(require.resolve('../controller.js'),'utf8');
const native=fs.readFileSync(path.resolve(__dirname,'../../src/ui.cpp'),'utf8');
const backend=fs.readFileSync(path.resolve(__dirname,'../ControllerDesigner.cs'),'utf8');
const names=backend.match(/string\[\] Names = "([^"]+)"/)[1].split(' ');
const buttons=backend.match(/string\[\] Buttons = "([^"]+)"/)[1].split(' ');
const options=['F1','F4','F11','F12','Page Up','X','F9','G'];
function check(valid=true,dirty=false){
 return {valid,dirty,keyboard:names.map(()=>null),controller:names.map(()=>null),shared:names.map(()=>null),migrated:names.map(()=>null),
  effective:names.map((_,i)=>['F11','F8','F9','F4'][i]||'none')};
}
function editor(lang='en',running=false,runtime='generic'){
 const nodes=new Map();
 function $(key){
  if(!nodes.has(key))nodes.set(key,{scrollTop:0,options:[{}],classList:{toggle(){}},querySelector:k=>$(key+k),
   querySelectorAll:()=>[],focus(){},scrollIntoView(){},parentElement:{querySelector:k=>$(key+k)}});
  return nodes.get(key);
 }
 const sent=[];
 const env={window:{},$,activeId:0,meta:{generation:7,ready:true,running},modal:{open:false},enabled:()=>false,languageCode:()=>lang,
  line:(...args)=>args.join(' '),btn:(a,t)=>a+' '+t,esc:s=>s,choice:(id,name,values,index)=>id+' '+name+' '+values[index],
  document:{addEventListener(e,cb){env[e]=cb;}},send(action,payload){sent.push({action,...structuredClone(payload)});},
  show(){env.modal.open=true;},dismiss(){env.modal.open=false;},msg(text){env.success=text;}};
 vm.runInNewContext(src+'\nthis.entry=controllerEntry;this.click=controllerClick;this.reply=controllerResponse;',env);
 env.click('controllerOpen');
 const last=()=>sent.at(-1);
 assert.equal(last().action,'controllerRead');
 const initial=check();
 if(runtime==='darner')initial.effective[2]='none';
 env.reply({type:'controllerRead',ticket:last().ticket,session:7,revision:'rev',runtime,names,buttons,options,
  keys:names.map((_,i)=>i===10?'Insert':'auto'),pads:names.map((_,i)=>i?'none':'RB+Left'),check:initial});
 return {env,$,last,save:$('[data-act="controllerSave"]'),
  change:(id,n)=>env.change({target:Object.assign($('#'+id),{id,selectedIndex:n})}),
  reply:(data={})=>env.reply({type:'controllerCheck',ticket:last().ticket,session:7,check:check(true,true),...data})};
}
test('native INI actions and button order stay in sync',()=>{
 const keys=native.match(/kHotkeyIni\[\] = \{([^}]*)\}/)[1];
 assert.deepEqual(names,Array.from(keys.matchAll(/"(\w+)_key"/g),m=>m[1]));
 const pads=native.match(/kPadButtons\[\] = \{([\s\S]*?)\n\};/)[1];
 assert.deepEqual(buttons,Array.from(pads.matchAll(/\{[^,]+, "(\w+)"/g),m=>m[1]));
});
test('all eight languages include usable control labels and actions',()=>{
 const seen=new Set();
 for(const lang of ['en','fr','de','es','pt','ru','tr','zh']){
  const {env,$,save}=editor(lang);
  assert.match(env.entry(),/controllerOpen/);seen.add(env.entry());
  const html=$('#controllerRows').innerHTML;
  assert.equal((html.match(/class="controllerRow"/g)||[]).length,12);
  assert.doesNotMatch(html,/undefined|controllerKey10/);
  assert.match(html,/ViceHook/);
  assert.equal(save.disabled,true);
 }
 assert.equal(seen.size,8);
});
test('activation waits for a successful validation of the latest edit',()=>{
 const {env,$,last,change,reply,save}=editor();
 change('controllerKey0',2);
 const previous=last().ticket;
 assert.equal(last().keys[0],'F4');
 change('controllerKey1',3);
 assert.equal(last().keys[1],'F4');
 reply({ticket:previous});reply({session:6});
 assert.equal(save.disabled,true);
 const problem=check(false,true);problem.keyboard[0]='clean';problem.keyboard[1]='menu';
 reply({check:problem});
 assert.match($('#controllerRow0.controllerIssue').textContent,/Clean recording/);
 env.click('controllerSave');
 assert.equal(last().action,'controllerCheck');
 change('controllerKey1',5);
 reply();
 assert.equal(save.disabled,false);
 env.click('controllerSave');
 assert.equal(last().action,'controllerSave');
 assert.equal(last().revision,'rev');
 assert.equal(save.disabled,true);
 reply({type:'controllerSave'});
 assert.equal(env.modal.open,false);
});
test('Darner distinguishes reserved FPS key, automatic migration and advisory gameplay conflicts',()=>{
 for(const lang of ['en','fr','de','es','pt','ru','tr','zh']){
  const {env,$,last,change,reply,save}=editor(lang,false,'darner');
  const issue=$('#controllerRow2.controllerIssue'),status=$('#controllerStatus');
  const rows=$('#controllerRows').innerHTML;
  assert.doesNotMatch(rows,/undefined|Auto · F9/);
  assert.match(rows,/F9 · [^<]+Darner \(FPS\)/);
  if(lang==='fr')assert.match(rows,/Auto · Aucun/);
  change('controllerKey2',options.indexOf('F9')+2);
  const reserved=check(false,true);
  reserved.keyboard[2]='Darner · FPS';
  reply({check:reserved});
  assert.match(issue.textContent,/Darner · FPS/);
  assert.equal(save.disabled,true);
  env.click('controllerReset');
  const automatic=check(true,true);
  automatic.migrated[2]='F9';
  automatic.effective[2]='none';
  reply({check:automatic});
  assert.match(issue.textContent,/F9/);
  assert.doesNotMatch(issue.textContent,/undefined/);
  assert.equal(save.disabled,false);
  change('controllerKey2',options.indexOf('G')+2);
  const explicit=check(true,true);
  explicit.shared[2]='Darner · QuickThrow';
  reply({check:explicit});
  assert.match(issue.textContent,/QuickThrow/);
  assert.doesNotMatch(issue.textContent+status.innerHTML,/undefined/);
  assert.match(status.innerHTML,/controllerReview/);
  assert.equal(save.disabled,false);
  env.click('controllerSave');
  assert.equal(last().action,'controllerSave');
  assert.equal(last().keys[2],'G');
 }
});
test('controller labels follow physical position while stored button names stay canonical',()=>{
 const {env,$,change,last,reply}=editor();
 change('controllerFamily',1);
 assert.match($('#controllerRows').innerHTML,/R1/);
 change('controllerA1',1);change('controllerB1',9);
 assert.equal(last().pads[1],'LB+A');
 change('controllerFamily',2);
 assert.equal(last().pads[1],'LB+A');
 env.click('controllerReset');
 assert.equal(last().pads[0],'RB+Left');
 assert.equal(last().pads[1],'none');
 assert.equal(last().keys[10],'Insert');
 reply({type:'controllerError',code:'changed'});
 assert.match($('#controllerStatus').textContent,/Reopen/);
});
test('menu pad shortcut can be disabled or rebound independently of the keyboard',()=>{
 const {env,$,change,last,reply,save}=editor();
 change('controllerKey0',2);
 change('controllerA0',0);reply();
 assert.equal(last().pads[0],'none');
 assert.equal(last().keys[0],'F4');
 assert.match($('#controllerRows').innerHTML,/controllerA0 Open \/ close menu · Controller 1 None/);
 assert.equal(save.disabled,false);
 change('controllerA0',5);change('controllerB0',6);
 assert.equal(last().pads[0],'LS+RS');
 change('controllerB0',0);
 assert.equal(last().pads[0],'none');
 env.click('controllerReset');
 assert.equal(last().pads[0],'RB+Left');
});
test('desktop while running and in-game overlay cannot activate a draft',()=>{
 for(const running of [true,false]){
  const {env,save,change,last,reply}=editor('en',running);
  env.window.mangoOverlay=!running;
  change('controllerKey1',5);reply();
  assert.equal(save.disabled,true);
  env.click('controllerSave');
  assert.equal(last().action,'controllerCheck');
 }
});
