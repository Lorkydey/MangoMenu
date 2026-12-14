// Standalone .NET Framework helper. No credentials, elevation, shell or updater service.
using System;
using System.IO;
using System.IO.Compression;
using System.Diagnostics;
using System.Linq;
using System.Net;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

internal static class MangoUpdate {
    const string Repo = "Lorkydey/MangoMenu";
    const string Feed = "https://api.github.com/repos/" + Repo + "/releases?per_page=100";
    const int MaxZip = 32 * 1024 * 1024;
    internal class Asset {
        public string name, digest, browser_download_url, state;
        public long size;
    }
    internal class Release {
        public string tag_name;
        public bool draft, prerelease;
        public Asset[] assets;
    }
    static readonly Regex Tag = new Regex(@"\Av(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})(?:-(alpha|beta|rc)\.([1-9][0-9]{0,5}))?\z");
    internal static int[] Parts(string tag) {
        Match m=Tag.Match(tag ?? "");
        if (!m.Success) return null;
        return new []{int.Parse(m.Groups[1].Value),int.Parse(m.Groups[2].Value),int.Parse(m.Groups[3].Value),
            Array.IndexOf(new[]{"alpha","beta","rc",""},m.Groups[4].Value),
            m.Groups[5].Success ? int.Parse(m.Groups[5].Value) : 0};
    }
    internal static int Compare(string a,string b) {
        int[] x=Parts(a), y=Parts(b);
        Require(x!=null && y!=null);
        for (int i=0;i<x.Length;i++) if (x[i]!=y[i]) return x[i].CompareTo(y[i]);
        return 0;
    }
    static void Require(bool ok) { if (!ok) throw new InvalidDataException("Invalid update"); }
    internal static Release Select(Release[] rows,string current) {
        Require(rows!=null && Parts(current)!=null);
        bool beta=Parts(current)[3]<3;
        Release best=null;
        foreach (var r in rows) {
            if (r==null || r.draft || Parts(r.tag_name)==null) continue;
            if (!beta && (r.prerelease || Parts(r.tag_name)[3]<3)) continue;
            if (best==null || Compare(r.tag_name,best.tag_name)>0) best=r;
        }
        Require(best!=null);
        return best;
    }
    internal static Asset Package(Release r) {
        Require(Parts(r.tag_name)!=null && r.assets!=null);
        string name="MangoMenu-"+r.tag_name.Substring(1)+"-win64.zip";
        var a=r.assets.Single(x=>x!=null && x.name==name);
        Require(a.state=="uploaded" && a.size>0 && a.size<=MaxZip &&
                a.browser_download_url=="https://github.com/"+Repo+"/releases/download/"+r.tag_name+"/"+name &&
                Regex.IsMatch(a.digest ?? "",@"\Asha256:[0-9a-f]{64}\z"));
        return a;
    }
    internal static string Hash(byte[] bytes) {
        using (var h=SHA256.Create()) return BitConverter.ToString(h.ComputeHash(bytes)).Replace("-","");
    }
    static string FileHash(string file) {return Hash(File.ReadAllBytes(file));}
    static byte[] Read(Stream stream,int limit) {
        using (var output=new MemoryStream()) {
            var buf=new byte[65536];
            int n;
            while((n=stream.Read(buf,0,buf.Length))>0) {
                Require(output.Length+n<=limit);
                output.Write(buf,0,n);
            }
            return output.ToArray();
        }
    }
    internal static bool Allowed(Uri u) {
        return u.Scheme=="https" && u.IsDefaultPort && u.UserInfo=="" &&
            (u.Host=="api.github.com" || u.Host=="github.com" ||
             u.Host=="release-assets.githubusercontent.com" || u.Host=="objects.githubusercontent.com");
    }
    static byte[] Get(string url,int max) {
        var uri=new Uri(url);
        for(int i=0;i<4;i++) {
            Require(Allowed(uri));
            var req=(HttpWebRequest)WebRequest.Create(uri);
            req.UserAgent="MangoMenu-Updater/1";
            req.AllowAutoRedirect=false;
            req.Timeout=15000;
            req.ReadWriteTimeout=20000;
            req.UseDefaultCredentials=false;
            using(var res=(HttpWebResponse)req.GetResponse()) {
                int code=(int)res.StatusCode;
                if (code==301 || code==302 || code==303 || code==307 || code==308) {
                    uri=new Uri(uri,res.Headers["Location"]); continue;
                }
                Require(code==200 && res.ContentLength<=max);
                using(var stream=res.GetResponseStream()) return Read(stream,max);
            }
        }
        throw new InvalidDataException();
    }
    internal static byte[] Fetch(Asset a){return Get(a.browser_download_url,MaxZip);}
    internal static Release Latest(string current) {
        var json=Encoding.UTF8.GetString(Get(Feed,4194304));
        var parser=new JavaScriptSerializer {MaxJsonLength=4194304,RecursionLimit=30};
        return Select(parser.Deserialize<Release[]>(json),current);
    }
    internal static byte[][] Validate(Release r,byte[] zip) {
        var asset=Package(r);
        Require(zip.Length==asset.size && "sha256:"+Hash(zip).ToLowerInvariant()==asset.digest);
        using(var z=new ZipArchive(new MemoryStream(zip),ZipArchiveMode.Read)) {
            Require(z.Entries.Count<=2000);
            var pair=new byte[2][];
            for(int i=0;i<2;i++) {
                string name="mods/"+Names[i];
                var e=z.Entries.Single(x=>x.FullName.Replace('\\','/')==name);
                Require(e.Length>1024 && e.Length<=MaxZip);
                using(var s=e.Open()) pair[i]=Read(s,(int)e.Length);
                Require(pair[i].Length==e.Length && pair[i][0]==77 && pair[i][1]==90);
            }
            Require(Encoding.ASCII.GetString(pair[0]).Contains("MANGO-MENU:"+r.tag_name.Substring(1)+"/Kerosene:"));
            return pair;
        }
    }
    internal static readonly string[] Names={"MangoMenu.asi","ViceHook.dll"};
    static void Plain(string p) {
        Require((File.GetAttributes(p)&FileAttributes.ReparsePoint)==0);
    }
    static string[] Originals(string mods) {
        return Names.Select(n=>{string f=Path.Combine(mods,n); Plain(f); return FileHash(f);}).ToArray();
    }
    static void WriteAtomic(string path,string text) {
        string tmp=path+"."+Guid.NewGuid().ToString("N");
        File.WriteAllText(tmp,text,Encoding.ASCII);
        if(File.Exists(path)) {Plain(path);File.Replace(tmp,path,null);}
        else File.Move(tmp,path);
    }
    // A verified, versioned pair. No archive paths or scripts are extracted.
    internal static void Apply(string mods,string tag,byte[][] pair,string[] before) {
        string work=Path.Combine(mods,"MangoMenu","updates");
        Plain(mods);Plain(Path.Combine(mods,"MangoMenu"));Plain(work);
        Require(Parts(tag)!=null && before.SequenceEqual(Originals(mods)));
        string rollback=Path.Combine(work,"backup-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(rollback);
        string receipt=Path.Combine(work,"installed.txt");
        if(File.Exists(receipt)) { Plain(receipt);File.Copy(receipt,Path.Combine(rollback,"installed.txt")); }
        int count=0;
        try {
            for(int i=0;i<2;i++) {
                string name=Names[i], dest=Path.Combine(mods,name);
                string temp=Path.Combine(rollback,name+".new");
                File.WriteAllBytes(temp,pair[i]);
                Require(FileHash(temp)==Hash(pair[i]) && FileHash(dest)==before[i]);
                File.Replace(temp,dest,Path.Combine(rollback,name));
                count++;
                Require(FileHash(dest)==Hash(pair[i]));
            }
            WriteAtomic(receipt,tag+"\n"+Hash(pair[0])+"\n"+Hash(pair[1])+"\n");
        } catch {
            while(count>0) {
                string name=Names[--count];
                File.Replace(Path.Combine(rollback,name),Path.Combine(mods,name),null);
            }
            throw;
        }
    }
    static int Run(string[] args) {
        Require(args.Length==3 && (args[0]=="check" || args[0]=="install") && Parts(args[1])!=null);
        int pid=int.Parse(args[2]);
        var dir=new DirectoryInfo(AppDomain.CurrentDomain.BaseDirectory);
        Require(dir.Name=="MangoMenu" && dir.Parent!=null);
        var mods=dir.Parent.FullName;
        string work=Directory.CreateDirectory(Path.Combine(dir.FullName,"updates")).FullName;
        Plain(dir.FullName);Plain(work);
        string result=Path.Combine(work,"result-"+Process.GetCurrentProcess().Id+".txt");
        using(var game=Process.GetProcessById(pid)) {
            Require(!game.HasExited);
            var release=Latest(args[1]);
            string tag=release.tag_name;
            bool available=Compare(tag,args[1])>0;
            if(!available || args[0]=="check") {
                WriteAtomic(result,(available?"new ":"current ")+tag);
                return 0;
            }
            var before=Originals(mods);
            Require(Encoding.ASCII.GetString(File.ReadAllBytes(Path.Combine(mods,Names[0]))).Contains(
                "MANGO-MENU:"+args[1].Substring(1)+"/Kerosene:"));
            var asset=Package(release);
            byte[][] pair=Validate(release,Fetch(asset));
            WriteAtomic(result,"ready "+tag);
            game.WaitForExit();
            Apply(mods,tag,pair,before);
            WriteAtomic(Path.Combine(work,"last.txt"),"installed "+tag);
        }
        return 0;
    }
    public static int Main(string[] args) {
        ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
        try {return Run(args);}
        catch(Exception ex) {
            if(args.Length>0 && args[0]=="install") {
                try {WriteAtomic(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"updates","last.txt"),"error");}
                catch(IOException){} catch(UnauthorizedAccessException){}
            }
            Console.Error.WriteLine("Update unavailable: "+ex.GetType().Name);
            return 1;
        }
    }
}
