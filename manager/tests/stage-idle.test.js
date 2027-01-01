'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs'),vm=require('node:vm');

function stage(){
 const env={
  icons:{},document:{hidden:false,addEventListener(){},createElement:()=>({addEventListener(){}})},
  ResizeObserver:class{},matchMedia:()=>({matches:true}),
  requestAnimationFrame:()=>1,clearTimeout(){},setTimeout:()=>1
 };
 vm.runInNewContext(fs.readFileSync(require.resolve('../stage.js'),'utf8')+
  '\nObject.assign(this,{rig,stageClick,dressIdle,detachStage,shortSkirt,expressionAt,moveFace,fabricMotion,reduced})',env);
 return env;
}

test('only short skirts use the short hem response',()=>{
 const {shortSkirt}=stage();
 const subgroup='Skirts & sarongs';
 for(const name of ['Cutoff Mini Skirt (Blossom Pink)','Fitted Mini Skirt','Sports Skirt']){
  assert.ok(shortSkirt({subgroup,name}));
 }
 for(const name of ['High Split Maxi Skirt','Short Sarong','Tailored Pencil Skirt']){
  assert.equal(shortSkirt({subgroup,name}),false);
 }
 assert.equal(shortSkirt({subgroup:'T-shirts',name:'Mini Skirt (Print)'}),false);
 assert.equal(shortSkirt(undefined),false);
});

test('a fitted preview stays at rest and ignores retired playback requests',()=>{
 const env=stage(),{rig,stageClick,dressIdle,detachStage,reduced}=env;
 Object.assign(rig,{look:true,mesh:{fitted:true},id:'Lucia',yaw:0,zoom:1});
 assert.equal(stageClick('stageWalk'),false);
 dressIdle(rig,0);
 assert.equal(rig.idle,null);
 assert.equal(rig.clothResponse,null);
 reduced.matches=false;
 dressIdle(rig,100);
 assert.ok(rig.idle.every(Number.isFinite));
 assert.ok(rig.clothResponse.every(Number.isFinite));
 assert.equal(rig.stride,undefined);
 env.document.hidden=true;dressIdle(rig,500);
 assert.equal(rig.idle,null);assert.equal(rig.clothResponse,null);
 env.document.hidden=false;dressIdle(rig,600);detachStage();
 assert.equal(rig.idle,null);assert.equal(rig.sway,null);
});

test('expressions animate continuously, with manual still poses for reduced motion',()=>{
 const {expressionAt,moveFace,rig,reduced}=stage();
 const poses=new Set();
 for(let mood=0;mood<5;mood++){
  const still=expressionAt(mood,0,false);
  poses.add(still.join(','));
  assert.deepEqual(still,expressionAt(mood,2,false));
  assert.notDeepEqual(expressionAt(mood,.15,true),expressionAt(mood,1,true));
  assert.ok(Math.abs(expressionAt(mood,2.87,true)[3]-1)<1e-8);
 }
 assert.equal(poses.size,5);
 reduced.matches=false;
 rig.fitRef={mood:1};moveFace(rig,0);moveFace(rig,160);
 const expression=rig.face;
 rig.fitRef.mood=3;moveFace(rig,160);
 assert.deepEqual(rig.face,expression);
 moveFace(rig,640);assert.ok(rig.face[1]>.6);
 reduced.matches=true;rig.fitRef.mood=2;moveFace(rig,645);
 assert.deepEqual(rig.face,expressionAt(2,0,false));
});
test('cloth follows turns and settles back to the idle response',()=>{
 const {fabricMotion,rig}=stage();
 fabricMotion(rig,600,0);
 const idle=rig.clothResponse;
 fabricMotion(rig,600,-.5);
 assert.equal(rig.clothResponse[0],-.5);
 assert.ok(rig.clothResponse[1]>idle[1]);
 fabricMotion(rig,600,0);
 assert.deepEqual(rig.clothResponse,idle);
});
