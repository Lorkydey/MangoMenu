using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

// A hotkey belongs to Mango Menu settings.ini, not to an individual Manager
// module profile. Never rewrite ViceHook.ini or the user's keybind.* commands.
internal sealed class ControllerDesigner
{
    // Keep in ui.cpp's kHotkeyIni, kPadButtons and kSpare order.
    internal static readonly string[] Names = "menu clean ghost noclip first_person waypoint undo_teleport auto_drive vehicle_jump restore_character reload_plugins favorites_wheel".Split();
    internal static readonly string[] Buttons = "LB RB LT RT LS RS View Menu A B X Y Up Down Left Right".Split();
    static readonly string[] Spare = "F5|F4|F12|F11|F8|F3|F6|F9|F7|F10|F1|F2|Home|End|Page Up|Page Down|Delete|Pause|Scroll Lock".Split('|');
    static readonly string[] GameActions = ("Headlights QuickThrow SwitchShoulder Dive VehicleAim Horn Handbrake AircraftYawLeft AircraftYawRight "+
        "AircraftPitchForward AircraftPitchBack AircraftGear Focus RightStickMouse MoveUp MoveDown MoveLeft MoveRight Sprint "+
        "RT LT A B X Y LB RB LS RS Menu View DpadUp DpadDown DpadLeft DpadRight LookUp LookDown LookLeft LookRight").Split();
    const int Reload = 10, Wheel = 11, MaxBytes = 256 * 1024;
    // Internal response codes map to the localized messages in controller.js.
    internal sealed class EditError : IOException
    {
        internal readonly string Code;
        internal EditError(string code) { Code=code; }
    }
    static readonly UTF8Encoding Utf8 = new UTF8Encoding(false, true);
    static readonly Dictionary<int,string> VirtualKeys = KeyNames();
    internal static readonly string[] Keys = VirtualKeys.Values.ToArray();
    readonly Dictionary<string,string> reserved = new Dictionary<string,string>();
    readonly Dictionary<string,string> gameplay = new Dictionary<string,string>();
    readonly Dictionary<string,string> bindings = new Dictionary<string,string>();
    readonly Dictionary<string,string> pairs = new Dictionary<string,string>();
    readonly string wheelFallbackOwner, reloadConflict;
    readonly string[] migrated = new string[Names.Length];
    readonly Dictionary<string,int> lines = new Dictionary<string,int>();
    readonly string[] source, automatic, oldKeys, oldPads;
    readonly string path, hook;
    readonly bool exists;
    internal readonly string Revision, Runtime;
    internal readonly string[] Hotkeys = new string[Names.Length], Pads = new string[Names.Length];

    static Dictionary<int,string> KeyNames()
    {
        var map = new Dictionary<int,string>();
        for (int i=1;i<=12;++i) map[111+i]="F"+i;
        foreach (char c in "BCEFGHIJKLMNOPQRTUVXYZ0123456789") map[c]=c.ToString();
        int[] codes={36,35,33,34,46,45,105,106,111,109,107,110,145,19,186,222,188,190,191,219,221,187};
        string[] labels="Home|End|Page Up|Page Down|Delete|Insert|Num 9|Num *|Num /|Num -|Num +|Num .|Scroll Lock|Pause|;|'|,|.|/|[|]|=".Split('|');
        for (int i=0;i<codes.Length;++i) map[codes[i]]=labels[i];
        return map;
    }

    static string Key(string value)
    {
        int vk;
        string name;
        if (value.StartsWith("0x", StringComparison.OrdinalIgnoreCase) &&
            Int32.TryParse(value.Substring(2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out vk) &&
            VirtualKeys.TryGetValue(vk,out name)) return name;
        return Keys.FirstOrDefault(k=>k.Equals(value,StringComparison.OrdinalIgnoreCase));
    }

    // Button order does not matter to the game. Compare canonical pairs so
    // "Left + RB" cannot bypass a conflict with "RB+Left".
    static string Pair(string value)
    {
        string[] parts=value.Split('+');
        if (parts.Length!=2) return null;
        int a=Array.FindIndex(Buttons,x=>x.Equals(parts[0].Trim(),StringComparison.OrdinalIgnoreCase));
        int b=Array.FindIndex(Buttons,x=>x.Equals(parts[1].Trim(),StringComparison.OrdinalIgnoreCase));
        return a<0 || b<0 || a==b ? null : Buttons[Math.Min(a,b)]+"+"+Buttons[Math.Max(a,b)];
    }

    static bool BlockedWheelPair(string pad)
    {
        return pad=="LB+RB" || pad.Split('+').Contains("B");
    }

    // ViceHook reads [keys] with the same Windows API, including quoted values.
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode)]
    static extern uint GetPrivateProfileString(string section,string name,string fallback,StringBuilder value,uint size,string file);
    string HookKey(string name,string fallback)
    {
        if (!Regular(hook)) return fallback;
        var buffer=new StringBuilder(64);
        GetPrivateProfileString("keys",name,fallback,buffer,64,hook);
        string raw=buffer.ToString().Trim();
        if (Regex.IsMatch(raw,@"^(off|none|0)?$",RegexOptions.IgnoreCase)) return "none";
        string key=Key(raw);
        if (key!=null) return key;
        // A valid key outside Mango's own key set still frees Insert.
        if (Regex.IsMatch(raw,@"^([WASD]|Space|Tab|Num [0-8]|F(1[3-9]|2[0-4])|[\x60\\-])$",RegexOptions.IgnoreCase)) return raw;
        int vk;
        if (raw.StartsWith("0x",StringComparison.OrdinalIgnoreCase) &&
            Int32.TryParse(raw.Substring(2),NumberStyles.HexNumber,CultureInfo.InvariantCulture,out vk) &&
            vk>=8 && vk<255 && (vk<195 || vk>218)) return raw;
        return fallback;
    }

    // The overlay inherits run.cmd's environment. Desktop can inspect the
    // selected profile's literal assignment without executing its launcher.
    static bool MangoKeys(string profile)
    {
        string flag=Environment.GetEnvironmentVariable("DARNER_MANGO_KEYS");
        if (!String.IsNullOrEmpty(flag)) return flag=="1";
        foreach (string line in Discovery.ReadSmall(Path.Combine(profile,"run.cmd")).Split('\n')) {
            string cmd=line.Trim().TrimStart('@');
            if (!cmd.StartsWith("set ",StringComparison.OrdinalIgnoreCase)) continue;
            string value=cmd.Substring(4).Trim();
            if (value.Length>=2 && value[0]=='"' && value[value.Length-1]=='"') value=value.Substring(1,value.Length-2);
            if (value.StartsWith("DARNER_MANGO_KEYS=",StringComparison.OrdinalIgnoreCase))
                flag=value.Substring("DARNER_MANGO_KEYS=".Length);
        }
        return flag=="1";
    }

    string GameBindings(string profile)
    {
        string file=Environment.GetEnvironmentVariable("DARNER_MNK_BINDINGS");
        if (String.IsNullOrEmpty(file)) file=Path.Combine(profile,"bindings.ini");
        string text=Discovery.ReadSmall(file,65536);
        if (text.Contains("\0")) return "";
        // Only action entries are keys. Numeric options such as NativeAim
        // and InvertY must not reserve the 1 and 0 keys.
        var actions=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
        foreach (string raw in text.Split('\n')) {
            string line=raw.Split('#')[0];
            int eq=line.IndexOf('=');
            if (eq>0) actions[line.Substring(0,eq).Trim()]=line.Substring(eq+1);
        }
        foreach (string action in GameActions) {
            string value;
            if (!actions.TryGetValue(action,out value)) continue;
            foreach (string key in value.Split(',').Select(v=>Key(v.Trim())).Where(k=>k!=null).Distinct()) {
                string other;
                gameplay[key]=gameplay.TryGetValue(key,out other)?other+", "+action:action;
            }
        }
        return text;
    }

    string[] Defaults(bool mangoKeys)
    {
        string taken="", clean="F8", ghost="F9", menu="F11", noclip="F4";
        switch(Runtime) {
            case "shadder":
                taken="F5 F6 F7 F8 F9 F10 F11 [ ]"; menu="F4"; noclip="Home"; clean="F3"; ghost="F2"; break;
            case "vodka": case "vodka-rdna":
                taken="F5 F6 F7 F8 F9 F10 [ ]"; clean="F3"; ghost="F2"; break;
            case "nerr":
                taken="F1 F2 F3 F4 F6 F7 F9 F10"; ghost="Home"; noclip="F5"; break;
            case "minixs":
                taken="F1 F3 F5 F6 F7 F8 F10 F12"; clean="F2"; ghost="Home"; break;
            case "darner":
                taken=mangoKeys?"F1 F5 F6 F7 F8 F9 F10 F12 [ ]":"F1 F2 F3 F7 F8 F9";
                clean=mangoKeys?"F3":"F10"; ghost="none"; break;
            case "ocean-drive": taken="F1"; break;
            case "larp": case "larp-more-better": case "larp-amd": case "larpcity":
            case "bandaid": case "gimzzy": case "clancy": case "larpslop": case "dilih": case "jaxe": case "sousa":
                taken="F2 F5 F6 F7 F8 F9 F10"+(Runtime=="larp-more-better"?" F12":""); clean="F3"; ghost="F1"; break;
        }
        foreach (string key in taken.Split(new[]{' '},StringSplitOptions.RemoveEmptyEntries)) reserved[key]=Runtime;
        if (Runtime=="darner") reserved["F9"]="Darner · FPS";
        return new[]{menu,clean,ghost,noclip};
    }

    static bool Regular(string file)
    {
        try {
            var flags=File.GetAttributes(file);
            if ((flags & (FileAttributes.Directory|FileAttributes.Offline|FileAttributes.ReparsePoint))!=0 ||
                new FileInfo(file).Length>MaxBytes) throw new InvalidDataException();
            return true;
        } catch (FileNotFoundException) { return false; }
    }

    string Value(string key)
    {
        int line;
        if (!lines.TryGetValue(key,out line)) return "";
        return source[line].Substring(source[line].IndexOf('=')+1).Trim();
    }

    internal ControllerDesigner(string folder,string runtime)
    {
        if ((File.GetAttributes(folder)&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0) throw new InvalidDataException();
        Runtime=runtime.ToLowerInvariant();
        path=Path.Combine(folder,"settings.ini");
        hook=Path.Combine(Path.GetDirectoryName(folder),"ViceHook.ini");
        exists=Regular(path);
        string text=exists?Utf8.GetString(File.ReadAllBytes(path)):"";
        if (text.Contains("\0")) throw new InvalidDataException();
        source=text.Split('\n');
        var commands=new List<string>();
        for (int i=0;i<source.Length;++i) {
            string l=source[i].TrimStart('\uFEFF').Trim();
            int eq=l.IndexOf('=');
            if (eq<=0 || "#;[".Contains(l[0])) continue;
            string name=l.Substring(0,eq).Trim();
            const string legacy="Kerosene settings";
            while (name.StartsWith(legacy,StringComparison.Ordinal)) name=name.Substring(legacy.Length);
            if (name.StartsWith("keybind.",StringComparison.Ordinal) && !lines.ContainsKey(name)) commands.Add(name);
            lines[name]=i; // util::Ini keeps the last value.
        }
        int commandCount=0;
        foreach (string command in commands) {
            string[] f=Value(command).Split('|');
            if (f.Length<5) continue;
            int row=f.Length==5?4:5;
            if (f[row].Trim()=="" || f[row-1].Trim()=="") continue;
            if (++commandCount>30) break; // keybinds.cpp kMax
            string shortcut=f[0].Trim();
            string key=Key(Regex.Replace(shortcut,@"^((ctrl|alt|shift)\+)+","",RegexOptions.IgnoreCase).Trim());
            string pad=f.Length==5?null:Pair(f[1]);
            string title=command+" · "+f[row].Trim();
            if (key=="X" && shortcut.IndexOf("alt+",StringComparison.OrdinalIgnoreCase)>=0) wheelFallbackOwner=title;
            if (key!=null) bindings[key]=title;
            if (pad!=null) pairs[pad]=title;
        }
        if (Value("spooner_key")=="1") bindings["G"]="Ctrl+G · Spooner";
        string profile=Path.GetDirectoryName(Path.GetDirectoryName(folder));
        bool darner=Runtime=="darner", mangoKeys=darner && MangoKeys(profile);
        string gameKeys=darner?GameBindings(profile):"";
        automatic=Defaults(mangoKeys);
        string console=HookKey("console_key","\x60"), reload=HookKey("reload_key","Insert");
        if (console==reload) reload="none";
        if (darner && reserved.ContainsKey(reload)) reloadConflict=reserved[reload];
        if (console!="none" && !reserved.ContainsKey(console)) reserved[console]="ViceHook";
        if (reload!="none" && !reserved.ContainsKey(reload)) reserved[reload]="ViceHook";
        using (var hash=SHA256.Create())
            Revision=Convert.ToBase64String(hash.ComputeHash(Utf8.GetBytes(Runtime+"\0"+mangoKeys+"\0"+gameKeys+"\0"+console+"\0"+reload+"\0"+exists+"\0"+text)));
        for (int i=0;i<Names.Length;++i) {
            string key=Value(Names[i]+"_key"), pad=Value(Names[i]+"_pad");
            Hotkeys[i]=i==Reload?reload:Key(key)??(i!=0 && key.Equals("none",StringComparison.OrdinalIgnoreCase)?"none":"auto");
            bool automaticPad=i==0 && !pad.Equals("none",StringComparison.OrdinalIgnoreCase);
            Pads[i]=Pair(pad)??(automaticPad?"RB+Left":"none");
            // The game ignores these old wheel shortcuts. They must not
            // prevent changing the menu combo on an upgraded installation.
            if (i==Wheel && BlockedWheelPair(Pads[i])) Pads[i]="none";
        }
        // settings.cpp migrates the key pair shipped with older profiles.
        if (Runtime=="shadder" && Hotkeys[0]=="F11" && Hotkeys[3]=="F4") Hotkeys[0]=Hotkeys[3]="auto";
        if (Runtime=="nerr" && Hotkeys[3]=="F4") Hotkeys[3]="auto";
        oldKeys=(string[])Hotkeys.Clone();
        oldPads=(string[])Pads.Clone();
        // Mirror native resolution of stale or hand-edited settings.
        // New choices still go through normal conflict validation.
        var seen=new HashSet<string>();
        for (int i=0;i<Names.Length;++i) {
            string key=Hotkeys[i];
            if (i==Reload || key=="auto" || key=="none") continue;
            if (reserved.ContainsKey(key) || !seen.Add(key)) {
                migrated[i]=key;
                Hotkeys[i]="auto";
            }
        }
    }

    internal void Edit(string revision,IList keys,IList pads)
    {
        if (revision!=Revision) throw new EditError("changed");
        if (keys==null || pads==null || keys.Count!=Names.Length || pads.Count!=Names.Length) throw new InvalidDataException();
        for (int i=0;i<Names.Length;++i) {
            string key=keys[i] as string, pad=pads[i] as string;
            if (i==Reload ? key!=oldKeys[i] : !Keys.Contains(key) && key!="auto" && (key!="none" || i==0))
                throw new InvalidDataException();
            if (pad==null) throw new InvalidDataException();
            Hotkeys[i]=key;
            Pads[i]=pad=="none"?"none":Pair(pad)??"";
        }
    }

    internal sealed class Check
    {
        public string[] effective=new string[Names.Length], keyboard=new string[Names.Length], controller=new string[Names.Length];
        public string[] shared=new string[Names.Length], migrated=new string[Names.Length];
        public string wheelFallback;
        public bool valid, dirty, wheelConflict;
    }

    internal Check Validate()
    {
        var c=new Check();
        var used=new HashSet<string>(reserved.Keys);
        foreach (string key in Hotkeys) if (key!="auto") used.Add(key);
        for (int i=0;i<Names.Length;++i) {
            string key=Hotkeys[i], pad=Pads[i], who;
            if (key=="auto") {
                c.migrated[i]=migrated[i];
                key=i<automatic.Length?automatic[i]:"none";
                if (key!="none" && (used.Contains(key) || gameplay.ContainsKey(key))) {
                    var free=Spare.Where(k=>!used.Contains(k));
                    string fallback=used.Contains(key)?free.FirstOrDefault():key;
                    key=free.FirstOrDefault(k=>!gameplay.ContainsKey(k))??fallback??"none";
                }
                used.Add(key);
            }
            c.effective[i]=key;
            if (i==Reload && reloadConflict!=null) c.shared[i]=reloadConflict;
            else if (gameplay.TryGetValue(key,out who)) c.shared[i]="Darner · "+who;
            if (i!=Reload && key!="none") {
                if (reserved.TryGetValue(key,out who) || bindings.TryGetValue(key,out who)) c.keyboard[i]=who;
                if (key=="X" && i!=Wheel) {
                    c.keyboard[i]="Alt+X · @wheel";
                    c.wheelConflict=true;
                }
                for (int j=0;j<i;++j) if (key==c.effective[j] && j!=Reload) {
                    c.keyboard[i]=Names[j]; c.keyboard[j]=Names[i];
                }
            }
            if (pad=="none") continue;
            if (pad=="" || pad=="Up+Down" || pad=="Left+Right") c.controller[i]="@pair";
            else if (pad=="RB+Right") c.controller[i]="ViceMenu";
            else if (i==Wheel && BlockedWheelPair(pad)) c.controller[i]="@wheel";
            else if (pairs.TryGetValue(pad,out who)) c.controller[i]=who;
            for (int j=0;j<i;++j) if (pad!="" && pad==Pads[j]) {
                c.controller[i]=Names[j]; c.controller[j]=Names[i];
            }
        }
        c.wheelFallback=reserved.ContainsKey("X")?reserved["X"]:wheelFallbackOwner;
        c.wheelConflict|=c.wheelFallback!=null ||
            c.keyboard[Wheel]!=null || c.controller[Wheel]!=null;
        c.valid=!c.keyboard.Concat(c.controller).Any(x=>x!=null) &&
            (c.wheelFallback==null || (Hotkeys[Wheel]==oldKeys[Wheel] && Pads[Wheel]==oldPads[Wheel]));
        c.dirty=!Hotkeys.SequenceEqual(oldKeys) || !Pads.SequenceEqual(oldPads);
        return c;
    }

    internal void Save(Func<bool> running)
    {
        var check=Validate();
        if (!check.valid || !check.dirty) throw new InvalidDataException();
        // Preserve comments, unknown keys, BOM and original line endings.
        var body=(string[])source.Clone();
        string newline=source.Any(l=>l.EndsWith("\r"))?"\r\n":"\n";
        var appended=new StringBuilder();
        Action<string,string> set=(name,value)=>{
            int index;
            if (lines.TryGetValue(name,out index)) {
                string line=body[index];
                body[index]=line.Substring(0,line.IndexOf('=')+1)+value+(line.EndsWith("\r")?"\r":"");
            } else appended.Append(name+"="+value+newline);
        };
        for (int i=0;i<Names.Length;++i) {
            if (i!=Reload && Hotkeys[i]!=oldKeys[i]) set(Names[i]+"_key",Hotkeys[i]);
            if (Pads[i]!=oldPads[i]) set(Names[i]+"_pad",i==0 && Pads[i]=="RB+Left"?"auto":Pads[i]);
        }
        // Legacy profiles infer opt-in from the presence of a wheel shortcut.
        // Assigning the first shortcut must leave module activation separate.
        if (!lines.ContainsKey("favorites_wheel") && (oldKeys[Wheel]=="auto" || oldKeys[Wheel]=="none" || migrated[Wheel]!=null) &&
            oldPads[Wheel]=="none" && (Pads[Wheel]!="none" || (Hotkeys[Wheel]!="auto" && Hotkeys[Wheel]!="none")))
            set("favorites_wheel","0");
        string text=String.Join("\n",body);
        if (appended.Length>0) text+=(text.Length>0 && !text.EndsWith("\n")?newline:"")+appended;
        byte[] bytes=Utf8.GetBytes(text);
        if (bytes.Length>MaxBytes) throw new InvalidDataException();
        string folder=Path.GetDirectoryName(path), temp=Path.Combine(folder,Guid.NewGuid().ToString("N")+".tmp");
        bool created=false;
        try {
            using (var file=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)) {
                created=true; file.Write(bytes,0,bytes.Length); file.Flush(true);
            }
            if (running()) throw new EditError("running");
            if (new ControllerDesigner(folder,Runtime).Revision!=Revision) throw new EditError("changed");
            if (exists) File.Replace(temp,path,null);
            else File.Move(temp,path);
            created=false;
        } finally { if (created) File.Delete(temp); }
    }
}

internal sealed partial class MangoManager
{
    string ControllerRuntime()
    {
        string runtime=(selected.evidence??"").Split('·').Select(x=>x.Trim()).FirstOrDefault(Discovery.IsRuntime)??"generic";
        string requested=(Environment.GetEnvironmentVariable("MANGO_PORT")??"").Replace(' ','-').Replace('_','-').Replace('.','-');
        if (Discovery.IsRuntime(requested) || requested.Equals("generic",StringComparison.OrdinalIgnoreCase)) return requested;
        // Some launchers keep a stock larp.exe. Match the native detector's
        // known companions in the selected runtime, without scanning drives.
        if (runtime.Equals("larp",StringComparison.OrdinalIgnoreCase)) {
            string profile=Path.GetDirectoryName(Path.GetDirectoryName(data));
            if (File.Exists(Path.Combine(profile,@"..\..\Nerr Launcher.exe"))) return "nerr";
            if (File.Exists(Path.Combine(profile,"vodka-launcher.exe"))) return "vodka";
        }
        return runtime;
    }

    bool ControllerMessage(string action,Dictionary<string,object> payload)
    {
        if (action!="controllerRead" && action!="controllerCheck" && action!="controllerSave") return false;
        object ticket;
        payload.TryGetValue("ticket",out ticket);
        try {
            string runtime=ControllerRuntime();
            bool save=action=="controllerSave";
            if (save && (inGame || IsRunning())) throw new ControllerDesigner.EditError("running");
            using (save?store.LockFile():null) {
                var designer=new ControllerDesigner(data,runtime);
                if (action!="controllerRead") designer.Edit(payload["revision"] as string,payload["keys"] as IList,payload["pads"] as IList);
                var check=designer.Validate();
                if (save) designer.Save(IsRunning);
                Send(new { type=action, ticket, session=generation, revision=designer.Revision, runtime=designer.Runtime,
                    names=ControllerDesigner.Names, options=ControllerDesigner.Keys, buttons=ControllerDesigner.Buttons,
                    keys=designer.Hotkeys, pads=designer.Pads, check });
            }
        } catch (Exception error) {
            var edit=error as ControllerDesigner.EditError;
            string code=edit==null?"failed":edit.Code;
            Send(new { type="controllerError", ticket, session=generation, code });
        }
        return true;
    }
}
