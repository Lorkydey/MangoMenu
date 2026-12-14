using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Text;
using R=MangoUpdate.Release;
using A=MangoUpdate.Asset;
using M=MangoUpdate;
class UpdateTests {
    static void Check(bool ok){ if (!ok) throw new Exception("Test failed"); }
    static void Reject(Action a){try{a();}catch(InvalidDataException){return;} throw new Exception("Not rejected");}
    static byte[] Blob(string value){
        byte[] b=new byte[4096];
        Encoding.ASCII.GetBytes("MZ"+value).CopyTo(b,0);
        return b;
    }
    static int Main(string[] args){
        ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
        if(args.Length==1 && args[0]=="--online") {
            R r=M.Latest("v1.1.0-beta.1"); A a=M.Package(r);
            Console.WriteLine("Validated GitHub release metadata: "+r.tag_name+" "+a.name);
            var pair=M.Validate(r,M.Fetch(a));
            Console.WriteLine("Verified pair: "+M.Hash(pair[0])+" "+M.Hash(pair[1]));return 0;
        }
        Check(M.Compare("v1.2.0-beta.10","v1.2.0-beta.9")>0);
        Check(M.Compare("v1.2.0","v1.2.0-rc.2")>0);
        Check(M.Compare("v1.2.0-beta.2","v1.2.0-beta.2")==0);
        Check(M.Parts("v1.0.0-beta.1/xx")==null && M.Parts("v01.0.0")==null);
        var rows=new[]{new R{tag_name="v2.0.0-beta.1",prerelease=true},new R{tag_name="v1.0.2"},new R{tag_name="v3.0.0",draft=true},new R{tag_name="latest"}};
        Check(M.Select(rows,"v1.0.0")==rows[1] && M.Select(rows,"v1.0.1-beta.3")==rows[0]);
        Reject(()=>M.Select(new R[0],"v0.0.1"));
        Check(!M.Allowed(new Uri("http://github.com/x")) && !M.Allowed(new Uri("https://github.com.invalid/")));
        string tag=rows[1].tag_name;
        string name="MangoMenu-1.0.2-win64.zip";
        A a1=new A{name=name,state="uploaded",browser_download_url="https://github.com/Lorkydey/MangoMenu/releases/download/"+tag+"/"+name};
        rows[1].assets=new[]{a1};
        var pair1=new[]{Blob("MANGO-MENU:1.0.2/Kerosene:test"),Blob("bridge")};
        var bytes=new MemoryStream();
        using(var z=new ZipArchive(bytes,ZipArchiveMode.Create,true)){
            for(int i=0;i<2;i++) using(var f=z.CreateEntry("mods/"+M.Names[i]).Open()) f.Write(pair1[i],0,pair1[i].Length);
            z.CreateEntry("../settings.ini");
        }
        byte[] archive=bytes.ToArray();
        a1.digest="sha256:"+M.Hash(archive).ToLowerInvariant();a1.size=archive.Length;
        var got=M.Validate(rows[1],archive);
        archive[3]^=1; Reject(()=>M.Validate(rows[1],archive));
        a1.browser_download_url="https://example.net/"+name;Reject(()=>M.Package(rows[1]));
        string mods=Path.GetFullPath("out/test/upgrade");
        string dir=Directory.CreateDirectory(Path.Combine(mods,"MangoMenu","updates")).FullName;
        var original=Blob("old");
        foreach(string n in M.Names)File.WriteAllBytes(Path.Combine(mods,n),original);
        string ini=Path.Combine(mods,"MangoMenu","settings.ini");
        File.WriteAllText(ini,"unchanged");
        string[] hashes={M.Hash(original),M.Hash(original)};
        Reject(()=>M.Apply(mods,tag,got,new[]{"bad","bad"}));
        using(var hold=File.Open(Path.Combine(mods,M.Names[1]),FileMode.Open,FileAccess.Read,FileShare.Read)){
            bool failed=false;
            try {M.Apply(mods,tag,got,hashes);} catch(IOException){failed=true;}
            Check(failed && File.ReadAllBytes(Path.Combine(mods,M.Names[0])).SequenceEqual(original));
        }
        M.Apply(mods,tag,got,hashes);
        Check(File.Exists(Path.Combine(dir,"installed.txt")) && File.ReadAllText(ini)=="unchanged");
        for(int i=0;i<2;i++)Check(File.ReadAllBytes(Path.Combine(mods,M.Names[i])).SequenceEqual(got[i]));
        Console.WriteLine("PASS channels, ordering, host, digest, ZIP, user changes, rollback, install and settings");
        return 0;
    }
}
