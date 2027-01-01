'use strict';
// Statuses come from the full verified manifest, never the truncated details list.
const mangoHealth=(()=>{
 const copy={
  checks:'Dependency check|Vérification des composants|Abhängigkeiten|Comprobación de componentes|Verificação de componentes|Проверка компонентов|Bileşen denetimi|组件检查',
  required:'Required|Requis|Erforderlich|Necesario|Obrigatório|Обязательно|Gerekli|必需',
  optional:'Optional|Facultatif|Optional|Opcional|Opcional|Необязательно|İsteğe bağlı|可选',
  verified:'Verified|Vérifié|Geprüft|Verificado|Verificado|Проверено|Doğrulandı|已验证',
  paused:'Paused|En pause|Pausiert|En pausa|Pausado|Приостановлено|Duraklatıldı|已暂停',
  missing:'Missing|Manquant|Fehlt|Falta|Ausente|Отсутствует|Eksik|缺失',
  different:'Version mismatch|Version différente|Abweichende Version|Versión diferente|Versão diferente|Другая версия|Farklı sürüm|版本不符',
  pinned:'Launcher version|Version du lanceur|Launcher-Version|Versión del lanzador|Versão do inicializador|Версия лаунчера|Başlatıcı sürümü|启动器指定版本',
  disabled:'Disabled|Désactivé|Deaktiviert|Desactivado|Desativado|Отключено|Devre dışı|已停用',
  extras:'Preview files need attention|Vérifie les fichiers d’aperçu|Vorschau prüfen|Revisa la vista previa|Verifique a prévia|Проверьте файлы предпросмотра|Önizleme dosyalarını denetle|请检查预览文件',
  assets:'Optional files need attention|Vérifie les fichiers facultatifs|Optionale Dateien prüfen|Revisa los archivos opcionales|Verifique os arquivos opcionais|Проверьте дополнительные файлы|İsteğe bağlı dosyaları denetle|请检查可选文件',
  duplicate:'Duplicate installation|Installation en double|Doppelte Installation|Instalación duplicada|Instalação duplicada|Повторная установка|Yinelenen kurulum|重复安装',
  keepOne:'Keep a single copy in the active mods folder, then scan again.|Garde une seule copie dans le dossier mods actif, puis relance la détection.|Nur eine Kopie im aktiven Mods-Ordner behalten und erneut suchen.|Deja una sola copia en la carpeta mods activa y vuelve a buscar.|Mantenha uma cópia na pasta mods ativa e verifique novamente.|Оставьте одну копию в активной папке mods и повторите проверку.|Etkin mods klasöründe tek kopya bırakıp tekrar tara.|在当前 mods 文件夹中只保留一份，然后重新扫描。',
  hook:'Mango Menu needs ViceHook to open. Repair before playing.|Sans ViceHook, Mango Menu ne s’ouvre pas. Répare avant de jouer.|Ohne ViceHook öffnet sich Mango Menu nicht. Vor dem Spielen reparieren.|Sin ViceHook no se abre Mango Menu. Repara antes de jugar.|Sem ViceHook o Mango Menu não abre. Repare antes de jogar.|Без ViceHook Mango Menu не откроется. Исправьте до запуска игры.|ViceHook olmadan Mango Menu açılmaz. Oynamadan önce onar.|缺少 ViceHook 时无法打开 Mango Menu。请先修复再启动游戏。',
  absent:'Install the missing files from the local package before playing.|Installe les fichiers manquants depuis le pack local avant de jouer.|Fehlende Dateien vor dem Spielen aus dem lokalen Paket installieren.|Instala los archivos que faltan del paquete local antes de jugar.|Instale os arquivos ausentes do pacote local antes de jogar.|До запуска игры установите недостающие файлы из локального пакета.|Oynamadan önce eksik dosyaları yerel paketten yükle.|请先从本地安装包补齐缺失的文件。',
  disabledHook:'ViceHook.dll.disabled was left in place. Check your mod profile before enabling it.|ViceHook.dll.disabled a été conservé. Vérifie ton profil de mods avant de le réactiver.|ViceHook.dll.disabled bleibt erhalten. Vor Aktivierung das Profil prüfen.|Se conservó ViceHook.dll.disabled. Revisa el perfil antes de activarlo.|ViceHook.dll.disabled foi preservado. Confira o perfil antes de ativar.|Файл ViceHook.dll.disabled сохранён. Проверьте профиль перед включением.|ViceHook.dll.disabled korundu. Etkinleştirmeden önce profili kontrol et.|已保留 ViceHook.dll.disabled。启用前请检查模组配置。',
  version:'Check the launcher requirements and use a matching pair from one release. Your files are unchanged.|Vérifie les exigences du lanceur. Utilise les deux fichiers de la même version. Tes fichiers sont intacts.|Launcher-Vorgaben prüfen und beide Dateien derselben Version verwenden. Keine Änderungen.|Revisa los requisitos del lanzador. Usa los dos archivos de la misma versión. No se modificó nada.|Confira os requisitos do inicializador. Use os dois arquivos da mesma versão. Nada foi alterado.|Проверьте требования лаунчера. Оба файла должны быть из одного выпуска. Изменений нет.|Başlatıcı gereksinimlerine bak. İki dosya da aynı sürümden olmalı. Dosyalar değiştirilmedi.|请检查启动器要求并使用同一版本的两个文件。未更改任何文件。',
  local:'3D previews may be limited. Close the app and extract the complete Mango Manager folder again.|Certains aperçus 3D peuvent manquer. Ferme l’application et extrais à nouveau tout le dossier Mango Manager.|3D-Vorschau eingeschränkt. App schließen und den ganzen Ordner Mango Manager erneut entpacken.|Se limitan las vistas 3D. Cierra la aplicación y extrae de nuevo toda la carpeta Mango Manager.|Prévias 3D limitadas. Feche o app e extraia a pasta Mango Manager completa novamente.|Предпросмотр 3D ограничен. Закройте приложение и заново распакуйте всю папку Mango Manager.|3B önizlemeler kısıtlı. Uygulamayı kapatıp Mango Manager klasörünün tamamını tekrar çıkar.|3D 预览可能受限。请关闭应用并重新解压整个 Mango Manager 文件夹。',
  partial:'Only the listed features may be affected. Other modules remain available.|Seules les fonctions indiquées peuvent être affectées. Les autres modules restent disponibles.|Nur die aufgeführten Funktionen sind betroffen. Andere Module bleiben verfügbar.|Solo afecta a las funciones indicadas. Los demás módulos siguen disponibles.|Apenas as funções listadas podem ser afetadas. Os outros módulos continuam disponíveis.|Проблема касается только указанных функций. Другие модули доступны.|Yalnızca listelenen özellikler etkilenebilir. Diğer modüller kullanılabilir.|只有列出的功能可能受影响。其他模块仍可使用。',
  fixOverlay:'Close the game and open MangoManager.exe in Windows to check the files.|Ferme le jeu puis ouvre MangoManager.exe sous Windows pour vérifier les fichiers.|Spiel schließen und MangoManager.exe unter Windows öffnen.|Cierra el juego y abre MangoManager.exe en Windows para revisar los archivos.|Feche o jogo e abra MangoManager.exe no Windows para verificar os arquivos.|Закройте игру и проверьте файлы в MangoManager.exe в Windows.|Oyunu kapatıp dosyaları Windows’ta MangoManager.exe ile denetle.|关闭游戏，在 Windows 中打开 MangoManager.exe 检查文件。',
  preview:'3D previews|Aperçus 3D|3D-Vorschau|Vistas 3D|Prévias 3D|3D-просмотр|3B önizlemeler|3D 预览',
  fitting:'Outfit previews|Aperçus des tenues|Outfit-Vorschau|Vista de atuendos|Prévia de roupas|Просмотр одежды|Kıyafet önizlemeleri|服装预览',
  cache:'Preview cache|Cache des aperçus|Vorschau-Cache|Caché de vistas|Cache de prévias|Кэш предпросмотра|Önizleme önbelleği|预览缓存'
 };
 const text=key=>copy[key].split('|')[Math.max(0,mangoLanguages().findIndex(x=>x.code===languageCode()))];
 const specs=[['ViceHook.dll','ViceHook'],['MangoMenu.asi','Mango Menu'],['MangoStage.dll','preview'],['MangoOutfit.exe','fitting'],
  ['MangoMenu/MangoPreviewCache.exe','cache'],['MangoMenu/characters/cj.msk','CJ'],['MangoMenu/mango_breaker.hlsl','Tsunami']];
 function inspect(a){
  const checks=specs.map(([file,key],i)=>({file,name:copy[key]?text(key):key,required:i<2,state:a?.dependencies?.[file]})).filter(x=>x.state);
  const bad=checks.filter(x=>['missing','different','disabled'].includes(x.state));
  const first=bad.find(x=>x.required&&x.state!=='missing')||bad[0];
  const fresh=a?.total>0&&a.total===a.missing;
  const local=bad.some(x=>x.file==='MangoStage.dll'||x.file==='MangoOutfit.exe');
  if(a?.duplicate)return {checks,bad,title:text('duplicate'),hint:text('keepOne')};
  if(!first)return {checks,bad,title:'',hint:''};
  const title=first.required&&!fresh?first.file+' · '+text(first.state):local?text('extras'):fresh?t('Ready to install'):text('assets');
  const hint=first.required?(first.state==='disabled'?text('disabledHook'):first.state==='different'?text('version'):
   first.name==='ViceHook'&&!fresh?text('hook'):text('absent')):local?text('local'):text('partial');
  return {checks,bad,title,hint};
 }
 function view(a,compact=false){
  if(!a || meta.stale)return '';
  const {checks,bad,title,hint}=inspect(a);
  if(!checks.length&&!a.duplicate)return '';
  const overlay=window.mangoOverlay;
  if(compact){
   if(!title)return '';
   return '<div class="depNote" role="status">'+icon('info')+'<div><strong>'+esc(title)+'</strong><p>'+esc(overlay?text('fixOverlay'):hint)+'</p></div>'+
     (overlay?'':btn('page:files',t('Installation'),'next','ghost'))+'</div>';
  }
  const fresh=a.total>0&&a.total===a.missing;
  const open=(bad.length>0&&!fresh)||!!a.duplicate;
  const repair=open&&!overlay&&!meta.running&&!meta.conflict&&a.canInstall;
  const action=repair?btn('review',t('Repair installation','Réparer l’installation'),'download','primary'):'';
  const row=x=>'<li class="'+(bad.includes(x)?'needsFile':'hasFile')+'"><i>'+icon(bad.includes(x)?'info':'check')+'</i>'+
   '<div><b>'+esc(x.name)+'</b><small>'+esc(x.file)+'</small></div><span>'+esc(text(x.state))+'</span></li>';
  const list=required=>'<section><h4>'+esc(text(required?'required':'optional'))+'</h4><ul>'+checks.filter(x=>x.required===required).map(row).join('')+'</ul></section>';
  return '<details class="depPanel'+(open?' attention':'')+'"'+(open?' open':'')+'><summary>'+icon(open?'info':'files')+'<b>'+esc(text('checks'))+
    '</b><span role="status">'+esc(title||text('verified'))+'</span>'+icon('down')+'</summary>'+
    (hint?'<div class="depAdvice"><p>'+esc(hint)+(a.duplicate?' <code>'+esc(a.duplicate)+'</code>':'')+'</p>'+action+'</div>':'')+
    '<div class="depRows">'+list(true)+list(false)+'</div></details>';
 }
 return {inspect,view};
})();
