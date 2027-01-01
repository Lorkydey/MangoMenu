using System;
using System.IO;
using System.Linq;
using System.Web.Script.Serialization;
using System.Runtime.InteropServices;

internal static class ExternalModsTest
{
    static int checks;
    static void Check(bool ok)
    {
        if(!ok)throw new Exception("Inventory check "+(checks+1)+" failed");
        checks++;
    }
    static string root;
    static string Put(string file)
    {
        var path=Path.Combine(root,file);
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        File.WriteAllText(path,"inert fixture");
        return path;
    }
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode)]
    static extern bool CreateHardLink(string link,string source,IntPtr security);

    static void Test()
    {
        var mods=Path.Combine(root,"mods");
        var plugin=Put(@"mods\Example.ASI");
        var other=Put(@"plugins\Set\example.asi");
        Put(@"mods\Example.dll");
        Put(@"mods\ViceHook.dll");
        Put(@"mods\MangoMenu.asi");
        Put(@"mods\ScriptHookVDotNet.asi");
        Put(@"VISE\scripts\demo.LUA.disabled");
        Put(@"scripts\Nested\Unknown.js");
        Put(@"scripts\Nested\thing.cs");
        Put(@"mods\MangoMenu\resources.js");
        Put(@"mods\PhoneSDK\apps\tool.js");
        Put(@"mods\Saves\story.asi");
        Put(@"scripts\node_modules\dependency.js");
        Put(@"other\scripts\ignored.cs");
        Put(@"mods\fake.asi.exe");
        Put(@"mods\hidden.asi.disabled.disabled");
        Put(@"mods\never.bak");
        Put(@"mods\never.rpf");
        Put(@"mods\Conflict.asi");
        Put(@"mods\Conflict.asi.disabled");
        var inventory=ExternalMods.Scan(mods,false,false);
        Check(!inventory.Partial && inventory.Items.Length==11);
        Check(inventory.Items.Count(r=>r.reason=="protected")==4);
        Check(inventory.Items.Count(r=>r.reason=="conflict")==2);
        Check(inventory.Items.Count(r=>r.duplicate)==4);
        var row=inventory.Items.Single(r=>r.file=="Example.ASI");
        Check(row.toggleable&&row.enabled&&row.bytes==13&&row.path=="mods/Example.ASI"&&row.ext=="asi");
        var json=new JavaScriptSerializer().Serialize(inventory.Items);
        Check(!json.Contains("identity")&&!json.Contains("volume")&&!json.Contains("fixture")&&!json.Contains(":"+@"\\"));
        Check(inventory.Toggle("../mods/Example.ASI",false,()=>false)=="changed");
        Check(inventory.Toggle(row.id,true,()=>false)=="changed");
        Check(inventory.Toggle(row.id,false,()=>true)=="running");
        int calls=0;
        Check(inventory.Toggle(row.id,false,()=>++calls==2)=="running");
        Check(File.Exists(plugin)&&!File.Exists(plugin+".disabled"));
        Check(inventory.Toggle(inventory.Items.First(r=>r.name=="MangoMenu").id,false,()=>false)=="protected");
        Check(inventory.Toggle(row.id,false,()=>false)=="");
        Check(!File.Exists(plugin)&&File.ReadAllText(plugin+".disabled")=="inert fixture"&&File.Exists(other));
        var guarded=ExternalMods.Scan(mods,true,false);
        Check(guarded.Items.Single(r=>r.name=="Example"&&r.ext=="asi").reason=="protected");
        var playing=ExternalMods.Scan(mods,false,true);
        Check(playing.Running&&playing.Items.All(r=>!r.toggleable));
        Check(playing.Toggle(playing.Items.First(r=>r.ext=="lua").id,true,()=>false)=="running");
        var again=ExternalMods.Scan(mods,false,false);
        Check(again.Toggle(row.id,false,()=>false)=="changed");
        var old=again.Items.Single(r=>r.file=="Example.ASI.disabled");
        Check(again.Toggle(old.id,true,()=>false)=="");
        Check(File.ReadAllText(plugin)=="inert fixture");
        Check(again.Toggle(again.Items.First(r=>r.ext=="lua").id,true,()=>false)=="");
        Check(File.Exists(Path.Combine(root,@"VISE\scripts\demo.LUA")));
        var cs=again.Items.First(r=>r.ext=="cs");
        Put(@"scripts\Nested\thing.cs.disabled");
        Check(again.Toggle(cs.id,false,()=>false)=="conflict");
        var js=again.Items.First(r=>r.ext=="js");
        File.AppendAllText(Path.Combine(root,js.path),"updated");
        Check(again.Toggle(js.id,false,()=>false)=="changed");
        Put(@"bin\plugins\VISE\scripts\inside.lua");
        Put(@"bin\plugins\VISE.asi");
        Put(@"bin\scripts\inside.cs");
        Put(@"bin\mods\plugin.js");
        Put(@"bin\system.dll");
        Put(@"profile.asi");
        Put(@"bin\standalone.asi");
        Put(@"sibling\mods\outside.asi");
        Put(@"sibling\scripts\other.lua");
        Put(@"root-not-script.js");
        var nested=ExternalMods.Scan(mods,false,false);
        Check(nested.Items.Any(r=>r.path=="bin/plugins/VISE/scripts/inside.lua"&&r.toggleable));
        Check(nested.Items.Any(r=>r.path=="bin/plugins/VISE.asi"&&r.reason=="protected"));
        Check(nested.Items.Any(r=>r.path=="bin/scripts/inside.cs"&&r.toggleable));
        Check(nested.Items.Any(r=>r.path=="bin/mods/plugin.js"&&r.toggleable));
        Check(nested.Items.Any(r=>r.path=="profile.asi"&&r.toggleable));
        Check(nested.Items.Any(r=>r.path=="bin/standalone.asi"&&r.toggleable));
        Check(!nested.Items.Any(r=>r.name=="outside"||r.name=="other"||r.name=="system"||r.name=="root-not-script"));
        Put(@"mods\Kerosene.asi");
        var competing=ExternalMods.Scan(mods,false,false);
        Check(competing.Toggle(competing.Items.Single(r=>r.name=="Kerosene").id,false,()=>false)=="");
        Check(ExternalMods.Scan(mods,false,false).Items.Single(r=>r.name=="Kerosene").reason=="conflict");
        var readOnly=Put(@"mods\Locked.asi");
        using(var file=File.Open(readOnly,FileMode.Open,FileAccess.ReadWrite,FileShare.None)){
            var scan=ExternalMods.Scan(mods,false,false);
            Check(scan.Items.Any(r=>r.name=="ViceHook"));
            var item=scan.Items.FirstOrDefault(r=>r.name=="Locked");
            Check(item==null||scan.Toggle(item.id,false,()=>false)=="unavailable");
        }
        var sameName=Put(@"mods\Replaced.asi");
        var oldScan=ExternalMods.Scan(mods,false,false);
        var original=oldScan.Items.Single(r=>r.name=="Replaced");
        File.Move(sameName,sameName+".old");
        Put(@"mods\Replaced.asi");
        File.SetLastWriteTimeUtc(sameName,File.GetLastWriteTimeUtc(sameName+".old"));
        Check(oldScan.Toggle(original.id,false,()=>false)=="changed");
        var installer=Put(@"mods\Driver.asi");
        if(CreateHardLink(Path.Combine(root,@"mods\Also.asi"),installer,IntPtr.Zero))
            Check(ExternalMods.Scan(mods,false,false).Items.Count(r=>(r.name=="Driver"||r.name=="Also")&&!r.toggleable)==2);
        Put(@"mods\deep\1\2\3\4\5\6\7\8\9\ignored.asi");
        var limited=ExternalMods.Scan(mods,false,false);
        Check(limited.Partial&&!limited.Items.Any(r=>r.name=="ignored"));
        Check(ExternalMods.Page("ped-wanted-911")=="https://gta6-mods.fr/ped-wanted-911/");
        Check(ExternalMods.Page("mod--slug")=="https://gta6-mods.fr/mod--slug/");
        Check(ExternalMods.Page(new string('a',200))!=null);
        Check(ExternalMods.Page("en/real--mod-1")=="https://gta6-mods.fr/en/real--mod-1/");
        Check(ExternalMods.Page("en/"+new string('a',200))!=null);
        foreach(var bad in new[]{null,"","..","_other","/path","mod/slug","x.y","a%2fb","X","abc\n","https://host",new string('a',201),"en/","en//test","fr/test","en/../test","en/a/b","en/target?query","en/"+new string('a',201)})
            Check(ExternalMods.Page(bad)==null);
    }
    static void Main()
    {
        root=Path.Combine(Path.GetTempPath(),"MangoInventory-"+Guid.NewGuid().ToString("N"));
        if(Directory.Exists(root))throw new IOException();
        Directory.CreateDirectory(root);
        try{Test();}
        finally{Directory.Delete(root,true);}
        Console.WriteLine("PASS inventory and safe file switches: "+checks);
    }
}
