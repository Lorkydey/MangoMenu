using System;
using System.IO;
using System.Linq;
using System.Diagnostics;
using System.Text;
using System.Collections.Generic;

internal static class DiscoveryTest
{
    static int checks;
    static void Check(bool success,string detail)
    {
        if (!success) throw new Exception("Discovery: "+detail);
        ++checks;
    }

    static void Put(string root,string name,string text)
    {
        Directory.CreateDirectory(root);
        File.WriteAllText(Path.Combine(root,name),text,Encoding.ASCII);
    }

    static void Cases(string root)
    {
        var g=Path.Combine(root,"GTA VI");
        var marker=Path.Combine(g,"game_scarlett_master.exe");
        Put(g,"game_scarlett_master.exe","MZ Windows");
        Check(!Discovery.IsGame(g) && Discovery.Inspect(marker).Count==0,"exe alone");
        Put(g,"levels.rpf","9FPR");
        Put(g,"common.rpf","unrelated archive");
        Check(!Discovery.IsGame(g),"foreign archive");
        Put(g,"common.rpf","9FPR");
        Check(Discovery.IsGame(g),"real headers");
        Check(Discovery.Inspect(marker).Single().mods=="","game not a runtime");
        Check(!Directory.Exists(Path.Combine(g,"mods")),"detection never writes");
        string profile=Path.Combine(g,"Mango Menu");
        string manager=Path.Combine(profile,"Mango Manager");
        string mods=Path.Combine(profile,"mods");
        Directory.CreateDirectory(manager);
        Directory.CreateDirectory(mods);
        Check(Discovery.Inspect(profile).Single().mods==mods,"empty first install");
        Put(mods,"MangoMenu.asi","file");
        Put(mods,"ViceHook.dll","file");
        Put(profile,"Lancer.ps1","'mods\\MangoMenu.asi' = '"+new string('a',64)+"'");
        Check(Discovery.Inspect(mods).Single().guarded,"profile pin");
        Put(profile,"Lancer.ps1","Get-FileHash 'mods\\MangoMenu.asi'");
        Check(Discovery.Inspect(g).Single().guarded,"profile script");
        Put(profile,"Lancer.ps1","no profile pin");
        Check(!Discovery.Inspect(g).Single().guarded,"free profile");
        string other=Path.Combine(root,"Unknown","mods");
        Directory.CreateDirectory(other);
        Check(Discovery.Inspect(other).Count==0,"unverified folder");
        Check(Discovery.Inspect(other,g).Single().mods==other,"explicit pairing");
        string loader=Path.Combine(g,"VODKA","portable");
        Put(loader,"vodka.exe","MZ loader");
        var newMods=Path.Combine(loader,"mods");
        Check(Discovery.Inspect(loader).Single().mods==newMods,"runtime");
        Check(Discovery.Inspect(newMods,g).Single().mods==newMods,"missing re-inspection");
        Check(!Directory.Exists(newMods),"no implicit creation");
        string outside=Path.Combine(root,"LARP");
        Put(outside,"game-dir.txt",g);
        Put(outside,"larp.exe","MZ runtime");
        Check(Discovery.Inspect(outside).Single().game==g,"runtime hint");
        var darner=Path.Combine(root,"GTX");
        Put(darner,"game-dir.txt",g);
        Put(Path.Combine(darner,"mods"),"MangoMenu.asi","file");
        Put(Path.Combine(darner,"native"),"darner.exe","invalid");
        Check(!Discovery.Inspect(darner).Single().evidence.Contains("DARNER"),"ignore invalid nested runtime");
        Put(Path.Combine(darner,"native"),"darner.exe","MZ runtime");
        Check(Discovery.Inspect(darner).Single().evidence.Contains("DARNER") &&
              Discovery.Inspect(Path.Combine(darner,"mods")).Single().evidence.Contains("DARNER"),"nested Darner profile");
        Put(Path.Combine(g,"Backups","mods"),"MangoMenu.asi","file");
        Put(Path.Combine(g,"QA-test","mods"),"MangoMenu.asi","file");
        var matches=Discovery.Inspect(g);
        Check(matches.Count==2 && matches[0].mods==mods && matches[1].mods==newMods,"priority and exclusions");
        foreach (var path in new[]{null,"","..\\mods",@"\\server\share\mods",@"\\?\C:\games",@"C:\bad|path",marker+":stream"})
            Check(!Discovery.IsGame(path) && Discovery.Inspect(path).Count==0,"invalid or remote path");
        string badFile=Path.Combine(g,"data.txt");
        Put(g,"data.txt","x");
        Check(Discovery.Inspect(badFile).Count==0,"random file");
        Put(loader,"mods","regular file");
        Check(Discovery.Inspect(loader).Count==0,"file instead of folder");
    }

    public static void Main(string[] args)
    {
        if (args.Length==1) {
            var clock=Stopwatch.StartNew();
            var items=Discovery.Scan(args[0]);
            foreach (var item in items) {
                Console.WriteLine("{0} | {1} | {2} | pinned={3}",item.label,item.mods,item.evidence,item.guarded);
                if (item.mods!="")
                    Check(Discovery.Inspect(item.mods,item.game).Any(x=>x.game==item.game&&x.mods==item.mods),"revalidation");
            }
            Console.WriteLine("Read-only scan took {0} ms",clock.ElapsedMilliseconds);
        }
        else {
            var tmp=Path.Combine(Path.GetTempPath(),"MangoDiscovery-"+Guid.NewGuid().ToString("N"));
            if (Directory.Exists(tmp)) throw new IOException("Sandbox already in use");
            Directory.CreateDirectory(tmp);
            try { Cases(tmp); }
            finally { Directory.Delete(tmp,true); }
        }
        Console.WriteLine("PASS Discovery checks: "+checks);
    }
}
