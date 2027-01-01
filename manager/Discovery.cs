using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

// A verified title can exist without a known loader. In that case mods stays
// empty until the user picks a loader's actual mods folder.
internal sealed class MangoTarget
{
    public string game, mods, label, evidence;
    public bool guarded;
}

internal static class Discovery
{
    static readonly StringComparer Same = StringComparer.OrdinalIgnoreCase;
    static readonly string[] Runtimes = {
        "vodka", "vodka-rdna", "larp", "larpcity", "larp-amd", "larp-more-better",
        "nerr", "shadder", "victory", "victory-nvidia", "foxhound", "ocean-drive",
        "darner", "clancy", "larpslop", "dilih", "jaxe", "sousa", "revictory",
        "aura", "vesper", "minixs", "bandaid", "gimzzy"
    };
    static readonly string[] LaunchScripts = {"Lancer.ps1", "Lancer-Natif.ps1"};
    public static bool IsRuntime(string processName){return Runtimes.Contains(processName,Same);}
    static readonly Regex Ignore = new Regex(@"(?:^|[\W_])(?:backups?|bak|old|tmp|test[s]?|qa|work|staging|cache|dist|out|source|downloads?)(?:$|[\W_])",
        RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);
    static readonly Regex LikelyInstall = new Regex(@"^(?:grand[\W_]*theft[\W_]*auto|gta[\W_]*(?:6|vi)|mango[\W_]*(?:menu|live)|vodka|larp|victory|revictory|darner|shadder|nerr)",
        RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);

    static bool IOFailure(Exception e)
    {
        return e is IOException || e is UnauthorizedAccessException || e is ArgumentException ||
               e is System.Security.SecurityException || e is NotSupportedException;
    }

    // Reject UNC, devices, mapped network drives, relative paths and junctions
    // before inspecting files. Never follow a link to another installation.
    static string Local(string raw, bool directory)
    {
        if (String.IsNullOrEmpty(raw) || !Regex.IsMatch(raw, @"^[A-Za-z]:[\\/]") ||
            raw.IndexOf(':', 2) != -1) return null;
        try {
            string path = Path.GetFullPath(raw);
            string root = Path.GetPathRoot(path);
            DriveType type = new DriveInfo(root).DriveType;
            if (type != DriveType.Fixed && type != DriveType.Removable) return null;
            path = path.TrimEnd('\\');
            if (path.Length < root.Length) return directory ? root : null;
            string current = root;
            var parts = path.Substring(root.Length).Split('\\');
            for (int i = 0; i < parts.Length; ++i) {
                current = Path.Combine(current, parts[i]);
                var flags = File.GetAttributes(current);
                if ((flags & (FileAttributes.ReparsePoint|FileAttributes.Offline)) != 0 ||
                    ((flags & FileAttributes.Directory) != 0) != (i < parts.Length - 1 || directory))
                    return null;
            }
            return path;
        } catch (Exception e) { if (!IOFailure(e)) throw; return null; }
    }

    static string Parent(string dir)
    {
        return String.IsNullOrEmpty(dir) ? null : Path.GetDirectoryName(dir);
    }

    static bool Prefix(string path, params string[] prefixes)
    {
        if (Local(path,false) == null) return false;
        try {
            using (var stream = new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete)) {
                var bytes = new byte[4];
                string signature = Encoding.ASCII.GetString(bytes, 0, stream.Read(bytes,0,bytes.Length));
                return prefixes.Any(p => signature.StartsWith(p,StringComparison.Ordinal));
            }
        } catch (Exception e) { if (!IOFailure(e)) throw; return false; }
    }

    public static bool IsGame(string path)
    {
        string dir = Local(path,true);
        return dir != null && Prefix(Path.Combine(dir,"game_scarlett_master.exe"),"MZ") &&
               Prefix(Path.Combine(dir,"levels.rpf"),"9FPR","RPF") &&
               Prefix(Path.Combine(dir,"common.rpf"),"9FPR","RPF");
    }

    internal static string ReadSmall(string file,int maxBytes=262144)
    {
        if (Local(file,false) == null) return "";
        try {
            using (var stream = new FileStream(file,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete)) {
                if (stream.Length > maxBytes) return "";
                var chars = new char[(int)stream.Length];
                using (var reader = new StreamReader(stream,true))
                    return new string(chars,0,reader.ReadBlock(chars,0,chars.Length));
            }
        } catch (Exception e) { if (!IOFailure(e)) throw; return ""; }
    }

    static bool Guarded(string profile)
    {
        foreach (var name in LaunchScripts) {
            var text = ReadSmall(Path.Combine(profile,name));
            if (text.IndexOf("MangoMenu.asi",StringComparison.OrdinalIgnoreCase) >= 0 &&
                (text.IndexOf("Get-FileHash",StringComparison.OrdinalIgnoreCase) >= 0 ||
                 Regex.IsMatch(text,@"(?i)[0-9a-f]{64}"))) return true;
        }
        return false;
    }

    static string Runtime(string profile)
    {
        if (profile == null) return null;
        foreach (string name in Runtimes) {
            string file = Path.Combine(profile,name+".exe");
            if (File.Exists(file) && Prefix(file,"MZ")) return name.ToUpperInvariant();
        }
        return null;
    }

    static string GameFor(string dir)
    {
        // A stale pointer copied with a mod must not redirect a profile away
        // from the title that physically contains it.
        var folders = new List<string>();
        for (int i=0; dir != null && i < 5; i++,dir=Parent(dir)) {
            if (IsGame(dir)) return dir;
            if (!Same.Equals(Path.GetFileName(dir),"mods") && Parent(dir)!=null) folders.Add(dir);
        }
        foreach (var folder in folders) {
            string hint=ReadSmall(Path.Combine(folder,"game-dir.txt")).Trim().Trim('"');
            if (IsGame(hint)) return Local(hint,true);
        }
        return null;
    }

    // Filesystem order varies. Prefer the selected profile, then the familiar
    // Mango Menu profile, then other existing installs, then empty loaders.
    static void Add(List<MangoTarget> targets, string game, string mods, string runtime, bool allowNew)
    {
        string profile = Parent(mods);
        if (Local(profile,true) == null || !Same.Equals(Path.GetFileName(mods),"mods") ||
            targets.Any(t => Same.Equals(t.mods,mods))) return;
        if (Local(mods,true) == null) {
            if (!allowNew) return;
            try { File.GetAttributes(mods); return; }
            catch (FileNotFoundException) {}
            catch (Exception e) { if (!IOFailure(e)) throw; return; }
        }
        bool mango = Local(Path.Combine(mods,"MangoMenu.asi"),false) != null;
        bool hook = Local(Path.Combine(mods,"ViceHook.dll"),false) != null;
        // A portable Mango profile can launch a nested or external runtime.
        // Use these hints only for display and shortcut reservations, never as
        // evidence that a different installation is safe to modify.
        if (mango && runtime == null && Prefix(Path.Combine(profile,@"native\darner.exe"),"MZ")) runtime="DARNER";
        if (mango && runtime == null && LaunchScripts.Any(name => {
            var script=ReadSmall(Path.Combine(profile,name));
            return script.IndexOf("vodka.exe",StringComparison.OrdinalIgnoreCase)>=0 &&
                   script.IndexOf("LARP_DATA_DIR",StringComparison.OrdinalIgnoreCase)>=0;
        })) runtime="VODKA";
        string folder = Path.GetFileName(profile);
        string label = Same.Equals(profile,game) ? (runtime ?? "GTA VI") :
            (Same.Equals(folder,"portable") || Same.Equals(folder,"engine")) ? (runtime ?? folder) : folder;
        targets.Add(new MangoTarget{
            game=game, mods=mods, label=label, guarded=Guarded(profile),
            evidence=String.Join(" · ",new[]{"GTA VI",runtime,mango?"Mango Menu":null,hook?"ViceHook":null}
                     .Where(v=>v!=null).Distinct(Same))
        });
    }

    static void Profile(List<MangoTarget> targets,string game,string profile,bool explicitPick)
    {
        if (Local(profile,true)==null) return;
        string runtime=Runtime(profile);
        var mods=Path.Combine(profile,"mods");
        bool existing=Local(mods,true)!=null;
        if (existing || runtime!=null) {
            bool known=Same.Equals(profile,game) || Same.Equals(Path.GetFileName(profile),"Mango Menu") ||
                (existing && (Local(Path.Combine(mods,"MangoMenu.asi"),false)!=null ||
                              Local(Path.Combine(mods,"ViceHook.dll"),false)!=null));
            if (explicitPick || runtime!=null || known) Add(targets,game,mods,runtime,runtime!=null);
        }
    }

    static List<string> Children(string root, bool installsOnly)
    {
        var result=new List<string>();
        if (Local(root,true)==null) return result;
        try {
            foreach (var dir in Directory.EnumerateDirectories(root).Take(512)) {
                string name=Path.GetFileName(dir);
                if (Ignore.IsMatch(name) || (installsOnly && !LikelyInstall.IsMatch(name))) continue;
                if (Local(dir,true)!=null) result.Add(dir);
            }
        } catch (Exception e) { if (!IOFailure(e)) throw; }
        result.Sort(Same);
        return result;
    }

    static void Game(List<MangoTarget> targets,string game)
    {
        Profile(targets,game,Path.Combine(game,"Mango Menu"),false);
        Profile(targets,game,game,false);
        foreach (var dir in Children(game,false)) {
            if (Same.Equals(Path.GetFileName(dir),"Mango Menu") || Same.Equals(Path.GetFileName(dir),"mods")) continue;
            Profile(targets,game,dir,false);
            if (LikelyInstall.IsMatch(Path.GetFileName(dir))) {
                Profile(targets,game,Path.Combine(dir,"portable"),false);
                Profile(targets,game,Path.Combine(dir,"engine"),false);
            }
        }
        if (!targets.Any(t=>Same.Equals(t.game,game)))
            targets.Add(new MangoTarget{game=game,mods="",label="GTA VI",evidence="GTA VI · RPF"});
    }

    public static List<MangoTarget> Inspect(string path) { return Inspect(path,null); }
    public static List<MangoTarget> Inspect(string path,string linkedGame)
    {
        var results = new List<MangoTarget>();
        string dir=Local(path,true);
        bool missingMods=false;
        if (dir==null && !String.IsNullOrEmpty(path) && Regex.IsMatch(path,@"(?i)[\\/]mods[\\/]*$")) {
            try {
                string parent=Local(Parent(path.TrimEnd('\\','/')),true);
                if (parent!=null && Runtime(parent)!=null) {
                    dir=Path.Combine(parent,"mods");
                    missingMods=true;
                }
            } catch (Exception e) { if (!IOFailure(e)) throw; }
        }
        if (dir==null) {
            string file=Local(path,false);
            if (file==null || !Same.Equals(Path.GetExtension(file),".exe")) return results;
            dir=Parent(file);
            if (!Same.Equals(Path.GetFileName(file),"game_scarlett_master.exe") &&
                !Runtimes.Contains(Path.GetFileNameWithoutExtension(file),Same)) return results;
        }
        if (IsGame(dir)) { Game(results,dir); return results; }
        if (Same.Equals(Path.GetFileName(dir),"MangoMenu") &&
            Same.Equals(Path.GetFileName(Parent(dir)),"mods")) dir=Parent(dir);
        string game=GameFor(dir);
        if (game==null && IsGame(linkedGame)) game=Local(linkedGame,true);
        if (game==null) return results;
        if (Same.Equals(Path.GetFileName(dir),"mods")) {
            Add(results,game,dir,Runtime(Parent(dir)),missingMods);
        } else {
            Profile(results,game,dir,true);
            foreach (var sub in new[]{"portable","engine"}) Profile(results,game,Path.Combine(dir,sub),false);
        }
        return results;
    }

    public static List<MangoTarget> Scan(string appDir)
    {
        var results = new List<MangoTarget>();
        var games = new HashSet<string>(Same);
        string app=Local(appDir,true);
        if (app!=null) {
            var near=Parent(app);
            if (near!=null) results.AddRange(Inspect(near));
            string game=GameFor(app);
            if (game!=null) games.Add(game);
        }
        foreach (var key in new[]{"LARP","VODKA","VICTORY","DARNER","REVICTORY","CLANCY","DILIH","JAXE","SOUSA","VESPER","AURA"}) {
            string g=Environment.GetEnvironmentVariable(key+"_GAME_DIR");
            if (!IsGame(g)) continue;
            g=Local(g,true);
            games.Add(g);
            var custom=Local(Environment.GetEnvironmentVariable(key+"_MODS_DIR"),true);
            if (custom!=null) Add(results,g,custom,key,false);
        }
        var runtimeFolders = new List<string>();
        foreach (var drive in DriveInfo.GetDrives()) {
            if (drive.DriveType!=DriveType.Fixed && drive.DriveType!=DriveType.Removable) continue;
            foreach (string common in new[]{"","Games","XboxGames",@"SteamLibrary\steamapps\common",@"Program Files\Rockstar Games"}) {
                foreach (var dir in Children(Path.Combine(drive.Name,common),true)) {
                    if (IsGame(dir)) games.Add(dir);
                    else if (IsGame(Path.Combine(dir,"Content"))) games.Add(Path.Combine(dir,"Content"));
                    else runtimeFolders.Add(dir);
                }
            }
        }
        foreach (var dir in runtimeFolders) {
            var linked=GameFor(dir);
            if (linked==null) continue;
            games.Add(linked);
            Profile(results,linked,dir,false);
            foreach (var sub in new[]{"portable","engine"}) Profile(results,linked,Path.Combine(dir,sub),false);
        }
        foreach (string game in games.OrderBy(g=>g,Same)) Game(results,game);
        // Never attach an unrelated AppData folder if more than one title is present.
        if (games.Count==1) {
            string game=games.First();
            var appData=Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            foreach (string name in new[]{"larp","victory","darner","revictory"}) {
                string folder=name=="darner"?Local(Environment.GetEnvironmentVariable("DARNER_HOME"),true):null;
                var dir=Path.Combine(folder??Path.Combine(appData,name),"mods");
                if (Local(dir,true)!=null && (Local(Path.Combine(dir,"MangoMenu.asi"),false)!=null ||
                    Local(Path.Combine(dir,"ViceHook.dll"),false)!=null))
                    Add(results,game,dir,name.ToUpperInvariant(),false);
            }
            var larpMods=Local(Environment.GetEnvironmentVariable("LARP_MODS_DIR"),true);
            if (larpMods!=null) Add(results,game,larpMods,"LARP",false);
        }
        return results.Where(t=>t.mods!="" || !results.Any(m=>m.mods!="" && Same.Equals(m.game,t.game))).ToList();
    }
}
