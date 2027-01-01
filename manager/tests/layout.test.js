'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const source=fs.readFileSync(require.resolve('../layout.js'),'utf8');
const catalog=fs.readFileSync(path.resolve(__dirname,'../../src/mango_layout_catalog.inc'),'utf8')
 .trim().split(/\r?\n/).slice(1,-1).map(row=>{
  const [category,id,label]=row.split('\t');return {category,id,label};
 });
const roots='player,vehicles,weapons,appearance,world,fun,quick,manager,settings';
const defaults=roots.replace('player','player,police,money');

// Use the same WebView message protocol as the desktop and overlay without
// launching GTA. Only the editor and the messages it sends are under test.
function editor(order=defaults,lang='en'){
 const nodes=new Map();
 const make=()=>({
  value:'',scrollTop:0,innerHTML:'',classList:{toggle(){}},focus(){},scrollIntoView(){},
  querySelector(){return this;},querySelectorAll(){return [];},setAttribute(){},
  addEventListener(event,fn){this[event]=fn;},showModal(){this.open=true;}
 });
 const $=id=>{if(!nodes.has(id))nodes.set(id,make());return nodes.get(id);};
 const dialog=make(),host=make(),window={};
 const document={body:{append(){}},createElement:()=>document.first?make():(document.first=dialog)};
 $('#layoutOrder').children=Array.from({length:18},make);
 let sent;
 vm.runInNewContext(source,{window,host,document,$,languageCode:()=>lang,icon:()=>'',esc:s=>s,
  mangoLabel:s=>s,send:(action,payload)=>{sent={action,payload};}});
 window.openLayoutEditor();
 assert.equal(sent.action,'layoutRead');
 host.message({data:{layoutAction:'read',layout:{mode:'modern',revision:'abc',order:order.split(','),
  hidden:[],groups:[],catalog}}});
 function click(layout,ids={}){
  const row={dataset:{layout,...ids},closest(){return this;}};
  dialog.click({target:{closest:()=>row}});
 }
 return {
  get rows(){return $('#layoutItems').innerHTML;},
  get order(){return Array.from($('#layoutOrder').innerHTML.matchAll(/data-category-id="([^"]+)"/g),m=>m[1]).join(',');},
  click,query(value){const input=$('#layoutSearch');input.id='layoutSearch';input.value=value;dialog.input({target:input});},
  save(){click('save');assert.equal(sent.action,'layoutSave');return JSON.parse(sent.payload.json);}
 };
}
test('Player contains two independently collapsible sections whose actions remain searchable',()=>{
 const app=editor();
 assert.equal(app.order,roots);
 assert.match(app.rows,/data-item-id="heal".*data-section-id="police".*data-section-id="money"/);
 assert.doesNotMatch(app.rows,/data-item-id="lose"/);
 app.click('section',{sectionId:'police'});
 assert.match(app.rows,/data-item-id="lose"/);
 app.query('add cash');
 assert.match(app.rows,/data-section-id="money".*data-item-id="addcash"/);
 assert.doesNotMatch(app.rows,/data-section-id="police"/);
 app.query('');
 assert.match(app.rows,/data-item-id="lose"/);
 app.click('sectionVisibility',{sectionId:'police'});
 const saved=app.save();
 assert.deepEqual(saved.hidden,['police']);
 assert.equal(saved.order.join(','),defaults);
});
test('Old custom orders survive visibility changes, visible reorders emit a valid v1 order',()=>{
 const custom='fun,quick,money,police,manager,player,world,settings,weapons,vehicles,appearance';
 const app=editor(custom);
 app.click('sectionVisibility',{sectionId:'money'});
 assert.equal(app.save().order.join(','),custom);
 const second=editor();
 second.click('down',{categoryId:'player'});
 assert.equal(second.order,roots.replace('player,vehicles','vehicles,player'));
 assert.equal(second.save().order.join(','),defaults.replace('player,police,money,vehicles','vehicles,player,police,money'));
});
test('Nested search matches localized category names',()=>{
 const app=editor(defaults,'fr');
 app.query('Argent');
 assert.match(app.rows,/data-section-id="money".*data-item-id="addcash"/);
 assert.doesNotMatch(app.rows,/data-section-id="police"/);
});
