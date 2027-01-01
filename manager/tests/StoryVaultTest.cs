using System;
using System.IO;
using System.Text;
using System.Linq;

static class StoryVaultTests
{
    static int checks;
    static void Check(bool value)
    {
        if(!value)throw new Exception("Vault assertion "+checks);
        checks++;
    }
    static void Reject(Action action)
    {
        try{action();}catch(InvalidDataException){checks++;return;}catch(IOException){checks++;return;}
        throw new Exception("Unexpected success "+checks);
    }
    static string Seed(string title,string name)
    {
        string v=Path.Combine(title,StoryVault.Container(name),"v10");
        Directory.CreateDirectory(v);
        using(var writer=new BinaryWriter(File.Create(Path.Combine(v,"manifest")))){
            foreach(string field in new[]{name,"story test","game","meta"}){
                byte[] b=Encoding.UTF8.GetBytes(field);
                writer.Write(b.Length);
                writer.Write(b);
            }
        }
        File.WriteAllBytes(Path.Combine(v,"blobs"),BitConverter.GetBytes(2));
        File.WriteAllText(Path.Combine(v,"0"),"synthetic story "+name);
        File.WriteAllText(Path.Combine(v,"1"),"synthetic metadata");
        return v;
    }
    static void Main()
    {
        string dir=Path.Combine(Path.GetTempPath(),"vault-"+Guid.NewGuid().ToString("N"));
        string saves=Path.Combine(dir,"saves"),title=Path.Combine(saves,"0009000000000001",StoryVault.Title);
        string dir0=Seed(title,"SARC0000"),dir15=Seed(title,"SARC0015");
        Check(StoryVault.Locate(saves)==title);
        Check(StoryVault.Container("SARC0000")=="SARC0000~f3a9b4e1a0576c96");
        Check(StoryVault.Container("SARC0015")=="SARC0015~f3ad35e1a05a7da0");
        var originals=Directory.GetFiles(title,"*",SearchOption.AllDirectories).ToDictionary(x=>x,x=>File.ReadAllBytes(x));
        var input=StoryVault.List(title).Single(x=>x.Name=="SARC0015");
        string file=Path.Combine(dir,"roundtrip.mangosave");
        StoryVault.Export(input,file);
        Reject(()=>StoryVault.Export(input,file));
        var copy=StoryVault.ImportFile(file);
        Check(copy.Name==input.Name && copy.Revision==input.Revision && copy.Parts.Length==2);
        var target=StoryVault.Free(title,copy);
        Check(target=="SARC0001");
        Reject(()=>StoryVault.Install(title,copy,target,()=>true));
        int times=0;
        Reject(()=>StoryVault.Install(title,copy,target,()=>++times==2));
        Check(times==2 && StoryVault.List(title).Length==2);
        Reject(()=>StoryVault.Install(title,copy,"SARC0000",()=>false));
        Reject(()=>StoryVault.Install(title,copy,"../Player",()=>false));
        StoryVault.Install(title,copy,target,()=>false);
        var result=StoryVault.List(title).Single(x=>x.Name=="SARC0001");
        Check(result.Parts[0].SequenceEqual(input.Parts[0]) && result.Parts[1].SequenceEqual(input.Parts[1]));
        Reject(()=>StoryVault.Install(title,copy,target,()=>false));
        var changed=File.ReadAllBytes(file);
        changed[changed.Length/2]^=1;
        string bad=Path.Combine(dir,"bad.mangosave");
        File.WriteAllBytes(bad,changed);
        Reject(()=>StoryVault.ImportFile(bad));
        File.WriteAllBytes(bad,changed.Take(14).ToArray());
        Reject(()=>StoryVault.ImportFile(bad));
        copy.Parts[0][0]^=1;
        Reject(()=>StoryVault.Install(title,copy,"SARC0002",()=>false));
        string v=Seed(title,"SARC0002");
        File.WriteAllBytes(Path.Combine(v,"blobs"),BitConverter.GetBytes(3));
        Reject(()=>StoryVault.List(title));
        File.WriteAllBytes(Path.Combine(v,"blobs"),BitConverter.GetBytes(2));
        for(int i=3;i<15;i++)Seed(title,"SARC"+i.ToString("D4"));
        Check(StoryVault.Free(title,input)==null);
        Directory.CreateDirectory(Path.Combine(saves,"0009000000000002",StoryVault.Title));
        Reject(()=>StoryVault.Locate(saves));
        Check(dir0!=dir15);
        foreach(var pair in originals)Check(File.ReadAllBytes(pair.Key).SequenceEqual(pair.Value));
        Console.WriteLine("Save Vault passed "+checks+" checks");
    }
}
