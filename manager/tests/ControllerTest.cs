using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Web.Script.Serialization;

// Standalone fixture for ControllerDesigner.cs. Exercise the WebView payload
// shape without launching the game, reading a profile or starting WebView.
internal sealed partial class MangoManager
{
    static int checks;
    static readonly JavaScriptSerializer json=new JavaScriptSerializer();
    string data;
    bool inGame=false;
    int generation=1;
    readonly Target selected=new Target();
    readonly Store store=new Store();
    Dictionary<string,object> reply;
    sealed class Target { internal string evidence="GTA VI · VODKA · Mango Menu"; }
    sealed class Store { internal IDisposable LockFile(){return new MemoryStream();} }
    static bool IsRunning(){return false;}
    void Send(object message){reply=json.Deserialize<Dictionary<string,object>>(json.Serialize(message));}

    static void Check(bool success,string detail)
    {
        if (!success) throw new Exception(detail);
        ++checks;
    }
    static void Reject(Action action,string detail)
    {
        try { action(); }
        catch (InvalidDataException) { ++checks; return; }
        catch (IOException) { ++checks; return; }
        throw new Exception("Accepted "+detail);
    }
    static ControllerDesigner Draft(string data,int index,string key,string pad,string runtime="generic")
    {
        var c=new ControllerDesigner(data,runtime);
        var keys=c.Hotkeys.ToArray();
        var pads=c.Pads.ToArray();
        keys[index]=key;
        pads[index]=pad;
        c.Edit(c.Revision,keys,pads);
        return c;
    }
    void Darner(string root)
    {
        string profile=Path.Combine(root,"GTX"), mods=Path.Combine(profile,"mods");
        string launcher=Path.Combine(profile,"run.cmd"), bindings=Path.Combine(profile,"bindings.ini");
        string hook=Path.Combine(mods,"ViceHook.ini");
        data=Path.Combine(mods,"MangoMenu");
        Directory.CreateDirectory(data);
        string file=Path.Combine(data,"settings.ini");
        string cmd="rem set \"DARNER_MANGO_KEYS=1\"\r\necho set DARNER_MANGO_KEYS=1\r\n";
        File.WriteAllText(launcher,cmd);
        Func<ControllerDesigner> read=()=>new ControllerDesigner(data,"darner");
        Func<string,ControllerDesigner> ghost=k=>Draft(data,2,k,"none","darner");
        var c=read();
        Check(c.Validate().effective.Take(4).SequenceEqual(new[]{"F11","F10","none","F4"}),"base Darner defaults");
        foreach (var key in "F1 F2 F3 F7 F8 F9".Split())
            Check(!ghost(key).Validate().valid,"base Darner reserves "+key);
        Check(ghost("F5").Validate().valid,"base Darner allows F5");
        c=ghost("Home");
        File.AppendAllText(launcher,"set \"DARNER_MANGO_KEYS=1\"\r\n");
        Reject(()=>c.Save(IsRunning),"launcher changed while editing");
        Check(read().Validate().effective.Take(4).SequenceEqual(new[]{"F11","F3","none","F4"}),"Mango Darner defaults");
        foreach (var key in "F1 F5 F6 F7 F8 F9 F10 F12 [ ]".Split())
            Check(!ghost(key).Validate().valid,"Mango Darner reserves "+key);
        Check(ghost("F9").Validate().keyboard[2]=="Darner · FPS","F9 owner");
        Reject(()=>ghost("F9").Save(IsRunning),"manually assigned F9");
        Check(!File.Exists(file),"no write on conflict");
        const string legacy="mango_messages=3\r\nclean_key=F10\r\nghost_key=0x78\r\nghost_pad=LS+RS\r\nwaypoint_key=F9\r\n";
        File.WriteAllText(file,legacy);
        c=read();
        var check=c.Validate();
        Check(check.valid && check.dirty && check.migrated[2]=="F9" && check.migrated[5]=="F9" &&
            check.effective[2]=="none" && check.effective[1]=="F3" && c.Pads[2]=="LS+RS","legacy Darner clashes");
        Check(File.ReadAllText(file)==legacy,"opening the designer never writes");
        c.Save(IsRunning);
        Check(File.ReadAllText(file)==legacy.Replace("F10","auto").Replace("0x78","auto").Replace("F9","auto"),"repair only affected hotkeys");
        File.WriteAllText(file,"ghost_key=F2\nwaypoint_key=f2\n");
        c=read();
        Check(c.Hotkeys[2]=="F2" && c.Validate().effective[5]=="none" && c.Validate().migrated[5]=="F2","first explicit shortcut wins");
        Check(!Draft(data,5,"F2","none","darner").Validate().valid,"new duplicate rejected");
        c.Save(IsRunning);
        Check(File.ReadAllText(file)=="ghost_key=F2\nwaypoint_key=auto\n","preserve explicit F2");
        File.WriteAllText(file,"ghost_key=none\n");
        Check(read().Hotkeys[2]=="none","explicitly disabled Ghost stays disabled");
        File.WriteAllText(file,"");
        const string maps="NativeAim=1\nInvertY = 0\nHeadlights=H\nheadlights=none\nQuickThrow = F3, G # H\nAircraftGear=g\nLookDown=0x4B\nX=X\n";
        File.WriteAllText(bindings,maps,Encoding.UTF8);
        check=read().Validate();
        Check(check.effective[1]=="F4" && check.effective[3]=="F2" && !check.wheelConflict,"automatic keys avoid gameplay");
        Check(ghost("G").Validate().shared[2]=="Darner · QuickThrow, AircraftGear" && ghost("K").Validate().shared[2]!=null,
            "all known overlapping actions including a hexadecimal key");
        foreach (string key in new[]{"0","1","H"}) Check(ghost(key).Validate().shared[2]==null,"ignore non-bindings "+key);
        Check(ghost("G").Validate().valid && !ghost("G").Validate().wheelConflict,"game overlap is advisory");
        ghost("G").Save(IsRunning);
        Check(read().Hotkeys[2]=="G" && File.ReadAllText(bindings)==maps,"explicit gameplay overlap can be saved");
        c=ghost("P");
        File.AppendAllText(bindings,"A = P\n");
        Reject(()=>c.Save(IsRunning),"game bindings changed during edit");
        File.WriteAllText(file,"");
        File.WriteAllText(hook,"[keys]\r\nreload_key=F9\r\n");
        Check(read().Validate().shared[10]=="Darner · FPS" && ghost("P").Validate().valid,"locked ViceHook reload warning");
        Check(ghost("F9").Validate().keyboard[2]=="Darner · FPS","Darner takes priority over ViceHook");
        File.Delete(hook);
        string custom=Path.Combine(profile,"custom.ini");
        File.WriteAllText(custom,"Y=P\n");
        Environment.SetEnvironmentVariable("DARNER_MNK_BINDINGS",custom);
        Check(ghost("G").Validate().shared[2]==null && ghost("P").Validate().shared[2]=="Darner · Y","custom binding path");
        File.WriteAllText(custom,"Y=F2,F3,F4,F11,Home,End,Page Up,Page Down,Delete,Pause,Scroll Lock\n");
        check=read().Validate();
        Check(check.valid && check.shared[0]!=null && check.effective.Take(4).SequenceEqual(new[]{"F11","F3","none","F4"}),"all keys shared, prefer the default");
        File.WriteAllText(custom,"Y=F3\n"+new string('#',65536));
        Check(read().Validate().effective[1]=="F3","ignore oversized bindings");
        File.WriteAllText(custom,"Y=F3\n\0");
        Check(read().Validate().effective[1]=="F3","ignore malformed bindings");
        Environment.SetEnvironmentVariable("DARNER_MNK_BINDINGS","bindings.ini");
        Check(read().Validate().effective[1]=="F3","ignore relative binding override");
        Environment.SetEnvironmentVariable("DARNER_MANGO_KEYS","0");
        Environment.SetEnvironmentVariable("DARNER_MNK_BINDINGS",null);
        Check(read().Validate().effective[1]=="F10","explicit environment overrides launcher");
        File.WriteAllText(launcher,"set DARNER_MANGO_KEYS=0\n");
        Environment.SetEnvironmentVariable("DARNER_MANGO_KEYS","1");
        selected.evidence="GTA VI · DARNER · Mango Menu";
        ControllerMessage("controllerRead",new Dictionary<string,object>());
        Check((string)reply["runtime"]=="darner" && read().Validate().effective[1]=="F4","desktop Darner selected");
        selected.evidence="GTA VI · Mango Menu";
        Environment.SetEnvironmentVariable("MANGO_PORT","darner");
        inGame=true;
        ControllerMessage("controllerRead",new Dictionary<string,object>());
        Check((string)reply["runtime"]=="darner" && ((System.Collections.IList)((Dictionary<string,object>)reply["check"])["effective"])[2].Equals("none"),"overlay Darner selected");
        Check(new ControllerDesigner(data,"generic").Validate().effective[2]=="F9","other runtimes unchanged");
        File.WriteAllText(file,"clean_key=Page Up\nfavorites_wheel_key=Page Up\n");
        c=new ControllerDesigner(data,"generic");
        Check(c.Hotkeys[1]=="Page Up" && c.Hotkeys[11]=="auto" && c.Validate().valid,"duplicate wheel assignment rejected on read");
        Draft(data,11,"F1","none").Save(IsRunning);
        Check(File.ReadAllText(file).Contains("favorites_wheel=0"),"repairing a duplicate wheel key does not enable the wheel");
    }
    void Cases(string root)
    {
        data=Path.Combine(root,"MangoMenu");
        Directory.CreateDirectory(data);
        string file=Path.Combine(data,"settings.ini");
        string hook=Path.Combine(root,"ViceHook.ini");
        var c=new ControllerDesigner(data,"generic");
        Check(!File.Exists(file) && c.Validate().valid && !c.Validate().dirty,"read without creating a file");
        Check(c.Pads[0]=="RB+Left" && c.Hotkeys[10]=="Insert","defaults");
        Check(c.Validate().effective.Take(4).SequenceEqual(new[]{"F11","F8","F9","F4"}),"automatic keys");
        Check(Draft(data,5,"F11","none").Validate().effective[0]=="F5","automatic spare key");
        Check(!Draft(data,5,"Insert","none").Validate().valid,"ViceHook reload");
        Check(!Draft(data,5,"auto","Left+RB").Validate().valid,"menu combo in reverse");
        Check(!Draft(data,5,"auto","RB+Right").Validate().valid,"ViceMenu");
        Check(!Draft(data,5,"auto","Up+Up").Validate().valid,"identical buttons");
        Check(!Draft(data,5,"auto","Up+Down").Validate().valid,"opposite directions");
        Check(!Draft(data,5,"auto","LB+").Validate().valid,"partial pair");
        Check(!Draft(data,11,"auto","LB+RB").Validate().valid,"wheel bumpers");
        Check(!Draft(data,11,"auto","B+Y").Validate().valid,"wheel cancel");
        Reject(()=>Draft(data,5,"Space","none"),"unsupported key");
        Reject(()=>Draft(data,0,"none","RB+Left"),"menu with no key");
        Reject(()=>Draft(data,0,"none","none"),"menu with no keyboard fallback");
        Reject(()=>Draft(data,10,"F12","none"),"ViceHook keyboard change");
        Reject(()=>Draft(data,1,"F1\nmenu_key=E","none"),"line injection");
        Reject(()=>Draft(data,1,"auto","RB+Left\nx=1").Save(IsRunning),"pad injection");
        Reject(()=>c.Edit(c.Revision,new[]{"auto"},c.Pads),"wrong number of rows");
        Reject(()=>Draft(data,3,"F12","none").Save(()=>true),"game started");
        Check(!Directory.EnumerateFiles(data).Any(),"failed saves leave no files");
        Draft(data,0,"End","none").Save(IsRunning);
        c=new ControllerDesigner(data,"generic");
        Check(c.Pads[0]=="none" && c.Validate().effective[0]=="End","menu pad disabled with custom keyboard fallback");
        Check(Draft(data,5,"auto","Left+RB").Validate().valid,"released default pair");
        Draft(data,0,"End","RB+Left").Save(IsRunning);
        Check(File.ReadAllText(file)=="menu_key=End\nmenu_pad=auto\n","restore default opening pair");
        File.WriteAllText(file,"favorites_wheel_pad= RB + lb\nmenu_pad= NoNe \n");
        c=new ControllerDesigner(data,"generic");
        Check(c.Pads[0]=="none" && c.Pads[11]=="none" && c.Validate().valid,"legacy conflicting wheel pair");
        Draft(data,0,"auto","LS+RS").Save(IsRunning);
        Check(new ControllerDesigner(data,"generic").Pads[0]=="LS+RS","rebind after upgrade");
        for (int level=0;level<=3;++level) {
            string messages="mango_messages="+level+"\r\n";
            File.WriteAllText(file,messages+"menu_pad=auto\r\n");
            Draft(data,0,"auto","none").Save(IsRunning);
            Check(File.ReadAllText(file)==messages+"menu_pad=none\r\n","preserve message level "+level);
        }
        File.Delete(file);
        Draft(data,11,"F1","none").Save(IsRunning);
        Check(File.ReadAllText(file).Contains("favorites_wheel=0"),"binding does not enable the wheel");
        File.Delete(file);
        Check(Draft(data,5,"X","none").Validate().wheelConflict,"Alt+X fallback");
        Check(Draft(data,11,"auto","Right+RB").Validate().wheelConflict,"wheel preflight detects ViceMenu");
        Draft(data,1,"F1","Y + LB").Save(IsRunning);
        Check(File.ReadAllText(file)=="clean_key=F1\nclean_pad=LB+Y\n","new settings file");
        const string text="# Mango ✓\r\nmenu_key=F12\r\n menu_key =0x7B\r\nnoclip_key=F4\r\ncolor=42\r\n"+
            "keybind.1=Shift+Alt+E|LS+RS|1|0|test|Test action|Test\r\nkeybind.2=Ctrl+Num +|1|0|page|row\r\n;keep me";
        File.WriteAllText(file,text,Encoding.UTF8);
        Check(!Draft(data,5,"F12","none").Validate().valid,"duplicate explicit key");
        Check(!Draft(data,5,"E","none").Validate().valid,"modified custom key");
        Check(!Draft(data,5,"Num +","none").Validate().valid,"legacy modified numpad plus");
        Check(!Draft(data,5,"auto","RS+LS").Validate().valid,"custom pair");
        Reject(()=>Draft(data,5,"E","none").Save(IsRunning),"save despite conflict");
        Check(File.ReadAllText(file)==text,"invalid edit unchanged");
        c=Draft(data,0,"Page Up","Left + LB");
        c.Save(IsRunning);
        string wanted=text.Replace("=0x7B","=Page Up")+"\r\nmenu_pad=LB+Left\r\n";
        Check(File.ReadAllBytes(file).SequenceEqual(Encoding.UTF8.GetPreamble().Concat(Encoding.UTF8.GetBytes(wanted))),"preserve BOM and unrelated bytes");
        c=Draft(data,5,"J","none");
        File.AppendAllText(file,"x=1\n");
        Reject(()=>c.Save(IsRunning),"external settings change");
        File.WriteAllText(hook,"[keys]\r\nreload_key=0x7B\r\nconsole_key=Q\r\n");
        Check(!Draft(data,5,"Q","none").Validate().valid,"ViceHook console");
        Check(!Draft(data,5,"F12","none").Validate().valid,"ViceHook moved reload");
        Check(Draft(data,5,"Insert","none").Validate().valid,"released Insert");
        c=Draft(data,5,"K","none");
        File.WriteAllText(hook,"[keys]\r\nreload_key=K\r\n");
        Reject(()=>c.Save(IsRunning),"external hook change");
        File.WriteAllText(file,"keybind.1=Alt+X|none|0|1|page|row\n");
        Check(new ControllerDesigner(data,"generic").Validate().wheelConflict,"custom Alt+X");
        Check(!Draft(data,11,"F1","none").Validate().valid,"cannot activate a conflicting wheel shortcut");
        Check(Draft(data,5,"F1","none").Validate().valid,"independent actions remain editable");
        File.WriteAllText(file,"menu_key=F11\nnoclip_key=F4\n");
        Check(new ControllerDesigner(data,"shadder").Validate().effective.Take(4).SequenceEqual(new[]{"F4","F3","F2","Home"}),"SHADDER migration");
        Check(new ControllerDesigner(data,"nerr").Validate().effective[3]=="F5","Nerr migration");
        foreach (var runtime in new[]{"generic","vodka","shadder","minixs","nerr","larp","darner","ocean-drive","larp-more-better"}) {
            c=new ControllerDesigner(data,runtime);
            Check(c.Validate().valid,runtime+" defaults");
        }
        Check(!ControllerMessage("other",new Dictionary<string,object>()),"ignore other actions");
        ControllerMessage("controllerRead",new Dictionary<string,object>{{"ticket",1}});
        Check((string)reply["runtime"]=="vodka","runtime from target");
        var payload=reply;
        ((System.Collections.IList)payload["keys"])[5]="F8";
        ControllerMessage("controllerCheck",payload);
        Check(!(bool)((Dictionary<string,object>)reply["check"])["valid"],"reserved runtime shortcut");
        ControllerMessage("controllerSave",payload);
        Check((string)reply["type"]=="controllerError","host denies invalid draft");
        ((System.Collections.IList)payload["keys"])[5]="Page Down";
        inGame=true;
        ControllerMessage("controllerSave",payload);
        Check((string)reply["code"]=="running","overlay cannot save");
        inGame=false;
        ControllerMessage("controllerSave",payload);
        Check((string)reply["type"]=="controllerSave" && File.ReadAllText(file).Contains("waypoint_key=Page Down"),"validated host save");
        ControllerMessage("controllerSave",payload);
        Check((string)reply["code"]=="changed","stale message");
        File.WriteAllBytes(file,new byte[]{255,255,255});
        RejectInvalidUtf8();
        File.WriteAllBytes(file,new byte[256*1024+1]);
        Reject(()=>new ControllerDesigner(data,"generic"),"oversized file");
    }
    void RejectInvalidUtf8()
    {
        ControllerMessage("controllerRead",new Dictionary<string,object>());
        Check((string)reply["type"]=="controllerError","invalid UTF-8 rejected");
    }
    static void Main()
    {
        string root=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"controls-"+Guid.NewGuid().ToString("N"));
        try {
            foreach (string name in new[]{"MANGO_PORT","DARNER_MANGO_KEYS","DARNER_MNK_BINDINGS"}) Environment.SetEnvironmentVariable(name,null);
            new MangoManager().Cases(root);
            new MangoManager().Darner(root);
            Console.WriteLine("Controller Designer passed {0} checks",checks);
        } finally { if (Directory.Exists(root)) Directory.Delete(root,true); }
    }
}
