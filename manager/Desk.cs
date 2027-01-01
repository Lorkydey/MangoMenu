using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Collections.Generic;
using System.Threading.Tasks;

// The UI submits IDs and choices only. Never accept native preset text or a
// filename from the WebView, even for an offline creation.
internal sealed class DeskDraft
{
    public string title {get;set;}
    public string author {get;set;}
    public string who {get;set;}
    public string[] clothes {get;set;}
    public string[] guns {get;set;}
    public string[][] parts {get;set;}
    public string car {get;set;}
    public string variant {get;set;}
    public bool black {get;set;}
    public bool tint {get;set;}
    public int tintLevel {get;set;}
    public string[] carParts {get;set;}
    public int? dirt {get;set;}
    public string paintColor {get;set;}
    public string trimColor {get;set;}
    public string[] saved {get;set;}
    public string[] installed {get;set;}

    static void Check(bool ok,string reason){if(!ok)throw new InvalidDataException(reason);}
    internal string Build(string dir, MangoStore library)
    {
        title=(title??"").Trim();
        author=(author??"").Trim();
        if(author=="")author="Local";
        foreach(string value in new[]{title,author})
            Check(value!="" && value[0]!=';' && value[0]!='#' && !value.Contains("|") && !value.Any(char.IsControl)
                && Encoding.UTF8.GetByteCount(value)<=56,"Choose a shorter pack or creator name.");
        Check(clothes!=null && guns!=null && parts!=null && saved!=null && installed!=null && guns.Length==parts.Length &&
            clothes.Length<=24 && guns.Length<=6 && parts.All(p=>p!=null&&p.Length<=40) && saved.Length+installed.Length<=12,
            "Check the selected items.");
        int n=(clothes.Length>0?1:0)+(guns.Length>0?1:0)+(!String.IsNullOrEmpty(car)?1:0)+saved.Length+installed.Length;
        Check(n>0 && n<=12,"Choose between 1 and 12 creations.");
        var packs=new List<string>();
        if(clothes.Length>0)packs.Add(OutfitDesk.Pack(dir,who,clothes,title+(n>1?" - "+who:""),author));
        if(guns.Length>0)packs.Add(GunDesk.Pack(dir,guns,parts,title+(n>1?" - Loadout":""),author));
        if(!String.IsNullOrEmpty(car))packs.Add(CarDesk.Pack(dir,car,black,tint,title+(n>1?" - Ride":""),author,variant,tintLevel,carParts,dirt??-1,paintColor,trimColor));
        else Check(String.IsNullOrEmpty(variant) && tintLevel==0 && (carParts==null || carParts.Length==0) && (dirt??-1)==-1 && String.IsNullOrEmpty(paintColor) && String.IsNullOrEmpty(trimColor), "Choose a vehicle first.");
        if(saved.Length>0){
            var local=MangoCreations.Read(dir);
            foreach(string id in saved){
                var item=local.FirstOrDefault(c=>c.id==id);
                Check(item!=null,"A save has changed. Check your selection.");
                packs.Add(item.Pack(n==1?title:item.title,author,item.description));
            }
        }
        foreach(string id in installed)packs.Add(library.PackText(id));
        return MangoStore.Combine(title,author,packs.ToArray());
    }
}

internal sealed partial class MangoManager
{
    string pendingDraft;
    int catalogTicket;

    async void ReadDesk()
    {
        var dir=data;
        int ticket=++catalogTicket,session=generation;
        try{
            var payload=await Task.Run(()=>new{
                looks=OutfitDesk.Catalog(dir),
                models=OutfitDesk.StoryModels,
                guns=GunDesk.Catalog(dir),
                cars=CarDesk.Catalog(dir)
            });
            if(!IsDisposed&&session==generation&&ticket==catalogTicket&&Ready())Send(new{desk=payload,session});
        }catch(Exception e){
            if(!IsDisposed&&session==generation&&ticket==catalogTicket)Send(new{deskError=e.Message,session});
        }
    }

    async Task Design(string message,bool play=false)
    {
        var draft=json.Deserialize<DeskDraft>(message);
        string dir=data;int session=generation;var library=store;
        string raw=await Task.Run(()=>draft.Build(dir,library));
        if(IsDisposed||session!=generation||!Ready())return;
        if(play){
            store.QueueDesign(raw,System.Diagnostics.Process.GetCurrentProcess().Id);
            Environment.ExitCode=0x4D101;
            Close();return;
        }
        var row=store.PreviewCollection(raw);
        incomingFile=null;pendingDraft=raw;incomingKey=Guid.NewGuid().ToString("N");
        Send(new{incoming=row,token=incomingKey,session,created=true});
    }

    void SaveDesign(Dictionary<string,object> payload)
    {
        if(pendingDraft==null || (string)payload["token"]!=incomingKey)throw new IOException("Review the creation first.");
        var name=Regex.Match(pendingDraft,@"(?m)^title=([^\r\n]+)").Groups[1].Value;
        Deliver(payload,ShareFilename(name),pendingDraft);
    }

    // Serve PNG previews only from this game's Mango gallery. Neither full
    // file paths nor references to other installations cross the web view.
    Stream Gallery(string url)
    {
        var match=Regex.Match(url,@"\Agallery/([0-9]{1,9})/(cars|items)/([a-zA-Z0-9_]{1,64})\.png\z");
        if(!match.Success || match.Groups[1].Value!=generation.ToString() || data==null)return null;
        var name=match.Groups[3].Value;
        if(Regex.IsMatch(name,@"^(?:CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])$",RegexOptions.IgnoreCase))return null;
        foreach(var mode in new[]{"","hd"}){
            string dir=data;
            try{
                foreach(string leaf in new[]{"gallery",mode,match.Groups[2].Value}){
                    if(leaf=="")continue;
                    dir=Path.Combine(dir,leaf);
                    if((File.GetAttributes(dir)&FileAttributes.ReparsePoint)!=0)return null;
                }
                var path=Path.Combine(dir,name+".png");
                var f=new FileInfo(path);
                if(!f.Exists || (f.Attributes&FileAttributes.ReparsePoint)!=0 || f.Length>5*1024*1024)continue;
                using(var stream=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete)){
                    var head=new byte[8];
                    if(stream.Read(head,0,8)!=8 || !head.SequenceEqual(new byte[]{137,80,78,71,13,10,26,10}))continue;
                    var bytes=new MemoryStream();
                    stream.Position=0;stream.CopyTo(bytes);bytes.Position=0;
                    return bytes;
                }
            }catch(IOException){}catch(UnauthorizedAccessException){}
        }
        return null;
    }
}
