'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');
const source=fs.readFileSync(path.resolve(__dirname,'../tools.js'),'utf8');
const env={document:{addEventListener:()=>{}},languageCode:()=>env.locale,icon:x=>x,esc:x=>x};
const api=vm.runInNewContext(source+'\n({smartMatches,smartAliases,utilityModules,smartEntry})',env);
test('Manager search handles multiple terms, accents and near misses',()=>{
 for(const term of ['IDLE ANIMATION','animation idle','animtaion','animaton','animaation','animation'])assert.ok(api.smartMatches('Idle animation',term),term);
 assert.ok(api.smartMatches('Équipement','equipement'));
 assert.ok(api.smartMatches('Véhicules','vehicules'));
 assert.ok(api.smartMatches('收藏夹 快捷键','快捷'));
 assert.ok(api.smartMatches(api.smartAliases(3),'500 km'));
 assert.ok(!api.smartMatches('Abilities','ability police'));
 assert.ok(!api.smartMatches('car','cat'));
});
test('Manager plugins and search have localized entries',()=>{
 const labels=new Set();
 for(const lang of ['en','fr','de','es','pt','ru','tr','zh']){
  env.locale=lang;
  const html=api.utilityModules()+api.smartEntry();
  assert.ok(html.includes('vaultRead')&&html.includes('controllerOpen')&&html.includes('smartSearchOpen')&&!html.includes('smartOpen')&&!html.includes('undefined'));
  labels.add(html);
 }
 assert.equal(labels.size,8);
});
