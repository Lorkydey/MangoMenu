using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using Microsoft.Win32.SafeHandles;

// A snapshot contains only metadata. No file is loaded, executed or sent
// outside Manager. The WebView gets relative names and single-scan IDs only.
internal sealed class ExternalMods
{
    internal sealed class Row
    {
        public string id, name, file, path, ext, modified, reason;
        public bool enabled, duplicate;
        public bool toggleable { get { return reason==""; } }
        public long bytes;
        internal FileData identity;
    }

    static readonly StringComparer Same=StringComparer.OrdinalIgnoreCase;
    const int MaxFiles=1024, MaxEntries=8192, MaxFolders=512, MaxDepth=8;
    const string Suffix=".disabled";
    static readonly string[] Roots={"mods","plugins","scripts","VISE","ViceHook","ASI","ScriptHook","ScriptHookVI","ScriptHookVDotNet","VISEPlugins"};
    static readonly HashSet<string> Exclude=new HashSet<string>(new[]{
        "MangoMenu","Mango Menu","Mango Manager","MangoManager","MangoPhone","PhoneSDK","MangoPreviewCache",
        "saves","save","saved","savegames","savegame","profiles","userdata","user data","settings","backups","backup",
        "cache","logs","node_modules","vendor","__pycache__","bin","obj","temp","tmp","resources","WebView","wwwroot"
    },Same);
    static readonly Regex Core=new Regex(@"\A(?:mangomenu|mangomanager|mangophone|mangostage|mangooutfit|mangopreviewcache|vicehook.*|viceconsole.*|vise(?:loader|hook|console|core|host|vfs|runtime)?|scripthook.*|asiloader.*|.*(?:loader|scripthost)|dinput8|dsound|winmm|version|xinput13|dxgi|d3d\d+|opengl32|reshade|openiv|nativeui|phonesdk.*)\z",
        RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);

    readonly string profile;
    readonly bool guarded;
    readonly List<Row> rows=new List<Row>();
    internal Row[] Items { get { return rows.ToArray(); } }
    internal bool Partial { get; private set; }
    internal bool Running { get; private set; }

    internal static string Page(string slug)
    {
        if(String.IsNullOrEmpty(slug)||slug.Length>203||!Regex.IsMatch(slug,@"\A(?:en/)?[a-z0-9][a-z0-9-]{0,199}\z"))return null;
        return "https://gta6-mods.fr/"+slug+"/";
    }

    ExternalMods(string mods,bool guarded,bool running)
    {
        if(String.IsNullOrEmpty(mods)||!Regex.IsMatch(mods,@"\A[A-Za-z]:\\")||mods.IndexOf(':',2)>=0||
            !Same.Equals(mods,Path.GetFullPath(mods))||!Same.Equals(Path.GetFileName(mods),"mods"))throw new IOException();
        profile=Path.GetDirectoryName(mods);
        var drive=new DriveInfo(Path.GetPathRoot(mods));
        if(profile.Length<=3||(drive.DriveType!=DriveType.Fixed && drive.DriveType!=DriveType.Removable))throw new IOException();
        this.guarded=guarded;
        Running=running;
    }

    // Open each component itself, never a junction's destination. Keep
    // directories open without delete sharing until the operation completes.
    [StructLayout(LayoutKind.Sequential)]
    internal struct FileData
    {
        internal FileAttributes flags;
        internal uint createdLo, createdHi, accessLo, accessHi, writtenLo, writtenHi, volume, sizeHi, sizeLo, links, indexHi, indexLo;
        internal long Length { get { return ((long)sizeHi<<32)|sizeLo; } }
        internal long Written { get { return ((long)writtenHi<<32)|writtenLo; } }
        internal bool Matches(FileData other)
        {
            return volume==other.volume && indexHi==other.indexHi && indexLo==other.indexLo &&
                createdLo==other.createdLo && createdHi==other.createdHi && Written==other.Written && Length==other.Length;
        }
    }

    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern SafeFileHandle CreateFile(string path,uint access,uint share,IntPtr security,uint creation,uint flags,IntPtr template);
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool GetFileInformationByHandle(SafeFileHandle h,out FileData info);
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool SetFileInformationByHandle(SafeFileHandle h,int kind,byte[] buffer,uint size);

    static bool Safe(FileAttributes attrs,bool directory)
    {
        return (attrs&(FileAttributes.ReparsePoint|FileAttributes.Offline|FileAttributes.Device))==0 &&
            ((attrs&FileAttributes.Directory)!=0)==directory;
    }
    static SafeFileHandle Open(string path,bool directory,bool edit,out FileData info)
    {
        // OPEN_EXISTING, OPEN_REPARSE_POINT, BACKUP_SEMANTICS for directories.
        var h=CreateFile(path,edit?0x10080u:0x80u,edit?1u:3u,IntPtr.Zero,3,directory?0x02200000u:0x00200000u,IntPtr.Zero);
        if(h.IsInvalid||!GetFileInformationByHandle(h,out info)||!Safe(info.flags,directory)){
            h.Dispose();throw new IOException();
        }
        return h;
    }
    sealed class Hold : IDisposable
    {
        readonly Stack<SafeFileHandle> handles=new Stack<SafeFileHandle>();
        internal Hold(string path)
        {
            try{
                string prefix=Path.GetPathRoot(path);
                foreach(var part in path.Substring(prefix.Length).Split('\\')){
                    if(!Component(part))throw new IOException();
                    prefix=Path.Combine(prefix,part);
                    FileData ignored;
                    handles.Push(Open(prefix,true,false,out ignored));
                }
            }catch{Dispose();throw;}
        }
        public void Dispose(){while(handles.Count>0)handles.Pop().Dispose();}
    }
    static bool Component(string value)
    {
        return !String.IsNullOrEmpty(value) && value.TrimEnd(' ','.')==value &&
            value.IndexOfAny(Path.GetInvalidFileNameChars())<0 &&
            !Regex.IsMatch(value,@"\A(?:con|nul|prn|aux|com[0-9]|lpt[0-9])(?:\.|\z)",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);
    }

    static string Other(string path,bool enable)
    {
        return enable?path.Substring(0,path.Length-Suffix.Length):path+Suffix;
    }
    static bool Exists(string path)
    {
        try{File.GetAttributes(path);return true;}
        catch(FileNotFoundException){return false;}
    }
    void Add(string path,bool top)
    {
        var file=Path.GetFileName(path);
        bool enabled=!file.EndsWith(Suffix,StringComparison.OrdinalIgnoreCase);
        var active=enabled?file:Other(file,true);
        string ext=Path.GetExtension(active).ToLowerInvariant();
        if(ext!=".asi"&&ext!=".dll"&&ext!=".js"&&ext!=".cs"&&ext!=".lua")return;
        if(top && ext!=".asi")return;
        var name=Path.GetFileNameWithoutExtension(active);
        if(!Component(name)||!Component(active))return;
        FileData identity;
        using(Open(path,false,false,out identity)){}
        var relative=path.Substring(profile.Length+1).Replace('\\','/');
        string stem=Regex.Replace(name,@"[\s_.-]","").ToLowerInvariant();
        bool locked=ext==".dll"||Core.IsMatch(stem)||identity.links!=1||
            (identity.flags&(FileAttributes.ReadOnly|FileAttributes.System))!=0||
            (guarded && !enabled && ext==".asi" && (Same.Equals(relative,"mods/"+file)||Same.Equals(relative,"bin/mods/"+file)));
        // The installer already flags competing Kerosene menus as a conflict.
        // Leave the user free to disable one, never introduce one by enabling it.
        bool competing=!enabled&&Same.Equals(relative,"mods/Kerosene.asi.disabled");
        var target=Other(path,!enabled);
        string reason=locked?"protected":target.Length>=260?"unavailable":(competing||Exists(target))?"conflict":Running?"running":"";
        rows.Add(new Row{
            id=Guid.NewGuid().ToString("N"),name=name,file=file,path=relative,ext=ext.Substring(1),enabled=enabled,
            bytes=identity.Length,modified=DateTime.FromFileTimeUtc(identity.Written).ToString("o"),
            reason=reason,identity=identity
        });
    }

    // Breadth first, with limits on all visited entries including non-mod files.
    // Only the chosen profile's mod roots are recursive. Sibling installs and
    // a separate game named in game-dir.txt do not belong to this selection.
    internal static ExternalMods Scan(string mods,bool guarded,bool running)
    {
        var snapshot=new ExternalMods(mods,guarded,running);
        snapshot.Read(mods);
        return snapshot;
    }
    static bool IOFailure(Exception e)
    {
        return e is IOException||e is UnauthorizedAccessException||e is ArgumentException||
            e is NotSupportedException||e is System.Security.SecurityException;
    }
    void Read(string mods)
    {
        int entries=0,folders=0;
        var queue=new Queue<KeyValuePair<string,int>>();
        using(new Hold(mods)){
            // Inspect the active profile and its conventional runtime folder.
            // A linked title can have another independent mods tree.
            foreach(var parent in new[]{profile,Path.Combine(profile,"bin")}){
                try{
                    if(!Safe(File.GetAttributes(parent),true))continue;
                    using(new Hold(parent)){
                        foreach(var root in Roots){
                            var path=Path.Combine(parent,root);
                            try{
                                if(Safe(File.GetAttributes(path),true))queue.Enqueue(new KeyValuePair<string,int>(path,1));
                            }catch(FileNotFoundException){}catch(DirectoryNotFoundException){}
                        }
                        queue.Enqueue(new KeyValuePair<string,int>(parent,0));
                    }
                }catch(FileNotFoundException){}catch(DirectoryNotFoundException){}
                catch(Exception e){if(!IOFailure(e))throw;Partial=true;}
            }
        }
        while(queue.Count!=0){
            var next=queue.Dequeue();
            try{
                using(new Hold(next.Key)){
                    foreach(var path in Directory.EnumerateFileSystemEntries(next.Key)){
                        if(++entries>MaxEntries||rows.Count>=MaxFiles){Partial=true;queue.Clear();break;}
                        try{
                            var leaf=Path.GetFileName(path);
                            if(!Component(leaf)||leaf.StartsWith(".",StringComparison.Ordinal))continue;
                            var attrs=File.GetAttributes(path);
                            if(Safe(attrs,false)){Add(path,next.Value==0);continue;}
                            if(next.Value==0||!Safe(attrs,true)||Exclude.Contains(leaf))continue;
                            if(next.Value>=MaxDepth||++folders>MaxFolders){Partial=true;continue;}
                            queue.Enqueue(new KeyValuePair<string,int>(path,next.Value+1));
                        }catch(Exception e){if(!IOFailure(e))throw;Partial=true;}
                    }
                }
            }catch(Exception e){if(!IOFailure(e))throw;Partial=true;}
        }
        foreach(var group in rows.GroupBy(r=>r.name+"."+r.ext,Same))
            if(group.Count()>1)foreach(var row in group)row.duplicate=true;
        rows.Sort((a,b)=>{int n=Same.Compare(a.name,b.name);return n==0?Same.Compare(a.path,b.path):n;});
    }

    // No browser-provided path, no overwrite, no new file. FILE_RENAME_INFO
    // targets the exact inspected handle and leaves ReplaceIfExists false.
    internal string Toggle(string id,bool enabled,Func<bool> running)
    {
        var row=rows.Find(r=>String.Equals(r.id,id,StringComparison.Ordinal));
        if(row==null||row.enabled==enabled)return "changed";
        if(!row.toggleable)return row.reason;
        if(running())return "running";
        var source=Path.Combine(profile,row.path.Replace('/','\\'));
        var target=Other(source,enabled);
        try{
            using(new Hold(Path.GetDirectoryName(source))){
                if(Exists(target))return "conflict";
                FileData info;
                using(var file=Open(source,false,true,out info)){
                    if(!info.Matches(row.identity))return "changed";
                    if(info.links!=1||(info.flags&(FileAttributes.ReadOnly|FileAttributes.System))!=0)return "protected";
                    var bytes=Encoding.Unicode.GetBytes(target);
                    int offset=IntPtr.Size*2;
                    var buffer=new byte[offset+4+bytes.Length+2];
                    Buffer.BlockCopy(BitConverter.GetBytes(bytes.Length),0,buffer,offset,4);
                    Buffer.BlockCopy(bytes,0,buffer,offset+4,bytes.Length);
                    if(running())return "running";
                    if(!SetFileInformationByHandle(file,3,buffer,(uint)buffer.Length))
                        return Exists(target)?"conflict":"failed";
                    return "";
                }
            }
        }catch(Exception e){if(!IOFailure(e))throw;return "unavailable";}
    }
}
