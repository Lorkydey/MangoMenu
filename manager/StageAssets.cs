using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Web.Script.Serialization;

// Only unpack a short-lived, validated stage packet. Raw game resources,
// game paths and material identifiers never enter the WebView message.
internal static partial class StageAssets
{
    const int PacketLimit=46*1024*1024, Stride=24;

    // These two renderers are optional. A partial unzip must not stop Library,
    // settings or recovery, and a mismatched native helper must not be loaded.
    static readonly object healthLock=new object();
    static readonly Dictionary<string,string> verifiedFiles=new Dictionary<string,string>();
    internal static string PreviewStatus(string name, bool rescan=false)
    {
        if(name!="MangoStage.dll" && name!="MangoOutfit.exe") return "different";
        lock(healthLock){
            try{
                var file=new FileInfo(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,name));
                if(!file.Exists){ verifiedFiles.Remove(name); return "missing"; }
                if((file.Attributes&FileAttributes.ReparsePoint)!=0 || file.Length==0 || file.Length>64*1024*1024)
                    return "different";
                string id=file.Length+"/"+file.LastWriteTimeUtc.Ticks;
                string last;
                if(!rescan && verifiedFiles.TryGetValue(name,out last) && id==last) return "verified";
                verifiedFiles.Remove(name);
                using(var manifest=typeof(StageAssets).Assembly.GetManifestResourceStream("preview-digests.txt")){
                    if(manifest==null)return "different";
                    using(var reader=new StreamReader(manifest))
                    using(var stream=file.Open(FileMode.Open,FileAccess.Read,FileShare.Read))
                    using(var hash=System.Security.Cryptography.SHA256.Create()){
                        var entry=BitConverter.ToString(hash.ComputeHash(stream)).Replace("-","")+" "+name;
                        string line;
                        while((line=reader.ReadLine())!=null){
                            if(line==entry){verifiedFiles[name]=id;return "verified";}
                        }
                    }
                }
            }catch(IOException){}catch(UnauthorizedAccessException){}
            return "different";
        }
    }

    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport("MangoStage.dll", CharSet=CharSet.Unicode, ExactSpelling=true)]
    static extern IntPtr MangoStageWeapon(string game, string weapon, string kit, out int size);
    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport("MangoStage.dll", CharSet=CharSet.Unicode, ExactSpelling=true)]
    static extern IntPtr MangoStageOutfit(string game, int actor, out int size);

    sealed class Part
    {
        public string id, group, model;
        public uint socket;
    }
    static readonly Dictionary<string,List<Part>> Weapons=ReadTable();
    static Dictionary<string,List<Part>> ReadTable()
    {
        var table=new Dictionary<string,List<Part>>(StringComparer.Ordinal);
        using(var stream=typeof(StageAssets).Assembly.GetManifestResourceStream("gun-desk.txt"))
        using(var reader=new StreamReader(stream,Encoding.UTF8)){
            string line;
            while((line=reader.ReadLine())!=null){
                var fields=line.Split('|');
                if(fields[0]=="W")table.Add(fields[1],new List<Part>());
                else if(fields[0]=="P")table[fields[1]].Add(new Part{
                    id=fields[2],group=fields[3],model=fields[5],socket=Convert.ToUInt32(fields[6],16)
                });
            }
        }
        return table;
    }

    public static object Weapon(string gameDir, string weaponId, string[] partIds)
    {
        List<Part> parts;
        if(weaponId==null || !Weapons.TryGetValue(weaponId,out parts) || partIds==null || partIds.Length>32)
            throw new InvalidDataException("Invalid weapon preview.");
        var selected=new Dictionary<string,Part>(StringComparer.Ordinal);
        var kit=new StringBuilder("-");
        foreach(string id in partIds){
            var match=parts.Find(p=>p.id==id);
            if(match==null || selected.ContainsKey(match.group))
                throw new InvalidDataException("Invalid or conflicting weapon attachments.");
            selected.Add(match.group,match);
            kit.Append(match.model);
        }
        if(String.IsNullOrEmpty(gameDir) || gameDir.IndexOf('\0')>=0)return null;
        try{
            int size;
            if(PreviewStatus("MangoStage.dll")!="verified")return null;
            IntPtr packet=MangoStageWeapon(gameDir,weaponId,kit.ToString(),out size);
            return Decode(packet,size,parts,selected);
        }catch(DllNotFoundException){return null;}
        catch(EntryPointNotFoundException){return null;}
        catch(BadImageFormatException){return null;}
    }

    public static object Outfit(string gameDir,string who,string[] ids=null)
    {
        if(who!="Jason" && who!="Lucia")throw new InvalidDataException("Invalid outfit preview.");
        if(String.IsNullOrEmpty(gameDir) || gameDir.IndexOf('\0')>=0)return null;
        if(ids!=null){
            object fitted=Fitted(gameDir,who,ids);
            if(fitted!=null)return fitted;
        }
        try{
            int size;
            if(PreviewStatus("MangoStage.dll")!="verified")return null;
            IntPtr packet=MangoStageOutfit(gameDir,who=="Jason"?1:2,out size);
            return Decode(packet,size,new List<Part>(),new Dictionary<string,Part>(),true);
        }catch(DllNotFoundException){return null;}
        catch(EntryPointNotFoundException){return null;}
        catch(BadImageFormatException){return null;}
    }

    static bool OutfitIds(string[] ids)
    {
        return ids!=null && ids.Length<=24 && ids.All(id=>id!=null && id.Length==8 &&
            id.All(c=>c>='0'&&c<='9'||c>='A'&&c<='F'));
    }

    public static object OutfitThumbnail(string gameDir,string who,string id)
    {
        return Fitted(gameDir,who,new[]{id},"--tile ");
    }

    public static object OutfitPortrait(string gameDir,string who,string[] ids)
    {
        return Fitted(gameDir,who,ids,"--portrait ");
    }

    // One bounded anonymous pipe per installation. The decoder owns the
    // read-only archive indices and caches previously fitted surfaces. Send
    // only validated catalog IDs; never accept arbitrary commands or paths.
    static readonly object outfitLock=new object();
    static Process outfitProcess;
    static string outfitGame;
    static DateTime lastFit;
    const int OutfitIdleMs=30000;
    static readonly System.Threading.Timer outfitTimer=new System.Threading.Timer(_=>{
        lock(outfitLock){
            if(outfitProcess!=null && (DateTime.UtcNow-lastFit).TotalMilliseconds>=OutfitIdleMs)
                StopDecoder();
        }
    },null,System.Threading.Timeout.Infinite,System.Threading.Timeout.Infinite);

    static void StopDecoder()
    {
        outfitTimer.Change(System.Threading.Timeout.Infinite,System.Threading.Timeout.Infinite);
        var child=outfitProcess;
        outfitProcess=null;
        outfitGame=null;
        if(child==null)return;
        try{
            try{child.StandardInput.Close();}catch(IOException){}
            if(!child.WaitForExit(250))child.Kill();
        }catch(InvalidOperationException){}
        catch(System.ComponentModel.Win32Exception){}
        finally{child.Dispose();}
    }

    public static void CloseOutfits()
    {
        // Never block a closing WebView on a pending archive read.
        if(System.Threading.Monitor.TryEnter(outfitLock)){
            try{StopDecoder();}finally{System.Threading.Monitor.Exit(outfitLock);}
        }else System.Threading.ThreadPool.QueueUserWorkItem(_=>{lock(outfitLock) StopDecoder();});
    }

    static object Fitted(string gameDir,string who,string[] ids,string mode="")
    {
        if(who!="Jason" && who!="Lucia" || !OutfitIds(ids))
            throw new InvalidDataException("Invalid outfit selection.");
        if(String.IsNullOrEmpty(gameDir) || gameDir.IndexOf('\0')>=0 ||
           gameDir.Length<3 || gameDir[1]!=':' || (gameDir[2]!='\\' && gameDir[2]!='/') ||
           gameDir.IndexOf(':',2)>=0)return null;
        string folder=AppDomain.CurrentDomain.BaseDirectory;
        string tool=Path.Combine(folder,"MangoOutfit.exe");
        byte[] response;
        lock(outfitLock){
            try{
                if(outfitProcess==null || outfitProcess.HasExited ||
                   !String.Equals(outfitGame,gameDir,StringComparison.OrdinalIgnoreCase)){
                    StopDecoder();
                    var drive=new DriveInfo(gameDir.Substring(0,3)).DriveType;
                    if(drive!=DriveType.Fixed && drive!=DriveType.Removable)return null;
                    if(PreviewStatus("MangoOutfit.exe",true)!="verified")return null;
                    var start=new ProcessStartInfo(tool,"--pipe"){
                        UseShellExecute=false,CreateNoWindow=true,RedirectStandardInput=true,
                        RedirectStandardOutput=true,WorkingDirectory=folder
                    };
                    start.EnvironmentVariables["MANGO_OUTFIT_GAME"]=gameDir;
                    outfitProcess=Process.Start(start);
                    outfitGame=gameDir;
                }
                var child=outfitProcess;
                var request=Encoding.ASCII.GetBytes(mode+who+" "+String.Join(" ",ids)+"\n");
                var write=child.StandardInput.BaseStream;
                write.Write(request,0,request.Length);
                write.Flush();
                var read=System.Threading.Tasks.Task.Run(()=>{
                    using(var input=new BinaryReader(child.StandardOutput.BaseStream,Encoding.UTF8,true)){
                        int length=input.ReadInt32();
                        if(length==0)return new byte[0];
                        if(length<20||length>PacketLimit)return null;
                        byte[] bytes=input.ReadBytes(length);
                        return bytes.Length==length?bytes:null;
                    }
                });
                if(!read.Wait(10000)||read.Result==null){StopDecoder();return null;}
                lastFit=DateTime.UtcNow;
                outfitTimer.Change(OutfitIdleMs,OutfitIdleMs);
                response=read.Result;
            }catch(IOException){StopDecoder();return null;}
            catch(UnauthorizedAccessException){StopDecoder();return null;}
            catch(InvalidOperationException){StopDecoder();return null;}
            catch(System.ComponentModel.Win32Exception){StopDecoder();return null;}
            catch(AggregateException){StopDecoder();return null;}
        }
        if(response.Length==0)return null;
        return DecodeBytes(response,new List<Part>(),new Dictionary<string,Part>(),true,true);
    }

    static object Decode(IntPtr packet,int size,List<Part> parts,Dictionary<string,Part> selected,bool outfit=false)
    {
        if(packet==IntPtr.Zero)return null;
        byte[] bytes;
        try{
            if(size<20 || size>PacketLimit)return null;
            bytes=new byte[size];
            Marshal.Copy(packet,bytes,0,size);
        }finally{Marshal.FreeCoTaskMem(packet);}
        return DecodeBytes(bytes,parts,selected,outfit,false);
    }

    static object DecodeBytes(byte[] bytes,List<Part> parts,Dictionary<string,Part> selected,bool outfit,bool fitted)
    {
        int size=bytes.Length;
        using(var stream=new MemoryStream(bytes,false))
        using(var reader=new BinaryReader(stream)){
            int version=reader.ReadInt32(),count=reader.ReadInt32(),pins=reader.ReadInt32(),batches=reader.ReadInt32();
            bool similar=reader.ReadInt32()!=0;
            if(version!=1 || count<=0 || count>1560000 || count%3!=0 || pins<0 || pins>256 ||
                batches<1 || batches>65 || 20+16*pins+count*Stride+batches*20>size)return null;
            var positions=new Dictionary<uint,float[]>();
            for(int i=0;i<pins;++i){
                uint socket=reader.ReadUInt32();
                var xyz=new[]{reader.ReadSingle(),reader.ReadSingle(),reader.ReadSingle()};
                if(xyz.All(v=>Math.Abs(v)<2))positions[socket]=xyz;
            }
            var anchors=new List<object>();
            foreach(var group in parts.GroupBy(p=>p.group)){
                Part choice;
                bool installed=selected.TryGetValue(group.Key,out choice);
                var part=installed?choice:group.FirstOrDefault(p=>positions.ContainsKey(p.socket));
                float[] xyz;
                if(part!=null && positions.TryGetValue(part.socket,out xyz))
                    anchors.Add(new{group=group.Key,id=installed?part.id:"",x=xyz[0],y=xyz[1],z=xyz[2]});
            }

            // Vertex stride 24. XYZ signed shorts / 60000, signed normal bytes
            // / 127, RGB and gloss / 255, zone byte, two pad bytes, float2 UV.
            var zones=new List<object>();
            var pages=new List<StagePage>();
            if(outfit&&!fitted){
                int offset=(int)stream.Position+13;
                for(int first=0;first<count;){
                    int zone=bytes[offset+first*Stride],end=first+3;
                    if(zone>16 || zones.Count>=17)return null;
                    while(end<count && bytes[offset+end*Stride]==zone)end+=3;
                    zones.Add(new{zone,start=first,count=end-first});
                    first=end;
                }
            }
            int vertexOffset=(int)stream.Position;
            var vertices=Take(stream,bytes,count*Stride);
            var maps=new List<object>();
            int next=0;
            for(int i=0;i<batches;++i){
                if(stream.Length-stream.Position<20)return null;
                int start=reader.ReadInt32(),length=reader.ReadInt32(),width=reader.ReadInt32();
                int height=reader.ReadInt32(),kind=reader.ReadInt32();
                if(start!=next || length<=0 || length>count-next || length%3!=0 ||
                    kind<0 || kind>3 || width<0 || width>(fitted?1024:512) || height<0 || height>512 ||
                    (kind==0 ? width!=0 || height!=0 : width==0 || height==0) ||
                    width*height*6>stream.Length-stream.Position)return null;
                var color=Take(stream,bytes,width*height*4);
                var normal=Take(stream,bytes,width*height*2);
                int zone=fitted ? bytes[vertexOffset+start*Stride+13] : -1;
                pages.Add(new StagePage{zone=zone,start=start,count=length,width=width,height=height,
                    kind=kind,color=color,normal=normal});
                if(fitted){
                    if(zone>16)return null;
                    zones.Add(new{zone,start,count=length,width,height,kind,color,normal});
                }else maps.Add(new{start,count=length,width,height,kind,color,normal});
                next+=length;
            }
            if(next!=count || stream.Position!=size)return null;
            return new StagePacket{vertices=vertices,count=count,maps=maps,anchors=anchors,similar=similar,
                zones=zones,fitted=fitted,pages=pages};
        }
    }

    // Keep the original JSON shape for existing callers. Only DecodeBytes
    // can construct these pages, with base64 produced from validated spans.
    sealed class StagePacket
    {
        public string vertices { get; set; }
        public int count { get; set; }
        public List<object> maps { get; set; }
        public List<object> anchors { get; set; }
        public bool similar { get; set; }
        public List<object> zones { get; set; }
        public bool fitted { get; set; }
        internal List<StagePage> pages;
    }

    sealed class StagePage
    {
        internal int zone,start,count,width,height,kind;
        internal string color,normal;
    }

    // JavaScriptSerializer escapes every character of every binary field,
    // even though Convert.ToBase64String never emits a JSON metacharacter.
    // Concatenate the validated buffers once. Ordinary text (in particular
    // weapon names and anchor IDs) always uses the normal JSON serializer.
    public static string FittedJson(object model)
    {
        StagePacket mesh=model as StagePacket;
        if(mesh==null)return null;
        var json=new JavaScriptSerializer();
        var parts=new List<string>{
            "{\"vertices\":\"",mesh.vertices,"\",\"count\":",mesh.count.ToString(System.Globalization.CultureInfo.InvariantCulture),
            ",\"anchors\":",json.Serialize(mesh.anchors),",\"similar\":",mesh.similar?"true":"false",
            mesh.fitted?",\"fitted\":true,\"maps\":[],\"zones\":[":",\"fitted\":false,\"zones\":"+json.Serialize(mesh.zones)+",\"maps\":["
        };
        bool first=true;
        foreach(var p in mesh.pages){
            if(!first)parts.Add(",");
            first=false;
            parts.Add(string.Format(System.Globalization.CultureInfo.InvariantCulture,
                "{{\"start\":{0},\"count\":{1},\"width\":{2},\"height\":{3},\"kind\":{4},",p.start,p.count,p.width,p.height,p.kind));
            if(p.zone>=0)parts.Add("\"zone\":"+p.zone.ToString(System.Globalization.CultureInfo.InvariantCulture)+",");
            parts.Add("\"color\":\"");
            parts.Add(p.color);
            parts.Add("\",\"normal\":\"");
            parts.Add(p.normal);
            parts.Add("\"}");
        }
        parts.Add("]}");
        return string.Concat(parts.ToArray());
    }

    static string Take(Stream stream,byte[] bytes,int length)
    {
        string encoded=Convert.ToBase64String(bytes,(int)stream.Position,length);
        stream.Position+=length;
        return encoded;
    }
}
