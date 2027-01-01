'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const source=fs.readFileSync(require.resolve('../character.js'),'utf8');
function studio(){
 const env={
  document:{addEventListener(_,fn){env.key=fn;}},structuredClone,
  $:s=>s==='#deskLayout'||s==='#deskHistory'&&env.bar,
  bar:{firstChild:true,firstElementChild:{},lastElementChild:{}},
  blankKit:()=>({who:'Jason',weapons:[],clothes:[],car:'',saved:[]}),
  draft:{key:'a',who:'Jason',clothes:[],weapons:[],car:''},basket:{clothes:[]},
  heldGun:null,focusGun:'',gunSet:null,deskSection:'look',deskPending:false,
  modal:{open:false},smartReset(){},undoKit:null,lookFold:'',lookPick:'',deskGroup:'',deskQuery:'',pageSize:40,
  refreshDesk(){env.tick();},writes:0,keepDraft(){env.writes++;},languageCode:()=>env.lang
 };
 vm.runInNewContext(source+'\nthis.tick=observeStudio;this.run=studioCommand;this.prune=pruneStudioHistory;this.label=studioWord;',env);
 env.tick();return env;
}
test('history follows edits across sections, excludes navigation and metadata',()=>{
 const env=studio();
 env.draft.clothes=['coat'];env.tick();env.deskSection='guns';env.tick();
 env.draft.title='Evening';env.draft.revision='2';env.tick();
 env.run('deskUndo');
 assert.equal(env.deskSection,'look');
 assert.equal(env.draft.clothes.length,0);
 assert.equal(env.draft.title,'Evening');assert.equal(env.draft.revision,'2');
 env.run('deskRedo');assert.equal(env.draft.clothes[0],'coat');
 assert.equal(env.writes,0);
});
test('restoring edited gun sets preserves selected entry reference',()=>{
 const e=studio();e.deskSection='guns';e.gunSet={entries:[{id:'one',parts:[]}]};
 e.heldGun=e.gunSet.entries[0];e.tick();e.heldGun.parts.push('muzzle');e.tick();
 e.run('deskUndo');assert.equal(e.heldGun,e.gunSet.entries[0]);assert.equal(e.heldGun.parts.length,0);
 e.run('deskRedo');assert.equal(e.heldGun.parts[0],'muzzle');
});
test('one pack write per undo, branching, and isolation between drafts',()=>{
 const e=studio();e.basket.clothes=['coat'];e.tick();e.run('deskUndo');assert.equal(e.writes,1);
 e.run('deskRedo');assert.equal(e.writes,2);
 e.run('deskUndo');e.draft.clothes=['shirt'];e.tick();e.run('deskRedo');assert.equal(e.writes,3);assert.equal(e.basket.clothes.length,0);
 e.draft.key='b';e.tick();e.run('deskUndo');assert.equal(e.draft.clothes[0],'shirt');
});
test('limit and keyboard safeguards',()=>{
 const e=studio();for(let i=1;i<=55;i++){e.draft.clothes=[i];e.tick();}
 for(const flag of ['modal','editable','pending']){
  e.modal.open=flag==='modal';e.deskPending=flag==='pending';
  e.key({ctrlKey:true,key:'z',target:{closest:()=>flag==='editable'},preventDefault(){assert.fail();}});
 }
 e.deskPending=false;for(let i=0;i<60;i++)e.run('deskUndo');
 assert.equal(e.draft.clothes[0],5);
});
test('camera labels and editor names in all app languages',()=>{
 const e=studio();
 for(const lang of ['en','fr','es','de','ru','tr','pt','zh']){
  e.lang=lang;
  for(const name of ['name','face','top','shoes','camera','full','pose','expression','undo','redo'])assert.ok(e.label(name));
 }
});

test('deleting a creation scrubs undo and redo without losing unrelated changes',()=>{
 const e=studio();
 e.draft.saved=['one','two'];e.basket.saved=['one','two'];e.tick();
 e.draft.clothes=['coat'];e.tick();
 e.draft.clothes=['shirt'];e.tick(); e.run('deskUndo');
 const prune=x=>{if(x?.saved)x.saved=x.saved.filter(id=>id!=='two');};
 prune(e.draft);prune(e.basket);e.prune(prune);e.tick();
 e.run('deskRedo');assert.equal(e.draft.clothes[0],'shirt');
 e.run('deskUndo');e.run('deskUndo');
 assert.equal(e.draft.clothes.length,0);
 assert.equal(e.draft.saved.join(','),'one');
 assert.equal(e.basket.saved.join(','),'one');
});
