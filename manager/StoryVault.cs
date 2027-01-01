using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Collections.Generic;
using System.Globalization;
using System.Security.Cryptography;
using System.Text.RegularExpressions;

// VODKA XGameSave, versioned story containers only. Never copy Player,
// SettingsProfileSettings, credentials, or profile identifiers to a share.
internal static class StoryVault
{
    internal const string Title = "00000000-0000-0000-0000-00007952987a";
    const int MaxTotal = 16 * 1024 * 1024;
    static readonly byte[] Magic = Encoding.ASCII.GetBytes("MangoSave/1/7952987A\n");
    static readonly UTF8Encoding Utf8 = new UTF8Encoding(false, true);
    internal sealed class Slot
    {
        internal string Name, Revision;
        internal byte[] Manifest;
        internal byte[][] Parts;
        internal DateTime Date;
        internal long Length {get{return Parts.Sum(p=>p.LongLength);}}
    }
    static void Check(bool value) { if (!value) throw new InvalidDataException(); }
    static byte[] Hash(byte[] bytes) {using(var sha=SHA256.Create())return sha.ComputeHash(bytes);}
    static void Plain(string path,bool directory)
    {
        FileAttributes f=File.GetAttributes(path);
        Check((f & FileAttributes.ReparsePoint)==0 && directory==((f & FileAttributes.Directory)!=0));
    }
    internal static void Folder(string path)
    {
        Check(!String.IsNullOrEmpty(path) && !path.StartsWith(@"\\",StringComparison.Ordinal));
        for(var d=new DirectoryInfo(path);d!=null;d=d.Parent)Plain(d.FullName,true);
    }
    internal static string Locate(string saves)
    {
        Folder(saves);
        Check(String.Equals(Path.GetFileName(saves),"saves",StringComparison.OrdinalIgnoreCase));
        var profiles=Directory.GetDirectories(saves).Where(p=>Regex.IsMatch(Path.GetFileName(p),@"\A[0-9a-fA-F]{16}\z"))
            .Select(p=>Path.Combine(p,Title)).Where(Directory.Exists).ToArray();
        Check(profiles.Length==1);
        Folder(profiles[0]);
        return profiles[0];
    }
    internal static string Container(string name)
    {
        Check(Regex.IsMatch(name,@"\ASARC[0-9]{4}\z"));
        ulong h=0xcbf29ce484222325UL;
        foreach(byte b in Encoding.ASCII.GetBytes(name))h=unchecked((h^b)*0x100000001b3UL);
        return name+"~"+h.ToString("x16",CultureInfo.InvariantCulture);
    }
    static string[] Fields(byte[] bytes)
    {
        Check(bytes.Length<=65536);
        var values=new List<string>();
        using(var rd=new BinaryReader(new MemoryStream(bytes))){
            while(rd.BaseStream.Position<bytes.Length){
                int n=rd.ReadInt32();
                Check(values.Count<34 && n>=0 && n<=4096 && n<=bytes.Length-rd.BaseStream.Position);
                values.Add(Utf8.GetString(rd.ReadBytes(n)));
            }
        }
        Check(values.Count>=3 && values.Skip(2).All(x=>!String.IsNullOrEmpty(x)) &&
              values.Skip(2).Distinct(StringComparer.Ordinal).Count()==values.Count-2);
        Container(values[0]);
        return values.ToArray();
    }
    static byte[] Read(string path,int max)
    {
        Plain(path,false);
        using(var f=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read))
        using(var rd=new BinaryReader(f)){
            Check(f.Length>0 && f.Length<=max);
            int size=(int)f.Length;
            byte[] result=rd.ReadBytes(size);
            Check(result.Length==size);
            return result;
        }
    }
    static Slot ReadRevision(string dir)
    {
        Folder(dir);
        var folder=new DirectoryInfo(dir);
        Check(Regex.IsMatch(folder.Name,@"\Av[1-9][0-9]{0,18}\z"));
        var result=new Slot{Manifest=Read(Path.Combine(dir,"manifest"),65536)};
        var fields=Fields(result.Manifest);
        result.Name=fields[0];
        Check(String.Equals(folder.Parent.Name,Container(result.Name),StringComparison.OrdinalIgnoreCase));
        var count=fields.Length-2;
        if(Directory.GetFileSystemEntries(dir,"blobs").Length!=0)
            Check(Read(Path.Combine(dir,"blobs"),4).SequenceEqual(BitConverter.GetBytes(count)));
        int budget=MaxTotal;
        result.Parts=new byte[count][];
        for(int i=0;i<count;i++){
            result.Parts[i]=Read(Path.Combine(dir,i.ToString(CultureInfo.InvariantCulture)),budget);
            budget-=result.Parts[i].Length;
        }
        result.Date=File.GetLastWriteTimeUtc(Path.Combine(dir,"0"));
        result.Revision=BitConverter.ToString(Hash(Encode(result))).Replace("-","");
        return result;
    }
    internal static Slot ReadStory(string container)
    {
        Folder(container);
        var versions=Directory.GetDirectories(container).Where(p=>Regex.IsMatch(Path.GetFileName(p),@"\Av[1-9][0-9]{0,18}\z"))
            .OrderByDescending(p=>Path.GetFileName(p).Length).ThenByDescending(p=>p,StringComparer.Ordinal);
        return ReadRevision(versions.FirstOrDefault()??"");
    }
    internal static Slot[] List(string title)
    {
        Folder(title);
        Check(new DirectoryInfo(title).Name.Equals(Title,StringComparison.OrdinalIgnoreCase));
        var dirs=Directory.GetFileSystemEntries(title,"SARC*");
        Check(dirs.Length<=32);
        return dirs.Select(ReadStory).OrderByDescending(x=>x.Date).ToArray();
    }
    // A fixed record stream with no paths, no decompression and a bounded
    // checksum envelope. The digest verifies integrity, not authorship.
    static byte[] Encode(Slot slot)
    {
        using(var s=new MemoryStream())
        using(var w=new BinaryWriter(s)){
            w.Write(Magic);
            w.Write(slot.Manifest.Length);w.Write(slot.Manifest);
            foreach(var part in slot.Parts){w.Write(part.Length);w.Write(part);}
            return s.ToArray();
        }
    }
    static byte[] Block(BinaryReader reader,int max)
    {
        int n=reader.ReadInt32();
        Check(n>0 && n<=max && n<=reader.BaseStream.Length-reader.BaseStream.Position);
        return reader.ReadBytes(n);
    }
    internal static Slot ImportFile(string path)
    {
        Folder(Path.GetDirectoryName(Path.GetFullPath(path)));
        var file=Read(path,MaxTotal+70000);
        Check(file.Length>Magic.Length+32);
        var bytes=file.Take(file.Length-32).ToArray();
        var digest=Hash(bytes);
        Check(digest.SequenceEqual(file.Skip(bytes.Length)));
        using(var rd=new BinaryReader(new MemoryStream(bytes))){
            Check(Magic.SequenceEqual(rd.ReadBytes(Magic.Length)));
            var slot=new Slot{Manifest=Block(rd,65536),Revision=BitConverter.ToString(digest).Replace("-","")};
            var fields=Fields(slot.Manifest);
            slot.Name=fields[0];
            slot.Parts=new byte[fields.Length-2][];
            int budget=MaxTotal;
            for(int i=0;i<slot.Parts.Length;i++){
                slot.Parts[i]=Block(rd,budget);
                budget-=slot.Parts[i].Length;
            }
            Check(rd.BaseStream.Position==bytes.Length);
            return slot;
        }
    }
    static void NewFile(string path,byte[] content)
    {
        using(var file=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            file.Write(content,0,content.Length);file.Flush(true);
        }
    }
    internal static void Export(Slot slot,string file)
    {
        Folder(Path.GetDirectoryName(Path.GetFullPath(file)));
        Check(String.Equals(Path.GetExtension(file),".mangosave",StringComparison.OrdinalIgnoreCase));
        var bytes=Encode(slot);
        NewFile(file,bytes.Concat(Hash(bytes)).ToArray());
        Check(ImportFile(file).Revision==slot.Revision);
    }
    internal static string Free(string title,Slot incoming)
    {
        var occupied=new HashSet<string>(List(title).Select(x=>x.Name),StringComparer.OrdinalIgnoreCase);
        var manual=Enumerable.Range(0,15).Select(i=>"SARC"+i.ToString("D4",CultureInfo.InvariantCulture));
        return manual.Where(x=>!occupied.Contains(x)).OrderByDescending(x=>x==incoming.Name).FirstOrDefault();
    }
    // Build a complete version outside 'saves', then atomically move a new
    // directory into a vacant slot. Directory.Move cannot replace a target.
    internal static void Install(string title,Slot incoming,string target,Func<bool> busy)
    {
        Check(!busy() && target!=null && target==Free(title,incoming));
        var baseDir=new DirectoryInfo(title).Parent.Parent;
        Check(Locate(baseDir.FullName).Equals(title,StringComparison.OrdinalIgnoreCase));
        var temp=Path.Combine(baseDir.Parent.FullName,".mango-"+Guid.NewGuid().ToString("N"));
        var container=Path.Combine(temp,Container(target));
        var revision=Path.Combine(container,"v1");
        var manifest=(byte[])incoming.Manifest.Clone();
        Check(Fields(manifest)[0]==incoming.Name && BitConverter.ToString(Hash(Encode(incoming))).Replace("-","")==incoming.Revision);
        Encoding.ASCII.GetBytes(target).CopyTo(manifest,4);
        Check(!Directory.Exists(temp));
        Directory.CreateDirectory(revision);
        Folder(revision);
        for(int i=0;i<incoming.Parts.Length;i++)NewFile(Path.Combine(revision,i.ToString(CultureInfo.InvariantCulture)),incoming.Parts[i]);
        NewFile(Path.Combine(revision,"blobs"),BitConverter.GetBytes(incoming.Parts.Length));
        NewFile(Path.Combine(revision,"manifest"),manifest);
        Slot read=ReadRevision(revision);
        Check(read.Name==target && read.Manifest.SequenceEqual(manifest) && read.Parts.Length==incoming.Parts.Length);
        for(int i=0;i<incoming.Parts.Length;i++)Check(read.Parts[i].SequenceEqual(incoming.Parts[i]));
        Check(target==Free(title,incoming) && !busy());
        Directory.Move(container,Path.Combine(title,Container(target)));
        try{Directory.Delete(temp,false);}catch(IOException){}catch(UnauthorizedAccessException){}
    }
}
