using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Collections.Generic;
using System.Windows.Forms;
using System.Threading.Tasks;
using System.Security.Cryptography;

internal sealed partial class MangoManager
{
    string incomingFile, incomingKey, lastCreationsStamp;
    int requestNo;
    bool watchCreations;

    static string CreationsStamp(string dir)
    {
        if(!Directory.Exists(dir))return "";
        var keys=new List<string>{"outfits.ini","saved_npcs.ini","outfit_names.ini","loadouts.txt","vehicles_saved.ini","vehicle_favorites.ini","themes"};
        for(int i=1;i<=16;i++)keys.Add("scene_"+i+".ini");
        var builder=new StringBuilder();
        foreach(string name in keys)builder.Append(TimeOf(Path.Combine(dir,name))).Append('/');
        string themes=Path.Combine(dir,"themes");
        if(Directory.Exists(themes)&&(File.GetAttributes(themes)&FileAttributes.ReparsePoint)==0)
            foreach(string path in Directory.EnumerateFiles(themes,"*.ini").Take(100))
                builder.Append(TimeOf(path)).Append('/');
        return builder.ToString();
    }
    void ResetWorkshop(){
        ++requestNo;
        watchCreations=false;
        pendingDraft=incomingKey=incomingFile=lastCreationsStamp=null;
    }
    async void ReadCreations(bool force)
    {
        if(!watchCreations||!Ready())return;
        int request=requestNo,session=generation;
        string folder=data;
        try{
            string fingerprint=CreationsStamp(folder);
            if(!force && lastCreationsStamp==fingerprint)return;
            request=++requestNo;
            lastCreationsStamp=fingerprint;
            var rows=await Task.Run(()=>{
                var list=new List<object>();
                foreach(var c in MangoCreations.Read(folder)){
                    try{
                        var row=MangoStore.PreviewText(c.Pack(c.title,"Local",c.description));
                        list.Add(new{key=c.id,character=c.character,pack=row,ticket=c.ticket,copies=c.copies,
                            favorite=c.type=="car"&&c.slot.StartsWith("favorite.",StringComparison.Ordinal)});
                    }catch(InvalidDataException){}
                }
                return list;
            });
            if(watchCreations&&request==requestNo&&session==generation&&!IsDisposed)
                Send(new{creations=rows,session});
        }catch(Exception e){
            if(watchCreations&&request==requestNo&&session==generation&&!IsDisposed){
                lastCreationsStamp=null;
                Send(new{creations=new object[0],session,creationError=e.Message});
            }
        }
    }

    void DeleteCreation(string id, string ticket)
    {
        if(!watchCreations)throw new IOException("This save changed. Refresh and try again.");
        // The ASI refreshes its caches when its own overlay returns. A separate
        // desktop window cannot signal that handoff to a running game.
        if(!inGame && IsRunning())throw new IOException("Use Mango Manager in game or close the game first.");
        ++requestNo;
        try{
            using(store.LockFile())MangoCreations.Delete(data,id,ticket);
            Send(new{done="deleteCreation",id,ticket,session=generation});
        }finally{ReadCreations(true);}
    }

    static string ShareFilename(string title){
        string safe=Regex.Replace(title,@"[^\p{L}\p{N} _.-]","").Trim(' ','.');
        if(safe.Length>64)safe=safe.Substring(0,64).Trim(' ','.');
        if(safe==""||Regex.IsMatch(safe,@"(?i)^(con|prn|aux|nul|com\d|lpt\d)(\.|$)"))safe="Mango creation";
        return safe+".mango";
    }

    // Only the OS picker can set a destination. The UI supplies a creation ID,
    // never a path. Re-read the selected save to catch edits while the dialog was open.
    string PrepareShare(Dictionary<string,object> message,out string filename){
        string key=(string)message["id"];
        string raw;
        if((bool)message["mine"]){
            var current=MangoCreations.Read(data).FirstOrDefault(c=>c.id==key);
            if(current==null)throw new IOException("This save changed. Refresh and try again.");
            string name=((string)message["title"]).Trim();
            string author=((string)message["author"]).Trim();
            string notes=((string)message["description"]).Trim();
            raw=MangoStore.ValidatePack(current.Pack(name,author==""?"Local":author,notes));
        }else raw=store.PackText(key);
        string title=Regex.Match(raw,@"(?m)^title=([^\r\n]+)").Groups[1].Value;
        filename=ShareFilename(title);
        return raw;
    }
    static void WriteNewPack(string file,byte[] bytes){
        if(!String.Equals(Path.GetExtension(file),".mango",StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("Choose a .mango file.");
        bool created=false;
        try{
            using(var f=new FileStream(file,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                created=true; f.Write(bytes,0,bytes.Length);f.Flush(true);
            }
        }catch{
            if(created)File.Delete(file);
            throw;
        }
    }
    static string ClipboardPack(string dir,string name,byte[] bytes){
        string digest;
        using(var sha=SHA256.Create())digest=BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-","");
        string folder=Path.Combine(dir,digest);
        Directory.CreateDirectory(folder);
        if(new[]{dir,folder}.Any(p=>(File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0))
            throw new IOException("Invalid sharing folder.");
        string file=Path.Combine(folder,name);
        if(!File.Exists(file))WriteNewPack(file,bytes);
        var info=new FileInfo(file);
        if((info.Attributes&FileAttributes.ReparsePoint)!=0||info.Length!=bytes.Length||!File.ReadAllBytes(file).SequenceEqual(bytes))
            throw new IOException("Share copy changed. Use Save file.");
        return file;
    }
    void Export(Dictionary<string,object> message){
        string name;
        string raw=PrepareShare(message,out name);
        Deliver(message,name,raw);
    }
    void Deliver(Dictionary<string,object> message,string name,string raw){
        var bytes=new UTF8Encoding(false,true).GetBytes(raw);
        bool copy=(bool)message["copy"];
#if MANAGER_TEST
        string export=Path.Combine(root,name);
        if(copy)export=ClipboardPack(Path.Combine(root,"Shared"),name,bytes);
        else WriteNewPack(export,bytes);
#else
        if(copy){
            var dest=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"MangoManager","Shared");
            string copyPath=ClipboardPack(dest,name,bytes);
            Clipboard.SetFileDropList(new System.Collections.Specialized.StringCollection{copyPath});
        }else{
            var text=Picker(message);
            using(var pick=new SaveFileDialog{Title=text.Share,DefaultExt="mango",AddExtension=true,
                        Filter=text.Filter,FileName=name,RestoreDirectory=true,
                        CreatePrompt=false,OverwritePrompt=false,CheckPathExists=true}){
                if(pick.ShowDialog(this)!=DialogResult.OK)return;
                if(File.Exists(pick.FileName))throw new IOException("This file exists. Choose another name.");
                WriteNewPack(pick.FileName,bytes);
            }
        }
#endif
        Send(new{done=copy?"copiedPack":"exported",name});
    }

    void PickPack(bool paste,PickerText text){
        pendingDraft=incomingFile=incomingKey=null;
        string path;
#if MANAGER_TEST
        path=Path.Combine(root,"Ocean Night.mango");
#else
        if(paste){
            var paths=Clipboard.GetFileDropList();
            if(paths.Count!=1)throw new IOException("Copy one .mango file first.");
            path=paths[0];
        }else{
            using(var pick=new OpenFileDialog{Title=text.Import,Filter=text.Filter,RestoreDirectory=true,CheckFileExists=true,Multiselect=false}){
                if(pick.ShowDialog(this)!=DialogResult.OK)return;
                path=pick.FileName;
            }
        }
#endif
        if(!Regex.IsMatch(path,@"^[A-Za-z]:[\\/]")||new DriveInfo(Path.GetPathRoot(path)).DriveType==DriveType.Network)
            throw new IOException("Choose a local file.");
        var previewRow=store.PreviewPack(path);
        incomingKey=Guid.NewGuid().ToString("N");
        incomingFile=path;
        Send(new{incoming=previewRow,token=incomingKey,session=generation});
    }
    // Only the collection just reviewed by this overlay may be sent to its parent.
    void QueueGameKit(string token,string id){
        if(String.IsNullOrEmpty(token)||token!=incomingKey)throw new IOException("Reopen the file to check it first.");
        int pid=System.Diagnostics.Process.GetCurrentProcess().Id;
        if(pendingDraft!=null)store.QueueKit(pendingDraft,id,pid);
        else if(incomingFile!=null)store.QueueKitFile(incomingFile,id,pid);
        else throw new IOException("Review the creation first.");
        pendingDraft=incomingFile=incomingKey=null;
    }
    void ConfirmImport(string token,string id){
        if(pendingDraft!=null && token==incomingKey){
            store.AddCollection(pendingDraft,id);pendingDraft=incomingKey=null;return;
        }
        if(incomingFile==null||token!=incomingKey)throw new IOException("Reopen the file to check it first.");
        var file=incomingFile;
        incomingFile=incomingKey=null;
        store.ImportPack(file,id);
    }
}
