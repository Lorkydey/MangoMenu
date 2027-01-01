using System;
using System.IO;
using System.Drawing;
using System.Threading.Tasks;
using System.Windows.Forms;
using Microsoft.Web.WebView2.Core;
internal sealed partial class MangoManager
{
    string root { get{return Directory.GetParent(Application.StartupPath).FullName;} }
    async Task Script(string js)
    {
        string result=await browser.CoreWebView2.ExecuteScriptAsync("(()=>{"+js+";return true})()");
        if(result!="true")throw new Exception("Test script failed: "+js);
        await Task.Delay(170);
    }
    // Installation flushes every file to disk and rescans the profile before reporting ready.
    const int InstallPolls = 900;
    async Task Check(string condition, int polls=150)
    {
        for(int i=0;i<polls;i++){
            if(await browser.CoreWebView2.ExecuteScriptAsync("!!("+condition+")")=="true")return;
            await Task.Delay(80);
        }
        throw new Exception("Check failed: "+condition);
    }
    async Task Shot(string title)
    {
        await Task.Delay(320);
        using(var file=File.Create(Path.Combine(root,title+".png")))
            await browser.CoreWebView2.CapturePreviewAsync(CoreWebView2CapturePreviewImageFormat.Png,file);
    }
    Task Press(string key){return Script("document.querySelector('[data-act=\""+key+"\"]').click()");}
    static void CheckOverlayFocus(){
        var focus=new OverlayFocus();
        if(focus.Update(0,true,false,false)!=OverlayFocus.Step.Activate ||
           focus.Update(120,true,false,false)!=OverlayFocus.Step.Wait ||
           focus.Update(440,true,false,false)!=OverlayFocus.Step.Activate ||
           focus.Update(500,false,true,false)!=OverlayFocus.Step.Wait ||
           focus.Update(1600,true,false,false)!=OverlayFocus.Step.Activate ||
           focus.Update(2080,true,false,true)!=OverlayFocus.Step.Activate ||
           focus.Update(2100,false,true,true)!=OverlayFocus.Step.Wait ||
           focus.Update(2400,true,false,true)!=OverlayFocus.Step.Wait ||
           focus.Update(2500,false,false,true)!=OverlayFocus.Step.Wait ||
           focus.Update(3700,true,false,true)!=OverlayFocus.Step.Wait ||
           focus.Update(4160,true,false,true)!=OverlayFocus.Step.Dismiss)
            throw new Exception("Manager startup or return to game failed");
        focus=new OverlayFocus();
        if(focus.Update(0,false,false,false)!=OverlayFocus.Step.Wait ||
           focus.Update(5100,false,false,true)!=OverlayFocus.Step.Wait ||
           focus.Update(5500,true,false,true)!=OverlayFocus.Step.Activate ||
           focus.Update(9550,true,false,true)!=OverlayFocus.Step.Failed)
            throw new Exception("Manager must never activate over another application");
    }
    async Task TestDeleteCreation()
    {
        if(!File.Exists(Path.Combine(root,"qa-only")) || !Paths.Equals(Path.Combine(root,@"mods\MangoMenu"),data))
            throw new Exception("Test target mismatch");
        string file = Path.Combine(data,"loadouts.txt");
        const string survivor = "# Mango\nKeep me|D1882243|D1882243|D1882243:7BFD7EB5\n";
        File.WriteAllText(file,survivor+"TESTLOADOUT|4969611C|4969611C|4969611C:-\n");
        await Press("page:workshop");
        await Press("tab:mine");
        await Press("refresh");
        await Check("saves?.some(x=>x.pack.title==='TESTLOADOUT' && x.ticket)");
        await Script("window.deleteKey=saves.find(x=>x.pack.title==='TESTLOADOUT').key");
        await Script("document.querySelector('[data-act=\"deleteSaved:'+deleteKey+'\"]').click()");
        await Check("modal.open && document.activeElement.dataset.act==='dismiss'");
        await Script("$('.deleteSave [data-act=dismiss]').click()");
        if(!File.ReadAllText(file).Contains("TESTLOADOUT"))throw new Exception("Cancel changed the save");
        await Press("openDesk:new");
        await Check("!!draft && !!$('#deskLayout')");
        await Press("section:saved");
        await Script("document.querySelector('[data-act=\"addSave:'+deleteKey+'\"]').click()");
        await Check("draftCount()===1 && !!$('.savedSummary .pieceRow')");
        await Script("$('.savedSummary .pieceRow button').click()");
        await Check("!draftCount() && saves.some(x=>x.key===deleteKey)");
        await Script("document.querySelector('[data-act=\"addSave:'+deleteKey+'\"]').click()");
        await Script("document.querySelector('[data-act=\"addSave:'+deleteKey+'\"]').dispatchEvent(new KeyboardEvent('keydown',{key:'Delete',bubbles:true}))");
        await Check("modal.open && $('.deletionTarget b').innerText==='TESTLOADOUT'");
        await Script("$('.deleteConfirm').click()");
        await Check("!modal.open && !saves.some(x=>x.key===deleteKey) && !draftCount() && !readLocal(draftStore()).some(x=>x.saved.includes(deleteKey))");
        await Script("studioCommand('deskUndo');studioCommand('deskRedo')");
        await Check("!draftCount() && !window.testFailure");
        if(File.ReadAllText(file)!=survivor)throw new Exception("Wrong loadout removed");
    }
    async Task Smoke()
    {
        Exception failure=null;
        try{
            if(!File.Exists(Path.Combine(root,"qa-only")))throw new Exception("No test marker");
            CheckOverlayFocus();
            Location=new Point(-16000,-16000);
            await Check("page==='files' && meta.audit?.canInstall && !meta.ready && !meta.running");
            if(!Paths.Equals(Path.Combine(root,"mods"),selected.mods))throw new Exception("Test target mismatch");
            if(!signature.IsLoadCompleted)throw new Exception("Missing startup sound");
            await Script("if(opening.hidden)startIntro(true)");
            await Check("opening.classList.contains('go')");
            await Task.Delay(1050);
            await Shot("intro");
            await Check("opening.hidden");
            await Check("meta.audit.dependencies['ViceHook.dll']==='missing' && !!$('.depPanel') && !$('.depPanel').open");
            await Shot("fresh");
            await Check("!$('#nav button') && !!$('.settingsHome') && !!$('#actions [aria-current]')");
            await Press("settingsHome");
            await Check("page==='settings' && !!$('.installEntry') && !$('#nav button') && document.activeElement===document.querySelector('.installEntry')");
            await Press("page:files");
            await Check("page==='files' && !!$('.settingsHome') && document.activeElement===document.querySelector('.settingsHome')");
            await Press("review");
            await Check("modal.open");
            await Press("dismiss");
            if(File.Exists(Path.Combine(root,@"mods\MangoMenu.asi")))throw new Exception("Cancel wrote files");
            await Press("review");
            await Press("setup:"+generation);
            await Check("meta.ready && !meta.audit.missing && !meta.audit.conflicts && !meta.audit.preserved", InstallPolls);
            await Check("$('.depPanel') && !$('.depPanel').open && document.querySelectorAll('.depRows .hasFile').length===7");
            await Shot("installed");
            // Inject failures only in the isolated QA installation.
            string qaHook=Path.Combine(root,@"mods\ViceHook.dll");
            File.Delete(qaHook);
            await Press("scan");
            await Check("!meta.ready && meta.audit.dependencies['ViceHook.dll']==='missing' && $('.depPanel').open && $('.depPanel summary').textContent.includes('ViceHook.dll') && !!$('.depAdvice [data-act=review]')");
            await Check("!$('#toast').classList.contains('show') && $('.depAdvice [data-act=review]').getBoundingClientRect().bottom<=innerHeight");
            await Shot("missing-hook");
            await Press("review");
            await Press("setup:"+generation);
            await Check("meta.ready && !meta.audit.missing && meta.audit.dependencies['ViceHook.dll']==='verified'", InstallPolls);
            string qaDecoder=Path.Combine(Application.StartupPath,"MangoOutfit.exe");
            File.Move(qaDecoder,qaDecoder+".fixture");
            try{
                await Press("scan");
                await Check("meta.ready && meta.audit.dependencies['MangoOutfit.exe']==='missing' && $('.depPanel').open && !$('.depAdvice [data-act=review]')");
                if(StageAssets.PreviewStatus("MangoOutfit.exe")!="missing")throw new Exception("Missing outfit renderer was allowed.");
                File.WriteAllText(qaDecoder,"corrupt fixture");
                if(StageAssets.PreviewStatus("MangoOutfit.exe")!="different")throw new Exception("Invalid outfit renderer was allowed.");
            }finally{
                if(File.Exists(qaDecoder))File.Delete(qaDecoder);
                File.Move(qaDecoder+".fixture",qaDecoder);
            }
            await Press("scan");
            await Check("meta.ready && meta.audit.dependencies['MangoOutfit.exe']==='verified' && !$('.depPanel').open");
            await Check("document.querySelectorAll('#nav button').length===3 && !!$('#nav [data-act$=mods]') && !$('#nav [data-act*=files]')");
            await Script("document.dispatchEvent(new KeyboardEvent('keydown',{key:'Escape',bubbles:true,cancelable:true}))");
            await Check("page==='settings' && $('.installHealth').textContent===t('Installed') && !!$('#actions [aria-current]')");
            await Press("menuLayout");
            await Check("$('#layoutEditor').open && Array.from(document.querySelectorAll('#layoutEditor [data-category-id]'),row=>row.dataset.categoryId).join(',')==='player,vehicles,weapons,appearance,world,fun,quick,manager,settings'");
            await Check("$('#layoutEditor').scrollWidth <= $('#layoutEditor').clientWidth && !!$('#layoutEditor [data-item-id=heal]')");
            await Check("Array.from(document.querySelectorAll('#layoutItems > li'),row=>row.dataset.sectionId||row.dataset.itemId).slice(0,5).join(',')==='god,fly,heal,police,money'");
            await Shot("menu-layout");
            await Script("$('#layoutItems [data-section-id=police] [data-layout=section]').click()");
            await Check("!!$('#layoutItems [data-section-id=police] [data-item-id=lose]')");
            await Script("$('#layoutItems [data-section-id=police] [data-layout=sectionVisibility]').click()");
            await Check("!!$('#layoutItems [data-section-id=police].ml-hidden') && !$('#layoutItems [data-section-id=money].ml-hidden')");
            await Script("$('#layoutItems [data-section-id=police] [data-layout=sectionVisibility]').click();$('#layoutSearch').value=$('#layoutItems [data-section-id=money] [data-layout=section] span:nth-child(2)').textContent;$('#layoutSearch').dispatchEvent(new Event('input',{bubbles:true}))");
            await Check("!!$('#layoutItems [data-section-id=money] [data-item-id=addcash]') && !$('#layoutItems [data-section-id=police]')");
            await Script("$('#layoutSearch').value='';$('#layoutSearch').dispatchEvent(new Event('input',{bubbles:true}))");
            await Script("$('#layoutEditor [data-layout=new]').click()");
            await Script("$('#layoutName').value='Night shift';$('#layoutName').dispatchEvent(new Event('input',{bubbles:true}))");
            await Script("for (let key of ['repair','heal','lose','ammo']) $('#layoutEditor [data-item-id='+key+'] [data-layout=item]').click()");
            await Check("$('#layoutCount').textContent.includes('4 / 30')");
            await Script("$('#layoutEditor [data-layout=save]').click()");
            await Check("$('#layoutEditor').getAttribute('aria-busy')==='false' && $('#layoutEditor [data-layout=save]').disabled");
            var layoutFile=Path.Combine(data,"layout.mango");
            if(!File.ReadAllText(layoutFile).Contains("custom1=Night shift\trepair,heal,lose,ammo"))throw new Exception("Custom menu was not saved.");
            if(!File.ReadAllText(layoutFile).Contains("order=player,police,money,custom1,vehicles,weapons,appearance,world,fun,quick,manager,settings\n"))throw new Exception("Child pages did not survive the layout round trip.");
            await Script("$('#layoutEditor [data-layout=close]').click()");
            await Press("menuLayout");
            await Check("$('#layoutEditor [data-category-id=custom1]')?.textContent.includes('Night shift')");
            await Script("$('#layoutEditor [data-category-id=custom1] [data-layout=select]').click()");
            await Shot("custom-category");
            await Script("$('#layoutEditor [data-layout=close]').click()");
            await Press("page:files");
            string marker=Path.Combine(data,"settings.ini");
            File.WriteAllText(marker,"QA = preserve");
            File.Delete(Path.Combine(data,"banner.png"));
            await Press("scan");
            await Check("meta.audit.missing===1");
            await Check("getComputedStyle($('.filemeter i.missing')).marginTop==='0px' && getComputedStyle($('.filemeter i.missing')).backgroundColor!=='rgba(0, 0, 0, 0)'");
            await Shot("repair");
            await Press("review");
            await Press("setup:"+generation);
            await Check("meta.audit.missing===0 && meta.ready && !meta.stale", InstallPolls);
            if(File.ReadAllText(marker)!="QA = preserve")throw new Exception("Settings overwritten");
            await Press("pauseCore");await Press("doPark");await Check("meta.audit.parked");await Shot("paused");
            await Press("page:settings");await Check("$('.installHealth').textContent===t('Disabled')");await Press("page:files");
            await Press("pauseCore");await Press("doPark");await Check("!meta.audit.parked && meta.ready");
            await Press("page:library");
            await Check("document.querySelectorAll('.tile').length===10 && !state.warning && meta.ready");
            await Check("state.modules.length===10 && !enabled(7) && !('profiles' in state) && !$('#profile') && !$('#nav [data-act*=profiles]')");
            await Script("localStorage.lang='en';fr=false;render()");
            await Task.Delay(530);
            await Shot("library");
            await Check("[...document.images].every(x=>x.complete&&x.naturalWidth>0)");
            await Check("!document.querySelector('[data-act=launch]') && !meta.running");
            await Script("window.lastCard=$('[data-module=\"0\"]');window.wheelCard=$('[data-module=\"7\"]');$('#filter').click()");
            await Check("$('#mango-options')?.dataset.owner==='filter' && document.querySelectorAll('#mango-options [role=option]').length===3");
            await Shot("filter-options");
            await Script("$('#filter').dispatchEvent(new KeyboardEvent('keydown',{key:'Escape',bubbles:true,cancelable:true}))");
            await Check("!$('#mango-options')");
            await Press("smartSearchOpen");
            await Check("!!$('#smartQuery') && !!$('#smartList button')");
            await Script("const x=$('#smartQuery');x.value='heal';x.dispatchEvent(new Event('input'))");
            await Check("$('#smartList strong')?.textContent==='Heal'");
            await Press("smartPick:0");
            await Check("!!$('#layoutSearch')?.value");
            await Script("$('#layoutEditor').close()");
            await Press("controllerOpen");
            await Check("!!$('#controllerKey0') && !!$('#controllerB11')");
            await Press("dismiss");
            await Press("detail:0");
            await Check("!!$('#nextbotStudio:not([inert])') && !!$('#nextbotName')");
            await Press("dismiss");
            await Script("window.queryY=$('#query').getBoundingClientRect().top");
            await Press("moduleCategory:fun");
            await Check("lastCard.isConnected && !lastCard.inert && lastCard===$('[data-module=\"0\"]')");
            await Check("document.querySelectorAll('.tile').length===5 && !!$('.mod9') && !!$('.mod0') && !!$('.mod2') && !!$('.mod3') && !!$('.mod5')");
            await Shot("category-fun");
            await Press("moduleCategory:player");
            await Check("document.querySelectorAll('.tile').length===3 && !!$('.mod8') && !!$('.mod4') && !!$('.mod6')");
            await Press("moduleCategory:utility");
            await Check("document.querySelectorAll('.tile').length===2 && !!$('.mod1') && !!$('.mod7')");
            await Shot("category-utility");
            await Script("const x=$('#filter');x.value=2;x.dispatchEvent(new Event('change',{bubbles:true}))");
            await Check("moduleCategory==='utility' && document.querySelectorAll('.tile').length===1 && !!$('.mod7') && $('.moduleCategories [aria-pressed=true] span').textContent==='1'");
            await Script("const x=$('#query');x.value='next';x.dispatchEvent(new Event('input',{bubbles:true}))");
            await Check("!!$('.empty') && $('.moduleCategories button span').textContent==='0' && Math.abs($('#query').getBoundingClientRect().top-queryY)<2");
            await Press("clear");await Check("moduleCategory==='all' && document.querySelectorAll('.tile').length===10 && !!$('.feature:not([hidden])')");
            await Press("moduleCategory:utility");
            await Press("detail:1");
            await Check("modal.open && activeId===1");
            await Check("!!$('.moduleHero .modulePower[data-act=\"toggle:1\"]') && !$('.moduleSheet .between') && !$('.moduleSheet [data-act^=\"copy:\"]')");
            await Check("$('.moduleSheet') && $('.tryModule').textContent.length>15 && !$('.tile .info svg')");
            await Shot("detail");
            await Press("dismiss");await Press("moduleCategory:all");
            await Script("for(const id of ['fun','player','utility','fun','all'])document.querySelector('[data-category='+id+']').click()");
            await Check("lastCard.isConnected && wheelCard.isConnected && !$('#cards [inert]') && [...document.querySelectorAll('.tile')].map(n=>n.dataset.module).join()==='0,1,2,3,4,5,6,7,8,9'");

            await Press("toggle:6");await Check("!enabled(6)");await Press("toggle:6");await Check("enabled(6)");
            await Check("$('.total').textContent==='7 / 10' && $('.tile:has(.mod7) .toggle').ariaChecked==='false' && $('.mod7 .wheelPoster')");
            await Press("toggle:7");
            await Check("enabled(7) && $('.total').textContent==='8 / 10' && $('.tile:has(.mod7) .toggle').ariaChecked==='true'");
            await Press("detail:7");
            await Check("modal.open && activeId===7 && $('#modalName').textContent==='Favorites Wheel' && $('#modal .path').textContent==='F11 → Mango Manager → Favorites Wheel'");
            await Shot("wheel");
            await Script("modal.querySelector('[data-act=\"toggle:7\"]').click()");
            await Check("!modal.open && !enabled(7) && $('.tile:has(.mod7) .toggle').ariaChecked==='false'");
            if(ReleaseUrl("v"+version)!="https://github.com/Lorkydey/MangoMenu/releases/tag/v"+version ||
               ReleaseUrl("v1.2.3/../../other")!=ReleaseUrl(null))throw new Exception("Release URL test failed");
            if(version=="1.1.0-beta.29"){
                await Check("!$('.feature [data-act^=toggle]') && $('.feature').textContent.includes(meta.version) && $('.feature p').textContent.includes('Mango Manager')");
                await Press("releaseNotes");await Check("modal.open && modal.querySelectorAll('.change').length===5 && modal.querySelector('.change h3').textContent==='Mango Manager' && modal.querySelector('.change p').textContent.includes('MangoManager.exe')");
                if(AssemblyFile.GetManifestResourceInfo(TrailerName)==null)
                    await Check("!modal.querySelector('[data-act=trailer]') && $('.feature .primary').dataset.act==='releaseNotes'");
                await Shot("release");await Press("dismiss");
                if(AssemblyFile.GetManifestResourceInfo(TrailerName)!=null){
                    await Script("document.addEventListener('error',e=>{if(e.target instanceof HTMLVideoElement)window.qaVideoError=e.target.error?.message},true);document.addEventListener('play',e=>e.target.muted=true,{capture:true,once:true})");
                    await Script("$('.feature .filmCover').click()");
                    await Check("modal.open && playing?.element.currentTime>.08 && !playing.element.paused && playing.element.duration>58");
                    await Script("playing.element.currentTime=14.3");
                    await Check("playing.element.currentTime>=14 && playing.element.readyState>=2 && !playing.element.seeking");
                    await Shot("trailer");
                    await Script("window.previousFilm=playing.element;modal.close()");
                    await Check("!playing && previousFilm.paused && !previousFilm.hasAttribute('src')");
                    await Script("document.addEventListener('play',e=>e.target.muted=true,{capture:true,once:true});$('.feature .primary').click();dismiss()");
                    await Check("!playing && !modal.open");
                }else await Check("!$('.feature [data-act=trailer]')");
                await Script("localStorage.releaseTag='v1.1.0-beta.30';localStorage.releaseHeadline='New <img> edition';updateBanner(localStorage.releaseTag)");
                await Check("!$('.feature [data-act=trailer]') && $('.feature p').textContent==='New <img> edition' && $('.feature .primary').dataset.act==='release:v1.1.0-beta.30'");
                await Script("localStorage.releaseTag='v'+meta.version;localStorage.releaseHeadline='';updateBanner(localStorage.releaseTag)");
            }
            await Press("page:workshop");
            await Check("!!desk && studioTab==='templates' && document.querySelectorAll('.templateCard.look').length===7 && document.querySelectorAll('.templateCard.guns').length===4 && document.querySelectorAll('.templateCard.car').length===60");
            await Check("!!window.workshopMotion");
            if(File.Exists(Path.Combine(Application.StartupPath,"MangoOutfit.exe"))){
                await Check("document.querySelectorAll('.templateCard.look .lookStrip.rendered canvas').length>=8 && [...document.querySelectorAll('.lookStrip canvas')].every(c=>c.getContext('2d').getImageData(165,160,1,1).data[3]>0)");
            }
            await Shot("templates");
            await Script("$('.templateCard.look').scrollIntoView({block:'start'})");
            await Check("document.querySelectorAll('.templateCard.look .lookStrip.rendered canvas').length===14");
            await Shot("looks");
            await Press("kindFilter:3");await Check("!$('.templateCard.look')&&!!$('.templateCard.guns')");await Press("kindFilter:0");
            await Press("openDesk:look-vacation");await Check("draftCount()===0 && findKit('look').id==='vacation' && draft.clothes.length===4 && rig.id==='Jason' && $('#stage')?.dataset.state==='ready'");
            bool fitted=File.Exists(Path.Combine(Application.StartupPath,"MangoOutfit.exe"));
            if(fitted)await Check("rig.mesh.fitted");
            await Shot("vacation");
            if(fitted){
                await Press("fold:studio");
                await Check("!$('[data-act=stageWalk]') && !$('[data-act=\"fitView:walk\"]') && !!$('[data-act=\"fitView:idle\"]')");
                await Press("fitView:models");
                await Check("desk.models.length===2164 && !!$('#modelList button')");
                await Script("const x=$('#modelSearch');x.value='cs_cal';x.dispatchEvent(new Event('input',{bubbles:true}))");
                await Press("fitDonor:cs_cal");await Press("fitStep:prev");
                await Check("$('#modelNumber').textContent==='45 / 45' && !$('[data-act=fitPreview]')");
                await Press("fitView:");await Press("fitView:mood");await Press("fitOption:1");
                await Check("document.querySelectorAll('[data-emotion] canvas').length===5 && rig.face[0]>.6");
                await Press("setScene:3");await Press("compareLook");
                await Check("rig.compare?.enabled && !!$('.previousLook') && rig.scene===3");
                await Shot("studio-face");
                await Press("compareLook");await Press("setScene:0");await Press("fitReset");await Press("fold:wear");
            }
            if(fitted){
                await Script("window.startTiles=performance.now()");
                await Press("chooseGroup:Tops");
                await Check("!!$('#garmentType') && types.includes('T-shirts') && types.includes('Hoodies') && document.querySelectorAll('.garment.rendered').length>=6");
                await Script("window.firstPage=performance.now()-startTiles");
                await Shot("tops");
                await Script("pickSubtype(types.indexOf('Hoodies')+1)");
                await Check("subtype==='Hoodies' && [...document.querySelectorAll('.pick')].every(x=>findClothes(x.dataset.act.split(':')[1]).subgroup==='Hoodies') && document.querySelectorAll('.garment.rendered').length>=6");
                await Shot("hoodies");
                await Script("const x=document.querySelectorAll('.pick')[2];window.t0=performance.now();x.click()");
                await Check("$('#stage').dataset.state==='ready' && !!$('.clothingCard[aria-pressed=true]')");
                await Script("window.swapMs=performance.now()-t0");
                await Shot("fitting");
                await Script("pickSubtype(0);const x=$('#itemSearch');x.value='247';x.dispatchEvent(new Event('input',{bubbles:true}))");
                await Check("!!$('.clothingCard') && !!$('.garment.rendered')");
                await Press("fold:wear");
                await Script("portraits.clear();window.oldDisk=artMetrics.disk");await Press("chooseGroup:Tops");
                await Check("artMetrics.disk>oldDisk && !!$('.garment.rendered')");await Press("fold:wear");
                await Script("const x=$('#kit');x.value='vacation';x.dispatchEvent(new Event('change',{bubbles:true}))");
                await Check("$('#stage').dataset.state==='ready' && artMetrics.instant>0 && draftCount()===0");
                File.WriteAllText(Path.Combine(root,"tiles.txt"),await browser.CoreWebView2.ExecuteScriptAsync("JSON.stringify({artMetrics,firstPage,swapMs})"));
            }
            await Press("who:Lucia");await Check("draft.clothes.every(x=>findKit('look').lucia.includes(x)) && rig.id==='Lucia' && $('#stage')?.dataset.state==='ready'");
            if(fitted)await Check("rig.mesh.fitted");
            await Shot("vacation-lucia");
            await Press("fold:beauty");await Check("!!$('[data-act=\"chooseGroup:Makeup\"]')");await Shot("salon");
            await Press("chooseGroup:Hairstyles");await Check("deskGroup==='Hairstyles'&&!!$('.pick')");
            await Script("deskClick('piece','FBE074E4')");await Check("draft.clothes.includes('FBE074E4')&&!basket.clothes.includes('FBE074E4') && $('#stage').dataset.state==='ready'");
            if(fitted){
                await Check("(()=>{const s={mesh:{}};hairLag(s,1,0);let peak=0;for(let i=1;i<=180;i++){const lag=hairLag(s,1+i*16,i<16?i*.08:1.2);if(!(Math.abs(lag)<1))return false;peak=Math.max(peak,Math.abs(lag))}return peak>.25&&Math.abs(s.sway.x)<.001&&hairLag(s,5000,44)===0})()");
            }
            await Shot("hair");await Script("deskClick('piece','FBE074E4')");await Press("fold:beauty");await Press("fold:wear");
            await Press("cycleNext:kit");await Check("$('#kit').value==='night-ride'");
            await Press("undoKit");await Check("$('#kit').value==='vacation' && draft.who==='Lucia'");
            if(fitted){
                await Script("deskClick('piece','EE8FED89')");
                await Check("draft.clothes.includes('EE8FED89') && $('#stage')?.dataset.state==='ready' && rig.mesh.fitted");
                await Press("inspectLook:Tops");await Check("rig.zoom>2 && rig.tracking==='Tops' && !rig.move");
                await Press("sizeStage");await Shot("shirt-lucia");await Press("sizeStage");await Press("pose");
            }
            await Press("tab:templates");await Press("openDesk:guns-assault");
            await Check("$('#kit').value==='assault' && gunSet.entries.length>1 && draftCount()===0");
            await Shot("assault");await Press("includeSet");await Check("!gunSet&&basket.weapons.length>1&&draftCount()===1");
            await Press("tab:templates");
            await Press("openDesk:car-tempesta_015C91B5");
            await Check("draft.car==='tempesta' && $('#variant').value==='015C91B5' && !draft.black && rig.car && $('#stage')?.dataset.state==='ready'");
            await Check("!basket.car && basket.weapons.length>1 && draftCount()===1");
            await Check("!!$('#inventory .cutout.loaded')");await Shot("variant");
            await Script("window.otherTile=$('#inventory .pick:not(.focused)')");
            await Press("carOption:black");await Check("draft.black && !draft.variant");
            await Check("window.otherTile?.isConnected && window.otherTile===$('#inventory .pick:not(.focused)')");
            await Script("for(const section of ['guns','saved','car'])deskClick('section',section)");
            await Check("deskSection==='car' && draft.black && !basket.car && !document.querySelector('.flowInk,.flowReceipt,.flowDigit')");
            await Press("carOption:tint");await Press("cycleNext:tintLevel");await Check("draft.tintLevel===2");
            await Press("dropCar");await Check("!draft.car && !draft.tint && !draft.tintLevel && !draft.variant && !draft.black");
            await Script("deskClick('pickCar','emerus')");await Check("rig.id==='emerus'&&$('#stage').dataset.state==='ready'");
            await Press("garageColor:FF434A");await Check("draft.paintColor==='FF434A'&&!basket.car");await Shot("emerus");
            await Press("garageTab:body");await Press("garageOpen:diffuser");await Press("garageMod:DD92B772");
            await Check("draft.carParts.includes('DD92B772')");await Shot("bodykit");
            await Press("deskUndo");
            await Check("draft.car==='emerus' && draft.paintColor==='FF434A' && !draft.carParts.length && !basket.car");
            await Press("deskRedo");
            await Check("draft.carParts.join()==='DD92B772' && draft.paintColor==='FF434A' && !basket.car");
            await Press("garageTab:wheels");await Press("garageOpen:wheel");await Press("garageMod:143472DB");
            await Check("draft.carParts.includes('143472DB') && draft.carParts.length===2 && !basket.car");await Check("!rig.move && rig.tracking==='wheel' && rig.shiftY<0");await Shot("wheels");
            await Press("askPreset");await Script("$('#presetTitle').value='Redline'");await Press("saveSingle");
            await Check("!!importItem && localPresets().some(x=>x.kind==='car'&&x.car==='emerus'&&x.paintColor==='FF434A'&&x.carParts.includes('143472DB')&&x.carParts.includes('DD92B772')) && !basket.car");await Press("dismiss");
            await Press("dropCar");await Check("!draft.car&&!draft.carParts.length&&!draft.paintColor");
            await Script("editPersonal(localPresets().find(p=>p.title==='Redline').key)");
            await Check("draft.car==='emerus' && draft.paintColor==='FF434A' && draft.carParts.length===2 && !basket.car");
            await Press("dropCar");
            await Press("tab:templates");
            await Script("window.mangoActor='Lucia';startPack('robbery')");
            await Check("draft.who==='Lucia' && basket.who==='Lucia' && draft.clothes.join()==desk.looks.lucia.join()");
            await Script("delete window.mangoActor");
            await Press("openDesk:robbery");
            await Check("!!desk && !!draft && draftCount()===3 && draft.clothes.length===7 && draft.weapons.length===2 && draft.black && draft.tint && draft.car==='tempesta'");
            await Check("$('#inventory .pick').getBoundingClientRect().height>110 && $('#inventory').scrollHeight>$('#inventory').clientHeight");
            await Check("$('#stage')?.dataset.state==='ready' && rig.mesh?.count && rig.nodes.length>0");
            await Check("!!$('#inventory .cutout.loaded')");await Shot("pack");
            await Press("sizeStage");await Check("rig.expanded");await Shot("inspect");
            await Script("rig.canvas.dispatchEvent(new WheelEvent('wheel',{deltaY:-90}))");
            await Check("rig.zoom>1");await Press("pose");await Press("sizeStage");
            await Script("const x=$('#itemGroup');x.value='1';x.dispatchEvent(new Event('change',{bubbles:true}))");
            await Check("deskGroup && $('#itemGroup').parentElement.querySelector('strong').textContent===groupLabel(deskGroup)");
            await Press("section:look");
            await Check("rig.id==='Jason' && $('#stage')?.dataset.state==='ready'");await Shot("jason");
            await Check("$('.studioCamera')?.children.length===4 && !!$('#deskHistory') && $('.deskHead .shelfTabs').textContent.includes(studioWord('name'))");
            await Press("studioFrame:face");await Check("rig.tracking==='Hairstyles'");
            await Press("studioFrame:shoes");await Check("rig.tracking==='Shoes'");
            await Press("studioFrame:full");await Check("!rig.tracking");
            await Script("window.qaLookInPack=basket.clothes.join()");
            await Press("smartOpen");await Press("smartStyle:stealth");
            await Check("!!$('.smartStyles [data-act=\\\"smartStyle:stealth\\\"][aria-pressed=true]')");
            await Press("smartRoll");
            await Check("draft.clothes.length>=3 && !lookNeeds().length && draft.clothes.every(findClothes)");
            await Script("window.qaFirstLook=draft.clothes.join();window.qaLockedTop=draft.clothes.map(findClothes).find(p=>p.group==='Tops').id");
            await Press("smartLock:Tops");
            await Check("!!$('.smartItems [data-act=\\\"smartLock:Tops\\\"][aria-pressed=true]')");
            await Press("smartRoll");
            await Check("draft.clothes.includes(window.qaLockedTop) && draft.clothes.join()!==window.qaFirstLook && !lookNeeds().length");
            await Check("rig.id==='Jason' && $('#stage')?.dataset.state==='ready'");await Shot("smart-outfit");
            await Script("window.qaSecondLook=draft.clothes.join()");
            await Script("$('.smartControls [data-act=smartKeep]').click()");
            await Check("!!$('[data-act=smartOpen]') && draft.clothes.join()===window.qaSecondLook && basket.clothes.join()===window.qaLookInPack");
            await Press("deskUndo");
            await Check("draft.clothes.join()===window.qaFirstLook && basket.clothes.join()===window.qaLookInPack");
            await Press("deskRedo");
            await Check("draft.clothes.join()===window.qaSecondLook && basket.clothes.join()===window.qaLookInPack && !lookNeeds().length");
            await Script("document.body.dispatchEvent(new KeyboardEvent('keydown',{key:'z',ctrlKey:true,bubbles:true}))");
            await Check("draft.clothes.join()===window.qaFirstLook");
            await Script("document.body.dispatchEvent(new KeyboardEvent('keydown',{key:'y',ctrlKey:true,bubbles:true}))");
            await Check("draft.clothes.join()===window.qaSecondLook");
            await Press("clearLook");await Check("!draft.clothes.length && $('#stage')?.dataset.state==='ready' && rig.mesh.count>0");
            await Check("document.querySelectorAll('#deskLayout .typeRow.needed [data-act^=chooseGroup] em').length===3 && lookNeeds().length===3");
            await Shot("requirements");
            await Press("sizeStage");await Shot("jason-base");
            await Script("stageMove({yaw:Math.PI/2},false)");await Shot("jason-side");
            await Press("pose");await Press("sizeStage");
            if(fitted){
                await Script("deskClick('piece','5A25A67E')");
                await Check("$('#stage').dataset.state==='ready' && rig.mesh.fitted && document.querySelectorAll('#deskLayout .typeRow.needed [data-act^=chooseGroup] em').length===2");
                await Check("lookNeeds().length===2 && !lookNeeds().includes('Tops')");
                await Press("chooseGroup:Shoes");await Check("deskGroup==='Shoes' && !!$('.clothingCard')");
                await Press("sizeStage");await Shot("shirt-jason");await Press("sizeStage");
                await Press("fold:wear");
            }
            await Script("const x=$('#kit');x.value='black';x.dispatchEvent(new Event('change',{bubbles:true}))");
            await Press("who:Lucia");
            await Check("draft.clothes.length===7 && draft.clothes.every(k=>desk.looks.lucia.includes(k))");
            await Check("rig.id==='Lucia' && $('#stage')?.dataset.state==='ready'");await Shot("clothes");
            await Press("clearLook");await Press("sizeStage");await Shot("lucia-base");
            await Script("stageMove({yaw:-Math.PI/2},false)");await Shot("lucia-side");
            await Press("pose");await Press("sizeStage");await Script("const x=$('#kit');x.value='black';x.dispatchEvent(new Event('change',{bubbles:true}))");
            await Press("addPreview");await Check("basket.who==='Lucia'");
            await Press("section:car");
            await Script("const x=$('#itemSearch');x.value='tempesta';x.dispatchEvent(new Event('input',{bubbles:true}))");
            await Check("rig.car && rig.mesh?.count>100000 && $('#stage').dataset.state==='ready'");await Shot("rides");
            await Press("inspectCar:side");await Check("!rig.move && rig.tracking==='side'");await Shot("car-side");
            await Press("inspectCar:rear");await Check("!rig.move && rig.tracking==='rear'");
            await Press("inspectCar:front");await Check("!rig.move && rig.tracking==='front'");await Shot("car-front");
            await Press("carOption:black");await Press("pose");await Shot("car-base");await Press("carOption:black");
            var normalSize=ClientSize;
            ClientSize=new Size(965,692);
            await Check("innerWidth<1100 && $('#deskLayout').scrollWidth<=$('#deskLayout').clientWidth");
            await Shot("compact");
            await Press("garageTab:performance");await Check("!!$('.garagePanel') && garagePage==='performance'");
            await Script("const p=byId(desk.cars.items,draft.car).upgrades[0];deskClick('garagePart',p.key)");
            await Check("draft.carParts.length===1 && !basket.carParts.length");
            await Shot("performance");await Press("garageTab:paint");
            await Script(@"for(const lang of mangoLanguages()){
                localStorage.lang=lang.code;fr=lang.code==='fr';render();
                if($('#content').scrollWidth>$('#content').clientWidth||$('#deskLayout').scrollWidth>$('#deskLayout').clientWidth)throw Error(lang.code);
            }localStorage.lang='en';fr=false;render()");
            await Script("deskClick('garagePart','stock-'+draft.carParts[0])");await Check("!draft.carParts.length && !basket.carParts.length");
            ClientSize=normalSize;
            await Press("carOption:tint"); await Check("!draft.tint"); await Press("carOption:tint");
            await Press("section:guns");
            await Press("packOverview");await Shot("overview");
            await Check("!$('[data-act=playDraft]')");
            await Script("window.mangoOverlay=true;overview()");
            await Check("!!$('[data-act=playDraft]') && !$('[data-act=playDraft]').disabled");
            await Shot("play-draft");await Press("previewDraft");
            await Check("modal.open && !!importItem && document.querySelectorAll('.buildRow').length===3");
            await Check("!!$('[data-act=equipKit]')");
            await Shot("bundle");await Script("delete window.mangoOverlay");await Press("ship:save");
            await Check("!modal.open");
            string robbery=File.ReadAllText(Path.Combine(root,"Robbery.mango"));
            foreach(string token in new[]{"format=MANGO2","691E2C3B","EE1562E6","A789560F","Lucia"})
                if(!robbery.Contains(token))throw new Exception("Pack export missing "+token);
            await Press("packOverview");await Press("previewDraft");await Check("modal.open && !!importItem");
            await Press("acceptPack");await Check("studioTab==='installed' && state.packs.filter(p=>p.installed).length===3");
            await Check("$('.rideArt .cutout.black') && state.packs.some(p=>p.installed&&p.primary==='9B877501')");
            if(Directory.GetFiles(Path.Combine(data,"Workshop"),"kit_*.kit").Length!=1)throw new Exception("Missing in-game kit");
            await Check("!!$('.installedKit') && installedKits().length===1");
            await Shot("splitpack");
            await Script("window.mangoOverlay=true;$('.installedKit').click()");
            await Check("!!$('[data-act^=equipInstalled]') && document.querySelectorAll('.buildRow').length===3");
            await Press("dismiss");await Script("delete window.mangoOverlay");
            for(int n=0;n<3;n++){
                string id=(await browser.CoreWebView2.ExecuteScriptAsync("state.packs.find(p=>p.installed).id")).Trim('"');
                await Press("remove:"+id); await Press("doRemove:"+id);
                await Check("state.packs.filter(p=>p.installed).length==="+(2-n));
            }
            await Check("!$('.installedKit') && !installedKits().length");
            await Press("openDesk");await Check("!!draft && draft.car==='tempesta'");await Press("openDesk:new");
            await Check("!draftCount() && draft.title===''");await Shot("blank");
            await Script("const x=$('#itemSearch');x.value='K17';x.dispatchEvent(new Event('input',{bubbles:true}))");
            await Press("chooseGun:5875B5DC");
            await Script("const x=[...document.querySelectorAll('select[data-gun]')].find(x=>[...x.options].some(o=>o.value==='A789560F'));x.value='A789560F';x.dispatchEvent(new Event('change',{bubbles:true}))");
            await Check("heldGun.parts[0]==='A789560F' && draftCount()===0 && draft.weapons.length===0");
            await Press("deskUndo");
            await Check("heldGun?.id==='5875B5DC' && !heldGun.parts.length && !draftCount() && !basket.weapons.length");
            await Press("deskRedo");
            await Check("heldGun?.id==='5875B5DC' && heldGun.parts.join()==='A789560F' && !draftCount() && !basket.weapons.length");
            await Press("askPreset");await Script("$('#presetFolder').value='Tactical'");await Press("saveSingle");await Check("localPresets().some(x=>x.folder==='Tactical'&&x.kind==='guns'&&x.weapons[0].parts[0]==='A789560F') && !draftCount() && !!importItem");await Shot("onegun");
            await Press("dismiss");await Press("addPreview");await Check("draftCount()===1&&basket.weapons[0].parts[0]==='A789560F'");
            await Check("$('#stage')?.dataset.state==='ready' && rig.mesh.anchors.some(a=>a.id==='A789560F')");await Shot("pistol");
            await Script("const x=$('select[data-gun]');document.querySelector('[data-act=\\\"cycleNext:'+x.id+'\\\"]').click()");
            await Check("$('#stage').dataset.state==='ready'");
            await Script("const x=$('.callout');x.click()");
            await Check("document.activeElement?.dataset?.gun==='5875B5DC'");
            await Shot("attachment");
            await Press("section:car");await Script("deskClick('pickCar','tempesta')");await Press("carOption:black");
            await Check("!basket.car && draft.black && draftCount()===1");await Press("askPreset");await Press("saveSingle");await Check("localPresets().some(x=>x.kind==='car'&&x.black)&& !basket.car");await Press("dismiss");
            await Press("section:look");await Script("const x=$('#kit');x.value='black';x.dispatchEvent(new Event('change',{bubbles:true}))");
            await Script("deskClick('piece','B54C9127')");await Check("draft.clothes.length===8 && !basket.clothes.length");await Press("askPreset");await Press("saveSingle");await Check("localPresets().some(x=>x.kind==='look'&&x.clothes.includes('B54C9127')) && !basket.clothes.length");await Press("dismiss");
            await Press("tab:installed");await Press("tab:templates");await Check("document.querySelectorAll('.personal').length>=3");await Shot("personal");
            await Script("const x=$('#folderFilter');x.value='1';x.dispatchEvent(new Event('change',{bubbles:true}))");
            await Check("document.querySelectorAll('.personal').length===1 && !$('.templateCard') && !!$('.personal button')");
            await Script("$('.personal button').click()");await Check("heldGun.parts.includes('A789560F') && draftCount()===1");
            await Press("tab:templates");await Script("const x=$('#folderFilter');x.value='0';x.dispatchEvent(new Event('change',{bubbles:true}))");
            await Press("tab:installed");await Check("studioTab==='installed' && !!$('#cards')");
            await Press("page:settings");
            await Press("backup");
            await Check("state.backups.length>0 && !$('#profile') && !$('.profile') && !$('#nav [data-act*=profiles]')");
            await Shot("module-backups");
            string backup=await browser.CoreWebView2.ExecuteScriptAsync("state.backups[0].id");
            // Simulate an existing installation with the legacy Story slot active.
            string managerPath=Path.Combine(data,"manager.ini");
            string prior=File.ReadAllText(managerPath);
            File.WriteAllText(managerPath,prior.Replace("Profile=0","Profile=1"));
            await Check("state.slot===1 && state.modules.every(v=>!v)");
            await Press("page:library");
            await Check("$('.total').textContent==='0 / 10' && !$('#profile') && !$('#nav [data-act*=profiles]')");
            await Task.Delay(580);
            await Shot("switches");
            await Press("toggle:0");
            await Check("enabled(0)");
            new MangoStore(data).SetModule(1,0,false);
            await Check("!enabled(0)");
            await Script("const x=document.querySelector('#query');x.value='next';x.dispatchEvent(new Event('input',{bubbles:true}))");
            await Check("document.querySelectorAll('.tile').length===1");
            await Press("page:settings");
            await Press("restore:"+backup.Trim('"'));
            await Press("doRestore:"+backup.Trim('"'));
            await Check("state.slot===1 && enabled(0)");
            File.WriteAllText(managerPath,prior);
            await Check("state.slot===0");
            string outfits=Path.Combine(data,"outfits.ini");
            const string look="player_story000_00|look:25,-000000AB,?000000FA,=C2896A70:00000000,=E088AD64:00000000,=402A97EB:00000000,=6E2A9DB7:00000000,=AA4393DC:00000000";
            File.WriteAllText(outfits,"slot.3="+look+"\nslot.3.name=Sunset Drive\n");
            File.WriteAllText(Path.Combine(data,"vehicle_favorites.ini"),"favorite.1=Ocean Blue|emerus|4A107770FE63D53A|00000000|00000000|-1.00|AB:1,CD:0|1,D\n");
            File.WriteAllText(Path.Combine(data,"loadouts.txt"),"Weekend|D1882243,5875B5DC,4969611C|D1882243|5875B5DC:1F1E807F,EF4D4D55;D1882243:7BFD7EB5;4969611C:-\n");
            await Press("page:workshop");
            await Press("tab:mine");
            await Check("state.packs.length>=6 && saves?.length===3 && !readError && document.querySelectorAll('.shareCard').length===3");
            await Shot("workshop");
            await Check("[...document.images].every(x=>x.complete&&x.naturalWidth>0)");
            await Check("saves.some(x=>x.pack.type==='guns' && x.pack.parts===3)");
            File.AppendAllText(outfits,"jason_1=CA00E972,live:000000AB,look:7,=000000AB:00000007\njason_1.name=Downtown\n");
            await Check("saves?.length===4");
            var untouched=File.ReadAllText(outfits);
            await Script("const x=$('#filter');x.value=1;x.dispatchEvent(new Event('change',{bubbles:true}))");
            await Check("document.querySelectorAll('.shareCard').length===2");
            string key=await browser.CoreWebView2.ExecuteScriptAsync("saves.find(x=>x.pack.title==='Sunset Drive').key");
            await Press("share:"+key.Trim('"'));
            await Check("modal.open && $('#packTitle').value==='Sunset Drive'");
            await Script("$('#packTitle').value='!|!'");
            await Press("savePack");
            await Check("modal.open && $('.packError').textContent.length>0");
            await Script("$('#packTitle').value='Ocean Night';$('#packCreator').value='Lorkydey';$('#packNote').value='For late nights in Vice City.'");
            await Press("copyPack");
            await Check("!modal.open");
            var shares=Directory.GetFiles(Path.Combine(root,"Shared"),"*.mango",SearchOption.AllDirectories);
            if(shares.Length!=1)throw new Exception("Missing share file");
            await Press("share:"+key.Trim('"'));
            await Check("$('#packCreator').value==='Lorkydey'");
            await Script("$('#packTitle').value='Ocean Night';$('#packNote').value='For late nights in Vice City.'");
            await Shot("share");
            await Press("savePack");
            await Check("!modal.open");
            string exported=File.ReadAllText(Path.Combine(root,"Ocean Night.mango"));
            if(exported!=File.ReadAllText(shares[0]) || !exported.Contains("look="+look+"\n")||!exported.Contains("author=Lorkydey\n")||exported.Contains("Downtown"))throw new Exception("Unexpected export");
            await Press("import");
            await Check("!!importItem && modal.open && $('#modalName').textContent==='Ocean Night'");
            await Check("document.querySelectorAll('.contents li').length===5 && $('.contents').textContent.includes('Baggy Cargos')");
            await Script("$('.contents summary').click()");
            await Shot("receive");
            await Press("dismiss");
            await Check("!state.packs.some(p=>p.title==='Ocean Night')");
            await Press("pastePack");
            await Check("!!importItem && modal.open");
            await Press("acceptPack");
            await Check("!modal.open && studioTab==='installed' && state.packs.some(p=>p.installed && p.title==='Ocean Night' && p.character==='Lucia')");
            string imported=await browser.CoreWebView2.ExecuteScriptAsync("state.packs.find(p=>p.title==='Ocean Night').id");
            await Press("import");
            await Check("modal.open && !document.querySelector('[data-act=acceptPack]')");
            await Press("dismiss");
            await Press("remove:"+imported.Trim('"'));
            await Press("doRemove:"+imported.Trim('"'));
            await Check("!state.packs.some(p=>p.title==='Ocean Night')");
            if(untouched!=File.ReadAllText(outfits))throw new Exception("Outfits changed");
            await Press("page:settings");
            await Press("introSound");
            await Press("introEnabled");
            await Check("localStorage.opening==='off' && localStorage.introSound==='off'");
            await Press("replay");
            await Check("!opening.hidden");
            await Script("$('#skipIntro').click()");
            await Check("opening.hidden");
            await Press("introSound");
            await Press("introEnabled");
            await Shot("settings");
            await Script(@"document.querySelector('[data-tone=mint]').click(); render()");
            await Check("document.documentElement.dataset.accent==='mint'&&localStorage.mangoAccent==='mint'&&$('.tone[aria-pressed=true]').dataset.tone==='mint'");
            await Script("if(!$('#motionSwitch').disabled) { $('#motionSwitch').click(); render(); }");
            await Check("document.documentElement.dataset.motion==='off' && reduced.matches && !motionOK() && $('#motionSwitch').ariaChecked==='false' && $('[data-act=introEnabled]').disabled && $('[data-act=introEnabled]').ariaChecked==='false' && localStorage.opening==='on'");
            await Shot("settings-mint");
            await Script(@"if(!$('#motionSwitch').disabled)$('#motionSwitch').click();
                document.querySelector('[data-tone=amber]').click();render()");
            await Check("document.documentElement.dataset.accent==='amber' && (matchMedia('(prefers-reduced-motion: reduce)').matches||motionOK() && !$('[data-act=introEnabled]').disabled && $('[data-act=introEnabled]').ariaChecked==='true')");
            await Script(@"for(const lang of mangoLanguages()){
                localStorage.lang=lang.code;fr=lang.code==='fr';render();
                if($('.installInfo strong').textContent!==t('Installation') || $('#nav [data-act*=files]') ||
                    $('#content').scrollWidth>$('#content').clientWidth)throw Error('Settings '+lang.code);
                $('.installEntry').click();
                if(page!=='files'||$('.settingsHome').ariaLabel!==t('Back to settings'))throw Error('Back '+lang.code);
                $('.settingsHome').click();
            }localStorage.lang='en';fr=false;render()");
            await Check("newer('v1.1.0-beta.30','1.1.0-beta.9')&&!newer('1.0.8','1.1.0')&&newer('1.1.0','1.1.0-rc.2') && mangoLanguages().length===8");
            await Script("for(const lang of mangoLanguages()){localStorage.lang=lang.code;fr=lang.code==='fr';render();if(document.documentElement.lang!==lang.code||document.body.textContent.includes('undefined'))throw Error(lang.code)}");
            await Script("const x=document.querySelector('#lang');x.value=mangoLanguages().findIndex(l=>l.code==='fr');x.dispatchEvent(new Event('change',{bubbles:true}))");
            await Press("page:library");
            Size=new Size(1024,710);
            await Script(@"for(const lang of mangoLanguages()){
                localStorage.lang=lang.code;fr=lang.code==='fr';render();
                const tile=$('.tile:has(.mod7)'),name=t('Favorites Wheel');
                if(document.querySelectorAll('.moduleCategories button').length!==4 ||
                   $('.moduleCategories').scrollWidth>$('.moduleCategories').clientWidth)throw Error('Categories '+lang.code);
                const columns=matchMedia('(max-width:930px)').matches?2:matchMedia('(max-width:1170px)').matches?3:
                    matchMedia('(min-width:1310px)').matches?5:4;
                const rowStart=1+Math.floor(7/columns)*columns;
                if(getComputedStyle($('#cards')).gridTemplateColumns.split(' ').length!==columns||
                   tile.querySelector('.details').ariaLabel!==name||tile.querySelector('.rowLabel').textContent!==name||
                   tile.querySelector('strong').textContent!==name||tile.querySelector('.toggle').ariaLabel!==name||
                   tile.offsetTop!==$('.tile:nth-child('+rowStart+')').offsetTop||$('#content').scrollWidth>$('#content').clientWidth)throw Error(lang.code);
            }localStorage.lang='fr';fr=true;render()");
            await Shot("small-fr");
            if(version=="1.1.0-beta.29"){
                await Press("releaseNotes");await Shot("release-fr");await Press("dismiss");
                await Script("for(const lang of ['en','de','es','pt','zh','ru','tr','fr']){localStorage.lang=lang;render();const area=$('.feature').getBoundingClientRect();for(const el of document.querySelectorAll('.feature .row button')){if(el.getBoundingClientRect().right>area.left+area.width*.72)throw Error(lang)}if($('#content').scrollWidth>$('#content').clientWidth)throw Error(lang)}");
            }
            await Check("document.documentElement.lang==='fr' && document.documentElement.scrollWidth<=innerWidth");
            await Press("page:workshop");
            await Press("tab:templates");await Check("document.querySelectorAll('.templateCard').length===71 && $('#content').scrollWidth<=$('#content').clientWidth");
            await Shot("templates-fr");
            await Press("browse:look");await Press("fold:beauty");await Check("$('#stage')?.dataset.state==='ready'");await Shot("salon-fr");
            await Press("tab:templates");
            await Press("tab:mine");
            await Check("saves?.length===4 && $('#content').scrollWidth<=$('#content').clientWidth");
            await Shot("studio-fr");
            await Script("const x=$('#query');x.value='cargos';x.dispatchEvent(new Event('input',{bubbles:true}))");
            await Check("document.querySelectorAll('.shareCard').length===1 && $('.shareCard h3').textContent==='Sunset Drive'");
            await Script("const x=$('#query');x.value='';x.dispatchEvent(new Event('input',{bubbles:true}))");
            await Press("share:"+key.Trim('"'));
            await Check("modal.open && $('#packCreator').value==='Lorkydey'");
            File.WriteAllText(outfits,untouched.Replace("Sunset Drive","New name"));
            await Press("copyPack");
            await Check("modal.open && $('.packError').textContent.length>0");
            await Press("dismiss");
            File.WriteAllText(outfits,untouched);
            await Press("page:settings");
            await Press("page:files");
            await Check("meta.ready && !meta.audit.missing && page==='files' && !$('#nav [data-act*=files]')");
            await Shot("files-fr");
            await Check("document.documentElement.scrollWidth<=innerWidth");
            await Check("meta.targets.length===2 && meta.selected===0");
            await Press("choose:1");
            await Check("meta.selected===1 && !meta.ready && meta.audit.canInstall");
            await Press("choose:0");
            await Check("meta.selected===0 && meta.ready && $('#busy').hidden");
            if(!Same(Remembered(),selected))throw new Exception("Saved target mismatch");
            await TestDeleteCreation();
            await Press("page:settings");
            await Press("page:files");
            File.WriteAllText(Path.Combine(root,@"mods\ViceHook.dll"),"QA conflict");
            await Press("scan");
            await Check("!meta.ready && meta.audit.conflicts>0 && !document.querySelector('[data-act=review]')");
            await Check("meta.audit.dependencies['ViceHook.dll']==='different' && $('.depPanel').open");
            await Shot("conflict");
            File.WriteAllText(Path.Combine(root,"test.txt"),"PASS WebView2 template catalog, outfit switching, attachment focus, car preview and customization, game detection, cancellation, installation, repair, conflict, preservation, live module switch sync, restore, packs, search, localization, intro and signature, Workshop live saves, export, clipboard files, review, import, duplicate prevention, CJ, validated pause and resume, WebGL 3D loadout rendering and attachment anchors, Jason and Lucia, 8 languages, release cards, comparisons and embedded media if supplied, Pack Studio, Robbery bundle, tint, character and suppressor editing");
        }catch(Exception e){failure=e;}
        if(failure!=null){
            var debug=await browser.CoreWebView2.ExecuteScriptAsync("JSON.stringify({page,ready:meta?.ready,parked:meta?.audit?.parked,run:meta?.running,version:meta?.generation,err:window.testFailure,video:window.qaVideoError||$('.cinema')?.dataset.failure,rig:rig.mesh?.count,stage:$('#stage')?.dataset.state,toast:$('#toast').textContent})");
            File.WriteAllText(Path.Combine(root,"test.txt"),debug+"\n"+failure.ToString());await Shot("failure");
        }
        Close();
    }
}
