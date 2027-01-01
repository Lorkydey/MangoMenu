using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;
using System.Collections.Generic;
using System.Diagnostics;
using System.Threading.Tasks;
using System.Security.Cryptography;

internal sealed partial class MangoManager
{
    readonly string version;
    string data;
    MangoStore store;
    MangoTarget selected;
    MangoInspection audit;
    List<MangoTarget> targets=new List<MangoTarget>();
    int generation;
    bool installing;
    string binding="",selectionError="";
    string[] plugins=new string[0];
    static string[] Plugins(MangoTarget t){
        if(!HasMods(t) || !Directory.Exists(t.mods))return new string[0];
        return Directory.EnumerateFiles(t.mods).Take(512)
            .Where(p=>Paths.Equals(Path.GetExtension(p),".asi")||Paths.Equals(Path.GetExtension(p),".dll"))
            .Where(p=>(File.GetAttributes(p)&FileAttributes.ReparsePoint)==0)
            .Select(p=>Path.GetFileName(p)).OrderBy(x=>x,Paths).ToArray();
    }
    static readonly StringComparer Paths=StringComparer.OrdinalIgnoreCase;

    static string SelectionPath {
        get {
#if MANAGER_TEST
            return Path.Combine(Application.StartupPath,"target.txt");
#else
            string key;
            using(var h=SHA256.Create()){
                key=BitConverter.ToString(h.ComputeHash(Encoding.UTF8.GetBytes(Application.StartupPath.ToUpperInvariant())),0,10).Replace("-","");
            }
            return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"MangoManager","install-"+key+".txt");
#endif
        }
    }
    static bool Same(MangoTarget a,MangoTarget b)
    {
        return a!=null && b!=null && Paths.Equals(a.game,b.game) && Paths.Equals(a.mods,b.mods);
    }
    static bool HasMods(MangoTarget t){return t!=null && !String.IsNullOrEmpty(t.mods);}
    static bool Valid(MangoTarget t)
    {
        return HasMods(t) && Discovery.IsGame(t.game) &&
            Discovery.Inspect(t.mods,t.game).Any(x=>Same(t,x));
    }
    static string CoreStamp(MangoTarget t)
    {
        if(!HasMods(t))return "";
        return String.Join("|",new[]{"MangoMenu.asi","MangoMenu.asi.disabled","ViceHook.dll"}.Select(file=>{
            var f=new FileInfo(Path.Combine(t.mods,file));
            return f.Exists?f.LastWriteTimeUtc.Ticks+"."+f.Length:"-";
        }));
    }
    static bool Conflict(MangoTarget t){
        return HasMods(t) && (File.Exists(Path.Combine(t.mods,"Kerosene.asi"))||File.Exists(Path.Combine(t.mods,"Kerosene.dll")));
    }
    bool Ready(){
        return audit!=null && audit.coreMatches && audit.conflicts==0 && store!=null &&
               Directory.Exists(data) && binding==CoreStamp(selected);
    }
    static long TimeOf(string path){return File.GetLastWriteTimeUtc(path).Ticks;}
    void RefreshData(bool force)
    {
        try{
            if(force||(DateTime.UtcNow-lastScan).TotalSeconds>3){
                running=IsRunning(); lastScan=DateTime.UtcNow;
            }
            bool ready=Ready(),conflict=Conflict(selected);
            int protocol=ProtocolStatus();
            string current=string.Join("/",ready?TimeOf(Path.Combine(data,"manager.ini")):0,
                ready && store.UsesLegacyWheel?TimeOf(Path.Combine(data,"settings.ini")):0,
                ready?TimeOf(Path.Combine(data,"Workshop")):0,ready?TimeOf(Path.Combine(data,"ManagerBackups")):0,
                ready,running,protocol,conflict,generation);
            if(!force && current==stamp)return;
            object snapshot=new {slot=0,modules=new bool[0],warning="",packs=new object[0],backups=new object[0]};
            if(ready){
                try{snapshot=store.State();}
                catch(Exception e){selectionError=e.Message;ready=false;}
            }
            Send(new{state=snapshot,meta=new{running,version,ready,protocol,trailer=AssemblyFile.GetManifestResourceInfo(TrailerName)!=null,conflict,path=data,
                artStamp=ready && selected.game!=null ? TimeOf(Path.Combine(selected.game,"common.rpf")).ToString()+"-"+TimeOf(Path.Combine(selected.game,"levels.rpf")):"",
                generation,audit,plugins,targets,selected=targets.FindIndex(t=>Same(t,selected)),
                exists=HasMods(selected)&&Directory.Exists(selected.mods),
                stale=HasMods(selected)&&binding!=CoreStamp(selected),warning=selectionError}});
            stamp=current;
        }catch(Exception e){if(force)Send(new{error=e.Message});}
    }

    static void Remember(MangoTarget target){
        var path=SelectionPath;
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        var tmp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            File.WriteAllLines(tmp,new[]{target.game,target.mods??""},new UTF8Encoding(false));
            if(File.Exists(path))File.Replace(tmp,path,null);
            else File.Move(tmp,path);
        }finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
    static MangoTarget Remembered(){
        try{
            var path=SelectionPath;
            if(!File.Exists(path)||new FileInfo(path).Length>4096)return null;
            var pair=File.ReadAllLines(path);
            if(pair.Length==2)return new MangoTarget{game=pair[0],mods=pair[1]};
        }catch(IOException){}catch(UnauthorizedAccessException){}
        return null;
    }
    static List<MangoTarget> Search(bool full){
        var profile=Directory.GetParent(Application.StartupPath);
        var game=profile==null?null:profile.Parent;
        if(!full && game!=null && Discovery.IsGame(game.FullName))
            return Discovery.Inspect(game.FullName);
#if MANAGER_TEST
        return Discovery.Inspect(game.FullName);
#else
        return Discovery.Scan(Application.StartupPath);
#endif
    }
    static MangoTarget Preferred(List<MangoTarget> list,MangoTarget previous){
        if(previous!=null){
            var prior=list.FirstOrDefault(x=>Same(x,previous));
            if(prior!=null)return prior;
            if(Valid(previous)){
                prior=Discovery.Inspect(previous.mods,previous.game).First(x=>Same(x,previous));
                list.Insert(0,prior);
                return prior;
            }
            return null; // Never silently redirect edits when a saved drive has gone away.
        }
        var parent=Directory.GetParent(Application.StartupPath);
        var adjacent=parent==null?null:Path.Combine(parent.FullName,"mods");
        var local=list.Where(x=>Paths.Equals(x.mods,adjacent)).ToList();
        if(local.Count==1)return local[0];
        return list.Count==1?list[0]:null;
    }

    async Task Activate(List<MangoTarget> list,MangoTarget next,bool persist)
    {
        string failure="",fingerprint="";
        string[] found=new string[0];
        MangoInspection inspected=null;
        if(HasMods(next)){
            try{
                inspected=await Task.Run(()=>{
                    if(!Valid(next))throw new IOException("Verify the game and mods folders first.");
                    string before=CoreStamp(next);
                    var report=new MangoInstaller(next.mods).Inspect();
                    foreach (var renderer in new[]{"MangoStage.dll","MangoOutfit.exe"})
                        report.dependencies[renderer]=StageAssets.PreviewStatus(renderer,true);
                    found=Plugins(next);
                    if(CoreStamp(next)!=before)throw new IOException("Files changed during inspection. Scan again.");
                    fingerprint=before;
                    return report;
                });
            }catch(Exception ex){failure=ex.Message;}
        }
        if(IsDisposed)return;
        if(persist && HasMods(next) && failure=="")Remember(next);
        ResetWorkshop();
        targets=list;selected=next;audit=inspected;generation++;
        selectionError=failure;binding=fingerprint;plugins=found;
        data=HasMods(next)?Path.Combine(next.mods,"MangoMenu"):null;
        store=data==null?null:new MangoStore(data);
        if(store!=null)store.Preflight=Preflight;
        RefreshData(true);
    }
    async Task Rescan(bool full){
        var previous=selected??Remembered();
        var list=await Task.Run(()=>Search(full));
        var next=Preferred(list,previous);
        await Activate(list,next,false);
    }
    async Task PickLocation(bool modsOnly,PickerText text){
        if(modsOnly && selected==null)throw new IOException("Choose a game folder first.");
        using(var pick=new FolderBrowserDialog()){
            pick.ShowNewFolderButton=false;
            pick.Description=modsOnly?text.Mods:text.Game;
            if(selected!=null)pick.SelectedPath=modsOnly&&HasMods(selected)?selected.mods:selected.game;
            if(pick.ShowDialog(this)!=DialogResult.OK)return;
            var path=pick.SelectedPath;
            var found=await Task.Run(()=>modsOnly?Discovery.Inspect(path,selected.game):Discovery.Inspect(path));
            if(modsOnly)found=found.Where(t=>HasMods(t)&&Paths.Equals(t.game,selected.game)).ToList();
            if(found.Count==0)throw new IOException(modsOnly?"Choose the game's actual mods folder.":
                "Choose the GTA VI folder containing the game executable and .rpf files.");
            var list=new List<MangoTarget>(found);
            foreach(var t in targets)if(!list.Any(x=>Same(t,x)))list.Add(t);
            await Activate(list,found.Count==1?found[0]:null,found.Count==1);
        }
    }
    async Task InstallMissing(){
        if(!HasMods(selected)||audit==null||!audit.canInstall||IsRunning()||Conflict(selected))
            throw new IOException("Check the installation and close the game before installing.");
        installing=true;
        var target=selected;
        Exception failure=null;
        try{
            await Task.Run(()=>{
                if(!Valid(target)||binding!=CoreStamp(target))throw new IOException("Location changed. Scan again.");
                var installer=new MangoInstaller(target.mods);
                var fresh=installer.Inspect();
                if(!fresh.canInstall || fresh.missing!=audit.missing || fresh.present!=audit.present ||
                    fresh.preserved!=audit.preserved || !fresh.missingFiles.SequenceEqual(audit.missingFiles) ||
                    fresh.dependencies.Any(kv=>!audit.dependencies.ContainsKey(kv.Key) || audit.dependencies[kv.Key]!=kv.Value) ||
                    Conflict(target) || IsRunning())
                    throw new IOException("Installation changed. Review it again.");
                installer.Install();
            });
        }catch(Exception e){failure=e;}
        finally{installing=false;}
        if(!IsDisposed)await Activate(targets,target,false);
        if(failure!=null)throw new IOException(failure.Message,failure);
        if(audit==null||!Ready()||audit.missing!=0)throw new IOException("Review the file check before using this installation.");
        Send(new{done="setup"});
    }
    void OpenMods(){
        if(!Valid(selected)||!Directory.Exists(selected.mods))throw new IOException("Folder unavailable.");
        Process.Start(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"explorer.exe"),"\""+selected.mods+"\"");
    }
}
