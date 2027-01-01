'use strict';
// Run with node --test manager/tests/languages.test.js from the source root.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const manager = path.resolve(__dirname, '..');
const read = file => fs.readFileSync(path.resolve(manager, file), 'utf8');
const source = read('languages.js');
const localStorage = {};
const { mangoLanguages, languageCode, mangoLocale, mangoT, mangoLabel, mangoItem,
        mangoCount, mangoInstallText, mangoLookText } = vm.runInNewContext(source +
 '\n({mangoLanguages,languageCode,mangoLocale,mangoT,mangoLabel,mangoItem,mangoCount,mangoInstallText,mangoLookText})',
 {localStorage});

const locales = ['en-US', 'fr-FR', 'de-DE', 'es-MX', 'pt-BR', 'ru-RU', 'tr-TR', 'zh-CN'];
const messages = new Map();
for (const match of source.matchAll(/^  ("[^\n]+?"): (\[.+\]),$/gm)) {
 const key = JSON.parse(match[1]);
 assert.ok(!messages.has(key), 'Duplicate translation for ' + key);
 messages.set(key, JSON.parse(match[2]));
}

test('the language picker keeps existing choices and validates persisted settings', () => {
 assert.deepEqual(Array.from(mangoLanguages(), x => x.code), locales.map(l => l.slice(0, 2)));
 for (const locale of locales) {
  for (const lang of [locale.slice(0, 2), locale]) {
   localStorage.lang = lang;
   assert.equal(languageCode(), locale.slice(0, 2));
   assert.equal(mangoLocale(), locale);
  }
 }
 for (const invalid of ['', 'constructor', '__proto__', 'unknown', undefined]) {
  localStorage.lang = invalid;
  assert.equal(languageCode(), 'en');
  assert.equal(mangoT('Workshop', 'Atelier'), 'Workshop');
 }
});

test('each message has all columns and preserves interpolation fields', () => {
 const tokens = value => (value.match(/\{\w+\}/g) || []).sort();
 assert.ok(messages.size > 400);
 for (const [key, translations] of messages) {
  assert.equal(translations.length, locales.length - 1, key);
  for (const [i, text] of [key, ...translations].entries()) {
   localStorage.lang = locales[i].slice(0, 2);
   assert.ok(text.trim().length, key);
   assert.deepEqual(tokens(text), tokens(key), text);
   assert.equal(mangoT(key), text, key + ' ' + locales[i]);
  }
 }
});

test('cover literal desktop messages and game vehicle categories', () => {
 const missing = new Set();
 for (const file of fs.readdirSync(manager).filter(x => x.endsWith('.js') && x !== 'languages.js')) {
  for (const [, key] of read(file).matchAll(/\b(?:t|mangoT)\(\s*'([^'\n]+)'\s*[,)]/g)) {
   if (!messages.has(key)) missing.add(key);
  }
 }
 for (const [, key] of read('../resources/vehicles.txt').matchAll(/^([A-Za-z][^|\n]+)\|/gm)) {
  if (!messages.has(key)) missing.add(key);
 }
 assert.deepEqual([...missing], []);
});

test('beta 29 opens localized Manager notes without a trailer in all eight languages', () => {
 const desk = read('desk.js');
 const banner = desk.slice(desk.indexOf('const featuredBuild='), desk.indexOf('let playing='));
 let dialog;
 const {newsHeader, releaseNotes} = vm.runInNewContext(banner + '\n({newsHeader,releaseNotes})', {
  meta:{version:'1.1.0-beta.29', trailer:false}, available:'', localStorage, activeId:-1,
  t:mangoT, esc:String, icon:()=>'', modal:{}, show:html=>{dialog=html;},
  btn:(action,label)=>'<button data-act="'+action+'">'+label+'</button>'
 });
 const teasers = new Set(), notes = new Set();
 for (const locale of locales) {
  localStorage.lang = locale;
  const header = newsHeader();
  assert.ok(header.includes('data-act="releaseNotes">'+mangoT('Changelog')), locale);
  teasers.add(header.match(/<p>([^<]+)<\/p>/)[1]);
  releaseNotes();
  assert.equal((dialog.match(/class="change"/g) || []).length, 5);
  assert.ok(dialog.includes('MangoManager.exe') && dialog.includes('F11') && dialog.includes('.mango'));
  assert.ok(dialog.includes('data-act="release:v1.1.0-beta.29"'));
  assert.doesNotMatch(header+dialog, /data-act="trailer"|filmTime/);
  notes.add(dialog.match(/<p>([^<]+)<\/p>/)[1]);
 }
 assert.equal(teasers.size, locales.length);
 assert.equal(notes.size, locales.length);
});

test('F11 breadcrumbs match the labels shipped in the game', () => {
 for (const locale of locales) {
  localStorage.lang = locale;
  const dict = new Map(Array.from(read('../resources/locales/' + locale + '.ini')
   .matchAll(/^text\.([A-F0-9]+)=(.+)$/gm), m => [m[1], m[2]]));
  assert.equal(mangoT('F11 → Mango Manager → Workshop → Local Packs'),
   ['F11', 'Mango Manager', dict.get('13AB95631CD1784C'), dict.get('C39F5E4A4067553E')].join(' → '));
  assert.equal(mangoT('F11 → Player → Outfit Studio → Saved Looks'),
   ['F11', dict.get('333DC56DDFFD8EA0'), dict.get('FE1E179571DE17A0'), dict.get('C8787341939947BC')].join(' → '));
  assert.equal(mangoT('Favorites Wheel'), dict.get('DBB40D83CF8226CD'));
  const wheel = mangoT('Pin an action with Ctrl+P. Close the menu, hold Alt+X and use the arrow keys to choose a favorite. Release to use it. For a controller, set a shortcut in Hotkeys and use the right stick.');
  assert.match(wheel, /(?:Ctrl|Strg)\+P.*Alt\+X/);
  assert.ok(wheel.includes(dict.get('9A94F431BA931D60')), locale);
  // The English desktop uses title case for the all-caps FUN tab.
  const fun = dict.get('F30674199CD2953E');
  assert.equal(mangoT('F11 → Fun → Become CJ'),
   ['F11', locale === 'en-US' ? fun[0] + fun.slice(1).toLowerCase() : fun,
    dict.get('97C95827A093A451')].join(' → '));
 }
});

test('Windows dialog labels match the desktop language table', () => {
 const captions = ['Choose the active GTA VI mods folder.', 'Choose the GTA VI game or profile folder.',
                   'Import .mango', 'Share creation', 'Mango packs'];
 const labels = read('Manager.cs').matchAll(/(?:case "([a-z]+)"|default): return new PickerText\((.*)\);/g);
 const found = [];
 for (const [, lang, values] of labels) {
  localStorage.lang = lang || 'en';
  found.push(localStorage.lang);
  assert.deepEqual(JSON.parse('[' + values + ']'), captions.map(k => mangoT(k)), localStorage.lang);
 }
 assert.deepEqual(found.sort(), locales.map(l => l.slice(0, 2)).sort());
});

test('literal manager errors have localized messages', () => {
 const errors = /\b(?:new (?:IOException|InvalidDataException)\(|const string error = |warning = )"([^"\r\n]+)"[;)]/g;
 const missing = new Set();
 for (const file of fs.readdirSync(manager).filter(x => x.endsWith('.cs'))) {
  for (const [, key] of read(file).matchAll(errors)) {
   if (!messages.has(key.split(' · ')[0])) missing.add(key);
  }
 }
 assert.deepEqual([...missing], []);
});

test('desk weapon names match the in-game catalog in every language', () => {
 const candidates = /lockerCatalog\(\)\s*\{[\s\S]*?uint32_t candidates\[\] = \{([^}]*)\}/.exec(read('../src/weapons.cpp'));
 const names = new Map(Array.from(read('../resources/weapons.txt')
  .matchAll(/^0x([A-F0-9]{8})\|([^|\r\n]+)$/gm), m => [m[1], m[2].trim()]));
 const ids = Array.from(candidates[1].matchAll(/0x([A-F0-9]{8})u/g), m => m[1]);
 assert.ok(ids.length > 0);
 for (const locale of locales) {
  localStorage.lang = locale;
  const dict = new Map(Array.from(read('../resources/locales/' + locale + '.ini')
   .matchAll(/^name\.weapon\.0X([A-F0-9]{8})=(.+)$/gm), m => [m[1], m[2]]));
  for (const id of ids) {
   assert.ok(names.has(id) && dict.has(id), id);
   assert.equal(mangoItem({id, name:names.get(id)}), dict.get(id), locale + ' ' + id);
  }
 }
});

test('catalog labels distinguish the stock part from the stock setting', () => {
 localStorage.lang = 'fr';
 assert.equal(mangoLabel('Stock'), 'Crosse');
 assert.equal(mangoT('Stock'), 'Origine');
 assert.equal(mangoItem({name:'Stock 02'}), 'Crosse 02');
 assert.equal(mangoItem({name:'Suppressor 02 A'}), 'Silencieux 02 A');
 assert.equal(mangoItem({name:'Claw Hammer (2)'}), mangoT('Claw Hammer') + ' (2)');
 assert.equal(mangoItem({name:'Stock', pack:{}}), 'Stock');
 assert.equal(mangoItem({name:'Black', fr:'Noir'}), 'Noir');
 localStorage.lang = 'tr';
 assert.equal(mangoItem({name:'Black', labels:{tr:'Siyah'}}), 'Siyah');
 assert.equal(mangoItem({name:'Suppressor 05'}), 'Susturucu 05');
 assert.equal(mangoLabel('Handguns (2 max).'), 'Tabancalar (en fazla 2).');
 assert.equal(mangoLabel('Missing resource · characters/cj.msk'), 'Kaynak eksik · characters/cj.msk');
 assert.equal(mangoLabel('Cannot create $&.mango'), '$&.mango oluşturulamıyor');
 assert.equal(mangoLabel('__proto__'), '__proto__');
 assert.equal(mangoLabel('Unrecognized 04'), 'Unrecognized 04');
});

test('dynamic sentences preserve values and inflect quantities', () => {
 localStorage.lang = 'en';
 assert.match(mangoInstallText(1), /^Add 1 missing file\./);
 assert.match(mangoInstallText(2), /^Add 2 missing files\./);
 localStorage.lang = 'ru';
 assert.equal(mangoCount(1, 'preset'), '1 заготовка');
 assert.equal(mangoCount(2, 'preset'), '2 заготовки');
 assert.equal(mangoCount(11, 'preset'), '11 заготовок');
 assert.equal(mangoCount(21, 'preset'), '21 заготовка');
 assert.match(mangoInstallText(22), /22 недостающих файла/);
 localStorage.lang = 'zh';
 assert.equal(mangoCount(2, 'weapon'), '2件武器');
 for (const locale of locales) {
  localStorage.lang = locale;
  assert.ok(mangoLookText('Lucia').includes('Lucia'));
  assert.ok(mangoLookText('$&').includes('$&'));
  assert.doesNotMatch(mangoLookText(), /[{}]/);
  assert.ok(mangoInstallText(42).includes('42'));
 }
});

test('studio translations retain non-ASCII characters',()=>{
 for(const key of ['Face Studio','Body Studio','Tattoo Studio','Hair Studio','Head, jaw, cheeks, eyes, ears and neck.','Preview Camera']){
  for(const text of messages.get(key))assert.ok(!text.includes('?'),key+' '+text);
 }
});
