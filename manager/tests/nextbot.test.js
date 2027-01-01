'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const source=fs.readFileSync(require.resolve('../nextbot.js'),'utf8');
const image={name:'face.png',width:320,height:240,url:'nextbot/test.png'};
const voice={name:'shout.wav',url:'nextbot/test.bin',ext:'.wav'};
function harness(){
 const controls={},handlers={},requests=[],revoked=[];
 const node={querySelector(){return null;}};
 const env={
  modal:{open:true,addEventListener(key,fn){handlers[key]=fn;}},
  meta:{generation:1},languageCode:()=>env.lang,lang:'fr',
  t:k=>k,btn:key=>key,button:key=>key,icon:k=>k,esc:s=>String(s).replaceAll('<','&lt;'),
  $:key=>controls[key]??=(key==='#nextbotStudio'?Object.assign(node,{setAttribute(){}}):
    {select(){},removeAttribute(){}}),
  send:(action,data)=>requests.push({action,...data}),queueMicrotask,
  requestAnimationFrame:fn=>{env.tick=fn;return 1;},cancelAnimationFrame(){},
  fetch:async()=>({ok:true,arrayBuffer:async()=>new ArrayBuffer(16)}),
  URL:{createObjectURL:()=> 'blob:sound',revokeObjectURL:url=>revoked.push(url)},Blob,
  Audio:class{constructor(){env.player=this;this.duration=23;}pause(){this.paused=true;}async play(){this.paused=false;}}
 };
 vm.runInNewContext(source+'\nObject.assign(this,{nextbotEntry,nextbotClick,nextbotResponse});',env);
 const receive=(type,data={})=>env.nextbotResponse({type,session:env.meta.generation,...data});
 return {env,node,controls,handlers,requests,revoked,receive};
}
test('in-module fields, eight languages, generation boundary and empty drafts',async()=>{
 const {env,requests,receive,node}=harness();
 const labels=new Set();
 for(const lang of ['en','fr','de','es','pt','ru','tr','zh']){
  env.lang=lang;
  const html=env.nextbotEntry();
  assert.match(html,/Nextbot Studio/);assert.doesNotMatch(html,/undefined/);
  labels.add(html.match(/<b>(.*?)<\/b>/)[1]);
 }
 assert.equal(labels.size,8);
 await Promise.resolve();
 assert.deepEqual(requests.map(r=>r.action),['nextbotList']);
 receive('nextbotList',{list:[]});
 assert.match(node.innerHTML,/data-act="nextbotSave" disabled/);
 env.nextbotClick('nextbotImage');
 receive('nextbotImage',{image:{...image,name:'<x>.png'}});
 assert.match(node.innerHTML,/value="&lt;x>"/);
 env.meta.generation++;
 assert.doesNotMatch(env.nextbotEntry(),/nextbot\/test/);
 receive('nextbotImage',{session:1,image});
 assert.doesNotMatch(env.nextbotEntry(),/nextbot\/test/);
});
test('a saved profile is copied under a new name, unmanaged media cannot be archived',async()=>{
 const {env,requests,receive,node,handlers}=harness();
 env.nextbotEntry();await Promise.resolve();
 receive('nextbotList',{list:[]});
 receive('nextbotImage',{image});
 env.nextbotClick('nextbotSave');
 assert.equal(requests.at(-1).name,'face');
 const profile={id:'a',name:'face',managed:true};
 receive('nextbotSave',{image,list:[profile],name:'face',selectedId:'a'});
 assert.match(node.innerHTML,/nextbotMove/);
 assert.match(node.innerHTML,/data-act="nextbotSave" disabled/);
 env.nextbotClick('nextbotMove');
 assert.equal(requests.at(-1).id,'a');
 receive('nextbotList',{list:[{...profile,managed:false}],image});
 assert.doesNotMatch(node.innerHTML,/nextbotMove/);
 handlers.input({target:{id:'nextbotName',value:'  Copy  '}});
 env.nextbotClick('nextbotSave');
 assert.equal(requests.at(-1).name,'Copy');
 receive('nextbotError',{issue:'exists'});
 assert.match(node.innerHTML,/Nom déjà pris/);
});
test('voice preview waits for playback, uses native pitch, stops at 12s and on dismissal',async()=>{
 const {env,handlers,receive,controls,revoked}=harness();
 env.nextbotEntry();await Promise.resolve();
 receive('nextbotImage',{image});
 receive('nextbotVoice',{image,voice});
 assert.equal(controls['[data-act="nextbotSave"]'].disabled,true);
 await new Promise(resolve=>setImmediate(resolve));
 env.player.oncanplay();
 assert.equal(controls['[data-act="nextbotSave"]'].disabled,false);
 handlers.change({target:{id:'nextbotStyle',value:'1',closest:()=>({querySelector:()=>({})})}});
 env.nextbotClick('nextbotTest');
 assert.equal(env.player.playbackRate,.8);
 assert.equal(env.player.preservesPitch,false);
 handlers.input({target:{id:'nextbotVolume',value:'45'}});
 assert.equal(env.player.volume,.45);
 env.player.currentTime=12;env.tick();assert.equal(env.player.paused,true);
 env.nextbotClick('nextbotTest');assert.equal(env.player.paused,false);
 handlers.close();assert.equal(env.player.paused,true);
 receive('nextbotSilent',{image,voice:null});
 assert.deepEqual(revoked,['blob:sound']);
});
test('changing media proposes an unused copy name, and New clears the selection',async()=>{
 const {env,receive,node,requests,handlers}=harness();
 env.nextbotEntry();await Promise.resolve();
 const profile={id:'a',name:'Face',managed:true};
 receive('nextbotList',{list:[profile,{name:'Face 2',id:'b'}]});
 handlers.change({target:{id:'nextbotList',value:'a'}});
 assert.equal(requests.at(-1).id,'a');
 receive('nextbotOpen',{image,selectedId:'a',name:'Face'});
 receive('nextbotImage',{image});
 assert.doesNotMatch(node.innerHTML,/nextbotMove/);
 env.nextbotClick('nextbotSave');
 assert.equal(requests.at(-1).name,'Face 3');
 receive('nextbotNew');
 assert.doesNotMatch(node.innerHTML,/nextbotMove|nextbot\/test/);
 assert.match(node.innerHTML,/value="" selected/);
});
test('bad audio never enables a save, removing it restores the silent image',async()=>{
 const {env,receive,node,requests,controls}=harness();
 env.nextbotEntry();await Promise.resolve();
 receive('nextbotImage',{image});
 receive('nextbotVoice',{image,voice});
 await new Promise(resolve=>setImmediate(resolve));
 env.player.onerror();
 assert.match(node.innerHTML,/Son illisible/);
 assert.equal(controls['[data-act="nextbotSave"]'].disabled,true);
 env.nextbotClick('nextbotSave');
 assert.equal(requests.length,1);
 env.nextbotClick('nextbotSilent');
 receive('nextbotSilent',{image,voice:null});
 env.nextbotClick('nextbotSave');
 assert.equal(requests.at(-1).name,'face');
});
